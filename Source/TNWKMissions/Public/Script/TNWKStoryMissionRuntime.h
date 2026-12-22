// The Names We Keep: unofficial fan concept. Mission scripting toolkit (US-GPL-01) over the story core (US-NAR-02).
// ITNWKMissionRuntime answered by FStoryJournalState: the one adapter through which missions change story state.
// Stands in for US-NAR-04's runtime subsystem; every rule (order, refusals, checkpoints) is FStoryWorld's own.

#pragma once

#include "CoreMinimal.h"
#include "Script/TNWKMissionServices.h"

class FStoryJournalState;
struct FStoryCallResult;
class FStoryWorld;

class TNWKMISSIONS_API FTNWKStoryMissionRuntime final : public ITNWKMissionRuntime
{
public:
	/** State must outlive this runtime; the game instance owns both. */
	explicit FTNWKStoryMissionRuntime(FStoryJournalState& InState);

	virtual FTNWKRuntimeResult StartMission(FName MissionId) override;
	virtual FTNWKRuntimeResult ReachStage(FName StageId) override;
	virtual FTNWKRuntimeResult Choose(FName Flag, const FTNWKChoiceValue& Value) override;
	virtual FTNWKRuntimeResult ChooseApproach(FName ApproachId) override;
	virtual FTNWKRuntimeResult CompleteMission() override;
	virtual FTNWKRestartResult FailMission(FName Reason) override;
	virtual FTNWKRuntimeResult AbandonMission() override;
	virtual FTNWKConductResult RecordConduct(const FTNWKConductReport& Report) override;

private:
	FStoryCallResult Write(TFunctionRef<FStoryCallResult(FStoryWorld&)> Call);

	FStoryJournalState& State;
};
