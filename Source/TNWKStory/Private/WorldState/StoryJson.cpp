// The Names We Keep: unofficial fan concept. World-state core (US-NAR-02).

#include "WorldState/StoryJson.h"

#include "Algo/Sort.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace StoryJsonPrivate
{
	using FJsonObjectPtr = TSharedPtr<FJsonObject>;
	using FJsonValuePtr = TSharedPtr<FJsonValue>;

	/** printf %.{P}e. FString::Printf needs a literal format, hence the table. */
	static FString ScientificText(double D, int32 Precision)
	{
		switch (Precision)
		{
		case 0: return FString::Printf(TEXT("%.0e"), D);
		case 1: return FString::Printf(TEXT("%.1e"), D);
		case 2: return FString::Printf(TEXT("%.2e"), D);
		case 3: return FString::Printf(TEXT("%.3e"), D);
		case 4: return FString::Printf(TEXT("%.4e"), D);
		case 5: return FString::Printf(TEXT("%.5e"), D);
		case 6: return FString::Printf(TEXT("%.6e"), D);
		case 7: return FString::Printf(TEXT("%.7e"), D);
		case 8: return FString::Printf(TEXT("%.8e"), D);
		case 9: return FString::Printf(TEXT("%.9e"), D);
		case 10: return FString::Printf(TEXT("%.10e"), D);
		case 11: return FString::Printf(TEXT("%.11e"), D);
		case 12: return FString::Printf(TEXT("%.12e"), D);
		case 13: return FString::Printf(TEXT("%.13e"), D);
		case 14: return FString::Printf(TEXT("%.14e"), D);
		case 15: return FString::Printf(TEXT("%.15e"), D);
		default: return FString::Printf(TEXT("%.16e"), D);
		}
	}

	/** Lays out "-d.ddde+XX" as ECMAScript Number::toString does (ECMA-262, Number::toString step 5 onwards). */
	static FString JsLayout(const FString& Sci)
	{
		int32 EPos = INDEX_NONE;
		if (!Sci.FindChar(TEXT('e'), EPos))
		{
			return Sci;
		}
		FString Mantissa = Sci.Left(EPos);
		const int32 Exponent = FCString::Atoi(*Sci.Mid(EPos + 1));
		const bool bNegative = Mantissa.StartsWith(TEXT("-"));
		if (bNegative)
		{
			Mantissa.RightChopInline(1);
		}
		FString Digits = Mantissa.Replace(TEXT("."), TEXT(""));
		while (Digits.Len() > 1 && Digits.EndsWith(TEXT("0")))
		{
			Digits.LeftChopInline(1);
		}
		const int32 K = Digits.Len();
		const int32 N = Exponent + 1;
		FString Out;
		if (K <= N && N <= 21)
		{
			Out = Digits + FString::ChrN(N - K, TEXT('0'));
		}
		else if (0 < N && N <= 21)
		{
			Out = Digits.Left(N) + TEXT(".") + Digits.Mid(N);
		}
		else if (-6 < N && N <= 0)
		{
			Out = TEXT("0.") + FString::ChrN(-N, TEXT('0')) + Digits;
		}
		else
		{
			const int32 E = N - 1;
			Out = Digits.Left(1) + (K > 1 ? TEXT(".") + Digits.Mid(1) : FString())
				+ TEXT("e") + (E >= 0 ? TEXT("+") : TEXT("-")) + FString::FromInt(FMath::Abs(E));
		}
		return bNegative ? TEXT("-") + Out : Out;
	}

	static FString NumberText(double D)
	{
		if (!FMath::IsFinite(D))
		{
			return TEXT("null"); // JSON.stringify(NaN) is null
		}
		if (D == FMath::RoundToDouble(D) && FMath::Abs(D) < 9007199254740992.0) // exact integers; larger ones use the shortest digits below
		{
			if (D == 0.0)
			{
				return TEXT("0"); // -0 prints as 0 in JS
			}
			return FString::Printf(TEXT("%.0f"), D);
		}
		// JS Number.prototype.toString: the shortest digits that read back to the same double, then the
		// ECMAScript layout rules. Save positions, wetness and similar physical values are fractional, and the
		// save checksum covers their text, so this must match Node exactly.
		FString Sci;
		for (int32 Precision = 0; Precision <= 16; ++Precision)
		{
			Sci = ScientificText(D, Precision);
			if (FCString::Atod(*Sci) == D)
			{
				break;
			}
		}
		return JsLayout(Sci);
	}

	static void Write(const FJsonValuePtr& V, FString& Out);

	static void WriteObject(const FJsonObjectPtr& O, FString& Out)
	{
		if (!O.IsValid())
		{
			Out += TEXT("null");
			return;
		}
		TArray<TPair<FString, FJsonValuePtr>> Fields = FStoryJson::Pairs(O);
		Algo::Sort(Fields, [](const TPair<FString, FJsonValuePtr>& A, const TPair<FString, FJsonValuePtr>& B) { return A.Key.Compare(B.Key, ESearchCase::CaseSensitive) < 0; });
		Out += TEXT("{");
		bool bFirst = true;
		for (const TPair<FString, FJsonValuePtr>& Field : Fields)
		{
			if (!bFirst) { Out += TEXT(","); }
			bFirst = false;
			Out += FStoryJson::QuoteString(Field.Key);
			Out += TEXT(":");
			Write(Field.Value, Out);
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

namespace StoryJsonPrivate
{
	static void WritePretty(const FJsonValuePtr& V, int32 Indent, FString& Out)
	{
		if (V.IsValid() && V->Type == EJson::Object && V->AsObject().IsValid())
		{
			const TArray<TPair<FString, FJsonValuePtr>> Values = FStoryJson::Pairs(V->AsObject());
			if (Values.Num() == 0)
			{
				Out += TEXT("{}");
				return;
			}
			Out += TEXT("{\n");
			int32 I = 0;
			for (const TPair<FString, FJsonValuePtr>& KV : Values)
			{
				Out += FString::ChrN(Indent + 2, TEXT(' '));
				Out += FStoryJson::QuoteString(KV.Key);
				Out += TEXT(": ");
				WritePretty(KV.Value, Indent + 2, Out);
				Out += (++I < Values.Num()) ? TEXT(",\n") : TEXT("\n");
			}
			Out += FString::ChrN(Indent, TEXT(' '));
			Out += TEXT("}");
			return;
		}
		if (V.IsValid() && V->Type == EJson::Array)
		{
			const TArray<FJsonValuePtr>& Items = V->AsArray();
			if (Items.Num() == 0)
			{
				Out += TEXT("[]");
				return;
			}
			Out += TEXT("[\n");
			for (int32 I = 0; I < Items.Num(); ++I)
			{
				Out += FString::ChrN(Indent + 2, TEXT(' '));
				WritePretty(Items[I], Indent + 2, Out);
				Out += (I + 1 < Items.Num()) ? TEXT(",\n") : TEXT("\n");
			}
			Out += FString::ChrN(Indent, TEXT(' '));
			Out += TEXT("]");
			return;
		}
		Write(V, Out); // scalars print the same either way
	}
}

FString FStoryJson::Pretty(const TSharedPtr<FJsonValue>& Value)
{
	FString Out;
	StoryJsonPrivate::WritePretty(Value, 0, Out);
	return Out;
}

FString FStoryJson::JsNumber(double Value)
{
	return StoryJsonPrivate::NumberText(Value);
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
	ApplyAliases(OutEvents, MissionAliases, FlagAliases, OutWarnings);
	return true;
}

void FStoryJson::ApplyAliases(TArray<FStoryEvent>& Events, const TMap<FName, FName>& MissionAliases, const TMap<FName, FName>& FlagAliases, TArray<FString>& OutWarnings)
{
	// save.js:applyAliases: data.mission, data.source and data.flag.
	for (FStoryEvent& E : Events)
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
}

TArray<TPair<FString, TSharedPtr<FJsonValue>>> FStoryJson::Pairs(const TSharedPtr<FJsonObject>& Object)
{
	TArray<TPair<FString, TSharedPtr<FJsonValue>>> Out;
	if (Object.IsValid())
	{
		Out.Reserve(Object->Values.Num());
		for (const auto& Field : Object->Values)
		{
			Out.Emplace(FString(*Field.Key), Field.Value);
		}
	}
	return Out;
}
