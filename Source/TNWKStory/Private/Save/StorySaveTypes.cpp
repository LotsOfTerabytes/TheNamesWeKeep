// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-03).

#include "Save/StorySaveTypes.h"

#include "Algo/Sort.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace StorySaveTypesPrivate
{
	/** A deep copy through text, so nested objects and arrays are never shared. */
	static TSharedRef<FJsonObject> DeepCopy(const TSharedRef<FJsonObject>& In)
	{
		FString Text;
		const TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Text);
		FJsonSerializer::Serialize(In, Writer);
		TSharedPtr<FJsonObject> Out;
		if (FJsonSerializer::Deserialize(TJsonReaderFactory<TCHAR>::Create(Text), Out) && Out.IsValid())
		{
			return Out.ToSharedRef();
		}
		return MakeShared<FJsonObject>();
	}

	static bool ReadVersion(const FJsonObject& Object, int32 Expected)
	{
		double V = 0.0;
		return Object.TryGetNumberField(TEXT("v"), V) && static_cast<int32>(V) <= Expected;
	}
}

// ---- entities ----

TSharedPtr<FJsonObject> FStorySaveEntities::ReadEntity(const FString& EntityId) const
{
	const TSharedRef<FJsonObject>* Found = Entities.Find(EntityId);
	return Found ? TSharedPtr<FJsonObject>(*Found) : TSharedPtr<FJsonObject>();
}

bool FStorySaveEntities::WriteEntity(const FString& EntityId, const TSharedRef<FJsonObject>& Entity)
{
	if (!IsValidKey(EntityId))
	{
		return false;
	}
	Entities.Add(EntityId, Entity);
	return true;
}

bool FStorySaveEntities::RemoveEntity(const FString& EntityId)
{
	return Entities.Remove(EntityId) > 0;
}

TArray<FString> FStorySaveEntities::GetKeys() const
{
	TArray<FString> Keys;
	Entities.GetKeys(Keys);
	Algo::Sort(Keys, [](const FString& A, const FString& B) { return A.Compare(B, ESearchCase::CaseSensitive) < 0; });
	return Keys;
}

bool FStorySaveEntities::IsValidKey(const FString& EntityId)
{
	if (EntityId.IsEmpty())
	{
		return false;
	}
	for (const TCHAR Ch : EntityId)
	{
		const bool bOk = (Ch >= TEXT('a') && Ch <= TEXT('z')) || (Ch >= TEXT('0') && Ch <= TEXT('9')) || Ch == TEXT('_') || Ch == TEXT('.');
		if (!bOk)
		{
			return false;
		}
	}
	// Derived state is recomputed from the journal on load and never trusted from a file (D-WS-02, D-WS-06).
	for (const TCHAR* Derived : { TEXT("layer."), TEXT("variant."), TEXT("fact."), TEXT("band.") })
	{
		if (EntityId.StartsWith(Derived, ESearchCase::CaseSensitive))
		{
			return false;
		}
	}
	return true;
}

TSharedRef<FJsonObject> FStorySaveEntities::ToJson() const
{
	const TSharedRef<FJsonObject> Out = MakeShared<FJsonObject>();
	for (const FString& Key : GetKeys())
	{
		Out->SetObjectField(Key, Entities.FindChecked(Key));
	}
	return Out;
}

void FStorySaveEntities::FromJson(const FJsonObject& Object, TArray<FString>* OutWarnings)
{
	Entities.Reset();
	for (const TPair<FString, TSharedPtr<FJsonValue>>& KV : Object.Values)
	{
		const TSharedPtr<FJsonObject> Entity = (KV.Value.IsValid() && KV.Value->Type == EJson::Object) ? KV.Value->AsObject() : nullptr;
		if (!Entity.IsValid() || !IsValidKey(KV.Key))
		{
			if (OutWarnings)
			{
				OutWarnings->Add(FString::Printf(TEXT("physical entity '%s' is not a valid entity and was skipped"), *KV.Key));
			}
			continue;
		}
		Entities.Add(KV.Key, Entity.ToSharedRef());
	}
}

// ---- physical ----

FName FStorySavePhysical::GetPlayerZone() const
{
	FString Zone;
	return Player->TryGetStringField(TEXT("zone"), Zone) && !Zone.IsEmpty() ? FName(*Zone) : NAME_None;
}

void FStorySavePhysical::SetPlayerZone(FName Zone)
{
	Player->SetStringField(TEXT("zone"), Zone.ToString());
}

FStorySavePhysical FStorySavePhysical::Clone() const
{
	using namespace StorySaveTypesPrivate;
	FStorySavePhysical Out;
	Out.Player = DeepCopy(Player);
	for (const FString& Key : Entities.GetKeys())
	{
		Out.Entities.WriteEntity(Key, DeepCopy(Entities.ReadEntity(Key).ToSharedRef()));
	}
	return Out;
}

// ---- reserved records ----

TSharedRef<FJsonObject> FStoryClockRecord::ToJson() const
{
	const TSharedRef<FJsonObject> O = MakeShared<FJsonObject>();
	O->SetNumberField(TEXT("v"), Version);
	O->SetNumberField(TEXT("dayCount"), DayCount);
	O->SetNumberField(TEXT("minute"), Minute);
	return O;
}

bool FStoryClockRecord::FromJson(const FJsonObject& Object, FStoryClockRecord& Out)
{
	double Day = 0.0;
	double Min = 0.0;
	if (!StorySaveTypesPrivate::ReadVersion(Object, Version) || !Object.TryGetNumberField(TEXT("dayCount"), Day) || !Object.TryGetNumberField(TEXT("minute"), Min))
	{
		return false;
	}
	Out.DayCount = static_cast<int32>(Day);
	Out.Minute = FMath::Clamp(static_cast<int32>(Min), 0, 1439);
	return true;
}

TSharedRef<FJsonObject> FStoryWeatherRecord::ToJson() const
{
	const TSharedRef<FJsonObject> O = MakeShared<FJsonObject>();
	O->SetNumberField(TEXT("v"), Version);
	O->SetStringField(TEXT("state"), State.ToString());
	if (TransitionTo.IsNone())
	{
		O->SetField(TEXT("transitionTo"), MakeShared<FJsonValueNull>());
	}
	else
	{
		O->SetStringField(TEXT("transitionTo"), TransitionTo.ToString());
	}
	O->SetNumberField(TEXT("transitionAlpha"), TransitionAlpha);
	O->SetNumberField(TEXT("seed"), Seed);
	return O;
}

bool FStoryWeatherRecord::FromJson(const FJsonObject& Object, FStoryWeatherRecord& Out)
{
	FString StateText;
	double Alpha = 0.0;
	double SeedValue = 0.0;
	if (!StorySaveTypesPrivate::ReadVersion(Object, Version) || !Object.TryGetStringField(TEXT("state"), StateText))
	{
		return false;
	}
	FString To;
	Out.State = FName(*StateText);
	Out.TransitionTo = Object.TryGetStringField(TEXT("transitionTo"), To) && !To.IsEmpty() ? FName(*To) : NAME_None;
	Out.TransitionAlpha = Object.TryGetNumberField(TEXT("transitionAlpha"), Alpha) ? FMath::Clamp(Alpha, 0.0, 1.0) : 0.0;
	Out.Seed = Object.TryGetNumberField(TEXT("seed"), SeedValue) ? static_cast<int32>(SeedValue) : 0;
	return true;
}

TSharedRef<FJsonObject> FStorySurfaceRecord::ToJson() const
{
	const TSharedRef<FJsonObject> O = MakeShared<FJsonObject>();
	O->SetNumberField(TEXT("v"), Version);
	O->SetNumberField(TEXT("wetness"), Wetness);
	O->SetNumberField(TEXT("snowAmount"), SnowAmount);
	return O;
}

bool FStorySurfaceRecord::FromJson(const FJsonObject& Object, FStorySurfaceRecord& Out)
{
	double Wet = 0.0;
	double Snow = 0.0;
	if (!StorySaveTypesPrivate::ReadVersion(Object, Version) || !Object.TryGetNumberField(TEXT("wetness"), Wet) || !Object.TryGetNumberField(TEXT("snowAmount"), Snow))
	{
		return false;
	}
	Out.Wetness = FMath::Clamp(Wet, 0.0, 1.0);
	Out.SnowAmount = FMath::Clamp(Snow, 0.0, 1.0);
	return true;
}
