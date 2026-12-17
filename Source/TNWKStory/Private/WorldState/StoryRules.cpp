// The Names We Keep: unofficial fan concept. World-state core (US-NAR-02).
// Port of world-state/src/rules.js and world-state/src/conduct.js. Amounts are whole numbers by
// validation, so 32-bit integers give Node's answers.

#include "WorldState/StoryRules.h"

#include "Algo/StableSort.h"

namespace StoryRulesPrivate
{
	static const FName NameAmos(TEXT("amos"));
	static const FName NameNell(TEXT("nell"));
	static const FName NameAny(TEXT("any"));
	static const FName FactAmosExecuted(TEXT("amos.executed"));
	static const FName FactAltsiteEstablished(TEXT("altsite.established"));
	static const FName KindWagonRepaired(TEXT("wagon_repaired"));
	static const FName KindFoodRetained(TEXT("food_retained"));
	static const FName KindRouteSurveyed(TEXT("route_surveyed"));

	static EStoryCoreBand BandFor(int32 Score, int32 Mid, int32 High)
	{
		return Score >= High ? EStoryCoreBand::High : Score >= Mid ? EStoryCoreBand::Mid : EStoryCoreBand::Low;
	}
}

// ---- facts and knowledge ----

const TArray<bool>& FStoryRules::FactTable(const FStoryContent& C, const FStoryProjection& S)
{
	// rules.js:facts: canon facts plus those established by completed missions.
	if (!S.bFactsCached)
	{
		S.FactOn.SetNumUninitialized(C.Facts.Num());
		for (int32 I = 0; I < C.Facts.Num(); ++I)
		{
			const FStoryFactDef& F = C.Facts[I];
			S.FactOn[I] = F.bCanon || S.IsComplete(F.EstablishedBy);
		}
		S.bFactsCached = true;
	}
	return S.FactOn;
}

bool FStoryRules::HasFact(const FStoryContent& C, const FStoryProjection& S, FName Fact)
{
	const int32 Index = C.FactIndex(Fact);
	return Index != INDEX_NONE && FactTable(C, S)[Index];
}

FStoryCoreValue FStoryRules::FactValue(const FStoryContent& C, const FStoryProjection& S, FName Fact)
{
	const int32 Index = C.FactIndex(Fact);
	return (Index != INDEX_NONE && FactTable(C, S)[Index]) ? C.Facts[Index].Value : FStoryCoreValue();
}

void FStoryRules::Facts(const FStoryContent& C, const FStoryProjection& S, TArray<TPair<FName, FStoryCoreValue>>& Out)
{
	Out.Reset();
	const TArray<bool>& On = FactTable(C, S);
	for (int32 I = 0; I < C.Facts.Num(); ++I)
	{
		if (On[I])
		{
			Out.Emplace(C.Facts[I].Id, C.Facts[I].Value);
		}
	}
}

bool FStoryRules::Knows(const FStoryContent& C, const FStoryProjection& S, FName Knower, FName Fact)
{
	// rules.js:knows
	const FStoryFactDef* F = C.FindFact(Fact);
	if (!F || !HasFact(C, S, Fact))
	{
		return false;
	}
	if (C.ExpandContains(F->bCanon ? F->KnownAtStart : F->KnownBy, Knower))
	{
		return true;
	}
	for (const FStoryMissionDef& M : C.Missions)
	{
		if (!S.IsComplete(M.Id))
		{
			continue;
		}
		for (const FStoryReveal& R : M.Reveals)
		{
			if (R.Fact == Fact && C.ExpandContains(R.To, Knower))
			{
				return true;
			}
		}
	}
	return false;
}

// ---- missions, calendar, protagonist ----

EStoryMissionStatus FStoryRules::MissionStatus(const FStoryContent& C, const FStoryProjection& S, FName Mission)
{
	// rules.js:missionStatus
	if (const EStoryMissionStatus* Touched = S.TouchedStatus(Mission))
	{
		return *Touched;
	}
	const FStoryMissionDef* M = C.FindMission(Mission);
	if (!M)
	{
		return EStoryMissionStatus::Locked;
	}
	for (const FName P : M->Prerequisites)
	{
		if (!S.IsComplete(P))
		{
			return EStoryMissionStatus::Locked;
		}
	}
	return EStoryMissionStatus::Available;
}

FName FStoryRules::ChapterForDate(const FStoryContent& C, int32 Date)
{
	// rules.js:chapterForDate
	if (C.Calendar.Chapters.Num() == 0)
	{
		return NAME_None;
	}
	FName Chapter = C.Calendar.Chapters[0].Id;
	for (const FStoryChapterDef& X : C.Calendar.Chapters)
	{
		if (X.WindowEarliest <= Date)
		{
			Chapter = X.Id;
		}
	}
	return Chapter;
}

FName FStoryRules::SeasonForDate(const FStoryContent& C, int32 Date)
{
	const int32 Month = FStoryDay::Month(Date);
	for (const FStorySeason& Season : C.Calendar.Seasons)
	{
		if (Season.Months.Contains(Month))
		{
			return Season.Id;
		}
	}
	return NAME_None;
}

FName FStoryRules::Protagonist(const FStoryContent& C, const FStoryProjection& S)
{
	// rules.js:protagonist
	using namespace StoryRulesPrivate;
	if (!S.Active.IsNone())
	{
		const FStoryMissionDef* M = C.FindMission(S.Active);
		if (M && M->Playable != NameAny)
		{
			return M->Playable;
		}
	}
	return HasFact(C, S, FactAmosExecuted) ? NameNell : NameAmos;
}

int32 FStoryRules::Ceiling(const FStoryContent& C, const FStoryProjection& S, FName Exclude)
{
	// rules.js:ceiling: no unfinished required mission may be left behind.
	int32 D = FStoryDay::Never();
	for (const FStoryMissionDef& M : C.Missions)
	{
		if (!M.bRequired || M.Id == Exclude || S.IsComplete(M.Id))
		{
			continue;
		}
		D = FStoryDay::Earlier(D, M.WindowLatest);
	}
	return D;
}

// ---- tracks, harms and values ----

const TArray<FStoryActiveHarm>& FStoryRules::HarmsActive(const FStoryContent& C, const FStoryProjection& S)
{
	// rules.js:harmsActive
	if (!S.bHarmsCached)
	{
		S.HarmsCache.Reset();
		for (const FStoryHarmDef& H : C.Harms)
		{
			const EStoryMissionStatus* St = S.TouchedStatus(H.ActiveFrom);
			if (H.bCanon || (St && (*St == EStoryMissionStatus::Active || *St == EStoryMissionStatus::Complete)))
			{
				FStoryActiveHarm A;
				A.Id = H.Id;
				A.Value = H.Value;
				A.Claimant = H.Claimant.ToString();
				A.bFromConduct = false;
				S.HarmsCache.Add(A);
			}
		}
		for (const FStoryConductItem& I : S.Conduct)
		{
			if (I.Assess.Harm != 0)
			{
				FStoryActiveHarm A;
				A.Id = FName(*FString::Printf(TEXT("harm.conduct_%s"), *I.Record.Id.ToString()));
				A.Value = I.Assess.Harm;
				A.Claimant = FString::Printf(TEXT("victim of %s"), *I.Record.Id.ToString());
				A.bFromConduct = true;
				// Map.set semantics: a repeated id replaces the earlier entry in place.
				FStoryActiveHarm* Existing = S.HarmsCache.FindByPredicate([&A](const FStoryActiveHarm& X) { return X.Id == A.Id; });
				if (Existing) { *Existing = A; } else { S.HarmsCache.Add(A); }
			}
		}
		S.bHarmsCached = true;
	}
	return S.HarmsCache;
}

const FStoryActiveHarm* FStoryRules::FindActiveHarm(const FStoryContent& C, const FStoryProjection& S, FName Harm)
{
	return HarmsActive(C, S).FindByPredicate([Harm](const FStoryActiveHarm& X) { return X.Id == Harm; });
}

const TMap<FName, int32>& FStoryRules::RestitutionPaid(const FStoryContent& C, const FStoryProjection& S)
{
	// rules.js:restitutionPaid: only against a real, active harm, never beyond what is still owed.
	if (!S.bPaidCached)
	{
		S.PaidCache.Reset();
		const FStoryTrackDef* T = C.FindTrack(FStoryContent::RestitutionTrack);
		if (T)
		{
			for (const FStoryLedgerRow& Row : S.Ledger)
			{
				const FStoryLedgerSpec& E = Row.Entry;
				if (E.Track != FStoryContent::RestitutionTrack || !T->AcceptedKinds.Contains(E.Kind))
				{
					continue;
				}
				const FStoryActiveHarm* H = FindActiveHarm(C, S, E.Harm);
				if (!H)
				{
					continue;
				}
				int32& Paid = S.PaidCache.FindOrAdd(E.Harm);
				Paid += FMath::Max(0, FMath::Min(E.Amount, H->Value - Paid));
			}
		}
		S.bPaidCached = true;
	}
	return S.PaidCache;
}

int32 FStoryRules::OutstandingConductHarm(const FStoryContent& C, const FStoryProjection& S)
{
	const TMap<FName, int32>& Paid = RestitutionPaid(C, S);
	int32 Total = 0;
	for (const FStoryActiveHarm& H : HarmsActive(C, S))
	{
		if (H.bFromConduct)
		{
			const int32* P = Paid.Find(H.Id);
			Total += H.Value - (P ? *P : 0);
		}
	}
	return Total;
}

int32 FStoryRules::SumKind(const FStoryProjection& S, FName Track, FName Kind)
{
	int32 Total = 0;
	for (const FStoryLedgerRow& Row : S.Ledger)
	{
		if (Row.Entry.Track == Track && Row.Entry.Kind == Kind)
		{
			Total += Row.Entry.Amount;
		}
	}
	return Total;
}

int32 FStoryRules::Score(const FStoryContent& C, const FStoryProjection& S, FName Track, FName Person)
{
	// rules.js:score
	if (Track == FStoryContent::FundTrack)
	{
		return Value(C, S, EStoryValueName::FundLegitimateIncome);
	}
	const TPair<FName, FName> Key(Track, Person);
	if (const int32* Cached = S.ScoreCache.Find(Key))
	{
		return *Cached;
	}
	const FStoryTrackDef* T = C.FindTrack(Track);
	if (!T)
	{
		return 0;
	}
	int32 Total = 0;
	if (Track == FStoryContent::RestitutionTrack)
	{
		// Repaying a harm the player caused in free roam only clears that debt; it never earns credit.
		for (const TPair<FName, int32>& Paid : RestitutionPaid(C, S))
		{
			const FStoryActiveHarm* H = FindActiveHarm(C, S, Paid.Key);
			if (H && !H->bFromConduct)
			{
				Total += Paid.Value;
			}
		}
		if (T->bSubtractOutstandingConductHarm)
		{
			Total -= OutstandingConductHarm(C, S);
		}
	}
	else
	{
		TMap<TPair<FName, FName>, int32> UsedByChapter;
		for (const FStoryLedgerRow& Row : S.Ledger)
		{
			const FStoryLedgerSpec& E = Row.Entry;
			if (E.Track != Track)
			{
				continue;
			}
			if (T->bPersonScope && E.Person != Person)
			{
				continue;
			}
			if (!T->AcceptedKinds.Contains(E.Kind))
			{
				continue;
			}
			int32 Amount = E.Amount;
			if (const int32* Limit = T->CapPerChapter.Find(E.Kind))
			{
				int32& U = UsedByChapter.FindOrAdd(TPair<FName, FName>(E.Kind, Row.Chapter));
				Amount = FMath::Max(0, FMath::Min(Amount, *Limit - U));
				U += Amount;
			}
			Total += Amount;
		}
		if (Track == FStoryContent::TrustTrack)
		{
			for (const FStoryConductItem& I : S.Conduct)
			{
				Total += I.Assess.TrustFor(Person);
			}
		}
	}
	S.ScoreCache.Add(Key, Total);
	return Total;
}

EStoryCoreBand FStoryRules::Band(const FStoryContent& C, const FStoryProjection& S, FName Track, FName Person)
{
	// rules.js:band
	const int32 Sc = Score(C, S, Track, Person);
	if (Track == FStoryContent::FundTrack)
	{
		return StoryRulesPrivate::BandFor(Sc, C.Fund.Mid, C.Fund.High);
	}
	const FStoryTrackDef* T = C.FindTrack(Track);
	return T ? StoryRulesPrivate::BandFor(Sc, T->Mid, T->High) : EStoryCoreBand::Low;
}

int32 FStoryRules::Value(const FStoryContent& C, const FStoryProjection& S, EStoryValueName Name)
{
	// rules.js:VALUES
	using namespace StoryRulesPrivate;
	switch (Name)
	{
	case EStoryValueName::FundBalance:
	{
		int32 Total = C.Fund.OpeningBalance;
		for (const FStoryFundRow& Row : S.Fund) { Total += Row.Entry.Amount; }
		return Total;
	}
	case EStoryValueName::FundLegitimateIncome:
	{
		int32 Total = C.Fund.bOpeningLegitimate ? C.Fund.OpeningBalance : 0;
		for (const FStoryFundRow& Row : S.Fund)
		{
			if (Row.Entry.bLegitimate && Row.Entry.Amount > 0) { Total += Row.Entry.Amount; }
		}
		return Total;
	}
	case EStoryValueName::WarrantsCount:
	{
		int32 Count = 0;
		for (const FStoryConductItem& I : S.Conduct) { Count += I.Assess.bWarrant ? 1 : 0; }
		return Count;
	}
	case EStoryValueName::HarmOutstanding:
		return OutstandingConductHarm(C, S);
	case EStoryValueName::RestitutionScore:
		return Score(C, S, FStoryContent::RestitutionTrack);
	case EStoryValueName::ReadinessScore:
		return Score(C, S, FStoryContent::ReadinessTrack);
	case EStoryValueName::EvidenceScore:
		return Score(C, S, FStoryContent::EvidenceTrack);
	case EStoryValueName::ReadinessSeats:
		return 12 + 4 * SumKind(S, FStoryContent::ReadinessTrack, KindWagonRepaired);
	case EStoryValueName::ReadinessFoodDays:
		return 3 + 2 * SumKind(S, FStoryContent::ReadinessTrack, KindFoodRetained);
	case EStoryValueName::ReadinessRoutes:
		return SumKind(S, FStoryContent::ReadinessTrack, KindRouteSurveyed) + (HasFact(C, S, FactAltsiteEstablished) ? 1 : 0);
	case EStoryValueName::Count:
	default:
		return 0;
	}
}

// ---- conditions and freezes ----

bool FStoryRules::EvalCond(const FStoryContent& C, const FStoryProjection& S, const FTNWKConditionTree& Tree)
{
	return Tree.IsAlways() || EvalNode(C, S, Tree, 0);
}

bool FStoryRules::EvalNode(const FStoryContent& C, const FStoryProjection& S, const FTNWKConditionTree& Tree, int32 Index)
{
	// rules.js:evalCond
	const FTNWKConditionNode& K = Tree.Nodes[Index];
	switch (K.Op)
	{
	case ETNWKConditionOp::True:
		return true;
	case ETNWKConditionOp::All:
		for (const int32 Child : K.Children)
		{
			if (!EvalNode(C, S, Tree, Child)) { return false; }
		}
		return true;
	case ETNWKConditionOp::Any:
		for (const int32 Child : K.Children)
		{
			if (EvalNode(C, S, Tree, Child)) { return true; }
		}
		return false;
	case ETNWKConditionOp::Not:
		return !EvalNode(C, S, Tree, K.Children[0]);
	case ETNWKConditionOp::Knows:
		return Knows(C, S, K.Subject, K.Object);
	case ETNWKConditionOp::Fact:
	{
		const int32 FI = C.FactIndex(K.Subject);
		if (FI == INDEX_NONE || !FactTable(C, S)[FI])
		{
			return false;
		}
		return K.Test == ETNWKConditionTest::Eq ? C.Facts[FI].Value.StrictEquals(K.Operands[0]) : true;
	}
	case ETNWKConditionOp::Flag:
	{
		const FStoryCoreValue* V = S.Flags.Find(K.Subject);
		if (!V)
		{
			return false;
		}
		if (K.Test == ETNWKConditionTest::Eq)
		{
			return V->EqualsOrContains(K.Operands[0]);
		}
		if (K.Test == ETNWKConditionTest::In)
		{
			for (const FStoryCoreValue& Operand : K.Operands)
			{
				if (V->StrictEquals(Operand)) { return true; } // a list value never matches, as in JS
			}
			return false;
		}
		return true;
	}
	case ETNWKConditionOp::Mission:
	{
		const EStoryMissionStatus St = MissionStatus(C, S, K.Subject);
		if (K.Test == ETNWKConditionTest::Is || K.Test == ETNWKConditionTest::In)
		{
			return (K.StatusMask & static_cast<uint8>(1u << static_cast<uint32>(St))) != 0;
		}
		return St == EStoryMissionStatus::Complete;
	}
	case ETNWKConditionOp::Band:
	{
		const uint8 B = static_cast<uint8>(Band(C, S, K.Subject, K.Object));
		if (K.Test == ETNWKConditionTest::Is) { return B == K.BandIndex; }
		if (K.Test == ETNWKConditionTest::AtLeast) { return B >= K.BandIndex; }
		return true;
	}
	case ETNWKConditionOp::Value:
	{
		EStoryValueName Name = EStoryValueName::Count;
		if (!FStoryContent::ParseValueName(K.Subject, Name))
		{
			return false; // Node throws; the loader rejects unknown names before this can happen
		}
		const double V = static_cast<double>(Value(C, S, Name));
		if (K.bHasLt && !(V < K.Lt)) { return false; }
		if (K.bHasGte && !(V >= K.Gte)) { return false; }
		return true;
	}
	case ETNWKConditionOp::Protagonist:
		return Protagonist(C, S) == K.Subject;
	case ETNWKConditionOp::Date:
		if (K.DateFrom != FStoryDay::None && S.Date < K.DateFrom) { return false; }
		if (K.DateBefore != FStoryDay::None && !(S.Date < K.DateBefore)) { return false; }
		return true;
	default:
		return false;
	}
}

void FStoryRules::CheckCondition(const FStoryContent& C, const FTNWKConditionTree& Tree, TArray<FString>& OutErrors)
{
	// content.js:checkCondition, over every node of the flat tree.
	static const FName Player(TEXT("player"));
	auto IsKnower = [&C](FName K) { return K == Player || C.FindPerson(K) != nullptr || C.Groups.Contains(K); };
	auto Literal = [](const FStoryCoreValue& V) { return V.Type == EStoryCoreValueType::String ? FString::Printf(TEXT("\"%s\""), *V.String) : V.ToJsString(); };
	for (const FTNWKConditionNode& K : Tree.Nodes)
	{
		switch (K.Op)
		{
		case ETNWKConditionOp::Knows:
			if (!IsKnower(K.Subject)) { OutErrors.Add(FString::Printf(TEXT("unknown knower '%s'"), *K.Subject.ToString())); }
			if (!C.FindFact(K.Object)) { OutErrors.Add(FString::Printf(TEXT("unknown fact '%s'"), *K.Object.ToString())); }
			break;
		case ETNWKConditionOp::Fact:
			if (!C.FindFact(K.Subject)) { OutErrors.Add(FString::Printf(TEXT("unknown fact '%s'"), *K.Subject.ToString())); }
			break;
		case ETNWKConditionOp::Flag:
		{
			const FStoryFlagDef* Def = C.FindFlag(K.Subject);
			if (!Def)
			{
				OutErrors.Add(FString::Printf(TEXT("unknown flag '%s'"), *K.Subject.ToString()));
				break;
			}
			for (const FStoryCoreValue& V : K.Operands)
			{
				if (!Def->Options.ContainsByPredicate([&V](const FStoryCoreValue& O) { return O.StrictEquals(V); }))
				{
					OutErrors.Add(FString::Printf(TEXT("flag '%s' can never be %s"), *K.Subject.ToString(), *Literal(V)));
				}
			}
			break;
		}
		case ETNWKConditionOp::Mission:
			if (!C.FindMission(K.Subject)) { OutErrors.Add(FString::Printf(TEXT("unknown mission '%s'"), *K.Subject.ToString())); }
			break;
		case ETNWKConditionOp::Band:
		{
			const bool bTrust = K.Subject == FStoryContent::TrustTrack;
			if (!bTrust && K.Subject != FStoryContent::FundTrack && !C.FindTrack(K.Subject))
			{
				OutErrors.Add(FString::Printf(TEXT("unknown track '%s'"), *K.Subject.ToString()));
			}
			if (bTrust && !C.TrustPeople().Contains(K.Object))
			{
				OutErrors.Add(FString::Printf(TEXT("trust needs a tracked person, got '%s'"), *K.Object.ToString()));
			}
			if (!bTrust && !K.Object.IsNone())
			{
				OutErrors.Add(TEXT("only trust is per person"));
			}
			break;
		}
		case ETNWKConditionOp::Value:
		{
			EStoryValueName Unused = EStoryValueName::Count;
			if (!FStoryContent::ParseValueName(K.Subject, Unused)) { OutErrors.Add(FString::Printf(TEXT("unknown value '%s'"), *K.Subject.ToString())); }
			break;
		}
		case ETNWKConditionOp::Protagonist:
			if (K.Subject != FName(TEXT("amos")) && K.Subject != FName(TEXT("nell")))
			{
				OutErrors.Add(FString::Printf(TEXT("protagonist is amos or nell, got '%s'"), *K.Subject.ToString()));
			}
			break;
		default:
			break;
		}
	}
	FString Problem;
	if (!Tree.IsWellFormed(&Problem))
	{
		OutErrors.Add(Problem);
	}
}

FStoryCoreValue FStoryRules::EvalFreeze(const FStoryContent& C, const FStoryProjection& S, const FStoryFreezeDef& F)
{
	// rules.js:evalFreeze: frozen outcomes read the tracks once, at an authored point.
	int32 Total = 0;
	for (const FStoryFreezeTerm& T : F.Score)
	{
		switch (T.Kind)
		{
		case EStoryFreezeTermKind::Const:
			Total += T.Const;
			break;
		case EStoryFreezeTermKind::Band:
			Total += T.BandPoints[static_cast<int32>(Band(C, S, T.Track, T.Person))];
			break;
		case EStoryFreezeTermKind::Flag:
			if (const FStoryCoreValue* V = S.Flags.Find(T.Flag))
			{
				if (const int32* Points = T.FlagPoints.Find(V->ToJsString()))
				{
					Total += *Points;
				}
			}
			break;
		case EStoryFreezeTermKind::ConductInMission:
		{
			bool bHit = false;
			for (const FStoryConductItem& I : S.Conduct)
			{
				if (I.Record.Mission == T.Mission && T.Classes.Contains(I.Record.VictimClass) && I.Assess.Severity >= T.MinSeverity)
				{
					bHit = true;
					break;
				}
			}
			if (bHit) { Total += T.Points; }
			break;
		}
		default:
			break;
		}
	}
	for (const FStoryFreezeThreshold& Th : F.Thresholds)
	{
		if (!Th.bHasMin || Total >= Th.Min)
		{
			return Th.Value;
		}
	}
	return F.Thresholds.Num() > 0 ? F.Thresholds.Last().Value : FStoryCoreValue();
}

// ---- conduct ----

FName FStoryRules::Classify(const FStoryContent& C, FName VictimId, FName VictimClass)
{
	// conduct.js:classify
	static const FName NoProtection(TEXT("none"));
	if (!VictimId.IsNone())
	{
		if (const FStoryPerson* P = C.FindPerson(VictimId))
		{
			if (P->Protection != NoProtection)
			{
				return P->Protection;
			}
		}
	}
	return VictimClass;
}

FStoryConductAssessment FStoryRules::Assess(const FStoryContent& C, const FStoryConductRecord& Act)
{
	// conduct.js:assess. One rulebook for every act; Act.Mission is never read here.
	const FStoryConductRules& K = C.Conduct;
	const FName Cls = Act.VictimClass;
	FStoryConductAssessment Out;
	if (K.ProtectedClasses.Contains(Cls))
	{
		Out.bProtected = true;
		return Out;
	}
	const TMap<FName, int32>* Row = K.Severity.Find(Act.Act);
	const int32* Sev = Row ? Row->Find(Cls) : nullptr;
	if (!Sev)
	{
		Out.bUnknown = true;
		return Out;
	}
	const int32 Severity = *Sev;
	Out.Severity = Severity;

	const FStoryZone* Zone = C.FindZone(Act.Zone);
	Out.bWarrant = Severity >= K.WarrantMinSeverity
		&& K.WarrantIdentified.Contains(Act.Identified)
		&& (!K.bWarrantRequiresWitness || Act.Witnesses.Num() > 0)
		&& Zone != nullptr && K.WarrantJurisdictions.Contains(Zone->Jurisdiction)
		&& !K.WarrantExcludeClasses.Contains(Cls);
	if (K.HarmClasses.Contains(Cls))
	{
		const int32* H = K.HarmValue.Find(Act.Act);
		Out.Harm = H ? *H : 0;
	}

	const TArray<FName>& TrustPeople = C.TrustPeople();
	auto Exempt = [&K, Cls](FName P)
	{
		const TArray<FName>* Classes = K.WitnessTrustExempt.Find(P);
		return Classes && Classes->Contains(Cls);
	};
	auto SetTrust = [&Out](FName P, int32 V)
	{
		for (TPair<FName, int32>& T : Out.Trust)
		{
			if (T.Key == P) { T.Value = V; return; }
		}
		Out.Trust.Emplace(P, V);
	};
	if (Severity >= K.WitnessTrustFromSeverity)
	{
		for (const FName W : Act.Witnesses)
		{
			if (TrustPeople.Contains(W) && !Exempt(W))
			{
				SetTrust(W, -(Severity - K.WitnessTrustOffset));
			}
		}
	}
	if (Severity >= K.GossipMinSeverity && K.GossipIdentified.Contains(Act.Identified))
	{
		for (const FName P : TrustPeople)
		{
			const bool bAlready = Out.Trust.ContainsByPredicate([P](const TPair<FName, int32>& T) { return T.Key == P; });
			if (!bAlready && !Exempt(P))
			{
				SetTrust(P, K.GossipAmount);
			}
		}
	}
	Out.bNeedsAck = Severity >= K.AckThreshold;
	return Out;
}

bool FStoryRules::Acknowledged(const FStoryContent& C, const FStoryProjection& S, const FStoryConductItem& Item)
{
	// rules.js:acknowledged
	if (S.Acks.Contains(Item.Record.Id))
	{
		return true;
	}
	if (!Item.Record.Mission.IsNone() && S.IsComplete(Item.Record.Mission))
	{
		const FStoryMissionDef* M = C.FindMission(Item.Record.Mission);
		if (M && M->AcknowledgesOwnConductMaxSeverity != INDEX_NONE && Item.Assess.Severity <= M->AcknowledgesOwnConductMaxSeverity)
		{
			return true;
		}
	}
	return false;
}

TArray<int32> FStoryRules::PendingAcks(const FStoryContent& C, const FStoryProjection& S)
{
	// rules.js:pendingAcks: worst first, then oldest first.
	TArray<int32> Out;
	for (int32 I = 0; I < S.Conduct.Num(); ++I)
	{
		const FStoryConductItem& Item = S.Conduct[I];
		if (Item.Assess.bNeedsAck && !Acknowledged(C, S, Item))
		{
			Out.Add(I);
		}
	}
	Algo::StableSort(Out, [&S](int32 A, int32 B)
	{
		const FStoryConductItem& X = S.Conduct[A];
		const FStoryConductItem& Y = S.Conduct[B];
		if (X.Assess.Severity != Y.Assess.Severity)
		{
			return X.Assess.Severity > Y.Assess.Severity;
		}
		return X.Seq < Y.Seq;
	});
	return Out;
}
