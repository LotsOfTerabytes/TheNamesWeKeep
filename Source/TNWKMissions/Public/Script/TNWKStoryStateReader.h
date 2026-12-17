// The Names We Keep: unofficial fan concept. Mission scripting toolkit (US-GPL-01).
// The director's story reads, answered by narrative-systems' IStoryState and the loaded FStoryContent.
// Reads only: nothing here can write story state (D-WS-02).

#pragma once

#include "CoreMinimal.h"
#include "Script/TNWKMissionServices.h"

class IStoryState;
class FStoryContent;

class TNWKMISSIONS_API FTNWKStoryStateReader final : public ITNWKMissionStoryReader
{
public:
	/** State must outlive this reader; the game instance owns both. */
	FTNWKStoryStateReader(const IStoryState& InState, TSharedRef<const FStoryContent> InContent);

	virtual bool GetMissionRecord(FName MissionId, FTNWKMissionRecordView& OutRecord) const override;
	/** IStoryState::GetMission. */
	virtual bool GetMissionState(FName MissionId, FTNWKMissionStateView& OutState) const override;
	virtual TArray<FString> WhyNotStart(FName MissionId) const override;
	virtual TArray<FTNWKExpiringArcView> GetExpiringArcs(FName BeforeMission) const override;
	/** IStoryState::CompileCondition; the ID is the handle's index. */
	virtual FTNWKConditionId CompileCondition(const FString& ConditionJson, FString* OutError = nullptr) const override;
	/** IStoryState::EvaluateCondition by handle. */
	virtual bool EvaluateCondition(FTNWKConditionId Condition) const override;

private:
	const IStoryState& State;
	TSharedRef<const FStoryContent> Content;
};
