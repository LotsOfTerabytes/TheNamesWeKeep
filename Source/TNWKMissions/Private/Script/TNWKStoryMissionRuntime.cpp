// The Names We Keep: unofficial fan concept. Mission scripting toolkit (US-GPL-01), mission runtime (US-NAR-04).

#include "Script/TNWKStoryMissionRuntime.h"

#include "Conduct/StoryConductService.h"
#include "WorldState/StoryContent.h"
#include "WorldState/StoryJournalState.h"
#include "WorldState/StoryRules.h"
#include "WorldState/StoryWorld.h"

namespace TNWKRuntimeCodes
{
	const FName UnknownMission(TEXT("UnknownMission"));
	const FName AlreadyComplete(TEXT("AlreadyComplete"));
	const FName Expired(TEXT("Expired"));
	const FName MissionRunning(TEXT("MissionRunning"));
	const FName NeedsPrerequisites(TEXT("NeedsPrerequisites"));
	const FName FreeRoamClosed(TEXT("FreeRoamClosed"));
	const FName WindowClosed(TEXT("WindowClosed"));
	const FName WouldPassCeiling(TEXT("WouldPassCeiling"));

	const FName NoMission(TEXT("NoMission"));
	const FName UnknownStage(TEXT("UnknownStage"));
	const FName NotAChoice(TEXT("NotAChoice"));
	const FName WrongMission(TEXT("WrongMission"));
	const FName AlreadyChosen(TEXT("AlreadyChosen"));
	const FName NotAnOption(TEXT("NotAnOption"));
	const FName TooMany(TEXT("TooMany"));
	const FName ChoiceMissing(TEXT("ChoiceMissing"));
	const FName BadReason(TEXT("BadReason"));
	const FName NoCheckpoint(TEXT("NoCheckpoint"));
	const FName CannotAbandon(TEXT("CannotAbandon"));
	const FName UnknownZone(TEXT("UnknownZone"));
	const FName BadEntry(TEXT("BadEntry"));
	const FName BadReport(TEXT("BadReport"));
}

namespace TNWKStoryMissionRuntimePrivate
{
	static FTNWKRuntimeResult ToResult(const FStoryCallResult& Call, FName CodeIfRefused)
	{
		return Call.bOk ? FTNWKRuntimeResult::Ok() : FTNWKRuntimeResult::Error(CodeIfRefused, Call.Error);
	}

	static FStoryCoreValue ToCoreValue(const FTNWKChoiceValue& Value)
	{
		switch (Value.Type)
		{
		case ETNWKChoiceValueType::Bool: return FStoryCoreValue::MakeBool(Value.bBool);
		case ETNWKChoiceValueType::List: return FStoryCoreValue::MakeList(Value.List);
		default: return FStoryCoreValue::MakeString(Value.String);
		}
	}
}

FTNWKStoryMissionRuntime::FTNWKStoryMissionRuntime(FStoryJournalState& InState, FStoryConductService* InConduct)
	: State(InState)
	, Conduct(InConduct)
{
}

FStoryCallResult FTNWKStoryMissionRuntime::Write(TFunctionRef<FStoryCallResult(FStoryWorld&)> Call)
{
	ensureMsgf(FTNWKMissionWriteScope::IsActive(), TEXT("Story write outside the mission director (D-WS-02)."));
	FStoryCallResult Result;
	State.Mutate([&Result, &Call](FStoryWorld& World) { Result = Call(World); });
	if (Conduct)
	{
		Conduct->SyncJournal();
	}
	return Result;
}

// ---- starting ----

TArray<FTNWKStartRefusal> FTNWKStoryMissionRuntime::ExplainStart(FName MissionId) const
{
	// The checks of FStoryWorld::WhyNotStart, in its order, so each line of its text gets the code it means.
	const FStoryWorld& World = State.World();
	const FStoryContent& Content = World.Content();
	const FStoryProjection& S = World.State();
	const TArray<FString> Lines = World.WhyNotStart(MissionId);
	TArray<FTNWKStartRefusal> Out;
	if (Lines.Num() == 0)
	{
		return Out;
	}
	auto Add = [&Out](FName Code) -> FTNWKStartRefusal&
	{
		FTNWKStartRefusal& Refusal = Out.AddDefaulted_GetRef();
		Refusal.Code = Code;
		return Refusal;
	};
	const FStoryMissionDef* Mission = Content.FindMission(MissionId);
	if (!Mission)
	{
		Add(TNWKRuntimeCodes::UnknownMission);
	}
	else
	{
		const EStoryMissionStatus Status = World.Status(MissionId);
		if (Status == EStoryMissionStatus::Complete) { Add(TNWKRuntimeCodes::AlreadyComplete); }
		if (Status == EStoryMissionStatus::Expired) { Add(TNWKRuntimeCodes::Expired); }
		if (!S.Active.IsNone()) { Add(TNWKRuntimeCodes::MissionRunning).Missions.Add(S.Active); }
		TArray<FName> Missing;
		for (const FName Prerequisite : Mission->Prerequisites)
		{
			if (!S.IsComplete(Prerequisite)) { Missing.Add(Prerequisite); }
		}
		if (Missing.Num() > 0) { Add(TNWKRuntimeCodes::NeedsPrerequisites).Missions = Missing; }
		if (!Mission->bRequired && S.FreeRoam == EStoryFreeRoam::Closed) { Add(TNWKRuntimeCodes::FreeRoamClosed); }
		const int32 Start = FStoryDay::Later(S.Date, Mission->WindowEarliest);
		if (Start > Mission->WindowLatest) { Add(TNWKRuntimeCodes::WindowClosed).Date = Mission->WindowLatest; }
		const int32 Ceiling = World.Ceiling(MissionId);
		if (Start > Ceiling) { Add(TNWKRuntimeCodes::WouldPassCeiling).Date = Ceiling; }
	}
	ensureMsgf(Out.Num() == Lines.Num(), TEXT("ExplainStart and WhyNotStart disagree about %s."), *MissionId.ToString());
	for (int32 I = 0; I < Out.Num() && I < Lines.Num(); ++I)
	{
		Out[I].Message = Lines[I];
	}
	return Out;
}

FTNWKRuntimeResult FTNWKStoryMissionRuntime::StartMission(FName MissionId)
{
	const TArray<FTNWKStartRefusal> Refusals = ExplainStart(MissionId);
	const FName Code = Refusals.Num() > 0 ? Refusals[0].Code : NAME_None;
	return TNWKStoryMissionRuntimePrivate::ToResult(Write([MissionId](FStoryWorld& World) { return World.StartMission(MissionId); }), Code);
}

// ---- inside a mission ----

FTNWKRuntimeResult FTNWKStoryMissionRuntime::ReachStage(FName StageId)
{
	const FName Code = State.World().State().Active.IsNone() ? TNWKRuntimeCodes::NoMission : TNWKRuntimeCodes::UnknownStage;
	return TNWKStoryMissionRuntimePrivate::ToResult(Write([StageId](FStoryWorld& World) { return World.ReachStage(StageId); }), Code);
}

FName FTNWKStoryMissionRuntime::ChoiceCode(FName Flag, const FTNWKChoiceValue& Value) const
{
	// Why FStoryWorld::Choose refused, in its order. Read after the refusal, which changed nothing.
	const FStoryProjection& S = State.World().State();
	const FStoryFlagDef* Def = State.World().Content().FindFlag(Flag);
	if (!Def || (Def->Kind != EStoryFlagKind::Choice && Def->Kind != EStoryFlagKind::Approach)) { return TNWKRuntimeCodes::NotAChoice; }
	if (S.Active != Def->Source) { return TNWKRuntimeCodes::WrongMission; }
	if (S.Flags.Contains(Flag)) { return TNWKRuntimeCodes::AlreadyChosen; }
	if (Def->bMulti && Value.Type == ETNWKChoiceValueType::List)
	{
		TSet<FString> Seen;
		bool bAllKnown = true;
		for (const FString& Item : Value.List)
		{
			const FStoryCoreValue Wanted = FStoryCoreValue::MakeString(Item);
			bAllKnown &= !Seen.Contains(Item) && Def->Options.ContainsByPredicate([&Wanted](const FStoryCoreValue& Option) { return Option.StrictEquals(Wanted); });
			Seen.Add(Item);
		}
		if (bAllKnown)
		{
			return TNWKRuntimeCodes::TooMany;
		}
	}
	return TNWKRuntimeCodes::NotAnOption;
}

FTNWKRuntimeResult FTNWKStoryMissionRuntime::Choose(FName Flag, const FTNWKChoiceValue& Value)
{
	const FStoryCallResult Call = Write([Flag, &Value](FStoryWorld& World)
	{
		return World.Choose(Flag, TNWKStoryMissionRuntimePrivate::ToCoreValue(Value));
	});
	return TNWKStoryMissionRuntimePrivate::ToResult(Call, Call.bOk ? NAME_None : ChoiceCode(Flag, Value));
}

FTNWKRuntimeResult FTNWKStoryMissionRuntime::ChooseApproach(FName ApproachId)
{
	const FStoryCallResult Call = Write([ApproachId](FStoryWorld& World) { return World.ChooseApproach(ApproachId); });
	FName Code;
	if (!Call.bOk)
	{
		const FName Active = State.World().State().Active;
		Code = Active.IsNone() ? TNWKRuntimeCodes::NoMission
			: ChoiceCode(FName(*TNWKMissionNames::ApproachFlag(Active)), FTNWKChoiceValue::MakeString(ApproachId.ToString()));
	}
	return TNWKStoryMissionRuntimePrivate::ToResult(Call, Code);
}

FTNWKRuntimeResult FTNWKStoryMissionRuntime::CompleteMission()
{
	const FName Code = State.World().State().Active.IsNone() ? TNWKRuntimeCodes::NoMission : TNWKRuntimeCodes::ChoiceMissing;
	return TNWKStoryMissionRuntimePrivate::ToResult(Write([](FStoryWorld& World) { return World.CompleteMission(); }), Code);
}

FTNWKRestartResult FTNWKStoryMissionRuntime::FailMission(FName Reason)
{
	FTNWKRestartResult Out;
	const FName Active = State.World().State().Active;
	const FStoryMissionDef* Mission = Active.IsNone() ? nullptr : State.World().Content().FindMission(Active);
	// An attack on a protected person restarts any mission: conduct.json's rule, not the record's.
	if (Mission && Reason != TNWKMissionNames::ProtectedHarmed && !Mission->FailureConditions.Contains(Reason))
	{
		Out.Result = FTNWKRuntimeResult::Error(TNWKRuntimeCodes::BadReason,
			FString::Printf(TEXT("'%s' is not a failure condition of %s"), *Reason.ToString(), *Active.ToString()));
		return Out;
	}
	return Truncate(Reason.ToString());
}

FTNWKRestartResult FTNWKStoryMissionRuntime::ReturnToCheckpoint()
{
	return Truncate(TEXT("resumed"));
}

FTNWKRestartResult FTNWKStoryMissionRuntime::Truncate(const FString& Why)
{
	FTNWKRestartResult Out;
	const FName Active = State.World().State().Active;
	const FStoryCallResult Call = Write([&Why](FStoryWorld& World) { return World.FailMission(Why); });
	Out.Result = TNWKStoryMissionRuntimePrivate::ToResult(Call, Active.IsNone() ? TNWKRuntimeCodes::NoMission : TNWKRuntimeCodes::NoCheckpoint);
	Out.Mission = Call.Mission;
	Out.RestartStage = Call.RestartStage;
	if (Call.bOk)
	{
		OnStateReplaced.Broadcast(Out.Mission, Out.RestartStage);
	}
	return Out;
}

FTNWKRuntimeResult FTNWKStoryMissionRuntime::AbandonMission()
{
	const FName Active = State.World().State().Active;
	const FStoryCallResult Call = Write([](FStoryWorld& World) { return World.AbandonMission(); });
	if (Call.bOk)
	{
		OnStateReplaced.Broadcast(Call.Mission, NAME_None);
	}
	return TNWKStoryMissionRuntimePrivate::ToResult(Call, Active.IsNone() ? TNWKRuntimeCodes::NoMission : TNWKRuntimeCodes::CannotAbandon);
}

// ---- conduct ----

FTNWKConductResult FTNWKStoryMissionRuntime::RecordConduct(const FTNWKConductReport& Report)
{
	FStoryConductInput Input;
	Input.Act = Report.Act;
	Input.VictimId = Report.VictimId;
	Input.VictimClass = Report.VictimClass;
	Input.Zone = Report.Zone;
	Input.Witnesses = Report.Witnesses;
	Input.Identified = Report.Identified;

	FTNWKConductResult Out;
	if (Conduct)
	{
		const FStoryConductResult Result = Conduct->RecordConduct(Input);
		Out.Result = Result.Outcome == EStoryConductOutcome::Refused
			? FTNWKRuntimeResult::Error(FName(FStoryConductResult::RefusalName(Result.Refusal)), Result.Message)
			: FTNWKRuntimeResult::Ok();
		Out.bFail = Result.Outcome == EStoryConductOutcome::ProtectedHarmed;
		Out.Restart = Result.Restart;
		Out.ConductId = Result.ConductId.IsNone() ? FString() : Result.ConductId.ToString();
		Out.Severity = Result.Assess.Severity;
		return Out;
	}
	const FStoryCallResult Call = Write([&Input](FStoryWorld& World) { return World.RecordConduct(Input); });
	Out.Result = TNWKStoryMissionRuntimePrivate::ToResult(Call, TNWKRuntimeCodes::BadReport);
	Out.bFail = Call.bConductFail;
	Out.Restart = Call.Restart;
	Out.ConductId = Call.ConductId.IsNone() ? FString() : Call.ConductId.ToString();
	Out.Severity = Call.Assess.Severity;
	return Out;
}

// ---- outside any one mission ----

FTNWKRuntimeResult FTNWKStoryMissionRuntime::EnterZone(FName ZoneId)
{
	const FTNWKMissionWriteScope Scope(TEXT("EnterZone"));
	return TNWKStoryMissionRuntimePrivate::ToResult(
		Write([ZoneId](FStoryWorld& World) { return World.EnterZone(ZoneId); }), TNWKRuntimeCodes::UnknownZone);
}

FTNWKRuntimeResult FTNWKStoryMissionRuntime::AdvanceDays(int32 Days)
{
	const FTNWKMissionWriteScope Scope(TEXT("AdvanceDays"));
	const FName Code = State.World().State().Active.IsNone() ? TNWKRuntimeCodes::FreeRoamClosed : TNWKRuntimeCodes::MissionRunning;
	return TNWKStoryMissionRuntimePrivate::ToResult(Write([Days](FStoryWorld& World) { return World.AdvanceDays(Days); }), Code);
}

FTNWKRuntimeResult FTNWKStoryMissionRuntime::AddLedger(const FStoryLedgerSpec& Entry)
{
	const FTNWKMissionWriteScope Scope(TEXT("AddLedger"));
	return TNWKStoryMissionRuntimePrivate::ToResult(Write([&Entry](FStoryWorld& World) { return World.AddLedger(Entry); }), TNWKRuntimeCodes::BadEntry);
}

FTNWKRuntimeResult FTNWKStoryMissionRuntime::AddFund(const FStoryFundSpec& Entry)
{
	const FTNWKMissionWriteScope Scope(TEXT("AddFund"));
	return TNWKStoryMissionRuntimePrivate::ToResult(Write([&Entry](FStoryWorld& World) { return World.AddFund(Entry); }), TNWKRuntimeCodes::BadEntry);
}
