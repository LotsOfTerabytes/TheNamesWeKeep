#pragma once

#include "CoreMinimal.h"
#include "WorldState/TNWKLayerPredicate.h"

class UTNWKStorySubsystem;
class UWorldStateDirector;
struct FStoryBeat;
struct FStoryCoreValue;

/**
 * US-WLD-02's story view (ITNWKLayerPredicateContext) over the narrative core's IStoryState. Read-only: the world
 * never writes story state (D-WS-02). Lives in TNWKGame so TNWKWorld never depends on TNWKStory.
 */
class FTNWKStoryLayerContext final : public ITNWKLayerPredicateContext
{
public:
    FTNWKStoryLayerContext(UTNWKStorySubsystem* InStory, UWorldStateDirector* InDirector);

    virtual FTNWKBeatPosition GetBeatPosition() const override;
    virtual bool TryGetFlag(FName Flag, FName& OutValue) const override;
    virtual bool TryGetFact(FName Fact, FName& OutValue) const override;

    /**
     * Maps the narrative beat onto the world's beat position: `M` is 2i and `M+` is 2i + 1, with i the mission's
     * index in the catalogue's RequiredMissionOrder (falling back to the beat's own ordinal, which uses the same
     * rule). NewGame maps to P01 running, so the yard is dressed for the first mission before it starts; a proof-
     * of-concept choice for world-streaming to confirm.
     */
    static FTNWKBeatPosition ToBeatPosition(const FStoryBeat& Beat, TConstArrayView<FName> RequiredMissionOrder);

    /** A story value as the layer predicate compares it: its JSON text (`true`, `3`, `lease`). */
    static FName ToName(const FStoryCoreValue& Value);

private:
    TWeakObjectPtr<UTNWKStorySubsystem> Story;
    TWeakObjectPtr<UWorldStateDirector> Director;
};
