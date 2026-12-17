#pragma once

#include "CoreMinimal.h"
#include "Lines/TNWKLineStoryView.h"

class UTNWKStorySubsystem;

/**
 * audio-dialogue's read-only story seam (ITNWKLineStoryView, US-AUD-02/03) over the narrative core, because TNWKAudio
 * may not link TNWKStory. Facts and mission completion come from IStoryState (Fact, GetMission); nothing here
 * writes story state (D-WS-02).
 */
class FTNWKLineStoryViewAdapter final : public ITNWKLineStoryView
{
public:
    explicit FTNWKLineStoryViewAdapter(UTNWKStorySubsystem* InStory);

    virtual bool HasFact(FName FactId) const override;
    virtual bool IsMissionComplete(FName MissionId) const override;

private:
    TWeakObjectPtr<UTNWKStorySubsystem> Story;
};
