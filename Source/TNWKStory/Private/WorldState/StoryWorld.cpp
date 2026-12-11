// The Names We Keep: unofficial fan concept. World-state core (US-NAR-02).
// Port of world-state/src/world.js. Error messages are Node's, word for word.

#include "WorldState/StoryWorld.h"

#include "WorldState/StoryRules.h"

#include "Algo/StableSort.h"

namespace StoryWorldPrivate
{
	static const FName NameMissionStart(TEXT("missionStart"));
	static const FName NameGameplay(TEXT("gameplay"));
	static const FName NameFreeze(TEXT("freeze"));
	static const FName NameNone(TEXT("none"));
	static const FName CauseFreeRoam(TEXT("freeRoam"));
	static const FName CauseMissionStart(TEXT("missionStart"));
	static const FName CauseJump(TEXT("jump"));

	/** JSON.stringify for a value, used in error messages. */
	static FString JsonLiteral(const FStoryCoreValue& V)
	{
		switch (V.Type)
		{
		case EStoryCoreValueType::String:
			return FString::Printf(TEXT("\"%s\""), *V.String);
		case EStoryCoreValueType::List:
		{
			TArray<FString> Parts;
			for (const FString& S : V.List)
			{
				Parts.Add(FString::Printf(TEXT("\"%s\""), *S));
			}
			return FString::Printf(TEXT("[%s]"), *FString::Join(Parts, TEXT(",")));
		}
		case EStoryCoreValueType::None:
			return TEXT("undefined");
		default:
			return V.ToJsString();
		}
	}

	static FString JoinNames(const TArray<FName>& Names, const TCHAR* Sep)
	{
		TArray<FString> Parts;
		for (const FName N : Names)
		{
			Parts.Add(N.ToString());
		}
		return FString::Join(Parts, Sep);
	}
}

FStoryWorld::FStoryWorld(TSharedRef<const FStoryContent> InContent, TArray<FStoryEvent> InJournal)
	: ContentRef(MoveTemp(InContent))
	, Events(MoveTemp(InJournal))
{
	FStoryProjector::Project(*ContentRef, Events, Current);
}

FStoryWorld FStoryWorld::NewGame(TSharedRef<const FStoryContent> InContent)
{
	FStoryWorld W(InContent);
	FStoryEvent E;
	E.Type = EStoryEventType::GameStarted;
	E.ContentVersion = InContent->Version;
	E.NewDate = InContent->Calendar.StartDate;
	W.Append(MoveTemp(E), InContent->Calendar.StartDate);
	return W;
}

// ---- reading ----

void FStoryWorld::StateAt(int32 Seq, FStoryProjection& Out) const
{
	FStoryProjector::Project(*ContentRef, Events, Out, Seq);
}

FName FStoryWorld::Chapter() const { return FStoryRules::ChapterForDate(*ContentRef, Current.Date); }
FName FStoryWorld::Season() const { return FStoryRules::SeasonForDate(*ContentRef, Current.Date); }
FName FStoryWorld::Protagonist() const { return FStoryRules::Protagonist(*ContentRef, Current); }

TArray<TPair<FName, FStoryCoreValue>> FStoryWorld::Facts() const
{
	TArray<TPair<FName, FStoryCoreValue>> Out;
	FStoryRules::Facts(*ContentRef, Current, Out);
	return Out;
}

bool FStoryWorld::HasFact(FName FactId) const { return FStoryRules::HasFact(*ContentRef, Current, FactId); }
FStoryCoreValue FStoryWorld::Fact(FName FactId) const { return FStoryRules::FactValue(*ContentRef, Current, FactId); }
bool FStoryWorld::Knows(FName Knower, FName FactId) const { return FStoryRules::Knows(*ContentRef, Current, Knower, FactId); }

FStoryCoreValue FStoryWorld::Flag(FName FlagId) const
{
	const FStoryCoreValue* V = Current.Flags.Find(FlagId);
	return V ? *V : FStoryCoreValue();
}

EStoryMissionStatus FStoryWorld::Status(FName MissionId) const { return FStoryRules::MissionStatus(*ContentRef, Current, MissionId); }
EStoryCoreBand FStoryWorld::Band(FName Track, FName Person) const { return FStoryRules::Band(*ContentRef, Current, Track, Person); }
int32 FStoryWorld::Score(FName Track, FName Person) const { return FStoryRules::Score(*ContentRef, Current, Track, Person); }
int32 FStoryWorld::Value(EStoryValueName ValueName) const { return FStoryRules::Value(*ContentRef, Current, ValueName); }

bool FStoryWorld::Value(FName Name, int32& Out) const
{
	EStoryValueName Parsed = EStoryValueName::Count;
	if (!FStoryContent::ParseValueName(Name, Parsed))
	{
		return false;
	}
	Out = FStoryRules::Value(*ContentRef, Current, Parsed);
	return true;
}

bool FStoryWorld::Check(const FTNWKConditionTree& Condition) const { return FStoryRules::EvalCond(*ContentRef, Current, Condition); }

TArray<FName> FStoryWorld::PendingAcks() const
{
	TArray<FName> Out;
	for (const int32 I : FStoryRules::PendingAcks(*ContentRef, Current))
	{
		Out.Add(Current.Conduct[I].Record.Id);
	}
	return Out;
}

const FStoryVariantDef* FStoryWorld::Resolve(FName ObjectId) const
{
	// world.js:resolve. A nextEntry object reads the state as of the last arrival in its zone. Each zone keeps
	// one frozen view at that arrival, so resolving every object is one pass (D-WS-04).
	const FStoryObjectDef* O = ContentRef->FindObject(ObjectId);
	if (!O)
	{
		return nullptr;
	}
	const FStoryProjection* View = &Current;
	if (O->bRevealNextEntry)
	{
		const int32* Arrived = Current.ZoneSeq.Find(O->Zone);
		const int32 Seq = Arrived ? *Arrived : 0;
		FZoneView& ZV = ZoneViews.FindOrAdd(O->Zone);
		if (!ZV.View.IsValid() || ZV.Seq != Seq)
		{
			ZV.Seq = Seq;
			ZV.View = MakeShared<FStoryProjection>();
			StateAt(Seq, *ZV.View);
		}
		View = ZV.View.Get();
	}
	for (const FStoryVariantDef& V : O->Variants)
	{
		if (V.When.IsAlways() || FStoryRules::EvalCond(*ContentRef, *View, V.When))
		{
			return &V;
		}
	}
	return nullptr;
}

// ---- calendar and availability ----

int32 FStoryWorld::Ceiling(FName Exclude) const { return FStoryRules::Ceiling(*ContentRef, Current, Exclude); }

TArray<FString> FStoryWorld::WhyNotStart(FName MissionId) const
{
	// world.js:whyNotStart
	using namespace StoryWorldPrivate;
	const FStoryContent& C = *ContentRef;
	const FStoryProjection& S = Current;
	const FStoryMissionDef* M = C.FindMission(MissionId);
	if (!M)
	{
		return { FString::Printf(TEXT("unknown mission '%s'"), *MissionId.ToString()) };
	}
	TArray<FString> Why;
	const EStoryMissionStatus St = FStoryRules::MissionStatus(C, S, MissionId);
	if (St == EStoryMissionStatus::Complete) { Why.Add(TEXT("already complete")); }
	if (St == EStoryMissionStatus::Expired) { Why.Add(TEXT("expired")); }
	if (!S.Active.IsNone()) { Why.Add(FString::Printf(TEXT("%s is still running"), *S.Active.ToString())); }
	TArray<FName> Missing;
	for (const FName P : M->Prerequisites)
	{
		if (!S.IsComplete(P)) { Missing.Add(P); }
	}
	if (Missing.Num() > 0) { Why.Add(FString::Printf(TEXT("needs %s first"), *JoinNames(Missing, TEXT(", ")))); }
	if (!M->bRequired && S.FreeRoam == EStoryFreeRoam::Closed) { Why.Add(TEXT("free roam is closed")); }
	const int32 Start = FStoryDay::Later(S.Date, M->WindowEarliest);
	if (Start > M->WindowLatest)
	{
		Why.Add(FString::Printf(TEXT("its window closed on %s"), *FStoryDay::Format(M->WindowLatest)));
	}
	const int32 Ceil = FStoryRules::Ceiling(C, S, MissionId);
	if (Start > Ceil)
	{
		Why.Add(FString::Printf(TEXT("starting on %s would pass %s, the last day for an unfinished required mission"),
			*FStoryDay::Format(Start), *FStoryDay::Format(Ceil)));
	}
	return Why;
}

TArray<FName> FStoryWorld::Available() const
{
	TArray<FName> Out;
	for (const FStoryMissionDef& M : ContentRef->Missions)
	{
		if (WhyNotStart(M.Id).Num() == 0)
		{
			Out.Add(M.Id);
		}
	}
	return Out;
}

TArray<const FStoryArcDef*> FStoryWorld::ExpiringArcs(FName BeforeMission) const
{
	// world.js:expiringArcs: feeds the continuous-sequence warning before C5_04.
	TArray<const FStoryArcDef*> Out;
	for (const FStoryArcDef& A : ContentRef->Arcs)
	{
		if (A.ExpiresBefore != BeforeMission || Current.ArcsExpired.Contains(A.Id))
		{
			continue;
		}
		bool bAllDone = true;
		for (const FName Id : A.Missions)
		{
			bAllDone &= Current.IsComplete(Id);
		}
		if (!bAllDone)
		{
			Out.Add(&A);
		}
	}
	return Out;
}

FStoryCallResult FStoryWorld::AdvanceDays(int32 Days)
{
	// world.js:advanceDays. The date stops at the ceiling; the day and night cycle can carry on.
	using namespace StoryWorldPrivate;
	if (!Current.Active.IsNone())
	{
		return FStoryCallResult::Fail(FString::Printf(TEXT("%s is running; mission time is authored"), *Current.Active.ToString()));
	}
	if (Current.FreeRoam == EStoryFreeRoam::Closed)
	{
		return FStoryCallResult::Fail(TEXT("free roam is closed"));
	}
	const int32 Target = FStoryDay::Earlier(Current.Date + Days, Ceiling());
	if (Target > Current.Date)
	{
		FStoryEvent E;
		E.Type = EStoryEventType::DateSet;
		E.NewDate = Target;
		E.Cause = CauseFreeRoam;
		Append(MoveTemp(E), Target);
	}
	FStoryCallResult R;
	R.Date = Current.Date;
	return R;
}

// ---- missions ----

FStoryCallResult FStoryWorld::StartMission(FName MissionId)
{
	// world.js:startMission
	using namespace StoryWorldPrivate;
	const TArray<FString> Why = WhyNotStart(MissionId);
	if (Why.Num() > 0)
	{
		return FStoryCallResult::Fail(FString::Printf(TEXT("Cannot start %s: %s"), *MissionId.ToString(), *FString::Join(Why, TEXT("; "))));
	}
	const FStoryContent& C = *ContentRef;
	const FStoryMissionDef& M = *C.FindMission(MissionId);
	const int32 Start = FStoryDay::Later(Current.Date, M.WindowEarliest);
	if (Start != Current.Date)
	{
		FStoryEvent E;
		E.Type = EStoryEventType::DateSet;
		E.NewDate = Start;
		E.Cause = CauseMissionStart;
		Append(MoveTemp(E), Start);
	}
	for (const FStoryArcDef* A : ExpiringArcs(MissionId))
	{
		FStoryEvent E;
		E.Type = EStoryEventType::ArcExpired;
		E.Arc = A->Id;
		Append(MoveTemp(E));
	}
	FStoryCallResult R;
	if (M.bRequired)
	{
		R.Reactions = Trigger(NameMissionStart);
	}
	{
		FStoryEvent E;
		E.Type = EStoryEventType::MissionStarted;
		E.Mission = MissionId;
		Append(MoveTemp(E));
	}
	for (const FStoryPromiseDef& P : C.Calendar.Promises)
	{
		if (P.EvaluatedAt == MissionId)
		{
			SetFlag(EStoryEventType::FlagFrozen, P.Flag, FStoryCoreValue::MakeString(Start <= P.DueDate ? P.OnTime : P.Late), P.Id);
		}
	}
	ApplyEffects(M, EStoryEffectTrigger::Start);
	Freeze(MissionId, false);
	{
		FStoryEvent E;
		E.Type = EStoryEventType::StageReached;
		E.Mission = MissionId;
		E.Stage = NameMissionStart;
		E.bCheckpoint = true;
		Append(MoveTemp(E));
	}
	R.Date = Start;
	return R;
}

FStoryCallResult FStoryWorld::ReachStage(FName Stage)
{
	if (Current.Active.IsNone())
	{
		return FStoryCallResult::Fail(TEXT("no mission is running"));
	}
	const FStoryMissionDef& M = *ContentRef->FindMission(Current.Active);
	const FStoryStage* St = M.Stages.FindByPredicate([Stage](const FStoryStage& X) { return X.Id == Stage; });
	if (!St)
	{
		return FStoryCallResult::Fail(FString::Printf(TEXT("%s has no stage '%s'"), *M.Id.ToString(), *Stage.ToString()));
	}
	FStoryEvent E;
	E.Type = EStoryEventType::StageReached;
	E.Mission = M.Id;
	E.Stage = Stage;
	E.bCheckpoint = St->bCheckpoint;
	Append(MoveTemp(E));
	return FStoryCallResult();
}

FStoryCallResult FStoryWorld::Choose(FName FlagId, const FStoryCoreValue& Choice)
{
	// world.js:choose. Choices are irreversible and belong to their mission.
	using namespace StoryWorldPrivate;
	const FStoryFlagDef* Def = ContentRef->FindFlag(FlagId);
	const FString FlagText = FlagId.ToString();
	if (!Def || (Def->Kind != EStoryFlagKind::Choice && Def->Kind != EStoryFlagKind::Approach))
	{
		return FStoryCallResult::Fail(FString::Printf(TEXT("'%s' is not a player choice"), *FlagText));
	}
	if (Current.Active != Def->Source)
	{
		return FStoryCallResult::Fail(FString::Printf(TEXT("'%s' belongs to %s, which is not running"), *FlagText, *Def->Source.ToString()));
	}
	if (Current.Flags.Contains(FlagId))
	{
		return FStoryCallResult::Fail(FString::Printf(TEXT("'%s' is irreversible and was already chosen"), *FlagText));
	}
	if (Def->bMulti)
	{
		if (!Choice.IsList())
		{
			return FStoryCallResult::Fail(FString::Printf(TEXT("'%s' takes a list of distinct options"), *FlagText));
		}
		TSet<FString> Seen;
		for (const FString& V : Choice.List)
		{
			bool bDup = false;
			Seen.Add(V, &bDup);
			if (bDup)
			{
				return FStoryCallResult::Fail(FString::Printf(TEXT("'%s' takes a list of distinct options"), *FlagText));
			}
		}
		for (const FString& V : Choice.List)
		{
			const FStoryCoreValue Item = FStoryCoreValue::MakeString(V);
			if (!Def->Options.ContainsByPredicate([&Item](const FStoryCoreValue& O) { return O.StrictEquals(Item); }))
			{
				return FStoryCallResult::Fail(FString::Printf(TEXT("'%s' is not an option for '%s'"), *V, *FlagText));
			}
		}
		// max = maxFromFlag ? flags.get(maxFromFlag) : options.length; a missing or non-number max never limits (JS comparison).
		const FStoryCoreValue* Max = Def->MaxFromFlag.IsNone() ? nullptr : Current.Flags.Find(Def->MaxFromFlag);
		const bool bHasMax = Def->MaxFromFlag.IsNone() || (Max && Max->Type == EStoryCoreValueType::Number);
		const double MaxCount = Def->MaxFromFlag.IsNone() ? static_cast<double>(Def->Options.Num()) : (bHasMax ? Max->Number : 0.0);
		if (bHasMax && static_cast<double>(Choice.List.Num()) > MaxCount)
		{
			const FString MaxText = Def->MaxFromFlag.IsNone() ? FString::FromInt(Def->Options.Num()) : Max->ToJsString();
			return FStoryCallResult::Fail(FString::Printf(TEXT("'%s' allows %s here"), *FlagText, *MaxText));
		}
	}
	else if (!Def->Options.ContainsByPredicate([&Choice](const FStoryCoreValue& O) { return O.StrictEquals(Choice); }))
	{
		return FStoryCallResult::Fail(FString::Printf(TEXT("%s is not an option for '%s'"), *JsonLiteral(Choice), *FlagText));
	}
	SetFlag(EStoryEventType::ChoiceMade, FlagId, Choice, NAME_None);
	return FStoryCallResult();
}

FStoryCallResult FStoryWorld::ChooseApproach(FName Approach)
{
	if (Current.Active.IsNone())
	{
		return FStoryCallResult::Fail(TEXT("no mission is running"));
	}
	const FName FlagId(*(Current.Active.ToString().ToLower() + TEXT(".approach")));
	return Choose(FlagId, FStoryCoreValue::MakeString(Approach.ToString()));
}

FStoryCallResult FStoryWorld::CompleteMission()
{
	// world.js:completeMission. A mission cannot complete with an allocation left unmade.
	using namespace StoryWorldPrivate;
	if (Current.Active.IsNone())
	{
		return FStoryCallResult::Fail(TEXT("no mission is running"));
	}
	const FStoryMissionDef& M = *ContentRef->FindMission(Current.Active);
	TArray<FName> Missing;
	for (const FStoryChoiceDef& Ch : M.Choices)
	{
		if (!Current.Flags.Contains(Ch.Id))
		{
			Missing.Add(Ch.Id);
		}
	}
	if (Missing.Num() > 0)
	{
		return FStoryCallResult::Fail(FString::Printf(TEXT("%s cannot complete before %s"), *M.Id.ToString(), *JoinNames(Missing, TEXT(", "))));
	}
	ApplyEffects(M, EStoryEffectTrigger::Complete);
	Freeze(M.Id, true);
	{
		FStoryEvent E;
		E.Type = EStoryEventType::MissionCompleted;
		E.Mission = M.Id;
		Append(MoveTemp(E));
	}
	if (M.AdvanceOnComplete != FStoryDay::None)
	{
		FStoryEvent E;
		E.Type = EStoryEventType::DateSet;
		E.NewDate = M.AdvanceOnComplete;
		E.Cause = CauseJump;
		Append(MoveTemp(E), M.AdvanceOnComplete);
	}
	FStoryCallResult R;
	R.Mission = M.Id;
	return R;
}

FStoryCallResult FStoryWorld::FailMission(const FString& Reason)
{
	// world.js:failMission: restart from the latest checkpoint; everything after it never happened.
	if (Current.Active.IsNone() || !Current.Checkpoint.IsSet())
	{
		return FStoryCallResult::Fail(TEXT("no mission checkpoint to restart from"));
	}
	const FStoryCheckpoint Cp = Current.Checkpoint.GetValue();
	TruncateTo(Cp.JournalLength);
	FStoryCallResult R;
	R.Mission = Cp.Mission;
	R.RestartStage = Cp.Stage;
	R.Reason = Reason;
	return R;
}

FStoryCallResult FStoryWorld::AbandonMission()
{
	// world.js:abandonMission. Companion missions only; the mission is offered again while its window and arc allow.
	if (Current.Active.IsNone())
	{
		return FStoryCallResult::Fail(TEXT("no mission is running"));
	}
	const FStoryMissionDef& M = *ContentRef->FindMission(Current.Active);
	if (M.bRequired)
	{
		return FStoryCallResult::Fail(FString::Printf(TEXT("%s is required and cannot be abandoned"), *M.Id.ToString()));
	}
	int32 At = INDEX_NONE;
	for (int32 I = Events.Num() - 1; I >= 0; --I)
	{
		if (Events[I].Type == EStoryEventType::MissionStarted && Events[I].Mission == M.Id)
		{
			At = I;
			break;
		}
	}
	if (At == INDEX_NONE)
	{
		return FStoryCallResult::Fail(FString::Printf(TEXT("no start recorded for %s"), *M.Id.ToString()));
	}
	const FName Abandoned = M.Id;
	TruncateTo(At);
	FStoryCallResult R;
	R.Mission = Abandoned;
	return R;
}

// ---- ledgers ----

FStoryCallResult FStoryWorld::AddLedger(const FStoryLedgerSpec& Entry, FName Source)
{
	// world.js:addLedger
	using namespace StoryWorldPrivate;
	const FStoryTrackDef* T = ContentRef->FindTrack(Entry.Track);
	if (!T)
	{
		return FStoryCallResult::Fail(FString::Printf(TEXT("unknown track '%s'"), *Entry.Track.ToString()));
	}
	if (!T->AcceptedKinds.Contains(Entry.Kind))
	{
		return FStoryCallResult::Fail(FString::Printf(TEXT("'%s' does not count toward %s"), *Entry.Kind.ToString(), *Entry.Track.ToString()));
	}
	if (T->bPersonScope && !T->People.Contains(Entry.Person))
	{
		return FStoryCallResult::Fail(FString::Printf(TEXT("%s needs a tracked person"), *Entry.Track.ToString()));
	}
	if (T->bHarmRequired && !FStoryRules::FindActiveHarm(*ContentRef, Current, Entry.Harm))
	{
		return FStoryCallResult::Fail(FString::Printf(TEXT("restitution must repay an active harm; '%s' is not one"), *Entry.Harm.ToString()));
	}
	FStoryEvent E;
	E.Type = EStoryEventType::LedgerEntry;
	E.Ledger = Entry;
	E.Source = Source.IsNone() ? NameGameplay : Source;
	Append(MoveTemp(E));
	return FStoryCallResult();
}

FStoryCallResult FStoryWorld::AddFund(const FStoryFundSpec& Entry, FName Source)
{
	using namespace StoryWorldPrivate;
	if (!ContentRef->Fund.Kinds.Contains(Entry.Kind))
	{
		return FStoryCallResult::Fail(FString::Printf(TEXT("unknown fund kind '%s'"), *Entry.Kind.ToString()));
	}
	FStoryEvent E;
	E.Type = EStoryEventType::FundEntry;
	E.Fund = Entry;
	E.Source = Source.IsNone() ? NameGameplay : Source;
	Append(MoveTemp(E));
	return FStoryCallResult();
}

// ---- conduct and arrival ----

FStoryCallResult FStoryWorld::RecordConduct(const FStoryConductInput& Input)
{
	// world.js:recordConduct: the same call from a mission or from free roam.
	using namespace StoryWorldPrivate;
	const FStoryContent& C = *ContentRef;
	const FName Cls = FStoryRules::Classify(C, Input.VictimId, Input.VictimClass);
	if (!C.Conduct.Acts.Contains(Input.Act))
	{
		return FStoryCallResult::Fail(FString::Printf(TEXT("unknown act '%s'"), *Input.Act.ToString()));
	}
	const bool bProtected = C.Conduct.ProtectedClasses.Contains(Cls);
	if (!bProtected && !C.Conduct.VictimClasses.Contains(Cls))
	{
		return FStoryCallResult::Fail(FString::Printf(TEXT("unknown victim class '%s'"), Cls.IsNone() ? TEXT("undefined") : *Cls.ToString()));
	}
	if (bProtected)
	{
		// Attacks on protected people fail and restart; nothing is recorded.
		FStoryCallResult R;
		R.bConductFail = true;
		R.Restart = Current.Active.IsNone() ? C.Conduct.RestartFreeRoam : C.Conduct.RestartInMission;
		return R;
	}
	FStoryConductRecord Record;
	Record.Id = FName(*FString::Printf(TEXT("cd%d"), Events.Num() + 1));
	Record.Act = Input.Act;
	Record.VictimId = Input.VictimId;
	Record.VictimClass = Cls;
	Record.Zone = Input.Zone;
	Record.Witnesses = Input.Witnesses;
	Record.Identified = Input.Identified.IsNone() ? NameNone : Input.Identified;
	Record.Mission = Current.Active;

	FStoryCallResult R;
	R.ConductId = Record.Id;
	R.Assess = FStoryRules::Assess(C, Record);
	FStoryEvent E;
	E.Type = EStoryEventType::ConductRecorded;
	E.Conduct = MoveTemp(Record);
	Append(MoveTemp(E));
	return R;
}

FStoryCallResult FStoryWorld::EnterZone(FName Zone)
{
	// world.js:enterZone: reveals pending variants and plays owed reactions.
	if (!ContentRef->FindZone(Zone))
	{
		return FStoryCallResult::Fail(FString::Printf(TEXT("unknown zone '%s'"), *Zone.ToString()));
	}
	FStoryEvent E;
	E.Type = EStoryEventType::ZoneEntered;
	E.Zone = Zone;
	Append(MoveTemp(E));
	FStoryCallResult R;
	R.Reactions = Trigger(FName(*FString::Printf(TEXT("zone:%s"), *Zone.ToString())));
	return R;
}

// ---- internals ----

TArray<FName> FStoryWorld::Trigger(FName Name)
{
	// world.js:_trigger: one authored scene per arrival, then the fallback covers the rest.
	const FStoryContent& C = *ContentRef;
	TArray<FName> Pending;
	TMap<FName, int32> PendingIndex; // conduct id to index in Current.Conduct
	for (const int32 I : FStoryRules::PendingAcks(C, Current))
	{
		Pending.Add(Current.Conduct[I].Record.Id);
		PendingIndex.Add(Current.Conduct[I].Record.Id, I);
	}
	TArray<FName> Played;
	if (Pending.Num() == 0)
	{
		return Played;
	}
	auto ItemOf = [this, &PendingIndex](FName Id) -> const FStoryConductItem& { return Current.Conduct[PendingIndex.FindChecked(Id)]; };

	TArray<const FStoryReactionDef*> Scenes;
	for (const FStoryReactionDef& R : C.Reactions)
	{
		if (R.Trigger == Name && !R.bFallback)
		{
			Scenes.Add(&R);
		}
	}
	Algo::StableSort(Scenes, [](const FStoryReactionDef* A, const FStoryReactionDef* B) { return A->Priority > B->Priority; });
	for (const FStoryReactionDef* R : Scenes)
	{
		TArray<FName> Hits;
		for (const FName Id : Pending)
		{
			const FStoryConductItem& I = ItemOf(Id);
			if (I.Assess.Severity >= R->MinSeverity
				&& (R->WitnessedBy.IsNone() || I.Record.Witnesses.Contains(R->WitnessedBy))
				&& (R->When.IsAlways() || FStoryRules::EvalCond(C, Current, R->When)))
			{
				Hits.Add(Id);
			}
		}
		if (Hits.Num() == 0)
		{
			continue;
		}
		TArray<FName> Items;
		if (R->bConsumesAll) { Items = Hits; } else { Items.Add(Hits[0]); }
		FStoryEvent E;
		E.Type = EStoryEventType::Acknowledged;
		E.Reaction = R->Id;
		E.Items = Items;
		Append(MoveTemp(E));
		Played.Add(R->Id);
		Pending.RemoveAll([&Items](FName Id) { return Items.Contains(Id); });
		break;
	}
	const FStoryReactionDef* Fallback = C.Reactions.FindByPredicate([Name](const FStoryReactionDef& R) { return R.Trigger == Name && R.bFallback; });
	if (Fallback)
	{
		TArray<FName> Rest;
		for (const FName Id : Pending)
		{
			if (ItemOf(Id).Assess.Severity >= Fallback->MinSeverity)
			{
				Rest.Add(Id);
			}
		}
		if (Rest.Num() > 0)
		{
			FStoryEvent E;
			E.Type = EStoryEventType::Acknowledged;
			E.Reaction = Fallback->Id;
			E.Items = Rest;
			Append(MoveTemp(E));
			Played.Add(Fallback->Id);
		}
	}
	return Played;
}

void FStoryWorld::SetFlag(EStoryEventType Type, FName FlagId, const FStoryCoreValue& NewValue, FName By)
{
	// world.js:_setFlag, then any effect waiting for this flag value.
	{
		FStoryEvent E;
		E.Type = Type;
		E.Flag = FlagId;
		E.Value = NewValue;
		E.By = By;
		Append(MoveTemp(E));
	}
	if (const TArray<int32>* MissionIndices = ContentRef->MissionsWithFlagEffects(FlagId))
	{
		for (const int32 MI : *MissionIndices)
		{
			const FStoryMissionDef& M = ContentRef->Missions[MI];
			for (const FStoryEffect& Effect : M.Effects)
			{
				if (Effect.On == EStoryEffectTrigger::Flag && Effect.Flag == FlagId && NewValue.EqualsOrContains(Effect.Eq))
				{
					Emit(M.Id, Effect);
				}
			}
		}
	}
}

void FStoryWorld::ApplyEffects(const FStoryMissionDef& Mission, EStoryEffectTrigger On)
{
	for (const FStoryEffect& Effect : Mission.Effects)
	{
		if (Effect.On == On)
		{
			Emit(Mission.Id, Effect);
		}
	}
}

void FStoryWorld::Emit(FName Source, const FStoryEffect& Effect)
{
	for (const FStoryLedgerSpec& L : Effect.Ledger)
	{
		FStoryEvent E;
		E.Type = EStoryEventType::LedgerEntry;
		E.Ledger = L;
		E.Source = Source;
		Append(MoveTemp(E));
	}
	for (const FStoryFundSpec& F : Effect.Fund)
	{
		FStoryEvent E;
		E.Type = EStoryEventType::FundEntry;
		E.Fund = F;
		E.Source = Source;
		Append(MoveTemp(E));
	}
}

void FStoryWorld::Freeze(FName MissionId, bool bOnComplete)
{
	for (const FStoryFreezeDef& F : ContentRef->Freezes)
	{
		if (F.AtMission == MissionId && F.bAtComplete == bOnComplete)
		{
			SetFlag(EStoryEventType::FlagFrozen, F.Flag, FStoryRules::EvalFreeze(*ContentRef, Current, F), StoryWorldPrivate::NameFreeze);
		}
	}
}

void FStoryWorld::Append(FStoryEvent&& Event, int32 EventDate)
{
	// world.js:_append. Only the 13 known types can be appended; there is no FactSet.
	check(Event.Type != EStoryEventType::Unknown);
	Event.Seq = Events.Num() + 1;
	Event.Version = FStoryEvent::CurrentVersion(Event.Type);
	Event.Date = EventDate != FStoryDay::None ? EventDate : Current.Date;
	const int32 Index = Events.Add(MoveTemp(Event));
	FStoryProjector::Apply(*ContentRef, Current, Events[Index]);
	++RevisionCounter;
}

void FStoryWorld::TruncateTo(int32 Length)
{
	// The one sanctioned truncation: checkpoint restart and abandoning a companion mission.
	Events.SetNum(FMath::Clamp(Length, 0, Events.Num()));
	FStoryProjector::Project(*ContentRef, Events, Current);
	ZoneViews.Reset();
	++RevisionCounter;
}
