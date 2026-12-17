// The Names We Keep: unofficial fan concept. Mission scripting toolkit (US-GPL-01).

#include "Script/TNWKMissionTypes.h"

DEFINE_LOG_CATEGORY(LogTNWKMissions);

namespace TNWKMissionNames
{
	const FName MissionStart(TEXT("missionStart"));
	const FName ProtectedHarmed(TEXT("protected_harmed"));
	const FName AmosIncapacitated(TEXT("amos_incapacitated"));
	const FName NellIncapacitated(TEXT("nell_incapacitated"));
	const FName WitnessLost(TEXT("witness_lost"));
	const FName CoachEscapes(TEXT("coach_escapes"));
	const FName Archie(TEXT("archie"));

	bool IsNoTimerMission(FName MissionId)
	{
		static const FName NoTimer[] = { FName(TEXT("C2_05")), FName(TEXT("C5_04")), FName(TEXT("C6_01")), FName(TEXT("C6_05")) };
		for (const FName& Id : NoTimer)
		{
			if (Id == MissionId)
			{
				return true;
			}
		}
		return false;
	}

	bool IsUntimedChoiceMission(FName MissionId)
	{
		static const FName Untimed[] = { FName(TEXT("C2_05")), FName(TEXT("C6_01")), FName(TEXT("C6_05")) };
		for (const FName& Id : Untimed)
		{
			if (Id == MissionId)
			{
				return true;
			}
		}
		return false;
	}

	FString ApproachFlag(FName MissionId)
	{
		return MissionId.ToString().ToLower() + TEXT(".approach");
	}
}

int32 FTNWKMissionRecordView::FindStageIndex(FName StageId) const
{
	return Stages.IndexOfByPredicate([StageId](const FTNWKMissionStageRecord& Stage) { return Stage.Id == StageId; });
}

bool FTNWKMissionRecordView::IsCheckpointStage(FName StageId) const
{
	if (StageId == TNWKMissionNames::MissionStart)
	{
		return true;
	}
	const int32 Index = FindStageIndex(StageId);
	return Index != INDEX_NONE && Stages[Index].bCheckpoint;
}

bool FTNWKMissionRecordView::HasFailureCondition(FName Condition) const
{
	return FailureConditions.Contains(Condition);
}

bool FTNWKMissionRecordView::HasApproach(FName ApproachId) const
{
	return Approaches.Contains(ApproachId);
}

const FTNWKMissionChoiceRecord* FTNWKMissionRecordView::FindChoice(FName Flag) const
{
	return Choices.FindByPredicate([Flag](const FTNWKMissionChoiceRecord& Choice) { return Choice.Flag == Flag; });
}

const FTNWKChoiceValue* FTNWKMissionStateView::FindOutcome(FName Flag) const
{
	for (const TPair<FName, FTNWKChoiceValue>& Outcome : Outcomes)
	{
		if (Outcome.Key == Flag)
		{
			return &Outcome.Value;
		}
	}
	return nullptr;
}

FTNWKChoiceValue FTNWKChoiceValue::MakeString(const FString& In)
{
	FTNWKChoiceValue V;
	V.Type = ETNWKChoiceValueType::String;
	V.String = In;
	return V;
}

FTNWKChoiceValue FTNWKChoiceValue::MakeBool(bool bIn)
{
	FTNWKChoiceValue V;
	V.Type = ETNWKChoiceValueType::Bool;
	V.bBool = bIn;
	return V;
}

FTNWKChoiceValue FTNWKChoiceValue::MakeList(const TArray<FString>& In)
{
	FTNWKChoiceValue V;
	V.Type = ETNWKChoiceValueType::List;
	V.List = In;
	return V;
}

FString FTNWKChoiceValue::ToRecordString() const
{
	switch (Type)
	{
	case ETNWKChoiceValueType::Bool:
		return bBool ? TEXT("true") : TEXT("false");
	case ETNWKChoiceValueType::List:
		return FString::Join(List, TEXT(","));
	case ETNWKChoiceValueType::String:
	default:
		return String;
	}
}

bool FTNWKChoiceValue::operator==(const FTNWKChoiceValue& Other) const
{
	if (Type != Other.Type)
	{
		return false;
	}
	switch (Type)
	{
	case ETNWKChoiceValueType::Bool:
		return bBool == Other.bBool;
	case ETNWKChoiceValueType::List:
		return List == Other.List;
	case ETNWKChoiceValueType::String:
	default:
		return String.Equals(Other.String, ESearchCase::CaseSensitive);
	}
}

FTNWKMissionSignal FTNWKMissionSignal::Named(FName InName)
{
	FTNWKMissionSignal S;
	S.Kind = ETNWKSignalKind::Named;
	S.Id = InName;
	return S;
}

FTNWKMissionSignal FTNWKMissionSignal::Volume(FName VolumeId, FName Who, bool bExited)
{
	FTNWKMissionSignal S;
	S.Kind = bExited ? ETNWKSignalKind::VolumeExited : ETNWKSignalKind::VolumeEntered;
	S.Id = VolumeId;
	S.Instigator = Who;
	return S;
}

FTNWKMissionSignal FTNWKMissionSignal::Interactable(FName InteractableId, FName InState)
{
	FTNWKMissionSignal S;
	S.Kind = ETNWKSignalKind::InteractableState;
	S.Id = InteractableId;
	S.State = InState;
	return S;
}

FTNWKMissionSignal FTNWKMissionSignal::Conversation(FName ConversationId, FName EventName)
{
	FTNWKMissionSignal S;
	S.Kind = ETNWKSignalKind::ConversationEvent;
	S.Id = ConversationId;
	S.State = EventName;
	return S;
}

FTNWKMissionSignal FTNWKMissionSignal::Scene(FName SceneId, FName EventName)
{
	FTNWKMissionSignal S;
	S.Kind = ETNWKSignalKind::SceneEvent;
	S.Id = SceneId;
	S.State = EventName;
	return S;
}

FTNWKMissionSignal FTNWKMissionSignal::Actor(FName RoleId, ETNWKActorState InState)
{
	FTNWKMissionSignal S;
	S.Kind = ETNWKSignalKind::ActorState;
	S.Id = RoleId;
	S.ActorState = InState;
	return S;
}

namespace
{
	thread_local int32 GTNWKWriteScopeDepth = 0;
	thread_local const TCHAR* GTNWKWriteScopeCall = nullptr;
}

FTNWKMissionWriteScope::FTNWKMissionWriteScope(const TCHAR* InCall)
	: PreviousCall(GTNWKWriteScopeCall)
{
	++GTNWKWriteScopeDepth;
	GTNWKWriteScopeCall = InCall;
}

FTNWKMissionWriteScope::~FTNWKMissionWriteScope()
{
	--GTNWKWriteScopeDepth;
	GTNWKWriteScopeCall = PreviousCall;
}

bool FTNWKMissionWriteScope::IsActive()
{
	return GTNWKWriteScopeDepth > 0;
}

const TCHAR* FTNWKMissionWriteScope::CurrentCall()
{
	return GTNWKWriteScopeCall ? GTNWKWriteScopeCall : TEXT("");
}
