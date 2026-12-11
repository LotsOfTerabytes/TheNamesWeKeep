// The Names We Keep: unofficial fan concept. Narrow, read-only story seam for line selection (US-AUD-02, DLG-10).
#pragma once

#include "CoreMinimal.h"

/**
 * What line selection may ask of the story. Every member is const and there is no writer anywhere on the seam,
 * so selecting a line can never alter a story fact or outcome (D-WS-02). narrative-systems' `IStoryState` is
 * adapted to this interface by the owner of the game-instance wiring once `IStoryState` lands (US-NAR-01);
 * TNWKAudio itself never links the mission runtime API.
 */
class ITNWKLineStoryView
{
public:
    virtual ~ITNWKLineStoryView() = default;

    /** True once the fact is established (facts come from completed missions, `world-state/data/facts.json`). */
    virtual bool HasFact(FName FactId) const = 0;

    /** True once the bible mission (`C2_05`) is complete. */
    virtual bool IsMissionComplete(FName MissionId) const = 0;
};
