// The Names We Keep: unofficial fan concept. World-state core (US-NAR-02).
// TNWK.Story.Core.Parity: the C++ core must give the Node reference build's answers (D-WS-03).
// Loads world-state/data, replays the three campaign profiles of world-state/test/helpers.js and every golden
// save, and compares each digest and the final journals with world-state/fixtures/parity-golden.json, which
// world-state/tools/make-parity-fixture.js writes. Regenerate the fixture after any rule or content change:
//   node world-state/tools/make-parity-fixture.js

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "WorldState/StoryContent.h"
#include "WorldState/StoryContentLoader.h"
#include "WorldState/StoryJson.h"
#include "WorldState/StoryRules.h"
#include "WorldState/StoryWorld.h"
#include "WorldState/StoryCampaign.h"

namespace StoryParityPrivate
{
	// Packaged builds don't keep an FName's capitals (WITH_CASE_PRESERVING_NAME), and IDs never differ only by them.
#if WITH_CASE_PRESERVING_NAME
	constexpr ESearchCase::Type IdCase = ESearchCase::CaseSensitive;
#else
	constexpr ESearchCase::Type IdCase = ESearchCase::IgnoreCase;
#endif

	using FJsonObjectPtr = TSharedPtr<FJsonObject>;
	using FJsonValuePtr = TSharedPtr<FJsonValue>;

	static constexpr int32 MaxReportedMismatches = 25;

	static FJsonValuePtr Str(const FString& S) { return MakeShared<FJsonValueString>(S); }
	static FJsonValuePtr NameOrNull(FName N) { return N.IsNone() ? FJsonValuePtr(MakeShared<FJsonValueNull>()) : Str(N.ToString()); }

	static FJsonValuePtr NameList(const TArray<FName>& Names)
	{
		TArray<FJsonValuePtr> Items;
		for (const FName N : Names)
		{
			Items.Add(Str(N.ToString()));
		}
		return MakeShared<FJsonValueArray>(Items);
	}

	static FJsonValuePtr StringList(const TArray<FString>& Strings)
	{
		TArray<FJsonValuePtr> Items;
		for (const FString& S : Strings)
		{
			Items.Add(Str(S));
		}
		return MakeShared<FJsonValueArray>(Items);
	}

	/** Same shape as digest() in world-state/tools/make-parity-fixture.js. */
	static FJsonObjectPtr Digest(const FStoryWorld& W, bool bFull)
	{
		const FStoryContent& C = W.Content();
		const FStoryProjection& S = W.State();
		const FJsonObjectPtr D = MakeShared<FJsonObject>();
		D->SetStringField(TEXT("date"), FStoryDay::Format(S.Date));
		D->SetStringField(TEXT("chapter"), W.Chapter().ToString());
		D->SetStringField(TEXT("protagonist"), W.Protagonist().ToString());
		D->SetField(TEXT("active"), NameOrNull(S.Active));
		D->SetField(TEXT("stage"), NameOrNull(S.Stage));
		D->SetStringField(TEXT("freeRoam"), StoryCoreNames::FreeRoamName(S.FreeRoam));
		D->SetNumberField(TEXT("journalLength"), W.Journal().Num());
		D->SetStringField(TEXT("ceiling"), FStoryDay::Format(W.Ceiling()));
		D->SetNumberField(TEXT("warnings"), S.Warnings.Num());

		const FJsonObjectPtr Facts = MakeShared<FJsonObject>();
		for (const TPair<FName, FStoryCoreValue>& F : W.Facts())
		{
			Facts->SetField(F.Key.ToString(), FStoryJson::ValueToJson(F.Value));
		}
		D->SetObjectField(TEXT("facts"), Facts);

		TArray<FName> Knowers = { FName(TEXT("player")) };
		for (const FStoryPerson& P : C.People)
		{
			Knowers.Add(P.Id);
		}
		const FJsonObjectPtr Knows = MakeShared<FJsonObject>();
		for (const FStoryFactDef& F : C.Facts)
		{
			TArray<FName> Who;
			for (const FName K : Knowers)
			{
				if (W.Knows(K, F.Id))
				{
					Who.Add(K);
				}
			}
			if (Who.Num() > 0)
			{
				Knows->SetField(F.Id.ToString(), NameList(Who));
			}
		}
		D->SetObjectField(TEXT("knows"), Knows);

		const FJsonObjectPtr Flags = MakeShared<FJsonObject>();
		for (const TPair<FName, FStoryCoreValue>& F : S.Flags)
		{
			Flags->SetField(F.Key.ToString(), FStoryJson::ValueToJson(F.Value));
		}
		D->SetObjectField(TEXT("flags"), Flags);

		const FJsonObjectPtr Bands = MakeShared<FJsonObject>();
		const FJsonObjectPtr Scores = MakeShared<FJsonObject>();
		for (const FName T : { FStoryContent::RestitutionTrack, FStoryContent::ReadinessTrack, FStoryContent::EvidenceTrack, FStoryContent::FundTrack })
		{
			Bands->SetStringField(T.ToString(), StoryCoreNames::BandName(W.Band(T)));
			Scores->SetNumberField(T.ToString(), W.Score(T));
		}
		for (const FName P : C.TrustPeople())
		{
			const FString Key = FString::Printf(TEXT("trust:%s"), *P.ToString());
			Bands->SetStringField(Key, StoryCoreNames::BandName(W.Band(FStoryContent::TrustTrack, P)));
			Scores->SetNumberField(Key, W.Score(FStoryContent::TrustTrack, P));
		}
		D->SetObjectField(TEXT("bands"), Bands);
		D->SetObjectField(TEXT("scores"), Scores);

		const FJsonObjectPtr Values = MakeShared<FJsonObject>();
		for (int32 I = 0; I < static_cast<int32>(EStoryValueName::Count); ++I)
		{
			const EStoryValueName N = static_cast<EStoryValueName>(I);
			Values->SetNumberField(FStoryContent::ValueFName(N).ToString(), W.Value(N));
		}
		D->SetObjectField(TEXT("values"), Values);

		const FJsonObjectPtr Objects = MakeShared<FJsonObject>();
		for (const FStoryObjectDef& O : C.Objects)
		{
			const FStoryVariantDef* V = W.Resolve(O.Id);
			Objects->SetField(O.Id.ToString(), V ? Str(V->Id.ToString()) : FJsonValuePtr(MakeShared<FJsonValueNull>()));
		}
		D->SetObjectField(TEXT("objects"), Objects);

		const FJsonObjectPtr Missions = MakeShared<FJsonObject>();
		for (const FStoryMissionDef& M : C.Missions)
		{
			Missions->SetStringField(M.Id.ToString(), StoryCoreNames::MissionStatusName(W.Status(M.Id)));
		}
		D->SetObjectField(TEXT("missions"), Missions);

		D->SetField(TEXT("available"), NameList(W.Available()));
		D->SetField(TEXT("pendingAcks"), NameList(W.PendingAcks()));

		const FJsonObjectPtr Expiring = MakeShared<FJsonObject>();
		for (const FStoryArcDef& A : C.Arcs)
		{
			const FString Key = A.ExpiresBefore.ToString();
			if (Expiring->HasField(Key))
			{
				continue;
			}
			TArray<FName> Ids;
			for (const FStoryArcDef* E : W.ExpiringArcs(A.ExpiresBefore))
			{
				Ids.Add(E->Id);
			}
			Expiring->SetField(Key, NameList(Ids));
		}
		D->SetObjectField(TEXT("expiring"), Expiring);

		if (bFull)
		{
			const FJsonObjectPtr WhyNot = MakeShared<FJsonObject>();
			for (const FStoryMissionDef& M : C.Missions)
			{
				WhyNot->SetField(M.Id.ToString(), StringList(W.WhyNotStart(M.Id)));
			}
			D->SetObjectField(TEXT("whyNot"), WhyNot);
		}
		return D;
	}

	/** Compares two digests field by field in canonical form. Returns the number of mismatching fields. */
	static int32 CompareDigests(FAutomationTestBase& Test, const FString& Where, const FJsonObjectPtr& Expected, const FJsonObjectPtr& Actual, int32& Reported)
	{
		int32 Mismatches = 0;
		TSet<FString> Keys;
		for (const TPair<FString, FJsonValuePtr>& KV : FStoryJson::Pairs(Expected)) { Keys.Add(KV.Key); }
		for (const TPair<FString, FJsonValuePtr>& KV : FStoryJson::Pairs(Actual)) { Keys.Add(KV.Key); }
		for (const FString& Key : Keys)
		{
			const FJsonValuePtr E = Expected->TryGetField(Key);
			const FJsonValuePtr A = Actual->TryGetField(Key);
			if (E.IsValid() && A.IsValid() && E->Type == EJson::Object && A->Type == EJson::Object)
			{
				// One level down, so a mismatch names the fact, flag or object.
				const FJsonObjectPtr Eo = E->AsObject();
				const FJsonObjectPtr Ao = A->AsObject();
				TSet<FString> Sub;
				for (const TPair<FString, FJsonValuePtr>& KV : FStoryJson::Pairs(Eo)) { Sub.Add(KV.Key); }
				for (const TPair<FString, FJsonValuePtr>& KV : FStoryJson::Pairs(Ao)) { Sub.Add(KV.Key); }
				for (const FString& SubKey : Sub)
				{
					const FString Ev = FStoryJson::Canonical(Eo->TryGetField(SubKey));
					const FString Av = FStoryJson::Canonical(Ao->TryGetField(SubKey));
					if (!Ev.Equals(Av, IdCase))
					{
						++Mismatches;
						if (Reported++ < MaxReportedMismatches)
						{
							Test.AddError(FString::Printf(TEXT("%s: %s.%s is %s in C++, %s in Node"), *Where, *Key, *SubKey, *Av, *Ev));
						}
					}
				}
				continue;
			}
			const FString Ev = FStoryJson::Canonical(E);
			const FString Av = FStoryJson::Canonical(A);
			if (!Ev.Equals(Av, IdCase))
			{
				++Mismatches;
				if (Reported++ < MaxReportedMismatches)
				{
					Test.AddError(FString::Printf(TEXT("%s: %s is %s in C++, %s in Node"), *Where, *Key, *Av, *Ev));
				}
			}
		}
		return Mismatches;
	}

	static int32 CompareJournal(FAutomationTestBase& Test, const FString& Where, const TArray<FJsonValuePtr>& Expected, const FStoryWorld& W, int32& Reported)
	{
		const TArray<FStoryEvent>& Events = W.Journal();
		if (Expected.Num() != Events.Num())
		{
			if (Reported++ < MaxReportedMismatches)
			{
				Test.AddError(FString::Printf(TEXT("%s: journal holds %d events in C++, %d in Node"), *Where, Events.Num(), Expected.Num()));
			}
		}
		const int32 N = FMath::Min(Expected.Num(), Events.Num());
		for (int32 I = 0; I < N; ++I)
		{
			const FString Ev = Expected[I].IsValid() ? Expected[I]->AsString() : FString();
			const FString Av = FStoryJson::Canonical(FStoryJson::EventToJson(Events[I]));
			if (!Ev.Equals(Av, IdCase))
			{
				if (Reported++ < MaxReportedMismatches)
				{
					Test.AddError(FString::Printf(TEXT("%s: first journal difference at event %d:\n  C++:  %s\n  Node: %s"), *Where, I + 1, *Av, *Ev));
				}
				return 1; // later events follow from the first difference
			}
		}
		return Expected.Num() != Events.Num() ? 1 : 0;
	}

	static FJsonObjectPtr LoadJsonFile(const FString& Path)
	{
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *Path))
		{
			return nullptr;
		}
		FJsonObjectPtr Root;
		const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Text);
		return FJsonSerializer::Deserialize(Reader, Root) ? Root : nullptr;
	}

	static FString WorldStateDir()
	{
		return FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), TEXT("world-state")));
	}

	static TSharedPtr<const FStoryContent> LoadContent(FAutomationTestBase& Test)
	{
		const TSharedRef<FStoryContent> Content = MakeShared<FStoryContent>();
		TArray<FString> Errors;
		if (!FStoryContentLoader::LoadFromDirectory(FStoryContentLoader::DefaultDataDir(), *Content, Errors))
		{
			for (const FString& E : Errors)
			{
				Test.AddError(E);
			}
			return nullptr;
		}
		return Content;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FTNWKStoryCoreParityTest,
	"TNWK.Story.Core.Parity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FTNWKStoryCoreParityTest::RunTest(const FString& Parameters)
{
	using namespace StoryParityPrivate;

	const TSharedPtr<const FStoryContent> ContentPtr = LoadContent(*this);
	if (!ContentPtr.IsValid())
	{
		return false;
	}
	const TSharedRef<const FStoryContent> Content = ContentPtr.ToSharedRef();

	const FString FixturePath = FPaths::Combine(WorldStateDir(), TEXT("fixtures"), TEXT("parity-golden.json"));
	const FJsonObjectPtr Fixture = LoadJsonFile(FixturePath);
	if (!Fixture.IsValid())
	{
		AddError(FString::Printf(TEXT("Cannot read %s. Run: node world-state/tools/make-parity-fixture.js"), *FixturePath));
		return false;
	}
	const FString FixtureVersion = Fixture->GetStringField(TEXT("contentVersion"));
	if (!FixtureVersion.Equals(Content->Version))
	{
		AddError(FString::Printf(TEXT("Fixture is for content %s but world-state/data is %s. Run: node world-state/tools/make-parity-fixture.js"),
			*FixtureVersion, *Content->Version));
		return false;
	}

	// Play order (helpers.js:playOrder), which depends on the earliest-start pass of the content index.
	{
		const TArray<FName> Order = FStoryCampaign::PlayOrder(*Content);
		TArray<FString> OrderText;
		for (const FName N : Order) { OrderText.Add(N.ToString()); }
		const FString Expected = FStoryJson::Canonical(Fixture->TryGetField(TEXT("playOrder")));
		const FString Actual = FStoryJson::Canonical(StringList(OrderText));
		TestEqual(TEXT("Play order matches helpers.js:playOrder"), Actual, Expected);
	}

	// The three campaign profiles.
	static const TMap<FString, FString> Endings = {
		{ TEXT("generous"), TEXT("1910_cooperative") },
		{ TEXT("middling"), TEXT("1910_lease") },
		{ TEXT("careless"), TEXT("1910_abandoned") } };
	const FJsonObjectPtr Profiles = Fixture->GetObjectField(TEXT("profiles"));
	for (const FStoryCampaignProfile& Profile : { FStoryCampaign::Generous(), FStoryCampaign::Middling(), FStoryCampaign::Careless() })
	{
		const FJsonObjectPtr Expected = Profiles.IsValid() ? Profiles->GetObjectField(Profile.Name) : nullptr;
		if (!Expected.IsValid())
		{
			AddError(FString::Printf(TEXT("Fixture has no profile '%s'"), *Profile.Name));
			continue;
		}
		const TArray<FJsonValuePtr>& Steps = Expected->GetArrayField(TEXT("steps"));
		int32 Reported = 0;
		int32 Mismatches = 0;
		int32 StepIndex = 0;

		FStoryWorld World = FStoryWorld::NewGame(Content);
		FString RunError;
		const bool bRan = FStoryCampaign::Run(World, Profile, [&](FName Before)
		{
			const FString Where = FString::Printf(TEXT("%s, before %s"), *Profile.Name, *Before.ToString());
			if (!Steps.IsValidIndex(StepIndex))
			{
				++Mismatches;
				if (Reported++ < MaxReportedMismatches) { AddError(FString::Printf(TEXT("%s: Node recorded no digest here"), *Where)); }
				return;
			}
			const FJsonObjectPtr Step = Steps[StepIndex++]->AsObject();
			if (Step->GetStringField(TEXT("before")) != Before.ToString())
			{
				++Mismatches;
				if (Reported++ < MaxReportedMismatches)
				{
					AddError(FString::Printf(TEXT("%s: Node's step %d is before %s"), *Where, StepIndex, *Step->GetStringField(TEXT("before"))));
				}
			}
			Mismatches += CompareDigests(*this, Where, Step->GetObjectField(TEXT("digest")), Digest(World, false), Reported);
		}, RunError);
		if (!bRan)
		{
			AddError(FString::Printf(TEXT("%s: the campaign stopped: %s"), *Profile.Name, *RunError));
			continue;
		}
		TestEqual(FString::Printf(TEXT("%s: steps replayed"), *Profile.Name), StepIndex, Steps.Num());
		Mismatches += CompareDigests(*this, Profile.Name + TEXT(", final"), Expected->GetObjectField(TEXT("final")), Digest(World, true), Reported);
		Mismatches += CompareJournal(*this, Profile.Name, Expected->GetArrayField(TEXT("journal")), World, Reported);

		const FStoryVariantDef* Layer = World.Resolve(FName(TEXT("mercy.layer")));
		TestEqual(FString::Printf(TEXT("%s: Mercy in 1910"), *Profile.Name), Layer ? Layer->Id.ToString() : FString(), Endings.FindChecked(Profile.Name));
		TestEqual(FString::Printf(TEXT("%s: mismatching fields"), *Profile.Name), Mismatches, 0);
	}

	// Golden saves: project the journal and compare (US-NAR-02 criterion 2). Checksums and migrations are US-NAR-03's.
	const FJsonObjectPtr Saves = Fixture->GetObjectField(TEXT("saves"));
	if (Saves.IsValid())
	{
		for (const TPair<FString, FJsonValuePtr>& KV : FStoryJson::Pairs(Saves))
		{
			const FString SavePath = FPaths::Combine(WorldStateDir(), TEXT("fixtures"), TEXT("saves"), KV.Key);
			FString Text;
			if (!FFileHelper::LoadFileToString(Text, *SavePath))
			{
				AddError(FString::Printf(TEXT("Cannot read golden save %s"), *SavePath));
				continue;
			}
			TArray<FStoryEvent> Events;
			TArray<FString> Warnings;
			FString Error;
			if (!FStoryJson::JournalFromSaveText(Text, Content->MissionAliases, Content->FlagAliases, Events, Warnings, Error))
			{
				AddError(FString::Printf(TEXT("%s: %s"), *KV.Key, *Error));
				continue;
			}
			const FStoryWorld World(Content, MoveTemp(Events));
			const FJsonObjectPtr Expected = KV.Value->AsObject();
			int32 Reported = 0;
			int32 Mismatches = CompareDigests(*this, KV.Key, Expected->GetObjectField(TEXT("final")), Digest(World, true), Reported);
			Mismatches += CompareJournal(*this, KV.Key, Expected->GetArrayField(TEXT("journal")), World, Reported);
			TestEqual(FString::Printf(TEXT("%s: mismatching fields"), *KV.Key), Mismatches, 0);
		}
	}
	return !HasAnyErrors();
}

#endif // WITH_DEV_AUTOMATION_TESTS
