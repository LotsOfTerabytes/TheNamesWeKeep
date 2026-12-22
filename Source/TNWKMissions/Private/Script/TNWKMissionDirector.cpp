// The Names We Keep: unofficial fan concept. Mission scripting toolkit (US-GPL-01).

#include "Script/TNWKMissionDirector.h"
#include "Script/TNWKEncounterAsset.h"
#include "Script/TNWKMissionScriptAsset.h"
#include "Script/TNWKMissionTriggers.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "TNWKLog.h"

DECLARE_CYCLE_STAT(TEXT("Mission director"), STAT_TNWKMissionDirector, STATGROUP_TNWK);

namespace TNWKMissionDirectorPrivate
{
	constexpr float PollInterval = 0.25f;

	bool IsLossState(ETNWKActorState State)
	{
		return State == ETNWKActorState::Lost || State == ETNWKActorState::Incapacitated || State == ETNWKActorState::Dead;
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Binding

void UTNWKMissionDirector::Deinitialize()
{
	ClearActive();
	Services = FTNWKMissionServices();
	CompiledConditions.Reset();
	Scripts.Reset();
	Super::Deinitialize();
}

void UTNWKMissionDirector::BindServices(const FTNWKMissionServices& InServices)
{
	Services = InServices;
	CompiledConditions.Reset();
	if (!HasServices())
	{
		UE_LOG(LogTNWKMissions, Warning, TEXT("Mission director bound without a runtime or reader; missions cannot start."));
		return;
	}
	for (const TPair<FName, TObjectPtr<UTNWKMissionScriptAsset>>& Pair : Scripts)
	{
		if (Pair.Value != nullptr)
		{
			CompileConditions(*Pair.Value);
		}
	}
}

bool UTNWKMissionDirector::HasServices() const
{
	return Services.Runtime.IsValid() && Services.Reader.IsValid();
}

void UTNWKMissionDirector::RegisterScript(UTNWKMissionScriptAsset* Script)
{
	if (Script == nullptr || Script->MissionId.IsNone())
	{
		UE_LOG(LogTNWKMissions, Warning, TEXT("Ignored a mission script with no mission ID."));
		return;
	}
	Scripts.Add(Script->MissionId, Script);
	if (Services.Reader.IsValid())
	{
		CompileConditions(*Script);
	}
}

void UTNWKMissionDirector::CompileConditions(const UTNWKMissionScriptAsset& Script)
{
	Script.ForEachTrigger([this, &Script](const UTNWKMissionTrigger& Trigger, FName StageId)
	{
		const UTNWKTrigger_StoryCondition* Condition = Cast<UTNWKTrigger_StoryCondition>(&Trigger);
		if (Condition == nullptr || CompiledConditions.Contains(FObjectKey(Condition)))
		{
			return;
		}
		FString Error;
		const FTNWKConditionId Id = Services.Reader->CompileCondition(Condition->ConditionJson, &Error);
		// Stored even when invalid, so a bad condition is compiled and reported once; it never fires.
		CompiledConditions.Add(FObjectKey(Condition), Id);
		if (!Id.IsValid())
		{
			UE_LOG(LogTNWKMissions, Error, TEXT("%s stage %s: story condition does not compile: %s"),
				*Script.MissionId.ToString(), *StageId.ToString(), *Error);
		}
	});
}

UTNWKMissionScriptAsset* UTNWKMissionDirector::FindScript(FName MissionId) const
{
	const TObjectPtr<UTNWKMissionScriptAsset>* Found = Scripts.Find(MissionId);
	return Found ? Found->Get() : nullptr;
}

// ---------------------------------------------------------------------------------------------------------------
// Starting and the continuous-sequence gate

ETNWKStartRequestResult UTNWKMissionDirector::Refuse(FName MissionId, const TArray<FString>& Reasons)
{
	FTNWKMissionEvent Event = MakeEvent(ETNWKMissionEventType::StartRefused);
	Event.MissionId = MissionId;
	Event.Reasons = Reasons;
	Broadcast(Event);
	UE_LOG(LogTNWKMissions, Log, TEXT("Start of %s refused: %s"), *MissionId.ToString(), *FString::Join(Reasons, TEXT("; ")));
	return ETNWKStartRequestResult::Refused;
}

ETNWKStartRequestResult UTNWKMissionDirector::RequestStart(FName MissionId)
{
	if (!HasServices())
	{
		return Refuse(MissionId, { TEXT("no mission runtime is bound") });
	}
	if (bRestarting || bCompleting)
	{
		return Refuse(MissionId, { TEXT("a mission transition is running") });
	}
	if (!PendingStart.IsNone())
	{
		return Refuse(MissionId, { FString::Printf(TEXT("%s is waiting for the player's answer"), *PendingStart.ToString()) });
	}
	if (ActiveScript != nullptr)
	{
		return Refuse(MissionId, { FString::Printf(TEXT("%s is still running"), *ActiveRecord.Id.ToString()) });
	}
	if (bInContinuousSequence && MissionId != ContinuousNext)
	{
		return Refuse(MissionId, { FString::Printf(TEXT("the continuous sequence continues with %s"), *ContinuousNext.ToString()) });
	}
	if (FindScript(MissionId) == nullptr)
	{
		return Refuse(MissionId, { TEXT("no mission script is registered") });
	}
	FTNWKMissionRecordView Record;
	if (!Services.Reader->GetMissionRecord(MissionId, Record))
	{
		return Refuse(MissionId, { TEXT("no mission record") });
	}
	const TArray<FString> Why = Services.Reader->WhyNotStart(MissionId);
	if (Why.Num() > 0)
	{
		return Refuse(MissionId, Why);
	}

	if (Record.bWarnBefore)
	{
		// The continuous-sequence gate: nothing is written until the player confirms US-UI-04's warning.
		PendingStart = MissionId;
		PendingArcs = Services.Reader->GetExpiringArcs(MissionId);
		FTNWKMissionEvent Event = MakeEvent(ETNWKMissionEventType::StartNeedsConfirmation);
		Event.MissionId = MissionId;
		Event.Arcs = PendingArcs;
		Broadcast(Event);
		return ETNWKStartRequestResult::NeedsConfirmation;
	}

	return BeginStart(MissionId);
}

bool UTNWKMissionDirector::ConfirmPendingStart()
{
	if (PendingStart.IsNone() || !HasServices())
	{
		return false;
	}
	const FName MissionId = PendingStart;
	PendingStart = NAME_None;
	PendingArcs.Reset();

	FTNWKMissionRecordView Record;
	if (!Services.Reader->GetMissionRecord(MissionId, Record))
	{
		Refuse(MissionId, { TEXT("no mission record") });
		return false;
	}
	if (Record.bContinuous)
	{
		bInContinuousSequence = true;
		ContinuousNext = MissionId;
		FTNWKMissionEvent Event = MakeEvent(ETNWKMissionEventType::ContinuousSequenceEntered);
		Event.MissionId = MissionId;
		Broadcast(Event);
	}
	return BeginStart(MissionId) != ETNWKStartRequestResult::Refused;
}

void UTNWKMissionDirector::DeclinePendingStart()
{
	if (PendingStart.IsNone())
	{
		return;
	}
	FTNWKMissionEvent Event = MakeEvent(ETNWKMissionEventType::StartDeclined);
	Event.MissionId = PendingStart;
	PendingStart = NAME_None;
	PendingArcs.Reset();
	Broadcast(Event);
}

ETNWKStartRequestResult UTNWKMissionDirector::BeginStart(FName MissionId)
{
	const UTNWKMissionScriptAsset* Script = FindScript(MissionId);
	if (Script == nullptr)
	{
		return Refuse(MissionId, { TEXT("no mission script is registered") });
	}
	if (Script->bStartBehindCover || bInContinuousSequence)
	{
		// A refusal inside the cover is reported through StartRefused.
		RunCovered(TEXT("MissionStart"), [this, MissionId]() { DoStart(MissionId); });
		return ETNWKStartRequestResult::Started;
	}
	return DoStart(MissionId) ? ETNWKStartRequestResult::Started : ETNWKStartRequestResult::Refused;
}

bool UTNWKMissionDirector::DoStart(FName MissionId)
{
	UTNWKMissionScriptAsset* Script = FindScript(MissionId);
	FTNWKMissionRecordView Record;
	if (Script == nullptr || !Services.Reader.IsValid() || !Services.Reader->GetMissionRecord(MissionId, Record))
	{
		UE_LOG(LogTNWKMissions, Error, TEXT("Start of %s lost its script or record."), *MissionId.ToString());
		bInContinuousSequence = false;
		ContinuousNext = NAME_None;
		return false;
	}

	ClearActive();
	const FTNWKRuntimeResult Result = WriteStart(MissionId);
	if (!Result.bOk)
	{
		bInContinuousSequence = false;
		ContinuousNext = NAME_None;
		Refuse(MissionId, { Result.Message });
		return false;
	}

	ActiveScript = Script;
	ActiveRecord = Record;
	CheckpointSerials.Add(TNWKMissionNames::MissionStart, WriteSerial);
	ContinuousNext = bInContinuousSequence ? Script->ContinuesInto : NAME_None;

	CompileConditions(*Script);
	bHasPolledTriggers = false;
	Script->ForEachTrigger([this](const UTNWKMissionTrigger& Trigger, FName)
	{
		bHasPolledTriggers |= Trigger.IsPolled();
	});

	if (Services.World.IsValid())
	{
		Services.World->CaptureSnapshot(MissionId, TNWKMissionNames::MissionStart, Script->StartSnapshotTags);
		if (Script->bLockClock)
		{
			Services.World->LockClock(Script->LockedHour);
			bClockLocked = true;
		}
	}
	for (const FName& SetId : Script->MissionSets)
	{
		ActivateSet(SetId, INDEX_NONE);
	}

	FTNWKMissionEvent Event = MakeEvent(ETNWKMissionEventType::MissionStarted);
	Broadcast(Event);

	if (Script->Stages.Num() == 0)
	{
		FinishMission();
		return true;
	}
	BeginStage(0);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------
// Stages and objectives

void UTNWKMissionDirector::BeginStage(int32 StageIndex)
{
	check(ActiveScript != nullptr && ActiveScript->Stages.IsValidIndex(StageIndex));
	if (ActiveScript->Stages[StageIndex].EnterWhen != nullptr)
	{
		bAwaitingStageEntry = true;
		PendingStageIndex = StageIndex;
		return;
	}
	EnterStage(StageIndex);
}

void UTNWKMissionDirector::EnterStage(int32 StageIndex)
{
	const FTNWKStageScript& Stage = ActiveScript->Stages[StageIndex];
	const FTNWKRuntimeResult Result = WriteReachStage(Stage.StageId);
	if (!Result.bOk)
	{
		UE_LOG(LogTNWKMissions, Error, TEXT("%s: the runtime refused stage %s: %s"),
			*ActiveRecord.Id.ToString(), *Stage.StageId.ToString(), *Result.Message);
		return;
	}

	CurrentStageIndex = StageIndex;
	bAwaitingStageEntry = false;
	PendingStageIndex = INDEX_NONE;
	CompletedObjectives.Reset();
	StageSeconds = 0.f;
	PollAccumulator = 0.f;

	if (ActiveRecord.IsCheckpointStage(Stage.StageId))
	{
		CheckpointSerials.Add(Stage.StageId, WriteSerial);
		if (Services.World.IsValid())
		{
			Services.World->CaptureSnapshot(ActiveRecord.Id, Stage.StageId, Stage.SnapshotTags);
		}
	}
	SpawnStageContent(StageIndex);
	BroadcastStage(StageIndex);
	TryCompleteStage();
}

void UTNWKMissionDirector::TryCompleteStage()
{
	if (ActiveScript == nullptr || bAwaitingStageEntry || bRestarting || bCompleting || CurrentStageIndex == INDEX_NONE)
	{
		return;
	}
	const FTNWKStageScript& Stage = ActiveScript->Stages[CurrentStageIndex];
	for (const FTNWKObjectiveScript& Objective : Stage.Objectives)
	{
		if (!Objective.bOptional && IsObjectiveApplicable(Objective) && !CompletedObjectives.Contains(Objective.ObjectiveId))
		{
			return;
		}
	}
	const int32 Next = CurrentStageIndex + 1;
	if (Next < ActiveScript->Stages.Num())
	{
		BeginStage(Next);
	}
	else
	{
		FinishMission();
	}
}

bool UTNWKMissionDirector::IsObjectiveApplicable(const FTNWKObjectiveScript& Objective) const
{
	return Objective.RequiredApproach.IsNone() || Objective.RequiredApproach == ChosenApproach;
}

void UTNWKMissionDirector::FinishMission()
{
	if (ActiveScript == nullptr || bCompleting)
	{
		return;
	}
	if (ActiveScript->bEndBehindCover || !ActiveScript->ContinuesInto.IsNone())
	{
		bCompleting = true;
		RunCovered(TEXT("MissionEnd"), [this]() { DoComplete(); });
	}
	else
	{
		DoComplete();
	}
}

void UTNWKMissionDirector::DoComplete()
{
	bCompleting = false;
	if (ActiveScript == nullptr)
	{
		return;
	}
	const FTNWKRuntimeResult Result = WriteComplete();
	if (!Result.bOk)
	{
		// Typically a record choice not yet made; CommitChoice retries completion.
		UE_LOG(LogTNWKMissions, Warning, TEXT("%s cannot complete yet: %s"), *ActiveRecord.Id.ToString(), *Result.Message);
		return;
	}

	const FName Completed = ActiveRecord.Id;
	const FName Next = ActiveScript->ContinuesInto;
	TearDownPhysical();
	FTNWKMissionEvent Event = MakeEvent(ETNWKMissionEventType::MissionCompleted);
	ClearActive();
	Broadcast(Event);

	if (bInContinuousSequence && !Next.IsNone())
	{
		// C5_04 into C5_05: no free roam between, started inside the same cover.
		ContinuousNext = Next;
		DoStart(Next);
	}
	else if (bInContinuousSequence)
	{
		bInContinuousSequence = false;
		ContinuousNext = NAME_None;
		FTNWKMissionEvent Ended = MakeEvent(ETNWKMissionEventType::ContinuousSequenceEnded);
		Ended.MissionId = Completed;
		Broadcast(Ended);
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Signals and triggers

void UTNWKMissionDirector::NotifySignal(const FTNWKMissionSignal& Signal)
{
	SCOPE_CYCLE_COUNTER(STAT_TNWKMissionDirector);
	if (ActiveScript == nullptr || bRestarting || bCompleting)
	{
		return;
	}
	Evaluate(&Signal, nullptr);
}

void UTNWKMissionDirector::FireNamedTrigger(FName TriggerName)
{
	NotifySignal(FTNWKMissionSignal::Named(TriggerName));
}

void UTNWKMissionDirector::AdvanceMissionTime(float DeltaSeconds, bool bForcePoll)
{
	SCOPE_CYCLE_COUNTER(STAT_TNWKMissionDirector);
	if (ActiveScript == nullptr || bRestarting || bCompleting)
	{
		return;
	}
	StageSeconds += DeltaSeconds;
	PollAccumulator += DeltaSeconds;
	if (!bForcePoll && PollAccumulator < TNWKMissionDirectorPrivate::PollInterval)
	{
		return;
	}
	PollAccumulator = 0.f;

	FTNWKTriggerPollContext Context;
	Context.Reader = Services.Reader.Get();
	Context.Conditions = &CompiledConditions;
	Context.ClockHour = Services.World.IsValid() ? Services.World->GetClockHour() : -1.f;
	Context.StageSeconds = StageSeconds;
	Evaluate(nullptr, &Context);
}

bool UTNWKMissionDirector::TimersLive() const
{
	return ActiveScript != nullptr && ActiveScript->bTimersAllowed && !TNWKMissionNames::IsNoTimerMission(ActiveRecord.Id);
}

bool UTNWKMissionDirector::Fires(const UTNWKMissionTrigger* Trigger, const FTNWKMissionSignal* Signal, const FTNWKTriggerPollContext* Poll) const
{
	if (Trigger == nullptr)
	{
		return false;
	}
	if (Signal != nullptr)
	{
		return Trigger->MatchesSignal(*Signal);
	}
	if (Poll != nullptr && Trigger->IsPolled())
	{
		if (Trigger->IsTimed() && !TimersLive())
		{
			return false;
		}
		return Trigger->EvaluatePoll(*Poll);
	}
	return false;
}

bool UTNWKMissionDirector::IsFailRuleLive(int32 RuleIndex) const
{
	const FTNWKFailRule& Rule = ActiveScript->FailRules[RuleIndex];
	if (Rule.ActiveInStages.Num() == 0)
	{
		return true;
	}
	const FName Stage = GetCurrentStage();
	return Rule.ActiveInStages.Contains(Stage);
}

bool UTNWKMissionDirector::HandleEssentialLoss(const FTNWKMissionSignal& Signal)
{
	if (Signal.Kind != ETNWKSignalKind::ActorState || !TNWKMissionDirectorPrivate::IsLossState(Signal.ActorState))
	{
		return false;
	}
	for (const FSpawnedEncounter& Spawned : SpawnedEncounters)
	{
		const UTNWKEncounterAsset* Encounter = ActiveScript->Stages[Spawned.StageIndex].Encounters[Spawned.EncounterIndex];
		const FTNWKEncounterRole* Role = Encounter ? Encounter->FindRole(Signal.Id) : nullptr;
		if (Role != nullptr && Role->bEssential && !Role->LossCondition.IsNone())
		{
			return RaiseFailure(Role->LossCondition, ETNWKFailureSource::EssentialRole);
		}
	}
	return false;
}

void UTNWKMissionDirector::Evaluate(const FTNWKMissionSignal* Signal, const FTNWKTriggerPollContext* Poll)
{
	// 1. Essential people lost: their failure condition, never invulnerability (D-CH-14, PHY-09).
	if (Signal != nullptr && HandleEssentialLoss(*Signal))
	{
		return;
	}

	// 2. Fail rules.
	for (int32 RuleIndex = 0; RuleIndex < ActiveScript->FailRules.Num(); ++RuleIndex)
	{
		const FTNWKFailRule& Rule = ActiveScript->FailRules[RuleIndex];
		if (IsFailRuleLive(RuleIndex) && Fires(Rule.Detector, Signal, Poll))
		{
			const ETNWKFailureSource Source = Rule.Detector->IsTimed() ? ETNWKFailureSource::Timer : ETNWKFailureSource::Detector;
			if (RaiseFailure(Rule.Condition, Source))
			{
				return;
			}
		}
	}

	// 3. Approach bindings.
	if (ChosenApproach.IsNone())
	{
		for (const FTNWKApproachBinding& Binding : ActiveScript->Approaches)
		{
			if (Fires(Binding.When, Signal, Poll))
			{
				ChooseApproach(Binding.ApproachId);
				break;
			}
		}
		if (ActiveScript == nullptr || bRestarting || bCompleting)
		{
			return;
		}
	}

	// 4. Choice bindings that physical acts or conversation events commit.
	const FName StageNow = GetCurrentStage();
	for (const FTNWKChoiceBinding& Binding : ActiveScript->Choices)
	{
		if (Binding.bCommittedByCode || MadeChoices.Contains(Binding.Flag))
		{
			continue;
		}
		if (!Binding.StageId.IsNone() && Binding.StageId != StageNow)
		{
			continue;
		}
		for (const FTNWKChoiceOptionBinding& Option : Binding.Options)
		{
			if (Fires(Option.When, Signal, Poll))
			{
				CommitChoice(Binding.Flag, Option.Value);
				break;
			}
		}
		if (ActiveScript == nullptr || bRestarting || bCompleting)
		{
			return;
		}
	}

	// 5. A stage waiting for its entry trigger.
	if (bAwaitingStageEntry)
	{
		if (Fires(ActiveScript->Stages[PendingStageIndex].EnterWhen, Signal, Poll))
		{
			EnterStage(PendingStageIndex);
		}
		return;
	}

	// 6. Objectives of the current stage.
	if (CurrentStageIndex == INDEX_NONE)
	{
		return;
	}
	const FTNWKStageScript& Stage = ActiveScript->Stages[CurrentStageIndex];
	bool bAnyCompleted = false;
	for (const FTNWKObjectiveScript& Objective : Stage.Objectives)
	{
		if (CompletedObjectives.Contains(Objective.ObjectiveId) || !IsObjectiveApplicable(Objective))
		{
			continue;
		}
		if (Fires(Objective.CompleteWhen, Signal, Poll))
		{
			CompletedObjectives.Add(Objective.ObjectiveId);
			bAnyCompleted = true;
			FTNWKMissionEvent Event = MakeEvent(ETNWKMissionEventType::ObjectiveCompleted);
			Event.ObjectiveId = Objective.ObjectiveId;
			Event.TextKey = Objective.TextKey;
			Broadcast(Event);
		}
	}
	if (bAnyCompleted)
	{
		TryCompleteStage();
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Approaches, choices, conduct, abandon

bool UTNWKMissionDirector::ChooseApproach(FName ApproachId)
{
	if (ActiveScript == nullptr || bRestarting || !ChosenApproach.IsNone())
	{
		return false;
	}
	if (!ActiveRecord.HasApproach(ApproachId))
	{
		UE_LOG(LogTNWKMissions, Warning, TEXT("%s has no approach '%s'."), *ActiveRecord.Id.ToString(), *ApproachId.ToString());
		return false;
	}
	const FTNWKRuntimeResult Result = WriteChooseApproach(ApproachId);
	if (!Result.bOk)
	{
		UE_LOG(LogTNWKMissions, Warning, TEXT("%s: approach refused: %s"), *ActiveRecord.Id.ToString(), *Result.Message);
		return false;
	}
	ChosenApproach = ApproachId;
	FTNWKMissionEvent Event = MakeEvent(ETNWKMissionEventType::ApproachChosen);
	Event.Detail = ApproachId;
	Broadcast(Event);

	// The branch switch: objectives for this approach become visible in the current stage.
	if (!bAwaitingStageEntry && CurrentStageIndex != INDEX_NONE)
	{
		for (const FTNWKObjectiveScript& Objective : ActiveScript->Stages[CurrentStageIndex].Objectives)
		{
			if (Objective.RequiredApproach == ApproachId)
			{
				FTNWKMissionEvent Shown = MakeEvent(ETNWKMissionEventType::ObjectiveShown);
				Shown.ObjectiveId = Objective.ObjectiveId;
				Shown.TextKey = Objective.TextKey;
				Broadcast(Shown);
			}
		}
	}
	TryCompleteStage();
	return true;
}

bool UTNWKMissionDirector::CommitChoice(FName Flag, const FTNWKChoiceValue& Value)
{
	if (ActiveScript == nullptr || bRestarting || MadeChoices.Contains(Flag))
	{
		return false;
	}
	const FTNWKChoiceBinding* Binding = ActiveScript->Choices.FindByPredicate(
		[Flag](const FTNWKChoiceBinding& B) { return B.Flag == Flag; });
	if (Binding == nullptr || ActiveRecord.FindChoice(Flag) == nullptr)
	{
		UE_LOG(LogTNWKMissions, Warning, TEXT("%s: '%s' is not a bound choice of this mission."), *ActiveRecord.Id.ToString(), *Flag.ToString());
		return false;
	}
	if (!Binding->StageId.IsNone() && Binding->StageId != GetCurrentStage())
	{
		UE_LOG(LogTNWKMissions, Warning, TEXT("%s: '%s' belongs to stage %s."), *ActiveRecord.Id.ToString(), *Flag.ToString(), *Binding->StageId.ToString());
		return false;
	}
	const FTNWKRuntimeResult Result = WriteChoose(Flag, Value);
	if (!Result.bOk)
	{
		UE_LOG(LogTNWKMissions, Warning, TEXT("%s: choice refused: %s"), *ActiveRecord.Id.ToString(), *Result.Message);
		return false;
	}
	MadeChoices.Add(Flag);
	FTNWKMissionEvent Event = MakeEvent(ETNWKMissionEventType::ChoiceMade);
	Event.Detail = Flag;
	Broadcast(Event);
	TryCompleteStage();
	return true;
}

FTNWKConductResult UTNWKMissionDirector::ReportConduct(const FTNWKConductReport& Report)
{
	if (!Services.Runtime.IsValid())
	{
		FTNWKConductResult None;
		None.Result = FTNWKRuntimeResult::Error(TEXT("NoRuntime"), TEXT("no mission runtime is bound"));
		return None;
	}
	const FTNWKConductResult Result = WriteConduct(Report);
	if (Result.bFail && ActiveScript != nullptr)
	{
		// In a mission an attack on a protected person restarts from the checkpoint (conduct.json restart.inMission).
		// Free roam's lastSafe is US-GPL-08's.
		RaiseFailure(TNWKMissionNames::ProtectedHarmed, ETNWKFailureSource::Conduct);
	}
	return Result;
}

bool UTNWKMissionDirector::AbandonActiveMission()
{
	if (ActiveScript == nullptr || bRestarting || bCompleting)
	{
		return false;
	}
	if (ActiveRecord.bRequired)
	{
		UE_LOG(LogTNWKMissions, Warning, TEXT("%s is required and cannot be abandoned."), *ActiveRecord.Id.ToString());
		return false;
	}
	bCompleting = true;
	RunCovered(TEXT("MissionAbandon"), [this]() { DoAbandon(); });
	return true;
}

void UTNWKMissionDirector::DoAbandon()
{
	bCompleting = false;
	if (ActiveScript == nullptr)
	{
		return;
	}
	const FTNWKRuntimeResult Result = WriteAbandon();
	if (!Result.bOk)
	{
		UE_LOG(LogTNWKMissions, Warning, TEXT("%s: abandon refused: %s"), *ActiveRecord.Id.ToString(), *Result.Message);
		return;
	}
	TearDownPhysical();
	FTNWKMissionEvent Event = MakeEvent(ETNWKMissionEventType::MissionAbandoned);
	ClearActive();
	Broadcast(Event);
}

// ---------------------------------------------------------------------------------------------------------------
// Failure, restart and anchors

bool UTNWKMissionDirector::IsCurrentStageRescue() const
{
	if (ActiveScript == nullptr)
	{
		return false;
	}
	const int32 Index = bAwaitingStageEntry ? PendingStageIndex : CurrentStageIndex;
	return ActiveScript->Stages.IsValidIndex(Index) && ActiveScript->Stages[Index].bRescue;
}

bool UTNWKMissionDirector::RaiseFailure(FName Condition, ETNWKFailureSource Source)
{
	if (ActiveScript == nullptr || bRestarting || bCompleting)
	{
		return false;
	}
	if (!ActiveRecord.HasFailureCondition(Condition))
	{
		UE_LOG(LogTNWKMissions, Warning, TEXT("%s: '%s' is not one of the record's failure conditions; ignored."),
			*ActiveRecord.Id.ToString(), *Condition.ToString());
		return false;
	}
	if (Source == ETNWKFailureSource::Timer
		&& (!TimersLive() || IsCurrentStageRescue() || TNWKMissionNames::IsNoTimerMission(ActiveRecord.Id)))
	{
		// INT-13: a mandatory rescue never fails by timing.
		UE_LOG(LogTNWKMissions, Warning, TEXT("%s: timed failure '%s' refused (INT-13)."), *ActiveRecord.Id.ToString(), *Condition.ToString());
		return false;
	}

	bRestarting = true;
	FTNWKMissionEvent Event = MakeEvent(ETNWKMissionEventType::Restarting);
	Event.Detail = Condition;
	Broadcast(Event);
	RunCovered(TEXT("MissionRestart"), [this, Condition]() { DoRestart(Condition); });
	return true;
}

void UTNWKMissionDirector::DoRestart(FName Condition)
{
	if (ActiveScript == nullptr)
	{
		bRestarting = false;
		return;
	}
	const FTNWKRestartResult Restart = WriteFail(Condition);
	if (!Restart.Result.bOk)
	{
		UE_LOG(LogTNWKMissions, Error, TEXT("%s: failMission(%s) refused: %s"),
			*ActiveRecord.Id.ToString(), *Condition.ToString(), *Restart.Result.Message);
		bRestarting = false;
		return;
	}
	EnterCheckpoint(Restart.RestartStage, Condition, ETNWKMissionEventType::Restarted);
}

void UTNWKMissionDirector::Forget()
{
	PendingStart = NAME_None;
	PendingArcs.Reset();
	bCompleting = false;
	bInContinuousSequence = false;
	ContinuousNext = NAME_None;
	TearDownPhysical();
	ClearActive();
}

bool UTNWKMissionDirector::ResumeMission(FName MissionId)
{
	FTNWKMissionStateView StateNow;
	if (!HasServices() || ActiveScript != nullptr || bRestarting || bCompleting || FindScript(MissionId) == nullptr
		|| !Services.Reader->GetMissionState(MissionId, StateNow) || !StateNow.IsRunning())
	{
		UE_LOG(LogTNWKMissions, Warning, TEXT("%s cannot be picked up from here."), *MissionId.ToString());
		return false;
	}
	bRestarting = true;
	RunCovered(TEXT("MissionResume"), [this, MissionId]() { DoResume(MissionId); });
	return true;
}

void UTNWKMissionDirector::DoResume(FName MissionId)
{
	UTNWKMissionScriptAsset* Script = FindScript(MissionId);
	FTNWKMissionRecordView Record;
	const bool bKnown = Script != nullptr && Services.Reader.IsValid() && Services.Reader->GetMissionRecord(MissionId, Record);
	const FTNWKRestartResult Checkpoint = bKnown ? WriteReturnToCheckpoint() : FTNWKRestartResult();
	if (!bKnown || !Checkpoint.Result.bOk)
	{
		UE_LOG(LogTNWKMissions, Error, TEXT("%s could not be picked up from the save: %s"), *MissionId.ToString(), *Checkpoint.Result.Message);
		bRestarting = false;
		return;
	}
	ClearActive();
	bRestarting = true;
	ActiveScript = Script;
	ActiveRecord = Record;
	CompileConditions(*Script);
	Script->ForEachTrigger([this](const UTNWKMissionTrigger& Trigger, FName)
	{
		bHasPolledTriggers |= Trigger.IsPolled();
	});
	// Writes are counted from here; the checkpoint picked up is where this count begins.
	CheckpointSerials.Add(TNWKMissionNames::MissionStart, WriteSerial);
	CheckpointSerials.Add(Checkpoint.RestartStage, WriteSerial);
	bInContinuousSequence = Record.bContinuous;
	ContinuousNext = bInContinuousSequence ? Script->ContinuesInto : NAME_None;
	if (Services.World.IsValid() && Script->bLockClock)
	{
		Services.World->LockClock(Script->LockedHour);
		bClockLocked = true;
	}
	for (const FName& SetId : Script->MissionSets)
	{
		ActivateSet(SetId, INDEX_NONE);
	}
	EnterCheckpoint(Checkpoint.RestartStage, NAME_None, ETNWKMissionEventType::Resumed);
}

void UTNWKMissionDirector::EnterCheckpoint(FName RestartStage, FName Detail, ETNWKMissionEventType Announce)
{
	// Follow the runtime's checkpoint. Node restarts from the latest checkpoint reached; the record's restartFrom
	// may differ (US-NAR-04 open question), so the runtime decides and the director restores physically there.
	int32 RestartIndex = INDEX_NONE;
	if (RestartStage != TNWKMissionNames::MissionStart)
	{
		RestartIndex = ActiveScript->FindStageIndex(RestartStage);
		if (RestartIndex == INDEX_NONE)
		{
			UE_LOG(LogTNWKMissions, Error, TEXT("%s: restart stage '%s' is not in the script; restarting from the start."),
				*ActiveRecord.Id.ToString(), *RestartStage.ToString());
		}
	}
	const FName RestartKey = RestartIndex == INDEX_NONE ? TNWKMissionNames::MissionStart : RestartStage;

	// Story-side bookkeeping returns to the checkpoint: later checkpoints and anchors never happened.
	WriteSerial = CheckpointSerials.Contains(RestartKey) ? CheckpointSerials[RestartKey] : WriteSerial;
	for (auto It = CheckpointSerials.CreateIterator(); It; ++It)
	{
		const int32 Index = It.Key() == TNWKMissionNames::MissionStart ? INDEX_NONE : ActiveScript->FindStageIndex(It.Key());
		if (Index > RestartIndex)
		{
			It.RemoveCurrent();
		}
	}
	TOptional<FTransform> Anchor;
	for (int32 i = Anchors.Num() - 1; i >= 0; --i)
	{
		const int32 Index = ActiveScript->FindStageIndex(Anchors[i].StageId);
		if (Index > RestartIndex)
		{
			Anchors.RemoveAt(i);
		}
		else if (!Anchor.IsSet() && Anchors[i].StageId == RestartKey && Anchors[i].Serial == WriteSerial)
		{
			Anchor = Anchors[i].Transform;
		}
	}
	RereadChoices();
	FTNWKMissionStateView StateNow;
	if (Services.Reader->GetMissionState(ActiveRecord.Id, StateNow) && (!StateNow.IsRunning() || StateNow.Stage != RestartKey))
	{
		UE_LOG(LogTNWKMissions, Error, TEXT("%s: back at the checkpoint the story state is at '%s', not '%s'."),
			*ActiveRecord.Id.ToString(), *StateNow.Stage.ToString(), *RestartKey.ToString());
	}

	// Physical restore at the checkpoint, the player at the latest valid anchor, encounters respawned.
	// Mission sets from later stages are released; every encounter respawns from data.
	ReleaseContentAfter(RestartIndex, true);
	FTNWKRestoreRequest Request;
	Request.MissionId = ActiveRecord.Id;
	Request.StageId = RestartKey;
	Request.PlayerAnchor = Anchor;
	if (Services.World.IsValid())
	{
		const FName Work = MakeWorkToken(TEXT("Restore"));
		TSharedPtr<ITNWKCoverService> Cover = Services.Cover;
		if (Cover.IsValid())
		{
			Cover->AddPendingWork(Work);
		}
		Services.World->RestoreCheckpoint(Request, [Cover, Work]()
		{
			if (Cover.IsValid())
			{
				Cover->CompleteWork(Work);
			}
		});
	}
	for (int32 Index = 0; Index <= RestartIndex; ++Index)
	{
		SpawnStageContent(Index);
	}

	CurrentStageIndex = RestartIndex;
	bAwaitingStageEntry = false;
	PendingStageIndex = INDEX_NONE;
	CompletedObjectives.Reset();
	StageSeconds = 0.f;
	PollAccumulator = 0.f;
	bRestarting = false;

	FTNWKMissionEvent Event = MakeEvent(Announce);
	Event.StageId = RestartKey;
	Event.Detail = Detail;
	Broadcast(Event);

	if (RestartIndex == INDEX_NONE)
	{
		BeginStage(0);
	}
	else
	{
		BroadcastStage(RestartIndex);
	}
}

bool UTNWKMissionDirector::RegisterRestartAnchor(FName AnchorId, const FTransform& Transform)
{
	if (ActiveScript == nullptr || bRestarting || bAwaitingStageEntry || CurrentStageIndex == INDEX_NONE)
	{
		return false;
	}
	const FTNWKStageScript& Stage = ActiveScript->Stages[CurrentStageIndex];
	if (!Stage.RestartAnchors.ContainsByPredicate([AnchorId](const FTNWKRestartAnchorScript& A) { return A.AnchorId == AnchorId; }))
	{
		UE_LOG(LogTNWKMissions, Warning, TEXT("%s: anchor '%s' is not declared in stage %s."),
			*ActiveRecord.Id.ToString(), *AnchorId.ToString(), *Stage.StageId.ToString());
		return false;
	}
	if (!ActiveRecord.IsCheckpointStage(Stage.StageId))
	{
		UE_LOG(LogTNWKMissions, Warning, TEXT("%s: anchor '%s' refused: %s is not a checkpoint stage."),
			*ActiveRecord.Id.ToString(), *AnchorId.ToString(), *Stage.StageId.ToString());
		return false;
	}
	const int32* CheckpointSerial = CheckpointSerials.Find(Stage.StageId);
	if (CheckpointSerial == nullptr || *CheckpointSerial != WriteSerial)
	{
		// AnchorAfterWrite: a restart here would leave the player past a story write.
		UE_LOG(LogTNWKMissions, Warning, TEXT("%s: anchor '%s' refused: a runtime write has happened since checkpoint %s."),
			*ActiveRecord.Id.ToString(), *AnchorId.ToString(), *Stage.StageId.ToString());
		return false;
	}
	FAnchorRecord& Record = Anchors.AddDefaulted_GetRef();
	Record.AnchorId = AnchorId;
	Record.StageId = Stage.StageId;
	Record.Transform = Transform;
	Record.Serial = WriteSerial;
	return true;
}

void UTNWKMissionDirector::RereadChoices()
{
	ChosenApproach = NAME_None;
	MadeChoices.Reset();
	if (!Services.Reader.IsValid())
	{
		return;
	}
	FTNWKMissionStateView State;
	if (!Services.Reader->GetMissionState(ActiveRecord.Id, State))
	{
		return;
	}
	if (ActiveRecord.Approaches.Num() > 0)
	{
		if (const FTNWKChoiceValue* Approach = State.FindOutcome(FName(*TNWKMissionNames::ApproachFlag(ActiveRecord.Id))))
		{
			ChosenApproach = FName(*Approach->String);
		}
	}
	for (const FTNWKMissionChoiceRecord& Choice : ActiveRecord.Choices)
	{
		if (State.FindOutcome(Choice.Flag) != nullptr)
		{
			MadeChoices.Add(Choice.Flag);
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Physical lifecycle: mission sets, encounters, covers

void UTNWKMissionDirector::SpawnStageContent(int32 StageIndex)
{
	const FTNWKStageScript& Stage = ActiveScript->Stages[StageIndex];
	for (int32 EncounterIndex = 0; EncounterIndex < Stage.Encounters.Num(); ++EncounterIndex)
	{
		const UTNWKEncounterAsset* Encounter = Stage.Encounters[EncounterIndex];
		if (Encounter == nullptr)
		{
			continue;
		}
		const bool bAlready = SpawnedEncounters.ContainsByPredicate([StageIndex, EncounterIndex](const FSpawnedEncounter& S)
		{
			return S.StageIndex == StageIndex && S.EncounterIndex == EncounterIndex;
		});
		if (bAlready)
		{
			continue;
		}
		if (Encounter->bCombatSpace && Encounter->ContainsCharacter(TNWKMissionNames::Archie))
		{
			// D-CH-15: refused at runtime as well as by lint.
			UE_LOG(LogTNWKMissions, Error, TEXT("%s: encounter '%s' puts Archie in a combat space; not spawned."),
				*ActiveRecord.Id.ToString(), *Encounter->EncounterId.ToString());
			continue;
		}
		SpawnedEncounters.Add({ StageIndex, EncounterIndex });
		if (Services.World.IsValid())
		{
			Services.World->SpawnEncounter(Encounter, ActiveRecord.Id, Stage.StageId);
		}
	}
	for (const FName& SetId : Stage.MissionSets)
	{
		ActivateSet(SetId, StageIndex);
	}
}

void UTNWKMissionDirector::ActivateSet(FName SetId, int32 StageIndex)
{
	if (ActiveSets.ContainsByPredicate([SetId](const FActiveSet& S) { return S.SetId == SetId; }))
	{
		return;
	}
	ActiveSets.Add({ SetId, StageIndex });
	if (!Services.World.IsValid())
	{
		return;
	}
	TSharedPtr<ITNWKCoverService> Cover = Services.Cover;
	const bool bHold = Cover.IsValid() && Cover->IsCovered();
	const FName Work = MakeWorkToken(TEXT("MissionSet"));
	if (bHold)
	{
		Cover->AddPendingWork(Work);
	}
	Services.World->ActivateMissionSet(SetId, [Cover, Work, bHold]()
	{
		if (bHold && Cover.IsValid())
		{
			Cover->CompleteWork(Work);
		}
	});
}

void UTNWKMissionDirector::ReleaseContentAfter(int32 StageIndex, bool bAllEncounters)
{
	// Mission-wide sets carry StageIndex INDEX_NONE, so INDEX_NONE - 1 releases everything.
	for (int32 i = SpawnedEncounters.Num() - 1; i >= 0; --i)
	{
		if (bAllEncounters || SpawnedEncounters[i].StageIndex > StageIndex)
		{
			const UTNWKEncounterAsset* Encounter = ActiveScript->Stages[SpawnedEncounters[i].StageIndex].Encounters[SpawnedEncounters[i].EncounterIndex];
			if (Services.World.IsValid() && Encounter != nullptr)
			{
				Services.World->ReleaseEncounter(Encounter);
			}
			SpawnedEncounters.RemoveAt(i);
		}
	}
	for (int32 i = ActiveSets.Num() - 1; i >= 0; --i)
	{
		if (ActiveSets[i].StageIndex > StageIndex)
		{
			if (Services.World.IsValid())
			{
				Services.World->ReleaseMissionSet(ActiveSets[i].SetId);
			}
			ActiveSets.RemoveAt(i);
		}
	}
}

void UTNWKMissionDirector::TearDownPhysical()
{
	if (ActiveScript == nullptr)
	{
		return;
	}
	ReleaseContentAfter(INDEX_NONE - 1, true);
	if (bClockLocked && Services.World.IsValid())
	{
		Services.World->UnlockClock();
	}
	bClockLocked = false;
}

void UTNWKMissionDirector::ClearActive()
{
	ActiveScript = nullptr;
	ActiveRecord = FTNWKMissionRecordView();
	CurrentStageIndex = INDEX_NONE;
	PendingStageIndex = INDEX_NONE;
	bAwaitingStageEntry = false;
	CompletedObjectives.Reset();
	ChosenApproach = NAME_None;
	MadeChoices.Reset();
	bHasPolledTriggers = false;
	WriteSerial = 0;
	CheckpointSerials.Reset();
	Anchors.Reset();
	SpawnedEncounters.Reset();
	ActiveSets.Reset();
	bClockLocked = false;
	bRestarting = false;
	StageSeconds = 0.f;
	PollAccumulator = 0.f;
}

FName UTNWKMissionDirector::MakeWorkToken(const TCHAR* Kind)
{
	return FName(*FString::Printf(TEXT("Missions.%s.%d"), Kind, ++WorkCounter));
}

void UTNWKMissionDirector::RunCovered(FName Reason, TFunction<void()> Work)
{
	TSharedPtr<ITNWKCoverService> Cover = Services.Cover;
	if (!Cover.IsValid())
	{
		Work();
		return;
	}

	struct FCoverRun
	{
		FName Token;
		bool bTokenKnown = false;
		bool bWorkDone = false;
	};
	TSharedRef<FCoverRun> Run = MakeShared<FCoverRun>();
	TWeakObjectPtr<UTNWKMissionDirector> WeakThis(this);

	// The callback may fire inside BeginCover (cover already up) or later (fade still rising).
	Run->Token = Cover->BeginCover(Reason, [WeakThis, Cover, Run, Work = MoveTemp(Work)]()
	{
		if (WeakThis.IsValid())
		{
			Work();
		}
		Run->bWorkDone = true;
		if (Run->bTokenKnown)
		{
			Cover->EndCoverWhenReady(Run->Token);
		}
	});
	Run->bTokenKnown = true;
	if (Run->bWorkDone)
	{
		Cover->EndCoverWhenReady(Run->Token);
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Events and queries

FName UTNWKMissionDirector::GetActiveMission() const
{
	return ActiveScript != nullptr ? ActiveRecord.Id : NAME_None;
}

FName UTNWKMissionDirector::GetCurrentStage() const
{
	if (ActiveScript == nullptr)
	{
		return NAME_None;
	}
	return ActiveScript->Stages.IsValidIndex(CurrentStageIndex) ? ActiveScript->Stages[CurrentStageIndex].StageId : TNWKMissionNames::MissionStart;
}

FTNWKMissionEvent UTNWKMissionDirector::MakeEvent(ETNWKMissionEventType Type) const
{
	FTNWKMissionEvent Event;
	Event.Type = Type;
	Event.MissionId = GetActiveMission();
	Event.StageId = GetCurrentStage();
	return Event;
}

void UTNWKMissionDirector::BroadcastStage(int32 StageIndex)
{
	const FTNWKStageScript& Stage = ActiveScript->Stages[StageIndex];
	FTNWKMissionEvent Event = MakeEvent(ETNWKMissionEventType::StageReached);
	Event.StageId = Stage.StageId;
	Event.TextKey = Stage.TextKey;
	Broadcast(Event);
	for (const FTNWKObjectiveScript& Objective : Stage.Objectives)
	{
		if (IsObjectiveApplicable(Objective))
		{
			FTNWKMissionEvent Shown = MakeEvent(ETNWKMissionEventType::ObjectiveShown);
			Shown.StageId = Stage.StageId;
			Shown.ObjectiveId = Objective.ObjectiveId;
			Shown.TextKey = Objective.TextKey;
			Broadcast(Shown);
		}
	}
}

void UTNWKMissionDirector::Broadcast(const FTNWKMissionEvent& Event)
{
	OnMissionEvent.Broadcast(Event);
	OnMissionEventBP.Broadcast(Event);
}

// ---------------------------------------------------------------------------------------------------------------
// Ticking

void UTNWKMissionDirector::Tick(float DeltaTime)
{
	AdvanceMissionTime(DeltaTime);
}

ETickableTickType UTNWKMissionDirector::GetTickableTickType() const
{
	return IsTemplate() ? ETickableTickType::Never : ETickableTickType::Conditional;
}

bool UTNWKMissionDirector::IsTickable() const
{
	return ActiveScript != nullptr && bHasPolledTriggers && !bRestarting;
}

TStatId UTNWKMissionDirector::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UTNWKMissionDirector, STATGROUP_TNWK);
}

UWorld* UTNWKMissionDirector::GetTickableGameObjectWorld() const
{
	const UGameInstance* Instance = GetGameInstance();
	return Instance ? Instance->GetWorld() : nullptr;
}

// ---------------------------------------------------------------------------------------------------------------
// Writes: every runtime call is made here, inside the write scope (D-WS-02).

FTNWKRuntimeResult UTNWKMissionDirector::WriteStart(FName MissionId)
{
	++RuntimeCallCount;
	FTNWKMissionWriteScope Scope(TEXT("StartMission"));
	const FTNWKRuntimeResult Result = Services.Runtime->StartMission(MissionId);
	if (Result.bOk)
	{
		++WriteSerial;
	}
	return Result;
}

FTNWKRuntimeResult UTNWKMissionDirector::WriteReachStage(FName StageId)
{
	++RuntimeCallCount;
	FTNWKMissionWriteScope Scope(TEXT("ReachStage"));
	const FTNWKRuntimeResult Result = Services.Runtime->ReachStage(StageId);
	if (Result.bOk)
	{
		++WriteSerial;
	}
	return Result;
}

FTNWKRuntimeResult UTNWKMissionDirector::WriteChoose(FName Flag, const FTNWKChoiceValue& Value)
{
	++RuntimeCallCount;
	FTNWKMissionWriteScope Scope(TEXT("Choose"));
	const FTNWKRuntimeResult Result = Services.Runtime->Choose(Flag, Value);
	if (Result.bOk)
	{
		++WriteSerial;
	}
	return Result;
}

FTNWKRuntimeResult UTNWKMissionDirector::WriteChooseApproach(FName ApproachId)
{
	++RuntimeCallCount;
	FTNWKMissionWriteScope Scope(TEXT("ChooseApproach"));
	const FTNWKRuntimeResult Result = Services.Runtime->ChooseApproach(ApproachId);
	if (Result.bOk)
	{
		++WriteSerial;
	}
	return Result;
}

FTNWKRuntimeResult UTNWKMissionDirector::WriteComplete()
{
	++RuntimeCallCount;
	FTNWKMissionWriteScope Scope(TEXT("CompleteMission"));
	const FTNWKRuntimeResult Result = Services.Runtime->CompleteMission();
	if (Result.bOk)
	{
		++WriteSerial;
	}
	return Result;
}

FTNWKRestartResult UTNWKMissionDirector::WriteFail(FName Reason)
{
	++RuntimeCallCount;
	FTNWKMissionWriteScope Scope(TEXT("FailMission"));
	return Services.Runtime->FailMission(Reason);
}

FTNWKRestartResult UTNWKMissionDirector::WriteReturnToCheckpoint()
{
	++RuntimeCallCount;
	FTNWKMissionWriteScope Scope(TEXT("ReturnToCheckpoint"));
	return Services.Runtime->ReturnToCheckpoint();
}

FTNWKRuntimeResult UTNWKMissionDirector::WriteAbandon()
{
	++RuntimeCallCount;
	FTNWKMissionWriteScope Scope(TEXT("AbandonMission"));
	return Services.Runtime->AbandonMission();
}

FTNWKConductResult UTNWKMissionDirector::WriteConduct(const FTNWKConductReport& Report)
{
	++RuntimeCallCount;
	FTNWKMissionWriteScope Scope(TEXT("RecordConduct"));
	const FTNWKConductResult Result = Services.Runtime->RecordConduct(Report);
	if (Result.Result.bOk && !Result.bFail)
	{
		// A recorded conduct item is a journal write: anchors registered before it are no longer valid.
		++WriteSerial;
	}
	return Result;
}
