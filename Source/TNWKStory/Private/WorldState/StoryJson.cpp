// The Names We Keep: unofficial fan concept. World-state core (US-NAR-02).

#include "WorldState/StoryJson.h"

#include "Algo/Sort.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace StoryJsonPrivate
{
	using FJsonObjectPtr = TSharedPtr<FJsonObject>;
	using FJsonValuePtr = TSharedPtr<FJsonValue>;

	static FString NumberText(double D)
	{
		if (!FMath::IsFinite(D))
		{
			return TEXT("null"); // JSON.stringify(NaN) is null
		}
		if (D == FMath::RoundToDouble(D) && FMath::Abs(D) < 1.0e21)
		{
			if (D == 0.0)
			{
				return TEXT("0"); // -0 prints as 0 in JS
			}
			return FString::Printf(TEXT("%.0f"), D);
		}
		// World-state amounts are whole numbers by validation, so fractions never reach a journal. This is
		// readable but not guaranteed to match JS's shortest round-trip text.
		return FString::SanitizeFloat(D);
	}

	static void Write(const FJsonValuePtr& V, FString& Out);

	static void WriteObject(const FJsonObjectPtr& O, FString& Out)
	{
		if (!O.IsValid())
		{
			Out += TEXT("null");
			return;
		}
		TArray<FString> Keys;
		O->Values.GetKeys(Keys);
		Algo::Sort(Keys, [](const FString& A, const FString& B) { return A.Compare(B, ESearchCase::CaseSensitive) < 0; });
		Out += TEXT("{");
		bool bFirst = true;
		for (const FString& K : Keys)
		{
			if (!bFirst) { Out += TEXT(","); }
			bFirst = false;
			Out += FStoryJson::QuoteString(K);
			Out += TEXT(":");
			Write(O->Values.FindChecked(K), Out);
		}
		Out += TEXT("}");
	}

	static void Write(const FJsonValuePtr& V, FString& Out)
	{
		if (!V.IsValid())
		{
			Out += TEXT("null");
			return;
		}
		switch (V->Type)
		{
		case EJson::Boolean:
			Out += V->AsBool() ? TEXT("true") : TEXT("false");
			break;
		case EJson::Number:
			Out += NumberText(V->AsNumber());
			break;
		case EJson::String:
			Out += FStoryJson::QuoteString(V->AsString());
			break;
		case EJson::Array:
		{
			Out += TEXT("[");
			bool bFirst = true;
			for (const FJsonValuePtr& Item : V->AsArray())
			{
				if (!bFirst) { Out += TEXT(","); }
				bFirst = false;
				Write(Item, Out);
			}
			Out += TEXT("]");
			break;
		}
		case EJson::Object:
			WriteObject(V->AsObject(), Out);
			break;
		case EJson::Null:
		case EJson::None:
		default:
			Out += TEXT("null");
			break;
		}
	}

	static FString Str(const FJsonObjectPtr& O, const TCHAR* Key)
	{
		FString S;
		return (O.IsValid() && O->TryGetStringField(Key, S)) ? S : FString();
	}

	static FName Name(const FJsonObjectPtr& O, const TCHAR* Key)
	{
		const FString S = Str(O, Key);
		return S.IsEmpty() ? NAME_None : FName(*S);
	}

	static int32 Int(const FJsonObjectPtr& O, const TCHAR* Key)
	{
		double D = 0.0;
		return (O.IsValid() && O->TryGetNumberField(Key, D)) ? static_cast<int32>(D) : 0;
	}

	static bool Bool(const FJsonObjectPtr& O, const TCHAR* Key)
	{
		bool B = false;
		return O.IsValid() && O->TryGetBoolField(Key, B) && B;
	}

	static TArray<FName> Names(const FJsonObjectPtr& O, const TCHAR* Key)
	{
		TArray<FName> Out;
		const TArray<FJsonValuePtr>* Items = nullptr;
		if (O.IsValid() && O->TryGetArrayField(Key, Items))
		{
			for (const FJsonValuePtr& V : *Items)
			{
				if (V.IsValid() && V->Type == EJson::String)
				{
					Out.Add(FName(*V->AsString()));
				}
			}
		}
		return Out;
	}

	static TArray<FJsonValuePtr> NameArray(const TArray<FName>& Items)
	{
		TArray<FJsonValuePtr> Out;
		for (const FName N : Items)
		{
			Out.Add(MakeShared<FJsonValueString>(N.ToString()));
		}
		return Out;
	}
}

FString FStoryJson::QuoteString(const FString& In)
{
	FString Out;
	Out.Reserve(In.Len() + 2);
	Out += TEXT("\"");
	for (const TCHAR Ch : In)
	{
		switch (Ch)
		{
		case TEXT('"'): Out += TEXT("\\\""); break;
		case TEXT('\\'): Out += TEXT("\\\\"); break;
		case TEXT('\b'): Out += TEXT("\\b"); break;
		case TEXT('\f'): Out += TEXT("\\f"); break;
		case TEXT('\n'): Out += TEXT("\\n"); break;
		case TEXT('\r'): Out += TEXT("\\r"); break;
		case TEXT('\t'): Out += TEXT("\\t"); break;
		default:
			if (Ch < 0x20)
			{
				Out += FString::Printf(TEXT("\\u%04x"), static_cast<uint32>(Ch));
			}
			else
			{
				Out.AppendChar(Ch);
			}
			break;
		}
	}
	Out += TEXT("\"");
	return Out;
}

FString FStoryJson::Canonical(const TSharedPtr<FJsonValue>& Value)
{
	FString Out;
	StoryJsonPrivate::Write(Value, Out);
	return Out;
}

FString FStoryJson::Canonical(const TSharedPtr<FJsonObject>& Object)
{
	FString Out;
	StoryJsonPrivate::WriteObject(Object, Out);
	return Out;
}

TSharedPtr<FJsonValue> FStoryJson::ValueToJson(const FStoryCoreValue& Value)
{
	switch (Value.Type)
	{
	case EStoryCoreValueType::Bool:
		return MakeShared<FJsonValueBoolean>(Value.bBool);
	case EStoryCoreValueType::Number:
		return MakeShared<FJsonValueNumber>(Value.Number);
	case EStoryCoreValueType::String:
		return MakeShared<FJsonValueString>(Value.String);
	case EStoryCoreValueType::List:
	{
		TArray<TSharedPtr<FJsonValue>> Items;
		for (const FString& S : Value.List)
		{
			Items.Add(MakeShared<FJsonValueString>(S));
		}
		return MakeShared<FJsonValueArray>(Items);
	}
	case EStoryCoreValueType::None:
	default:
		return MakeShared<FJsonValueNull>();
	}
}

bool FStoryJson::JsonToValue(const TSharedPtr<FJsonValue>& Json, FStoryCoreValue& Out)
{
	if (!Json.IsValid())
	{
		return false;
	}
	switch (Json->Type)
	{
	case EJson::Boolean: Out = FStoryCoreValue::MakeBool(Json->AsBool()); return true;
	case EJson::Number: Out = FStoryCoreValue::MakeNumber(Json->AsNumber()); return true;
	case EJson::String: Out = FStoryCoreValue::MakeString(Json->AsString()); return true;
	case EJson::Array:
	{
		TArray<FString> Items;
		for (const TSharedPtr<FJsonValue>& V : Json->AsArray())
		{
			if (!V.IsValid() || V->Type != EJson::String)
			{
				return false;
			}
			Items.Add(V->AsString());
		}
		Out = FStoryCoreValue::MakeList(Items);
		return true;
	}
	default:
		return false;
	}
}

TSharedPtr<FJsonObject> FStoryJson::EventToJson(const FStoryEvent& E)
{
	using namespace StoryJsonPrivate;
	const TSharedPtr<FJsonObject> D = MakeShared<FJsonObject>();
	auto SetName = [&D](const TCHAR* Key, FName N) { D->SetStringField(Key, N.ToString()); };
	switch (E.Type)
	{
	case EStoryEventType::GameStarted:
		D->SetStringField(TEXT("contentVersion"), E.ContentVersion);
		D->SetStringField(TEXT("startDate"), FStoryDay::Format(E.NewDate));
		break;
	case EStoryEventType::MissionStarted:
	case EStoryEventType::MissionCompleted:
		SetName(TEXT("mission"), E.Mission);
		break;
	case EStoryEventType::StageReached:
		SetName(TEXT("mission"), E.Mission);
		SetName(TEXT("stage"), E.Stage);
		D->SetBoolField(TEXT("checkpoint"), E.bCheckpoint);
		break;
	case EStoryEventType::ChoiceMade:
	case EStoryEventType::FlagFrozen:
		SetName(TEXT("flag"), E.Flag);
		D->SetField(TEXT("value"), ValueToJson(E.Value));
		if (!E.By.IsNone()) { SetName(TEXT("by"), E.By); }
		break;
	case EStoryEventType::LedgerEntry:
		SetName(TEXT("track"), E.Ledger.Track);
		SetName(TEXT("kind"), E.Ledger.Kind);
		D->SetNumberField(TEXT("amount"), E.Ledger.Amount);
		if (!E.Ledger.Person.IsNone()) { SetName(TEXT("person"), E.Ledger.Person); }
		if (!E.Ledger.Harm.IsNone()) { SetName(TEXT("harm"), E.Ledger.Harm); }
		SetName(TEXT("source"), E.Source);
		break;
	case EStoryEventType::FundEntry:
		SetName(TEXT("kind"), E.Fund.Kind);
		D->SetNumberField(TEXT("amount"), E.Fund.Amount);
		D->SetBoolField(TEXT("legitimate"), E.Fund.bLegitimate);
		SetName(TEXT("source"), E.Source);
		break;
	case EStoryEventType::ConductRecorded:
	{
		const FStoryConductRecord& R = E.Conduct;
		SetName(TEXT("id"), R.Id);
		SetName(TEXT("act"), R.Act);
		const TSharedPtr<FJsonObject> Victim = MakeShared<FJsonObject>();
		if (!R.VictimId.IsNone()) { Victim->SetStringField(TEXT("id"), R.VictimId.ToString()); }
		Victim->SetStringField(TEXT("class"), R.VictimClass.ToString());
		D->SetObjectField(TEXT("victim"), Victim);
		SetName(TEXT("zone"), R.Zone);
		D->SetArrayField(TEXT("witnesses"), NameArray(R.Witnesses));
		SetName(TEXT("identified"), R.Identified);
		if (R.Mission.IsNone()) { D->SetField(TEXT("mission"), MakeShared<FJsonValueNull>()); }
		else { SetName(TEXT("mission"), R.Mission); }
		break;
	}
	case EStoryEventType::Acknowledged:
		SetName(TEXT("reaction"), E.Reaction);
		D->SetArrayField(TEXT("items"), NameArray(E.Items));
		break;
	case EStoryEventType::DateSet:
		D->SetStringField(TEXT("date"), FStoryDay::Format(E.NewDate));
		SetName(TEXT("cause"), E.Cause);
		break;
	case EStoryEventType::ZoneEntered:
		SetName(TEXT("zone"), E.Zone);
		break;
	case EStoryEventType::ArcExpired:
		SetName(TEXT("arc"), E.Arc);
		break;
	case EStoryEventType::Unknown:
	default:
		break;
	}
	const TSharedPtr<FJsonObject> O = MakeShared<FJsonObject>();
	O->SetNumberField(TEXT("seq"), E.Seq);
	O->SetStringField(TEXT("type"), E.TypeName());
	O->SetNumberField(TEXT("v"), E.Version);
	O->SetStringField(TEXT("date"), FStoryDay::Format(E.Date));
	O->SetObjectField(TEXT("data"), D);
	return O;
}

bool FStoryJson::EventFromJson(const TSharedPtr<FJsonObject>& J, FStoryEvent& Out, FString& OutError)
{
	using namespace StoryJsonPrivate;
	if (!J.IsValid())
	{
		OutError = TEXT("event is not an object");
		return false;
	}
	Out = FStoryEvent();
	const FString TypeText = Str(J, TEXT("type"));
	Out.Type = FStoryEvent::NameToType(TypeText);
	Out.UnknownTypeName = Out.Type == EStoryEventType::Unknown ? TypeText : FString();
	Out.Seq = Int(J, TEXT("seq"));
	Out.Version = Int(J, TEXT("v"));
	Out.Date = FStoryDay::Parse(Str(J, TEXT("date")));
	const TSharedPtr<FJsonObject>* DataPtr = nullptr;
	const TSharedPtr<FJsonObject> D = (J->TryGetObjectField(TEXT("data"), DataPtr) && DataPtr->IsValid())
		? *DataPtr
		: TSharedPtr<FJsonObject>(MakeShared<FJsonObject>());
	switch (Out.Type)
	{
	case EStoryEventType::GameStarted:
		Out.ContentVersion = Str(D, TEXT("contentVersion"));
		Out.NewDate = FStoryDay::Parse(Str(D, TEXT("startDate")));
		break;
	case EStoryEventType::MissionStarted:
	case EStoryEventType::MissionCompleted:
		Out.Mission = Name(D, TEXT("mission"));
		break;
	case EStoryEventType::StageReached:
		Out.Mission = Name(D, TEXT("mission"));
		Out.Stage = Name(D, TEXT("stage"));
		Out.bCheckpoint = Bool(D, TEXT("checkpoint"));
		break;
	case EStoryEventType::ChoiceMade:
	case EStoryEventType::FlagFrozen:
		Out.Flag = Name(D, TEXT("flag"));
		if (!JsonToValue(D->TryGetField(TEXT("value")), Out.Value))
		{
			OutError = FString::Printf(TEXT("event %d: flag value is not a boolean, number, string or list of strings"), Out.Seq);
			return false;
		}
		Out.By = Name(D, TEXT("by"));
		break;
	case EStoryEventType::LedgerEntry:
		Out.Ledger.Track = Name(D, TEXT("track"));
		Out.Ledger.Kind = Name(D, TEXT("kind"));
		Out.Ledger.Amount = Int(D, TEXT("amount"));
		Out.Ledger.Person = Name(D, TEXT("person"));
		Out.Ledger.Harm = Name(D, TEXT("harm"));
		Out.Source = Name(D, TEXT("source"));
		break;
	case EStoryEventType::FundEntry:
		Out.Fund.Kind = Name(D, TEXT("kind"));
		Out.Fund.Amount = Int(D, TEXT("amount"));
		Out.Fund.bLegitimate = Bool(D, TEXT("legitimate"));
		Out.Source = Name(D, TEXT("source"));
		break;
	case EStoryEventType::ConductRecorded:
	{
		FStoryConductRecord& R = Out.Conduct;
		R.Id = Name(D, TEXT("id"));
		R.Act = Name(D, TEXT("act"));
		const TSharedPtr<FJsonObject>* VictimPtr = nullptr;
		if (D->TryGetObjectField(TEXT("victim"), VictimPtr))
		{
			R.VictimId = Name(*VictimPtr, TEXT("id"));
			R.VictimClass = Name(*VictimPtr, TEXT("class"));
		}
		R.Zone = Name(D, TEXT("zone"));
		R.Witnesses = Names(D, TEXT("witnesses"));
		R.Identified = Name(D, TEXT("identified"));
		R.Mission = Name(D, TEXT("mission")); // null reads as None
		break;
	}
	case EStoryEventType::Acknowledged:
		Out.Reaction = Name(D, TEXT("reaction"));
		Out.Items = Names(D, TEXT("items"));
		break;
	case EStoryEventType::DateSet:
		Out.NewDate = FStoryDay::Parse(Str(D, TEXT("date")));
		Out.Cause = Name(D, TEXT("cause"));
		break;
	case EStoryEventType::ZoneEntered:
		Out.Zone = Name(D, TEXT("zone"));
		break;
	case EStoryEventType::ArcExpired:
		Out.Arc = Name(D, TEXT("arc"));
		break;
	case EStoryEventType::Unknown:
	default:
		break;
	}
	return true;
}

bool FStoryJson::JournalFromSaveText(const FString& SaveText, const TMap<FName, FName>& MissionAliases, const TMap<FName, FName>& FlagAliases,
	TArray<FStoryEvent>& OutEvents, TArray<FString>& OutWarnings, FString& OutError)
{
	OutEvents.Reset();
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(SaveText);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		OutError = TEXT("The save file is not valid JSON.");
		return false;
	}
	const TArray<TSharedPtr<FJsonValue>>* Journal = nullptr;
	if (!Root->TryGetArrayField(TEXT("journal"), Journal))
	{
		OutError = TEXT("The save file has no journal.");
		return false;
	}
	for (const TSharedPtr<FJsonValue>& V : *Journal)
	{
		FStoryEvent E;
		if (!EventFromJson(V.IsValid() ? V->AsObject() : TSharedPtr<FJsonObject>(), E, OutError))
		{
			return false;
		}
		if (E.Type == EStoryEventType::Unknown)
		{
			OutWarnings.Add(FString::Printf(TEXT("event %d: type '%s' is not part of the story journal and was dropped"), E.Seq, *E.UnknownTypeName));
			continue;
		}
		if (E.Version > FStoryEvent::CurrentVersion(E.Type))
		{
			OutError = FString::Printf(TEXT("Event '%s' version %d is newer than this build."), *E.TypeName(), E.Version);
			return false;
		}
		OutEvents.Add(MoveTemp(E));
	}
	for (int32 I = 0; I < OutEvents.Num(); ++I)
	{
		OutEvents[I].Seq = I + 1;
	}
	// save.js:applyAliases: data.mission, data.source and data.flag.
	for (FStoryEvent& E : OutEvents)
	{
		FName* MissionField = E.Type == EStoryEventType::ConductRecorded ? &E.Conduct.Mission : &E.Mission;
		for (FName* Field : { MissionField, &E.Source })
		{
			if (const FName* To = Field->IsNone() ? nullptr : MissionAliases.Find(*Field))
			{
				OutWarnings.Add(FString::Printf(TEXT("event %d: mission %s renamed to %s"), E.Seq, *Field->ToString(), *To->ToString()));
				*Field = *To;
			}
		}
		if (const FName* To = E.Flag.IsNone() ? nullptr : FlagAliases.Find(E.Flag))
		{
			OutWarnings.Add(FString::Printf(TEXT("event %d: flag %s renamed to %s"), E.Seq, *E.Flag.ToString(), *To->ToString()));
			E.Flag = *To;
		}
	}
	return true;
}
