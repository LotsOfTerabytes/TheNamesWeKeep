#pragma once

#include "CoreMinimal.h"
#include "Lines/TNWKLineConditionSource.h"

class UTNWKStorySubsystem;

/**
 * audio-dialogue's line condition seam (ITNWKLineConditionSource, US-AUD-02) over IStoryState::CompileCondition and
 * EvaluateCondition, passing FStoryConditionHandle::Index through as the handle. Read only (D-WS-02).
 * Handles live as long as the story state, which the story subsystem keeps for the game instance's lifetime.
 */
class FTNWKLineConditionSourceAdapter final : public ITNWKLineConditionSource
{
public:
    explicit FTNWKLineConditionSourceAdapter(UTNWKStorySubsystem* InStory);

    virtual int32 Compile(const FString& ConditionJson, FString& OutError) const override;
    virtual bool Evaluate(int32 Handle) const override;

private:
    TWeakObjectPtr<UTNWKStorySubsystem> Story;
};
