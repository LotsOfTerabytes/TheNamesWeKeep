// The Names We Keep: unofficial fan concept. Mission scripting toolkit (US-GPL-01).

#include "Script/TNWKMissionScriptLint.h"
#include "Script/TNWKEncounterAsset.h"
#include "Script/TNWKMissionScriptAsset.h"
#include "Script/TNWKMissionServices.h"
#include "Script/TNWKMissionTriggers.h"

namespace TNWKMissionLintRules
{
	const FName MissionIdMismatch(TEXT("MissionIdMismatch"));
	const FName UnboundStage(TEXT("UnboundStage"));
	const FName UnknownStage(TEXT("UnknownStage"));
	const FName StageOrder(TEXT("StageOrder"));
	const FName StageWithoutObjective(TEXT("StageWithoutObjective"));
	const FName UnboundApproach(TEXT("UnboundApproach"));
	const FName UnknownApproach(TEXT("UnknownApproach"));
	const FName UnboundChoice(TEXT("UnboundChoice"));
	const FName UnknownChoice(TEXT("UnknownChoice"));
	const FName UnboundFailureCondition(TEXT("UnboundFailureCondition"));
	const FName UnknownFailureCondition(TEXT("UnknownFailureCondition"));
	const FName UnboundRestartFrom(TEXT("UnboundRestartFrom"));
	const FName MissingTrigger(TEXT("MissingTrigger"));
	const FName ArchieInCombatEncounter(TEXT("ArchieInCombatEncounter"));
	const FName EncounterOverCap(TEXT("EncounterOverCap"));
	const FName TimerNotAllowed(TEXT("TimerNotAllowed"));
	const FName TimerInProtectedMission(TEXT("TimerInProtectedMission"));
	const FName TimedFailInRescue(TEXT("TimedFailInRescue"));
	const FName TimedChoice(TEXT("TimedChoice"));
	const FName AnchorOutsideCheckpointStage(TEXT("AnchorOutsideCheckpointStage"));
	const FName AnchorAfterWrite(TEXT("AnchorAfterWrite"));
	const FName ContinuesIntoInvalid(TEXT("ContinuesIntoInvalid"));
	const FName ConditionCompileError(TEXT("ConditionCompileError"));
}

FString FTNWKScriptIssue::ToString() const
{
	return FString::Printf(TEXT("[%s] %s %s%s%s: %s"),
		Severity == ETNWKLintSeverity::Error ? TEXT("error") : TEXT("warning"),
		*Rule.ToString(),
		*MissionId.ToString(),
		StageId.IsNone() ? TEXT("") : TEXT(" stage "),
		StageId.IsNone() ? TEXT("") : *StageId.ToString(),
		*Message);
}

namespace
{
	struct FLintContext
	{
		const UTNWKMissionScriptAsset& Script;
		const FTNWKMissionRecordView& Record;
		TArray<FTNWKScriptIssue>& Issues;

		void Add(FName Rule, FName Stage, const FString& Message, ETNWKLintSeverity Severity = ETNWKLintSeverity::Error)
		{
			FTNWKScriptIssue& Issue = Issues.AddDefaulted_GetRef();
			Issue.Rule = Rule;
			Issue.Severity = Severity;
			Issue.MissionId = Script.MissionId;
			Issue.StageId = Stage;
			Issue.Message = Message;
		}
	};

	bool IsTimed(const UTNWKMissionTrigger* Trigger)
	{
		return Trigger != nullptr && Trigger->IsTimed();
	}

	void CheckStages(FLintContext& L)
	{
		const UTNWKMissionScriptAsset& S = L.Script;
		const FTNWKMissionRecordView& R = L.Record;

		for (const FTNWKMissionStageRecord& Stage : R.Stages)
		{
			if (S.FindStageIndex(Stage.Id) == INDEX_NONE)
			{
				L.Add(TNWKMissionLintRules::UnboundStage, Stage.Id, TEXT("record stage has no script stage"));
			}
		}

		int32 LastRecordIndex = INDEX_NONE;
		for (const FTNWKStageScript& Stage : S.Stages)
		{
			const int32 RecordIndex = R.FindStageIndex(Stage.StageId);
			if (RecordIndex == INDEX_NONE)
			{
				L.Add(TNWKMissionLintRules::UnknownStage, Stage.StageId, TEXT("script stage is not in the record"));
				continue;
			}
			if (RecordIndex < LastRecordIndex)
			{
				L.Add(TNWKMissionLintRules::StageOrder, Stage.StageId, TEXT("script stages must follow the record's order"));
			}
			LastRecordIndex = FMath::Max(LastRecordIndex, RecordIndex);

			bool bHasRequired = false;
			for (const FTNWKObjectiveScript& Objective : Stage.Objectives)
			{
				if (Objective.CompleteWhen == nullptr)
				{
					L.Add(TNWKMissionLintRules::MissingTrigger, Stage.StageId,
						FString::Printf(TEXT("objective '%s' has no trigger"), *Objective.ObjectiveId.ToString()));
				}
				bHasRequired |= !Objective.bOptional;
				if (!Objective.RequiredApproach.IsNone() && !R.HasApproach(Objective.RequiredApproach))
				{
					L.Add(TNWKMissionLintRules::UnknownApproach, Stage.StageId,
						FString::Printf(TEXT("objective '%s' needs approach '%s', which the record lacks"),
							*Objective.ObjectiveId.ToString(), *Objective.RequiredApproach.ToString()));
				}
			}
			if (!bHasRequired)
			{
				L.Add(TNWKMissionLintRules::StageWithoutObjective, Stage.StageId,
					TEXT("no required objective; the stage completes as soon as it is reached"), ETNWKLintSeverity::Warning);
			}

			const bool bCheckpoint = R.IsCheckpointStage(Stage.StageId);
			if (Stage.RestartAnchors.Num() > 0 && !bCheckpoint)
			{
				L.Add(TNWKMissionLintRules::AnchorOutsideCheckpointStage, Stage.StageId,
					TEXT("restart anchors belong only in checkpoint stages"));
			}
			if (Stage.RestartAnchors.Num() > 0 && bCheckpoint)
			{
				const bool bWritesInStage = S.Choices.ContainsByPredicate([&Stage](const FTNWKChoiceBinding& C) { return C.StageId == Stage.StageId; });
				if (bWritesInStage)
				{
					L.Add(TNWKMissionLintRules::AnchorAfterWrite, Stage.StageId,
						TEXT("a choice is written in this stage; anchors offered after it are refused at runtime"), ETNWKLintSeverity::Warning);
				}
			}

			for (const TObjectPtr<UTNWKEncounterAsset>& Encounter : Stage.Encounters)
			{
				if (Encounter == nullptr)
				{
					continue;
				}
				if (Encounter->bCombatSpace && Encounter->ContainsCharacter(TNWKMissionNames::Archie))
				{
					L.Add(TNWKMissionLintRules::ArchieInCombatEncounter, Stage.StageId,
						FString::Printf(TEXT("encounter '%s' is a combat space and lists archie (D-CH-15)"), *Encounter->EncounterId.ToString()));
				}
				if (Encounter->CountActors() > Encounter->PopulationCap)
				{
					L.Add(TNWKMissionLintRules::EncounterOverCap, Stage.StageId,
						FString::Printf(TEXT("encounter '%s' has %d actors over a cap of %d"),
							*Encounter->EncounterId.ToString(), Encounter->CountActors(), Encounter->PopulationCap));
				}
				for (const FTNWKSpawnGroup& Group : Encounter->Groups)
				{
					for (const FTNWKEncounterRole& Role : Group.Roles)
					{
						if (Role.bEssential && !Role.LossCondition.IsNone() && !R.HasFailureCondition(Role.LossCondition))
						{
							L.Add(TNWKMissionLintRules::UnknownFailureCondition, Stage.StageId,
								FString::Printf(TEXT("role '%s' raises '%s', which the record does not list"),
									*Role.RoleId.ToString(), *Role.LossCondition.ToString()));
						}
					}
				}
			}
		}

		if (R.RestartFrom != TNWKMissionNames::MissionStart
			&& (!R.IsCheckpointStage(R.RestartFrom) || S.FindStageIndex(R.RestartFrom) == INDEX_NONE))
		{
			L.Add(TNWKMissionLintRules::UnboundRestartFrom, R.RestartFrom,
				TEXT("restartFrom must be missionStart or a checkpoint stage bound in the script"));
		}
	}

	void CheckApproachesAndChoices(FLintContext& L)
	{
		const UTNWKMissionScriptAsset& S = L.Script;
		const FTNWKMissionRecordView& R = L.Record;

		for (const FName& Approach : R.Approaches)
		{
			if (!S.Approaches.ContainsByPredicate([Approach](const FTNWKApproachBinding& B) { return B.ApproachId == Approach; }))
			{
				L.Add(TNWKMissionLintRules::UnboundApproach, NAME_None, FString::Printf(TEXT("approach '%s' is not bound"), *Approach.ToString()));
			}
		}
		for (const FTNWKApproachBinding& Binding : S.Approaches)
		{
			if (!R.HasApproach(Binding.ApproachId))
			{
				L.Add(TNWKMissionLintRules::UnknownApproach, NAME_None, FString::Printf(TEXT("approach '%s' is not in the record"), *Binding.ApproachId.ToString()));
			}
			if (Binding.When == nullptr)
			{
				L.Add(TNWKMissionLintRules::MissingTrigger, NAME_None, FString::Printf(TEXT("approach '%s' has no trigger"), *Binding.ApproachId.ToString()));
			}
		}

		for (const FTNWKMissionChoiceRecord& Choice : R.Choices)
		{
			if (!S.Choices.ContainsByPredicate([&Choice](const FTNWKChoiceBinding& B) { return B.Flag == Choice.Flag; }))
			{
				L.Add(TNWKMissionLintRules::UnboundChoice, NAME_None, FString::Printf(TEXT("choice '%s' is not bound"), *Choice.Flag.ToString()));
			}
		}
		for (const FTNWKChoiceBinding& Binding : S.Choices)
		{
			if (R.FindChoice(Binding.Flag) == nullptr)
			{
				L.Add(TNWKMissionLintRules::UnknownChoice, Binding.StageId, FString::Printf(TEXT("choice '%s' is not in the record"), *Binding.Flag.ToString()));
			}
			if (!Binding.StageId.IsNone() && R.FindStageIndex(Binding.StageId) == INDEX_NONE)
			{
				L.Add(TNWKMissionLintRules::UnknownStage, Binding.StageId, FString::Printf(TEXT("choice '%s' names a stage the record lacks"), *Binding.Flag.ToString()));
			}
			if (!Binding.bCommittedByCode && Binding.Options.Num() == 0)
			{
				L.Add(TNWKMissionLintRules::MissingTrigger, Binding.StageId, FString::Printf(TEXT("choice '%s' has no option bindings"), *Binding.Flag.ToString()));
			}
			for (const FTNWKChoiceOptionBinding& Option : Binding.Options)
			{
				if (Option.When == nullptr && !Binding.bCommittedByCode)
				{
					L.Add(TNWKMissionLintRules::MissingTrigger, Binding.StageId,
						FString::Printf(TEXT("choice '%s' option '%s' has no trigger"), *Binding.Flag.ToString(), *Option.Value.ToRecordString()));
				}
				if (IsTimed(Option.When) && TNWKMissionNames::IsUntimedChoiceMission(S.MissionId))
				{
					L.Add(TNWKMissionLintRules::TimedChoice, Binding.StageId,
						FString::Printf(TEXT("choice '%s' is timed; never in C2_05, C6_01 or C6_05 (DLG-11)"), *Binding.Flag.ToString()));
				}
			}
		}
	}

	void CheckFailure(FLintContext& L)
	{
		const UTNWKMissionScriptAsset& S = L.Script;
		const FTNWKMissionRecordView& R = L.Record;
		const bool bAnyRescue = S.Stages.ContainsByPredicate([](const FTNWKStageScript& St) { return St.bRescue; });

		for (const FTNWKFailRule& Rule : S.FailRules)
		{
			if (!R.HasFailureCondition(Rule.Condition))
			{
				L.Add(TNWKMissionLintRules::UnknownFailureCondition, NAME_None,
					FString::Printf(TEXT("fail rule for '%s', which the record does not list"), *Rule.Condition.ToString()));
			}
			if (Rule.Detector == nullptr)
			{
				L.Add(TNWKMissionLintRules::MissingTrigger, NAME_None, FString::Printf(TEXT("fail rule '%s' has no detector"), *Rule.Condition.ToString()));
			}
			if (!IsTimed(Rule.Detector))
			{
				continue;
			}
			bool bInRescue = TNWKMissionNames::IsNoTimerMission(S.MissionId);
			if (Rule.ActiveInStages.Num() == 0)
			{
				bInRescue |= bAnyRescue;
			}
			for (const FName& StageId : Rule.ActiveInStages)
			{
				const FTNWKStageScript* Stage = S.FindStage(StageId);
				bInRescue |= Stage != nullptr && Stage->bRescue;
			}
			if (bInRescue)
			{
				L.Add(TNWKMissionLintRules::TimedFailInRescue, NAME_None,
					FString::Printf(TEXT("fail rule '%s' is timed in a rescue (INT-13)"), *Rule.Condition.ToString()));
			}
		}

		for (const FName& Condition : R.FailureConditions)
		{
			if (Condition == TNWKMissionNames::ProtectedHarmed)
			{
				continue; // Bound by recordConduct through ReportConduct.
			}
			bool bBound = S.FailRules.ContainsByPredicate([Condition](const FTNWKFailRule& Rule) { return Rule.Condition == Condition; });
			for (const FTNWKStageScript& Stage : S.Stages)
			{
				for (const TObjectPtr<UTNWKEncounterAsset>& Encounter : Stage.Encounters)
				{
					if (Encounter == nullptr)
					{
						continue;
					}
					for (const FTNWKSpawnGroup& Group : Encounter->Groups)
					{
						bBound |= Group.Roles.ContainsByPredicate([Condition](const FTNWKEncounterRole& Role)
						{
							return Role.bEssential && Role.LossCondition == Condition;
						});
					}
				}
			}
			if (!bBound)
			{
				L.Add(TNWKMissionLintRules::UnboundFailureCondition, NAME_None,
					FString::Printf(TEXT("failure condition '%s' has no detector or essential role"), *Condition.ToString()));
			}
		}
	}

	void CheckConditions(FLintContext& L, const ITNWKMissionStoryReader* Reader)
	{
		L.Script.ForEachTrigger([&L, Reader](const UTNWKMissionTrigger& Trigger, FName StageId)
		{
			const UTNWKTrigger_StoryCondition* Condition = Cast<UTNWKTrigger_StoryCondition>(&Trigger);
			if (Condition == nullptr)
			{
				return;
			}
			if (Condition->ConditionJson.TrimStartAndEnd().IsEmpty())
			{
				L.Add(TNWKMissionLintRules::ConditionCompileError, StageId, TEXT("story condition is empty"));
				return;
			}
			if (Reader == nullptr)
			{
				return;
			}
			FString Error;
			if (!Reader->CompileCondition(Condition->ConditionJson, &Error).IsValid())
			{
				L.Add(TNWKMissionLintRules::ConditionCompileError, StageId,
					FString::Printf(TEXT("story condition %s does not compile: %s"), *Condition->ConditionJson, *Error));
			}
		});
	}

	void CheckTimers(FLintContext& L)
	{
		const UTNWKMissionScriptAsset& S = L.Script;
		if (S.bTimersAllowed && TNWKMissionNames::IsNoTimerMission(S.MissionId))
		{
			L.Add(TNWKMissionLintRules::TimerInProtectedMission, NAME_None,
				TEXT("timers are never allowed in C2_05, C5_04, C6_01 or C6_05 (INT-13, DLG-11)"));
		}
		if (S.bTimersAllowed)
		{
			return;
		}
		auto Flag = [&L](const UTNWKMissionTrigger* Trigger, FName Stage, const TCHAR* Where)
		{
			if (IsTimed(Trigger))
			{
				L.Add(TNWKMissionLintRules::TimerNotAllowed, Stage, FString::Printf(TEXT("%s uses a timer, but the mission is not on the timer allow list"), Where));
			}
		};
		for (const FTNWKStageScript& Stage : S.Stages)
		{
			Flag(Stage.EnterWhen, Stage.StageId, TEXT("stage entry"));
			for (const FTNWKObjectiveScript& Objective : Stage.Objectives)
			{
				Flag(Objective.CompleteWhen, Stage.StageId, TEXT("an objective"));
			}
		}
		for (const FTNWKFailRule& Rule : S.FailRules)
		{
			Flag(Rule.Detector, NAME_None, TEXT("a fail rule"));
		}
		for (const FTNWKApproachBinding& Binding : S.Approaches)
		{
			Flag(Binding.When, NAME_None, TEXT("an approach"));
		}
		for (const FTNWKChoiceBinding& Binding : S.Choices)
		{
			for (const FTNWKChoiceOptionBinding& Option : Binding.Options)
			{
				Flag(Option.When, Binding.StageId, TEXT("a choice"));
			}
		}
	}
}

bool FTNWKMissionScriptLint::Run(const UTNWKMissionScriptAsset& Script, const FTNWKMissionRecordView& Record, TArray<FTNWKScriptIssue>& OutIssues,
	const ITNWKMissionStoryReader* Reader)
{
	const int32 Before = OutIssues.Num();
	FLintContext L{ Script, Record, OutIssues };

	if (Script.MissionId != Record.Id)
	{
		L.Add(TNWKMissionLintRules::MissionIdMismatch, NAME_None,
			FString::Printf(TEXT("script is for %s but the record is %s"), *Script.MissionId.ToString(), *Record.Id.ToString()));
	}
	CheckStages(L);
	CheckApproachesAndChoices(L);
	CheckFailure(L);
	CheckTimers(L);
	CheckConditions(L, Reader);
	if (!Script.ContinuesInto.IsNone() && !Record.bContinuous)
	{
		L.Add(TNWKMissionLintRules::ContinuesIntoInvalid, NAME_None, TEXT("only a continuous record may continue into another mission"));
	}

	for (int32 i = Before; i < OutIssues.Num(); ++i)
	{
		if (OutIssues[i].Severity == ETNWKLintSeverity::Error)
		{
			return false;
		}
	}
	return true;
}

bool FTNWKMissionScriptLint::HasRule(const TArray<FTNWKScriptIssue>& Issues, FName Rule)
{
	return Issues.ContainsByPredicate([Rule](const FTNWKScriptIssue& Issue) { return Issue.Rule == Rule; });
}
