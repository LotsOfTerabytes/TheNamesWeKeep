#include "Atmosphere/TNWKAtmosphereAuthority.h"

#include "Atmosphere/TNWKAtmosphereLog.h"
#include "UObject/Object.h"

namespace
{
	int32 GViolationCount = 0;
	int32 GQuietDepth = 0;

	FString DescribeObject(const UObject* Object)
	{
		return Object ? Object->GetPathName() : FString(TEXT("(null)"));
	}
}

void TNWKAtmosphereAuthority::ReportViolation(const UObject* Domain, const TCHAR* Rule, const FString& Detail)
{
	++GViolationCount;
	if (GQuietDepth > 0)
	{
		UE_LOG(LogTNWKAtmosphere, Display, TEXT("[%s] (expected by test) %s in %s"), Rule, *Detail, *DescribeObject(Domain));
		return;
	}
#if UE_BUILD_SHIPPING
	// Counted only.
#elif UE_BUILD_TEST
	UE_LOG(LogTNWKAtmosphere, Error, TEXT("[%s] %s in %s. Owner: rendering-lighting. Fix: route the value through the Atmosphere Director's inputs."),
		Rule, *Detail, *DescribeObject(Domain));
#else
	ensureMsgf(false, TEXT("[%s] %s in %s. Owner: rendering-lighting. Fix: route the value through the Atmosphere Director's inputs."),
		Rule, *Detail, *DescribeObject(Domain));
#endif
}

int32 TNWKAtmosphereAuthority::GetViolationCount()
{
	return GViolationCount;
}

TNWKAtmosphereAuthority::FScopedQuietViolations::FScopedQuietViolations()
{
	++GQuietDepth;
}

TNWKAtmosphereAuthority::FScopedQuietViolations::~FScopedQuietViolations()
{
	--GQuietDepth;
}

TMap<TObjectKey<UObject>, TWeakObjectPtr<const UObject>>& FTNWKAtmosphereWriterRegistry::Writers()
{
	static TMap<TObjectKey<UObject>, TWeakObjectPtr<const UObject>> Map;
	return Map;
}

bool FTNWKAtmosphereWriterRegistry::ClaimSoleWriter(const UObject* Domain, const UObject* Writer)
{
	check(IsInGameThread());
	if (!Domain || !Writer)
	{
		return false;
	}
	TWeakObjectPtr<const UObject>& Slot = Writers().FindOrAdd(TObjectKey<UObject>(Domain));
	const UObject* Current = Slot.Get();
	if (Current && Current != Writer)
	{
		TNWKAtmosphereAuthority::ReportViolation(Domain, TEXT("REN.SoleAuthority"),
			FString::Printf(TEXT("Second atmosphere writer %s refused; %s already holds the lighting"),
				*DescribeObject(Writer), *DescribeObject(Current)));
		return false;
	}
	Slot = Writer;
	return true;
}

void FTNWKAtmosphereWriterRegistry::ReleaseWriter(const UObject* Domain, const UObject* Writer)
{
	check(IsInGameThread());
	const TObjectKey<UObject> Key(Domain);
	if (TWeakObjectPtr<const UObject>* Slot = Writers().Find(Key))
	{
		if (!Slot->IsValid() || Slot->Get() == Writer)
		{
			Writers().Remove(Key);
		}
	}
}

bool FTNWKAtmosphereWriterRegistry::IsSoleWriter(const UObject* Domain, const UObject* Writer)
{
	return Writer != nullptr && GetWriter(Domain) == Writer;
}

const UObject* FTNWKAtmosphereWriterRegistry::GetWriter(const UObject* Domain)
{
	if (const TWeakObjectPtr<const UObject>* Slot = Writers().Find(TObjectKey<UObject>(Domain)))
	{
		return Slot->Get();
	}
	return nullptr;
}

const FName& FTNWKLookOverrideRegistry::Memory1891()
{
	static const FName Name(TEXT("LO_Memory1891"));
	return Name;
}

namespace
{
	struct FOverrideEntry
	{
		FName Name;
		TArray<FName> Missions;
	};

	const TArray<FOverrideEntry>& OverrideEntries()
	{
		// The only approved override (WORLD_STREAMING_ARCHITECTURE.md section 4). Adding a row needs a registry
		// entry with an approved mission list and art-direction sign-off; C4_04 and C5_04 must never appear.
		static const TArray<FOverrideEntry> Entries = {
			{ FTNWKLookOverrideRegistry::Memory1891(), { FName(TEXT("P02")), FName(TEXT("C2_01")) } }
		};
		return Entries;
	}
}

bool FTNWKLookOverrideRegistry::IsRegistered(FName OverrideName)
{
	for (const FOverrideEntry& Entry : OverrideEntries())
	{
		if (Entry.Name == OverrideName)
		{
			return true;
		}
	}
	return false;
}

bool FTNWKLookOverrideRegistry::IsApproved(FName OverrideName, FName MissionId)
{
	if (MissionId.IsNone())
	{
		return false;
	}
	return GetApprovedMissions(OverrideName).Contains(MissionId);
}

TConstArrayView<FName> FTNWKLookOverrideRegistry::GetApprovedMissions(FName OverrideName)
{
	for (const FOverrideEntry& Entry : OverrideEntries())
	{
		if (Entry.Name == OverrideName)
		{
			return Entry.Missions;
		}
	}
	return TConstArrayView<FName>();
}

const FName& TNWKWorldParameters::GetName(ETNWKWorldParameter Parameter)
{
	static const FName Names[TNWKWorldParameterCount] = {
		FName(TEXT("Wetness")),
		FName(TEXT("SnowAmount")),
		FName(TEXT("SnowLine")),
		FName(TEXT("WindDir")),
		FName(TEXT("WindStrength")),
		FName(TEXT("Temperature")),
		FName(TEXT("FoliageSeason")),
		FName(TEXT("AspenGold")),
		FName(TEXT("DustAmount")),
		FName(TEXT("FireGlow")),
	};
	const int32 Index = FMath::Clamp(static_cast<int32>(Parameter), 0, TNWKWorldParameterCount - 1);
	return Names[Index];
}

bool TNWKWorldParameters::IsVector(ETNWKWorldParameter Parameter)
{
	return Parameter == ETNWKWorldParameter::WindDir;
}

int32 FTNWKWorldParameterWriter::Write(ITNWKWorldParameterSink& Sink, const FLinearColor (&Values)[TNWKWorldParameterCount], const UObject* Domain)
{
	int32 FoundForeign = 0;
	for (int32 Index = 0; Index < TNWKWorldParameterCount; ++Index)
	{
		const ETNWKWorldParameter Parameter = static_cast<ETNWKWorldParameter>(Index);
		if (!Sink.HasParameter(Parameter))
		{
			continue;
		}
		const bool bVector = TNWKWorldParameters::IsVector(Parameter);
		FLinearColor Observed(0.f, 0.f, 0.f, 0.f);
		const bool bRead = Sink.Read(Parameter, Observed);
		const bool bObservedMatches = bRead && (bVector ? Observed.Equals(LastWritten[Index], 1.e-5f)
			: FMath::IsNearlyEqual(Observed.R, LastWritten[Index].R, 1.e-5f));

		if (bWritten[Index] && bRead && !bObservedMatches)
		{
			++FoundForeign;
			++ForeignWrites;
			TNWKAtmosphereAuthority::ReportViolation(Domain, TEXT("REN.SoleAuthority"),
				FString::Printf(TEXT("MPC_World.%s was written outside the Atmosphere Director"),
					*TNWKWorldParameters::GetName(Parameter).ToString()));
		}

		const FLinearColor& Wanted = Values[Index];
		const bool bSame = bRead && (bVector ? Observed.Equals(Wanted, 1.e-6f) : FMath::IsNearlyEqual(Observed.R, Wanted.R, 1.e-6f));
		if (!bSame)
		{
			Sink.Write(Parameter, Wanted);
			++WritesIssued;
		}
		LastWritten[Index] = Wanted;
		bWritten[Index] = true;
	}
	return FoundForeign;
}

void FTNWKWorldParameterWriter::Reset()
{
	for (int32 Index = 0; Index < TNWKWorldParameterCount; ++Index)
	{
		bWritten[Index] = false;
	}
	ForeignWrites = 0;
	WritesIssued = 0;
}
