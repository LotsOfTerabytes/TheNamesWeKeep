#pragma once

#include "CoreMinimal.h"
#include "Misc/DateTime.h"
#include "Templates/Function.h"

class ITNWKLayerPredicateContext;

/**
 * Everything the living world reads from other departments, as plain functions, so TNWKWorld never depends on TNWKStory
 * or TNWKUI (docs/backlog/README.md, contracts: IStoryState and the Cover API). The wiring module fills it once and
 * hands it to UTNWKWorldChangeSubsystem::Wire. Any function may be left empty; the matching behaviour then waits.
 */
struct FTNWKWorldFeed
{
    /** The story date (IStoryState::StoryDate). False while unknown. */
    TFunction<bool(FDateTime& OutDate)> StoryDate;

    /** The running mission's bible ID, or NAME_None between missions. */
    TFunction<FName()> RunningMission;

    /** Which variant of an objects.json object shows (IStoryState::Resolve). False for an unknown object. */
    TFunction<bool(FName ObjectId, FName& OutVariantId)> ResolveVariant;

    /** The World State Director's own story view, for Prefetch. Must live as long as the feed. */
    const ITNWKLayerPredicateContext* StoryView = nullptr;

    /** Cover API: true only while the screen is fully covered. */
    TFunction<bool()> IsCovered;

    /** Cover API: fades to a cover, registers named work on it and ends it when ready. Returns the work's id, 0 for none. */
    TFunction<int32(FName WorkName, bool bSeasonChange)> BeginCoverWork;

    /** Cover API: reports that work done, which lets the cover go. */
    TFunction<void(int32 WorkId)> CompleteCoverWork;
};
