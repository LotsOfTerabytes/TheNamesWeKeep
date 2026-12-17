// The Names We Keep: unofficial fan concept. Mission scripting toolkit (US-GPL-01).

#include "Script/TNWKStoryStateReader.h"
#include "WorldState/StoryContent.h"
#include "WorldState/StoryCoreTypes.h"
#include "WorldState/StoryState.h"

namespace
{
	ETNWKMissionStatus ToStatus(EStoryMissionStatus Status)
	{
		switch (Status)
		{
		case EStoryMissionStatus::Available: return ETNWKMissionStatus::Available;
		case EStoryMissionStatus::Active: return ETNWKMissionStatus::Active;
		case EStoryMissionStatus::Complete: return ETNWKMissionStatus::Complete;
		case EStoryMissionStatus::Expired: return ETNWKMissionStatus::Expired;
		case EStoryMissionStatus::Locked:
		default: return ETNWKMissionStatus::Locked;
		}
	}

	FTNWKChoiceValue ToChoiceValue(const FStoryCoreValue& Value)
	{
		switch (Value.Type)
		{
		case EStoryCoreValueType::Bool:
			return FTNWKChoiceValue::MakeBool(Value.bBool);
		case EStoryCoreValueType::List:
			return FTNWKChoiceValue::MakeList(Value.List);
		default:
			return FTNWKChoiceValue::MakeString(Value.ToJsString());
		}
	}
}

FTNWKStoryStateReader::FTNWKStoryStateReader(const IStoryState& InState, TSharedRef<const FStoryContent> InContent)
	: State(InState)
	, Content(MoveTemp(InContent))
{
}

bool FTNWKStoryStateReader::GetMissionRecord(FName MissionId, FTNWKMissionRecordView& OutRecord) const
{
	const FStoryMissionDef* Def = Content->FindMission(MissionId);
	if (Def == nullptr)
	{
		return false;
	}
	OutRecord = FTNWKMissionRecordView();
	OutRecord.Id = Def->Id;
	OutRecord.Title = Def->Title;
	OutRecord.Chapter = Def->Chapter;
	OutRecord.bRequired = Def->bRequired;
	OutRecord.Prerequisites = Def->Prerequisites;
	for (const FStoryStage& Stage : Def->Stages)
	{
		FTNWKMissionStageRecord& Out = OutRecord.Stages.AddDefaulted_GetRef();
		Out.Id = Stage.Id;
		Out.Objective = Stage.Objective;
		Out.bCheckpoint = Stage.bCheckpoint;
	}
	for (const FStoryApproach& Approach : Def->Approaches)
	{
		OutRecord.Approaches.Add(Approach.Id);
	}
	for (const FStoryChoiceDef& Choice : Def->Choices)
	{
		FTNWKMissionChoiceRecord& Out = OutRecord.Choices.AddDefaulted_GetRef();
		Out.Flag = Choice.Id;
		for (const FStoryCoreValue& Option : Choice.Options)
		{
			Out.Options.Add(Option.ToJsString());
		}
		Out.bMulti = Choice.bMulti;
		Out.MaxFromFlag = Choice.MaxFromFlag;
		Out.Presentation = Choice.Presentation;
	}
	OutRecord.FailureConditions = Def->FailureConditions;
	OutRecord.RestartFrom = Def->RestartFrom;
	OutRecord.bContinuous = Def->bContinuous;
	OutRecord.bWarnBefore = Def->bWarnBefore;
	return true;
}

bool FTNWKStoryStateReader::GetMissionState(FName MissionId, FTNWKMissionStateView& OutState) const
{
	FStoryMissionView View;
	if (!State.GetMission(MissionId, View))
	{
		return false;
	}
	OutState = FTNWKMissionStateView();
	OutState.Mission = View.Mission;
	OutState.Status = ToStatus(View.Status);
	OutState.Stage = View.Stage;
	for (const TPair<FName, FStoryCoreValue>& Outcome : View.Outcomes)
	{
		OutState.Outcomes.Emplace(Outcome.Key, ToChoiceValue(Outcome.Value));
	}
	return true;
}

TArray<FString> FTNWKStoryStateReader::WhyNotStart(FName MissionId) const
{
	return State.WhyNotStart(MissionId);
}

TArray<FTNWKExpiringArcView> FTNWKStoryStateReader::GetExpiringArcs(FName BeforeMission) const
{
	TArray<FTNWKExpiringArcView> Out;
	for (const FName& ArcId : State.ExpiringArcs(BeforeMission))
	{
		FTNWKExpiringArcView& View = Out.AddDefaulted_GetRef();
		View.ArcId = ArcId;
		const FStoryArcDef* Arc = Content->FindArc(ArcId);
		View.Title = Arc != nullptr ? Arc->Title : ArcId.ToString();
	}
	return Out;
}

FTNWKConditionId FTNWKStoryStateReader::CompileCondition(const FString& ConditionJson, FString* OutError) const
{
	const FStoryConditionHandle Handle = State.CompileCondition(ConditionJson, OutError);
	FTNWKConditionId Id;
	Id.Index = Handle.Index;
	return Id;
}

bool FTNWKStoryStateReader::EvaluateCondition(FTNWKConditionId Condition) const
{
	if (!Condition.IsValid())
	{
		return false;
	}
	FStoryConditionHandle Handle;
	Handle.Index = Condition.Index;
	return State.EvaluateCondition(Handle);
}
