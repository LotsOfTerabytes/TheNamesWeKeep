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
	virtual bool GetChoiceValue(FName Flag, FTNWKChoiceValue& OutValue) const override;
	virtual TArray<FString> WhyNotStart(FName MissionId) const override;
	virtual TArray<FTNWKExpiringArcView> GetExpiringArcs(FName BeforeMission) const override;

	/**
	 * Condition keys, until IStoryState exposes rules.js evalCond:
	 *   "fact:<id>"                 the fact holds and is not false
	 *   "outcome:<flag>"            the outcome or choice is recorded
	 *   "outcome:<flag>=<value>"    it equals, or as a list contains, the value (String(v) comparison)
	 *   "band:<track>>=mid|high"    the track's band is at least that
	 * Anything else is false and logged once.
	 */
	virtual bool EvaluateCondition(FName ConditionKey) const override;

private:
	const IStoryState& State;
	TSharedRef<const FStoryContent> Content;
};
