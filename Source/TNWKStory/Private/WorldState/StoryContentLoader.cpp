// The Names We Keep: unofficial fan concept. World-state core (US-NAR-02).
// JSON loader for world-state/data. Field names follow world-state/schema/*.json exactly.

#include "WorldState/StoryContentLoader.h"

#include "WorldState/StoryContent.h"
#include "WorldState/StoryJson.h"
#include "WorldState/StoryCondition.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace StoryLoaderPrivate
{
	using FJsonObjectPtr = TSharedPtr<FJsonObject>;
	using FJsonValuePtr = TSharedPtr<FJsonValue>;

	/** Collects errors with a location prefix, so a bad field names its file and record. */
	struct FCtx
	{
		TArray<FString>& Errors;
		FString Where;

		void Err(const FString& What) const { Errors.Add(FString::Printf(TEXT("%s: %s"), *Where, *What)); }
		FCtx At(const FString& Sub) const { return FCtx{ Errors, Where + TEXT(" ") + Sub }; }
	};

	static FJsonValuePtr Field(const FJsonObjectPtr& O, const TCHAR* Key)
	{
		return O.IsValid() ? O->TryGetField(Key) : FJsonValuePtr();
	}

	static bool Has(const FJsonObjectPtr& O, const TCHAR* Key)
	{
		return Field(O, Key).IsValid();
	}

	static FString ReqString(const FCtx& C, const FJsonObjectPtr& O, const TCHAR* Key)
	{
		const FJsonValuePtr V = Field(O, Key);
		if (!V.IsValid() || V->Type != EJson::String)
		{
			C.Err(FString::Printf(TEXT("'%s' must be a string"), Key));
			return FString();
		}
		return V->AsString();
	}

	static FString OptString(const FJsonObjectPtr& O, const TCHAR* Key)
	{
		const FJsonValuePtr V = Field(O, Key);
		return (V.IsValid() && V->Type == EJson::String) ? V->AsString() : FString();
	}

	static FName ReqName(const FCtx& C, const FJsonObjectPtr& O, const TCHAR* Key)
	{
		const FString S = ReqString(C, O, Key);
		return S.IsEmpty() ? NAME_None : FName(*S);
	}

	static FName OptName(const FJsonObjectPtr& O, const TCHAR* Key)
	{
		const FString S = OptString(O, Key);
		return S.IsEmpty() ? NAME_None : FName(*S);
	}

	static int32 ToInt(const FCtx& C, const FJsonValuePtr& V, const TCHAR* Key)
	{
		double D = 0.0;
		if (!V.IsValid() || V->Type != EJson::Number || !V->TryGetNumber(D) || D != FMath::RoundToDouble(D)
			|| D > static_cast<double>(MAX_int32) || D < static_cast<double>(MIN_int32))
		{
			C.Err(FString::Printf(TEXT("'%s' must be a whole number"), Key));
			return 0;
		}
		return static_cast<int32>(D);
	}

	static int32 ReqInt(const FCtx& C, const FJsonObjectPtr& O, const TCHAR* Key)
	{
		return ToInt(C, Field(O, Key), Key);
	}

	static int32 OptInt(const FCtx& C, const FJsonObjectPtr& O, const TCHAR* Key, int32 Default)
	{
		return Has(O, Key) ? ReqInt(C, O, Key) : Default;
	}

	static bool ReqBool(const FCtx& C, const FJsonObjectPtr& O, const TCHAR* Key)
	{
		const FJsonValuePtr V = Field(O, Key);
		if (!V.IsValid() || V->Type != EJson::Boolean)
		{
			C.Err(FString::Printf(TEXT("'%s' must be true or false"), Key));
			return false;
		}
		return V->AsBool();
	}

	static bool OptBool(const FJsonObjectPtr& O, const TCHAR* Key, bool bDefault)
	{
		const FJsonValuePtr V = Field(O, Key);
		return (V.IsValid() && V->Type == EJson::Boolean) ? V->AsBool() : bDefault;
	}

	static int32 ToDate(const FCtx& C, const FString& S, const TCHAR* Key)
	{
		const int32 D = FStoryDay::Parse(S);
		if (D == FStoryDay::None)
		{
			C.Err(FString::Printf(TEXT("'%s' is not a YYYY-MM-DD date: '%s'"), Key, *S));
		}
		return D;
	}

	static int32 ReqDate(const FCtx& C, const FJsonObjectPtr& O, const TCHAR* Key)
	{
		return ToDate(C, ReqString(C, O, Key), Key);
	}

	static const TArray<FJsonValuePtr>& OptArray(const FJsonObjectPtr& O, const TCHAR* Key)
	{
		static const TArray<FJsonValuePtr> Empty;
		const FJsonValuePtr V = Field(O, Key);
		return (V.IsValid() && V->Type == EJson::Array) ? V->AsArray() : Empty;
	}

	static const TArray<FJsonValuePtr>& ReqArray(const FCtx& C, const FJsonObjectPtr& O, const TCHAR* Key)
	{
		const FJsonValuePtr V = Field(O, Key);
		if (!V.IsValid() || V->Type != EJson::Array)
		{
			C.Err(FString::Printf(TEXT("'%s' must be an array"), Key));
		}
		return OptArray(O, Key);
	}

	static FJsonObjectPtr OptObject(const FJsonObjectPtr& O, const TCHAR* Key)
	{
		const FJsonValuePtr V = Field(O, Key);
		return (V.IsValid() && V->Type == EJson::Object) ? V->AsObject() : FJsonObjectPtr();
	}

	static FJsonObjectPtr ReqObject(const FCtx& C, const FJsonObjectPtr& O, const TCHAR* Key)
	{
		const FJsonObjectPtr R = OptObject(O, Key);
		if (!R.IsValid())
		{
			C.Err(FString::Printf(TEXT("'%s' must be an object"), Key));
		}
		return R;
	}

	static TArray<FName> Names(const FCtx& C, const TArray<FJsonValuePtr>& Items, const TCHAR* Key)
	{
		TArray<FName> Out;
		Out.Reserve(Items.Num());
		for (const FJsonValuePtr& V : Items)
		{
			if (!V.IsValid() || V->Type != EJson::String)
			{
				C.Err(FString::Printf(TEXT("'%s' must hold strings"), Key));
				continue;
			}
			Out.Add(FName(*V->AsString()));
		}
		return Out;
	}

	static TArray<FName> OptNames(const FCtx& C, const FJsonObjectPtr& O, const TCHAR* Key)
	{
		return Names(C, OptArray(O, Key), Key);
	}

	static TArray<FName> ReqNames(const FCtx& C, const FJsonObjectPtr& O, const TCHAR* Key)
	{
		return Names(C, ReqArray(C, O, Key), Key);
	}

	static bool ToCoreValue(const FJsonValuePtr& V, FStoryCoreValue& Out)
	{
		if (!V.IsValid())
		{
			return false;
		}
		switch (V->Type)
		{
		case EJson::Boolean:
			Out = FStoryCoreValue::MakeBool(V->AsBool());
			return true;
		case EJson::Number:
			Out = FStoryCoreValue::MakeNumber(V->AsNumber());
			return true;
		case EJson::String:
			Out = FStoryCoreValue::MakeString(V->AsString());
			return true;
		case EJson::Array:
		{
			TArray<FString> Items;
			for (const FJsonValuePtr& E : V->AsArray())
			{
				if (!E.IsValid() || E->Type != EJson::String)
				{
					return false; // list values hold strings only (multi choices)
				}
				Items.Add(E->AsString());
			}
			Out = FStoryCoreValue::MakeList(Items);
			return true;
		}
		default:
			return false;
		}
	}

	static FStoryCoreValue ReqValue(const FCtx& C, const FJsonObjectPtr& O, const TCHAR* Key)
	{
		FStoryCoreValue Out;
		if (!ToCoreValue(Field(O, Key), Out))
		{
			C.Err(FString::Printf(TEXT("'%s' must be a boolean, number, string or list of strings"), Key));
		}
		return Out;
	}

	// ---- conditions ----

	static int32 ParseCond(const FCtx& C, const FJsonValuePtr& V, FTNWKConditionTree& Tree);

	static int32 ParseCondObject(const FCtx& C, const FJsonObjectPtr& K, FTNWKConditionTree& Tree)
	{
		const int32 Self = Tree.Add(FTNWKConditionNode());
		FTNWKConditionNode N;
		auto Children = [&](const TCHAR* Key)
		{
			const TArray<FJsonValuePtr>& Items = OptArray(K, Key);
			if (Items.Num() == 0)
			{
				C.Err(FString::Printf(TEXT("'%s' needs at least one condition"), Key));
			}
			for (const FJsonValuePtr& Item : Items)
			{
				N.Children.Add(ParseCond(C, Item, Tree));
			}
		};

		// Same test order as rules.js:evalCond.
		if (Has(K, TEXT("all")))
		{
			N.Op = ETNWKConditionOp::All;
			Children(TEXT("all"));
		}
		else if (Has(K, TEXT("any")))
		{
			N.Op = ETNWKConditionOp::Any;
			Children(TEXT("any"));
		}
		else if (Has(K, TEXT("not")))
		{
			N.Op = ETNWKConditionOp::Not;
			N.Children.Add(ParseCond(C, Field(K, TEXT("not")), Tree));
		}
		else if (Has(K, TEXT("knows")))
		{
			N.Op = ETNWKConditionOp::Knows;
			N.Subject = ReqName(C, K, TEXT("knows"));
			N.Object = ReqName(C, K, TEXT("fact"));
		}
		else if (Has(K, TEXT("fact")))
		{
			N.Op = ETNWKConditionOp::Fact;
			N.Subject = ReqName(C, K, TEXT("fact"));
			if (Has(K, TEXT("eq")))
			{
				N.Test = ETNWKConditionTest::Eq;
				N.Operands.Add(ReqValue(C, K, TEXT("eq")));
			}
		}
		else if (Has(K, TEXT("flag")))
		{
			N.Op = ETNWKConditionOp::Flag;
			N.Subject = ReqName(C, K, TEXT("flag"));
			if (Has(K, TEXT("eq")))
			{
				N.Test = ETNWKConditionTest::Eq;
				N.Operands.Add(ReqValue(C, K, TEXT("eq")));
			}
			else if (Has(K, TEXT("in")))
			{
				N.Test = ETNWKConditionTest::In;
				for (const FJsonValuePtr& Item : OptArray(K, TEXT("in")))
				{
					FStoryCoreValue Operand;
					if (!ToCoreValue(Item, Operand))
					{
						C.Err(TEXT("flag 'in' holds a value that is not a boolean, number or string"));
					}
					N.Operands.Add(Operand);
				}
			}
		}
		else if (Has(K, TEXT("mission")))
		{
			N.Op = ETNWKConditionOp::Mission;
			N.Subject = ReqName(C, K, TEXT("mission"));
			auto Bit = [&C](const FString& S) -> uint8
			{
				EStoryMissionStatus St = EStoryMissionStatus::Locked;
				if (!StoryCoreNames::ParseMissionStatus(S, St))
				{
					C.Err(FString::Printf(TEXT("unknown mission status '%s'"), *S));
					return 0;
				}
				return static_cast<uint8>(1u << static_cast<uint32>(St));
			};
			if (Has(K, TEXT("is")))
			{
				N.Test = ETNWKConditionTest::Is;
				N.StatusMask = Bit(ReqString(C, K, TEXT("is")));
			}
			else if (Has(K, TEXT("in")))
			{
				N.Test = ETNWKConditionTest::In;
				for (const FJsonValuePtr& Item : OptArray(K, TEXT("in")))
				{
					N.StatusMask |= Bit(Item.IsValid() ? Item->AsString() : FString());
				}
			}
		}
		else if (Has(K, TEXT("band")))
		{
			N.Op = ETNWKConditionOp::Band;
			N.Subject = ReqName(C, K, TEXT("band"));
			N.Object = OptName(K, TEXT("person"));
			EStoryCoreBand B = EStoryCoreBand::Low;
			if (Has(K, TEXT("is")))
			{
				N.Test = ETNWKConditionTest::Is;
				if (!StoryCoreNames::ParseBand(ReqString(C, K, TEXT("is")), B)) { C.Err(TEXT("unknown band")); }
				N.BandIndex = static_cast<uint8>(B);
			}
			else if (Has(K, TEXT("atLeast")))
			{
				N.Test = ETNWKConditionTest::AtLeast;
				if (!StoryCoreNames::ParseBand(ReqString(C, K, TEXT("atLeast")), B)) { C.Err(TEXT("unknown band")); }
				N.BandIndex = static_cast<uint8>(B);
			}
		}
		else if (Has(K, TEXT("value")))
		{
			N.Op = ETNWKConditionOp::Value;
			N.Subject = ReqName(C, K, TEXT("value"));
			EStoryValueName Unused = EStoryValueName::Count;
			if (!FStoryContent::ParseValueName(N.Subject, Unused))
			{
				C.Err(FString::Printf(TEXT("unknown value '%s'"), *N.Subject.ToString()));
			}
			double D = 0.0;
			const FJsonValuePtr Lt = Field(K, TEXT("lt"));
			if (Lt.IsValid() && Lt->TryGetNumber(D)) { N.bHasLt = true; N.Lt = D; }
			const FJsonValuePtr Gte = Field(K, TEXT("gte"));
			if (Gte.IsValid() && Gte->TryGetNumber(D)) { N.bHasGte = true; N.Gte = D; }
		}
		else if (Has(K, TEXT("protagonist")))
		{
			N.Op = ETNWKConditionOp::Protagonist;
			N.Subject = ReqName(C, K, TEXT("protagonist"));
		}
		else if (Has(K, TEXT("date")))
		{
			N.Op = ETNWKConditionOp::Date;
			const FJsonObjectPtr D = ReqObject(C, K, TEXT("date"));
			if (Has(D, TEXT("from"))) { N.DateFrom = ReqDate(C, D, TEXT("from")); }
			if (Has(D, TEXT("before"))) { N.DateBefore = ReqDate(C, D, TEXT("before")); }
		}
		else
		{
			C.Err(TEXT("unknown condition"));
		}
		Tree.Nodes[Self] = MoveTemp(N);
		return Self;
	}

	static int32 ParseCond(const FCtx& C, const FJsonValuePtr& V, FTNWKConditionTree& Tree)
	{
		if (V.IsValid() && V->Type == EJson::Object)
		{
			return ParseCondObject(C, V->AsObject(), Tree);
		}
		if (V.IsValid() && V->Type == EJson::Boolean && V->AsBool())
		{
			return Tree.Add(FTNWKConditionNode()); // `true`
		}
		C.Err(TEXT("a condition must be an object"));
		return Tree.Add(FTNWKConditionNode());
	}

	/** Absent or `true` gives an empty (always) tree. */
	static void ParseOptionalCond(const FCtx& C, const FJsonObjectPtr& O, const TCHAR* Key, FTNWKConditionTree& Out)
	{
		Out.Nodes.Reset();
		const FJsonValuePtr V = Field(O, Key);
		if (!V.IsValid() || (V->Type == EJson::Boolean && V->AsBool()))
		{
			return;
		}
		ParseCond(C.At(Key), V, Out);
	}

	// ---- files ----

	static void ReadWorld(const FCtx& C, const FJsonObjectPtr& J, FStoryContent& Out)
	{
		Out.Version = ReqString(C, J, TEXT("contentVersion"));
		const FJsonObjectPtr Aliases = ReqObject(C, J, TEXT("aliases"));
		if (const FJsonObjectPtr MissionAliases = OptObject(Aliases, TEXT("missions")))
		{
			for (const TPair<FString, FJsonValuePtr>& KV : FStoryJson::Pairs(MissionAliases))
			{
				Out.MissionAliases.Add(FName(*KV.Key), FName(*KV.Value->AsString()));
			}
		}
		if (const FJsonObjectPtr FlagAliases = OptObject(Aliases, TEXT("flags")))
		{
			for (const TPair<FString, FJsonValuePtr>& KV : FStoryJson::Pairs(FlagAliases))
			{
				Out.FlagAliases.Add(FName(*KV.Key), FName(*KV.Value->AsString()));
			}
		}
		for (const FJsonValuePtr& V : ReqArray(C, J, TEXT("people")))
		{
			const FJsonObjectPtr P = V->AsObject();
			FStoryPerson Person;
			Person.Id = ReqName(C, P, TEXT("id"));
			Person.Name = OptString(P, TEXT("name"));
			Person.Protection = ReqName(C.At(Person.Id.ToString()), P, TEXT("protection"));
			Out.People.Add(Person);
		}
		const FJsonObjectPtr Groups = ReqObject(C, J, TEXT("groups"));
		if (Groups.IsValid())
		{
			for (const TPair<FString, FJsonValuePtr>& KV : FStoryJson::Pairs(Groups))
			{
				Out.Groups.Add(FName(*KV.Key), Names(C, KV.Value->AsArray(), *KV.Key));
			}
		}
		for (const FJsonValuePtr& V : ReqArray(C, J, TEXT("zones")))
		{
			const FJsonObjectPtr Z = V->AsObject();
			FStoryZone Zone;
			Zone.Id = ReqName(C, Z, TEXT("id"));
			Zone.Name = OptString(Z, TEXT("name"));
			Zone.Jurisdiction = ReqName(C, Z, TEXT("jurisdiction"));
			Out.Zones.Add(Zone);
		}
	}

	static void ReadFacts(const FCtx& C, const FJsonObjectPtr& J, FStoryContent& Out)
	{
		for (const FJsonValuePtr& V : ReqArray(C, J, TEXT("facts")))
		{
			const FJsonObjectPtr F = V->AsObject();
			FStoryFactDef Fact;
			Fact.Id = ReqName(C, F, TEXT("id"));
			const FCtx FC = C.At(Fact.Id.ToString());
			Fact.Statement = OptString(F, TEXT("statement"));
			Fact.Value = ReqValue(FC, F, TEXT("value"));
			Fact.EstablishedBy = ReqName(FC, F, TEXT("establishedBy"));
			Fact.bCanon = Fact.EstablishedBy == FStoryContent::Canon;
			Fact.KnownAtStart = OptNames(FC, F, TEXT("knownAtStart"));
			Fact.KnownBy = OptNames(FC, F, TEXT("knownBy"));
			Out.Facts.Add(Fact);
		}
		// minimumPersistent is a validator concern (content.js:checkCampaign); not needed at runtime.
	}

	static void ReadTracks(const FCtx& C, const FJsonObjectPtr& J, FStoryContent& Out)
	{
		for (const FJsonValuePtr& V : ReqArray(C, J, TEXT("tracks")))
		{
			const FJsonObjectPtr T = V->AsObject();
			FStoryTrackDef Track;
			Track.Id = ReqName(C, T, TEXT("id"));
			const FCtx TC = C.At(Track.Id.ToString());
			Track.bPersonScope = ReqString(TC, T, TEXT("scope")) == TEXT("person");
			Track.People = OptNames(TC, T, TEXT("people"));
			Track.Description = OptString(T, TEXT("description"));
			Track.AcceptedKinds = ReqNames(TC, T, TEXT("acceptedKinds"));
			Track.bHarmRequired = OptBool(T, TEXT("harmRequired"), false);
			Track.bSubtractOutstandingConductHarm = OptBool(T, TEXT("subtractOutstandingConductHarm"), false);
			if (const FJsonObjectPtr Caps = OptObject(T, TEXT("capPerChapter")))
			{
				for (const TPair<FString, FJsonValuePtr>& KV : FStoryJson::Pairs(Caps))
				{
					Track.CapPerChapter.Add(FName(*KV.Key), ToInt(TC, KV.Value, *KV.Key));
				}
			}
			const FJsonObjectPtr Th = ReqObject(TC, T, TEXT("thresholds"));
			Track.Mid = ReqInt(TC, Th, TEXT("mid"));
			Track.High = ReqInt(TC, Th, TEXT("high"));
			Out.Tracks.Add(Track);
		}
		const FJsonObjectPtr F = ReqObject(C, J, TEXT("fund"));
		const FCtx FC = C.At(TEXT("fund"));
		Out.Fund.Description = OptString(F, TEXT("description"));
		Out.Fund.OpeningBalance = ReqInt(FC, F, TEXT("openingBalance"));
		Out.Fund.bOpeningLegitimate = ReqBool(FC, F, TEXT("openingLegitimate"));
		Out.Fund.Kinds = ReqNames(FC, F, TEXT("kinds"));
		const FJsonObjectPtr Th = ReqObject(FC, F, TEXT("legitimateIncomeThresholds"));
		Out.Fund.Mid = ReqInt(FC, Th, TEXT("mid"));
		Out.Fund.High = ReqInt(FC, Th, TEXT("high"));
		const FJsonObjectPtr Jar = ReqObject(FC, F, TEXT("jarLevels"));
		Out.Fund.JarLow = ReqInt(FC, Jar, TEXT("low"));
		Out.Fund.JarHalf = ReqInt(FC, Jar, TEXT("half"));
	}

	static void ReadHarms(const FCtx& C, const FJsonObjectPtr& J, FStoryContent& Out)
	{
		for (const FJsonValuePtr& V : ReqArray(C, J, TEXT("claimants")))
		{
			Out.Claimants.Add(ReqName(C, V->AsObject(), TEXT("id")));
		}
		for (const FJsonValuePtr& V : ReqArray(C, J, TEXT("harms")))
		{
			const FJsonObjectPtr H = V->AsObject();
			FStoryHarmDef Harm;
			Harm.Id = ReqName(C, H, TEXT("id"));
			const FCtx HC = C.At(Harm.Id.ToString());
			Harm.Claimant = ReqName(HC, H, TEXT("claimant"));
			Harm.Value = ReqInt(HC, H, TEXT("value"));
			Harm.ActiveFrom = ReqName(HC, H, TEXT("activeFrom"));
			Harm.bCanon = Harm.ActiveFrom == FStoryContent::Canon;
			Harm.Note = OptString(H, TEXT("note"));
			Out.Harms.Add(Harm);
		}
	}

	static void ReadCalendar(const FCtx& C, const FJsonObjectPtr& J, FStoryContent& Out)
	{
		Out.Calendar.StartDate = ReqDate(C, J, TEXT("startDate"));
		if (const FJsonObjectPtr Seasons = ReqObject(C, J, TEXT("seasons")))
		{
			for (const TPair<FString, FJsonValuePtr>& KV : FStoryJson::Pairs(Seasons))
			{
				FStorySeason Season;
				Season.Id = FName(*KV.Key);
				for (const FJsonValuePtr& M : KV.Value->AsArray())
				{
					Season.Months.Add(ToInt(C, M, *KV.Key));
				}
				Out.Calendar.Seasons.Add(Season);
			}
		}
		for (const FJsonValuePtr& V : ReqArray(C, J, TEXT("chapters")))
		{
			const FJsonObjectPtr Ch = V->AsObject();
			FStoryChapterDef Chapter;
			Chapter.Id = ReqName(C, Ch, TEXT("id"));
			const FCtx CC = C.At(Chapter.Id.ToString());
			Chapter.Title = OptString(Ch, TEXT("title"));
			const FJsonObjectPtr W = ReqObject(CC, Ch, TEXT("window"));
			Chapter.WindowEarliest = ReqDate(CC, W, TEXT("earliest"));
			Chapter.WindowLatest = ReqDate(CC, W, TEXT("latest"));
			Chapter.Weather = OptNames(CC, Ch, TEXT("weather"));
			Out.Calendar.Chapters.Add(Chapter);
		}
		for (const FJsonValuePtr& V : ReqArray(C, J, TEXT("promises")))
		{
			const FJsonObjectPtr P = V->AsObject();
			FStoryPromiseDef Promise;
			Promise.Id = ReqName(C, P, TEXT("id"));
			const FCtx PC = C.At(Promise.Id.ToString());
			Promise.Description = OptString(P, TEXT("description"));
			Promise.MadeIn = ReqName(PC, P, TEXT("madeIn"));
			Promise.DueDate = ReqDate(PC, P, TEXT("dueDate"));
			Promise.EvaluatedAt = ReqName(PC, P, TEXT("evaluatedAt"));
			Promise.Flag = ReqName(PC, P, TEXT("flag"));
			Promise.OnTime = ReqString(PC, P, TEXT("onTime"));
			Promise.Late = ReqString(PC, P, TEXT("late"));
			Out.Calendar.Promises.Add(Promise);
		}
	}

	static void ReadConduct(const FCtx& C, const FJsonObjectPtr& J, FStoryContent& Out)
	{
		FStoryConductRules& K = Out.Conduct;
		K.Acts = ReqNames(C, J, TEXT("acts"));
		K.VictimClasses = ReqNames(C, J, TEXT("victimClasses"));
		K.ProtectedClasses = ReqNames(C, J, TEXT("protectedClasses"));
		if (const FJsonObjectPtr Sev = ReqObject(C, J, TEXT("severity")))
		{
			for (const TPair<FString, FJsonValuePtr>& Act : FStoryJson::Pairs(Sev))
			{
				TMap<FName, int32>& Row = K.Severity.Add(FName(*Act.Key));
				for (const TPair<FString, FJsonValuePtr>& Cls : FStoryJson::Pairs(Act.Value->AsObject()))
				{
					Row.Add(FName(*Cls.Key), ToInt(C, Cls.Value, *Cls.Key));
				}
			}
		}
		const FJsonObjectPtr Harm = ReqObject(C, J, TEXT("harm"));
		K.HarmClasses = ReqNames(C, Harm, TEXT("classes"));
		if (const FJsonObjectPtr Values = ReqObject(C, Harm, TEXT("value")))
		{
			for (const TPair<FString, FJsonValuePtr>& KV : FStoryJson::Pairs(Values))
			{
				K.HarmValue.Add(FName(*KV.Key), ToInt(C, KV.Value, *KV.Key));
			}
		}
		K.AckThreshold = ReqInt(C, J, TEXT("ackThreshold"));
		const FJsonObjectPtr W = ReqObject(C, J, TEXT("warrant"));
		K.WarrantMinSeverity = ReqInt(C, W, TEXT("minSeverity"));
		K.WarrantIdentified = ReqNames(C, W, TEXT("identified"));
		K.bWarrantRequiresWitness = ReqBool(C, W, TEXT("requiresWitness"));
		K.WarrantJurisdictions = ReqNames(C, W, TEXT("jurisdictions"));
		K.WarrantExcludeClasses = ReqNames(C, W, TEXT("excludeClasses"));
		const FJsonObjectPtr WT = ReqObject(C, J, TEXT("witnessTrust"));
		K.WitnessTrustFromSeverity = ReqInt(C, WT, TEXT("fromSeverity"));
		K.WitnessTrustOffset = ReqInt(C, WT, TEXT("offset"));
		if (const FJsonObjectPtr Exempt = ReqObject(C, WT, TEXT("exempt")))
		{
			for (const TPair<FString, FJsonValuePtr>& KV : FStoryJson::Pairs(Exempt))
			{
				K.WitnessTrustExempt.Add(FName(*KV.Key), Names(C, KV.Value->AsArray(), *KV.Key));
			}
		}
		const FJsonObjectPtr G = ReqObject(C, J, TEXT("gossip"));
		K.GossipMinSeverity = ReqInt(C, G, TEXT("minSeverity"));
		K.GossipIdentified = ReqNames(C, G, TEXT("identified"));
		K.GossipAmount = ReqInt(C, G, TEXT("amount"));
		const FJsonObjectPtr R = ReqObject(C, J, TEXT("restart"));
		K.RestartInMission = ReqName(C, R, TEXT("inMission"));
		K.RestartFreeRoam = ReqName(C, R, TEXT("freeRoam"));
	}

	static void ReadReactions(const FCtx& C, const FJsonObjectPtr& J, FStoryContent& Out)
	{
		for (const FJsonValuePtr& V : ReqArray(C, J, TEXT("reactions")))
		{
			const FJsonObjectPtr R = V->AsObject();
			FStoryReactionDef Reaction;
			Reaction.Id = ReqName(C, R, TEXT("id"));
			const FCtx RC = C.At(Reaction.Id.ToString());
			Reaction.Trigger = ReqName(RC, R, TEXT("trigger"));
			const FJsonObjectPtr Match = ReqObject(RC, R, TEXT("match"));
			Reaction.MinSeverity = ReqInt(RC, Match, TEXT("minSeverity"));
			Reaction.WitnessedBy = OptName(Match, TEXT("witnessedBy"));
			ParseOptionalCond(RC, Match, TEXT("when"), Reaction.When);
			Reaction.bConsumesAll = ReqString(RC, R, TEXT("consumes")) == TEXT("all");
			Reaction.Priority = ReqInt(RC, R, TEXT("priority"));
			Reaction.bFallback = OptBool(R, TEXT("fallback"), false);
			Reaction.Scene = OptString(R, TEXT("scene"));
			Out.Reactions.Add(Reaction);
		}
	}

	static void ReadOutcomes(const FCtx& C, const FJsonObjectPtr& J, FStoryContent& Out)
	{
		for (const FJsonValuePtr& V : ReqArray(C, J, TEXT("freezes")))
		{
			const FJsonObjectPtr F = V->AsObject();
			FStoryFreezeDef Freeze;
			Freeze.Flag = ReqName(C, F, TEXT("flag"));
			const FCtx FC = C.At(Freeze.Flag.ToString());
			const FJsonObjectPtr At = ReqObject(FC, F, TEXT("at"));
			Freeze.AtMission = ReqName(FC, At, TEXT("mission"));
			Freeze.bAtComplete = ReqString(FC, At, TEXT("on")) == TEXT("complete");
			Freeze.Description = OptString(F, TEXT("description"));
			for (const FJsonValuePtr& TV : ReqArray(FC, F, TEXT("score")))
			{
				const FJsonObjectPtr T = TV->AsObject();
				FStoryFreezeTerm Term;
				// Same test order as rules.js:evalFreeze.
				if (Has(T, TEXT("const")))
				{
					Term.Kind = EStoryFreezeTermKind::Const;
					Term.Const = ReqInt(FC, T, TEXT("const"));
				}
				else if (Has(T, TEXT("band")))
				{
					Term.Kind = EStoryFreezeTermKind::Band;
					Term.Track = ReqName(FC, T, TEXT("band"));
					Term.Person = OptName(T, TEXT("person"));
					const FJsonObjectPtr Pts = ReqObject(FC, T, TEXT("points"));
					Term.BandPoints[0] = ReqInt(FC, Pts, TEXT("low"));
					Term.BandPoints[1] = ReqInt(FC, Pts, TEXT("mid"));
					Term.BandPoints[2] = ReqInt(FC, Pts, TEXT("high"));
				}
				else if (Has(T, TEXT("flag")))
				{
					Term.Kind = EStoryFreezeTermKind::Flag;
					Term.Flag = ReqName(FC, T, TEXT("flag"));
					if (const FJsonObjectPtr Pts = ReqObject(FC, T, TEXT("points")))
					{
						for (const TPair<FString, FJsonValuePtr>& KV : FStoryJson::Pairs(Pts))
						{
							Term.FlagPoints.Add(KV.Key, ToInt(FC, KV.Value, *KV.Key));
						}
					}
				}
				else if (Has(T, TEXT("conductInMission")))
				{
					Term.Kind = EStoryFreezeTermKind::ConductInMission;
					Term.Mission = ReqName(FC, T, TEXT("conductInMission"));
					Term.Classes = ReqNames(FC, T, TEXT("classes"));
					Term.MinSeverity = ReqInt(FC, T, TEXT("minSeverity"));
					Term.Points = ReqInt(FC, T, TEXT("points"));
				}
				else
				{
					FC.Err(TEXT("unknown score term"));
					continue;
				}
				Freeze.Score.Add(Term);
			}
			for (const FJsonValuePtr& TV : ReqArray(FC, F, TEXT("thresholds")))
			{
				const FJsonObjectPtr T = TV->AsObject();
				FStoryFreezeThreshold Th;
				Th.bHasMin = Has(T, TEXT("min"));
				Th.Min = Th.bHasMin ? ReqInt(FC, T, TEXT("min")) : 0;
				Th.Value = ReqValue(FC, T, TEXT("value"));
				Freeze.Thresholds.Add(Th);
			}
			if (Freeze.Thresholds.Num() == 0)
			{
				FC.Err(TEXT("a freeze needs thresholds"));
			}
			Out.Freezes.Add(Freeze);
		}
	}

	static void ReadArcs(const FCtx& C, const FJsonObjectPtr& J, FStoryContent& Out)
	{
		for (const FJsonValuePtr& V : ReqArray(C, J, TEXT("arcs")))
		{
			const FJsonObjectPtr A = V->AsObject();
			FStoryArcDef Arc;
			Arc.Id = ReqName(C, A, TEXT("id"));
			const FCtx AC = C.At(Arc.Id.ToString());
			Arc.Title = OptString(A, TEXT("title"));
			Arc.Missions = ReqNames(AC, A, TEXT("missions"));
			Arc.ExpiresBefore = ReqName(AC, A, TEXT("expiresBefore"));
			Arc.Payoff = OptString(A, TEXT("payoff"));
			Out.Arcs.Add(Arc);
		}
	}

	static void ReadObjects(const FCtx& C, const FJsonObjectPtr& J, FStoryContent& Out)
	{
		for (const FJsonValuePtr& V : ReqArray(C, J, TEXT("objects")))
		{
			const FJsonObjectPtr O = V->AsObject();
			FStoryObjectDef Obj;
			Obj.Id = ReqName(C, O, TEXT("id"));
			const FCtx OC = C.At(Obj.Id.ToString());
			Obj.Zone = ReqName(OC, O, TEXT("zone"));
			Obj.bRevealNextEntry = ReqString(OC, O, TEXT("reveal")) == TEXT("nextEntry");
			Obj.Kind = ReqName(OC, O, TEXT("kind"));
			Obj.Description = OptString(O, TEXT("description"));
			Obj.Bindings = OptNames(OC, O, TEXT("bindings"));
			for (const FJsonValuePtr& VV : ReqArray(OC, O, TEXT("variants")))
			{
				const FJsonObjectPtr VO = VV->AsObject();
				FStoryVariantDef Variant;
				Variant.Id = ReqName(OC, VO, TEXT("id"));
				Variant.Asset = ReqString(OC, VO, TEXT("asset"));
				ParseOptionalCond(OC.At(Variant.Id.ToString()), VO, TEXT("when"), Variant.When);
				Obj.Variants.Add(MoveTemp(Variant));
			}
			Out.Objects.Add(MoveTemp(Obj));
		}
	}

	static void ReadLedgerSpec(const FCtx& C, const FJsonObjectPtr& L, FStoryLedgerSpec& Out)
	{
		Out.Track = ReqName(C, L, TEXT("track"));
		Out.Kind = ReqName(C, L, TEXT("kind"));
		Out.Amount = ReqInt(C, L, TEXT("amount"));
		Out.Person = OptName(L, TEXT("person"));
		Out.Harm = OptName(L, TEXT("harm"));
	}

	static void ReadMissions(const FCtx& C, const FJsonObjectPtr& J, FStoryContent& Out)
	{
		for (const FJsonValuePtr& V : ReqArray(C, J, TEXT("missions")))
		{
			const FJsonObjectPtr M = V->AsObject();
			FStoryMissionDef Mission;
			Mission.Id = ReqName(C, M, TEXT("id"));
			const FCtx MC = C.At(Mission.Id.ToString());
			Mission.Title = ReqString(MC, M, TEXT("title"));
			Mission.Chapter = ReqName(MC, M, TEXT("chapter"));
			Mission.bRequired = ReqBool(MC, M, TEXT("required"));
			Mission.Playable = ReqName(MC, M, TEXT("playable"));
			Mission.Detail = OptName(M, TEXT("detail"));
			Mission.Prerequisites = ReqNames(MC, M, TEXT("prerequisites"));
			const FJsonObjectPtr W = ReqObject(MC, M, TEXT("window"));
			Mission.WindowEarliest = ReqDate(MC, W, TEXT("earliest"));
			Mission.WindowLatest = ReqDate(MC, W, TEXT("latest"));
			const FJsonObjectPtr Loc = ReqObject(MC, M, TEXT("location"));
			Mission.Zone = ReqName(MC, Loc, TEXT("zone"));
			Mission.Place = OptString(Loc, TEXT("place"));
			Mission.Companions = ReqNames(MC, M, TEXT("companions"));
			for (const FJsonValuePtr& SV : ReqArray(MC, M, TEXT("stages")))
			{
				const FJsonObjectPtr S = SV->AsObject();
				FStoryStage Stage;
				Stage.Id = ReqName(MC, S, TEXT("id"));
				Stage.Objective = OptString(S, TEXT("objective"));
				Stage.bCheckpoint = OptBool(S, TEXT("checkpoint"), false);
				Mission.Stages.Add(Stage);
			}
			for (const FJsonValuePtr& AV : OptArray(M, TEXT("approaches")))
			{
				const FJsonObjectPtr A = AV->AsObject();
				FStoryApproach Approach;
				Approach.Id = ReqName(MC, A, TEXT("id"));
				Approach.Label = OptString(A, TEXT("label"));
				Mission.Approaches.Add(Approach);
			}
			for (const FJsonValuePtr& CV : OptArray(M, TEXT("choices")))
			{
				const FJsonObjectPtr Ch = CV->AsObject();
				FStoryChoiceDef Choice;
				Choice.Id = ReqName(MC, Ch, TEXT("id"));
				Choice.Prompt = OptString(Ch, TEXT("prompt"));
				for (const FJsonValuePtr& OV : ReqArray(MC, Ch, TEXT("options")))
				{
					FStoryCoreValue Option;
					if (!ToCoreValue(OV, Option) || Option.IsList())
					{
						MC.Err(FString::Printf(TEXT("choice %s: options are strings or booleans"), *Choice.Id.ToString()));
					}
					Choice.Options.Add(Option);
				}
				Choice.Presentation = OptName(Ch, TEXT("presentation"));
				Choice.bMulti = OptBool(Ch, TEXT("multi"), false);
				Choice.MaxFromFlag = OptName(Ch, TEXT("maxFromFlag"));
				Mission.Choices.Add(Choice);
			}
			for (const FJsonValuePtr& EV : OptArray(M, TEXT("effects")))
			{
				const FJsonObjectPtr E = EV->AsObject();
				FStoryEffect Effect;
				const FJsonObjectPtr T = ReqObject(MC, E, TEXT("trigger"));
				const FString On = ReqString(MC, T, TEXT("on"));
				if (On == TEXT("start")) { Effect.On = EStoryEffectTrigger::Start; }
				else if (On == TEXT("complete")) { Effect.On = EStoryEffectTrigger::Complete; }
				else if (On == TEXT("flag"))
				{
					Effect.On = EStoryEffectTrigger::Flag;
					Effect.Flag = ReqName(MC, T, TEXT("flag"));
					Effect.Eq = ReqValue(MC, T, TEXT("eq"));
				}
				else { MC.Err(FString::Printf(TEXT("unknown effect trigger '%s'"), *On)); }
				for (const FJsonValuePtr& LV : OptArray(E, TEXT("ledger")))
				{
					FStoryLedgerSpec L;
					ReadLedgerSpec(MC, LV->AsObject(), L);
					Effect.Ledger.Add(L);
				}
				for (const FJsonValuePtr& FV : OptArray(E, TEXT("fund")))
				{
					const FJsonObjectPtr Fo = FV->AsObject();
					FStoryFundSpec Fs;
					Fs.Kind = ReqName(MC, Fo, TEXT("kind"));
					Fs.Amount = ReqInt(MC, Fo, TEXT("amount"));
					Fs.bLegitimate = ReqBool(MC, Fo, TEXT("legitimate"));
					Effect.Fund.Add(Fs);
				}
				Mission.Effects.Add(Effect);
			}
			Mission.Establishes = OptNames(MC, M, TEXT("establishes"));
			for (const FJsonValuePtr& RV : OptArray(M, TEXT("reveals")))
			{
				const FJsonObjectPtr R = RV->AsObject();
				FStoryReveal Reveal;
				Reveal.Fact = ReqName(MC, R, TEXT("fact"));
				Reveal.To = ReqNames(MC, R, TEXT("to"));
				Mission.Reveals.Add(Reveal);
			}
			if (const FJsonObjectPtr Ack = OptObject(M, TEXT("acknowledgesOwnConduct")))
			{
				Mission.AcknowledgesOwnConductMaxSeverity = ReqInt(MC, Ack, TEXT("maxSeverity"));
			}
			const FJsonObjectPtr Failure = ReqObject(MC, M, TEXT("failure"));
			Mission.FailureConditions = ReqNames(MC, Failure, TEXT("conditions"));
			Mission.RestartFrom = ReqName(MC, Failure, TEXT("restartFrom"));
			Mission.RelationshipBeat = OptString(M, TEXT("relationshipBeat"));
			const FJsonObjectPtr Next = ReqObject(MC, M, TEXT("nextConsequence"));
			Mission.NextConsequenceObjects = ReqNames(MC, Next, TEXT("objects"));
			Mission.NextConsequenceNote = OptString(Next, TEXT("note"));
			if (!StoryCoreNames::ParseFreeRoam(ReqString(MC, M, TEXT("freeRoamAfter")), Mission.FreeRoamAfter))
			{
				MC.Err(TEXT("freeRoamAfter must be open, mercy or closed"));
			}
			Mission.bContinuous = OptBool(M, TEXT("continuous"), false);
			Mission.bWarnBefore = OptBool(M, TEXT("warnBefore"), false);
			if (Has(M, TEXT("advanceOnComplete")))
			{
				Mission.AdvanceOnComplete = ReqDate(MC, M, TEXT("advanceOnComplete"));
			}
			Out.Missions.Add(MoveTemp(Mission));
		}
	}

	static FJsonObjectPtr ParseJson(const FString& Text)
	{
		FJsonObjectPtr Root;
		const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Text);
		if (!FJsonSerializer::Deserialize(Reader, Root))
		{
			return FJsonObjectPtr();
		}
		return Root;
	}
}

const TArray<FString>& FStoryContentLoader::FileNames()
{
	static const TArray<FString> Files = {
		TEXT("world"), TEXT("facts"), TEXT("tracks"), TEXT("harms"), TEXT("calendar"), TEXT("conduct"),
		TEXT("reactions"), TEXT("outcomes"), TEXT("arcs"), TEXT("objects"), TEXT("missions") };
	return Files;
}

FString FStoryContentLoader::DefaultDataDir()
{
	return FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), TEXT("world-state"), TEXT("data")));
}

bool FStoryContentLoader::LoadFromDirectory(const FString& DataDir, FStoryContent& Out, TArray<FString>& OutErrors)
{
	TMap<FString, FString> Texts;
	for (const FString& Name : FileNames())
	{
		const FString Path = FPaths::Combine(DataDir, Name + TEXT(".json"));
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *Path))
		{
			OutErrors.Add(FString::Printf(TEXT("%s.json: cannot read %s"), *Name, *Path));
			continue;
		}
		Texts.Add(Name, MoveTemp(Text));
	}
	if (OutErrors.Num() > 0)
	{
		return false;
	}
	return LoadFromStrings(Texts, Out, OutErrors);
}

bool FStoryContentLoader::LoadFromStrings(const TMap<FString, FString>& FileTexts, FStoryContent& Out, TArray<FString>& OutErrors)
{
	using namespace StoryLoaderPrivate;
	const int32 ErrorsBefore = OutErrors.Num();
	Out = FStoryContent();

	TMap<FString, FJsonObjectPtr> Roots;
	for (const FString& Name : FileNames())
	{
		const FString* Text = FileTexts.Find(Name);
		if (!Text)
		{
			OutErrors.Add(FString::Printf(TEXT("%s.json: missing"), *Name));
			continue;
		}
		const FJsonObjectPtr Root = ParseJson(*Text);
		if (!Root.IsValid())
		{
			OutErrors.Add(FString::Printf(TEXT("%s.json: not valid JSON"), *Name));
			continue;
		}
		Roots.Add(Name, Root);
	}
	if (OutErrors.Num() > ErrorsBefore)
	{
		return false;
	}

	auto Ctx = [&OutErrors](const TCHAR* File) { return FCtx{ OutErrors, FString::Printf(TEXT("%s.json"), File) }; };
	ReadWorld(Ctx(TEXT("world")), Roots[TEXT("world")], Out);
	ReadFacts(Ctx(TEXT("facts")), Roots[TEXT("facts")], Out);
	ReadTracks(Ctx(TEXT("tracks")), Roots[TEXT("tracks")], Out);
	ReadHarms(Ctx(TEXT("harms")), Roots[TEXT("harms")], Out);
	ReadCalendar(Ctx(TEXT("calendar")), Roots[TEXT("calendar")], Out);
	ReadConduct(Ctx(TEXT("conduct")), Roots[TEXT("conduct")], Out);
	ReadReactions(Ctx(TEXT("reactions")), Roots[TEXT("reactions")], Out);
	ReadOutcomes(Ctx(TEXT("outcomes")), Roots[TEXT("outcomes")], Out);
	ReadArcs(Ctx(TEXT("arcs")), Roots[TEXT("arcs")], Out);
	ReadObjects(Ctx(TEXT("objects")), Roots[TEXT("objects")], Out);
	ReadMissions(Ctx(TEXT("missions")), Roots[TEXT("missions")], Out);
	if (OutErrors.Num() > ErrorsBefore)
	{
		return false;
	}
	return Out.Index(OutErrors);
}

bool FStoryContentLoader::ParseCondition(const FString& Json, FTNWKConditionTree& Out, FString& OutError)
{
	using namespace StoryLoaderPrivate;
	Out.Nodes.Reset();
	// Unreal's reader accepts only an object or array at the root, and `true` is a valid condition, so wrap it.
	FJsonObjectPtr Root;
	const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(FString::Printf(TEXT("{\"cond\":%s}"), *Json));
	const bool bRead = FJsonSerializer::Deserialize(Reader, Root) && Root.IsValid() && Root->Values.Num() == 1;
	const FJsonValuePtr Value = bRead ? Root->TryGetField(TEXT("cond")) : FJsonValuePtr();
	if (!Value.IsValid())
	{
		OutError = TEXT("not valid JSON");
		return false;
	}
	if (Value->Type == EJson::Boolean && Value->AsBool())
	{
		return true;
	}
	TArray<FString> Errors;
	ParseCond(FCtx{ Errors, TEXT("condition") }, Value, Out);
	if (Errors.Num() > 0)
	{
		OutError = FString::Join(Errors, TEXT("; "));
		return false;
	}
	return Out.IsWellFormed(&OutError);
}
