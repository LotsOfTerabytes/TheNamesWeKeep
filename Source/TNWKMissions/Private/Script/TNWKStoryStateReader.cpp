// The Names We Keep: unofficial fan concept. Mission scripting toolkit (US-GPL-01).

#include "Script/TNWKStoryStateReader.h"
#include "WorldState/StoryContent.h"
#include "WorldState/StoryCoreTypes.h"
#include "WorldState/StoryState.h"

namespace
{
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

bool FTNWKStoryStateReader::GetChoiceValue(FName Flag, FTNWKChoiceValue& OutValue) const
{
	const TOptional<FStoryCoreValue> Value = State.Outcome(Flag);
	if (!Value.IsSet() || !Value->IsSet())
	{
		return false;
	}
	OutValue = ToChoiceValue(Value.GetValue());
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

bool FTNWKStoryStateReader::EvaluateCondition(FName ConditionKey) const
{
	const FString Key = ConditionKey.ToString();
	FString Kind;
	FString Rest;
	if (!Key.Split(TEXT(":"), &Kind, &Rest))
	{
		UE_LOG(LogTNWKMissions, Warning, TEXT("Unknown story condition key '%s'."), *Key);
		return false;
	}

	if (Kind == TEXT("fact"))
	{
		const TOptional<FStoryCoreValue> Fact = State.Fact(FName(*Rest));
		if (!Fact.IsSet() || !Fact->IsSet())
		{
			return false;
		}
		return !(Fact->Type == EStoryCoreValueType::Bool && !Fact->bBool);
	}

	if (Kind == TEXT("outcome"))
	{
		FString Flag = Rest;
		FString Wanted;
		const bool bCompare = Rest.Split(TEXT("="), &Flag, &Wanted);
		const TOptional<FStoryCoreValue> Value = State.Outcome(FName(*Flag));
		if (!Value.IsSet() || !Value->IsSet())
		{
			return false;
		}
		if (!bCompare)
		{
			return true;
		}
		if (Value->IsList())
		{
			return Value->List.Contains(Wanted);
		}
		return Value->ToJsString().Equals(Wanted, ESearchCase::CaseSensitive);
	}

	if (Kind == TEXT("band"))
	{
		FString Track;
		FString Min;
		if (Rest.Split(TEXT(">="), &Track, &Min))
		{
			EStoryCoreBand MinBand;
			if (StoryCoreNames::ParseBand(Min, MinBand))
			{
				return static_cast<uint8>(State.Band(FName(*Track))) >= static_cast<uint8>(MinBand);
			}
		}
	}

	UE_LOG(LogTNWKMissions, Warning, TEXT("Unknown story condition key '%s'."), *Key);
	return false;
}
