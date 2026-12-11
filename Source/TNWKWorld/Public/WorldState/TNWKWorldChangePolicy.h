#pragma once

#include "CoreMinimal.h"
#include "WorldState/TNWKWorldStateResolver.h"

class UWorldStateDirector;

/** Why the Director produced a change set; picks the policy (WORLD_STREAMING_ARCHITECTURE.md §2, change policy). */
enum class EWorldStateChangeReason : uint8
{
    /** A beat change: applied under Cover. */
    Beat,
    /** An outcome set in free roam: applied Out of sight. */
    Outcome,
    /** A story-date change: the season source's layers. */
    Date,
    /** A save load or a new game: applied while the load screen shows. */
    Load,
    /** The `tnwk.World.Beat` picker (Development builds only). */
    Debug
};

TNWKWORLD_API const TCHAR* LexToString(EWorldStateChangeReason InReason);

/** The layers to add and remove to move from the last applied state to Target. Derived; never saved. */
struct TNWKWORLD_API FWorldStateChangeSet
{
    TArray<FName, TInlineAllocator<16>> Added;
    TArray<FName, TInlineAllocator<16>> Removed;
    EWorldStateChangeReason Reason = EWorldStateChangeReason::Load;
    FResolvedWorldState Target;

    bool IsEmpty() const { return Added.IsEmpty() && Removed.IsEmpty(); }

    /** Diffs two resolved states (both sorted by name); span and season layers go into one Added and Removed list. */
    static FWorldStateChangeSet Make(const FResolvedWorldState& From, const FResolvedWorldState& To, EWorldStateChangeReason InReason);
};

/**
 * Decides when a change set is applied (US-WLD-03 owns the real policy: Cover, Out of sight, Prefetch and the
 * never-in-view guarantee, D-WS-04). The policy calls UWorldStateDirector::ApplyChangeSet when the change can no
 * longer be seen. A newer submission supersedes an older pending one.
 */
class TNWKWORLD_API IWorldChangePolicy
{
public:
    virtual ~IWorldChangePolicy() = default;
    virtual void SubmitChangeSet(UWorldStateDirector& Director, const FWorldStateChangeSet& ChangeSet) = 0;
};

/**
 * M1 stub until US-WLD-03 lands: applies at load and from the beat picker only. Story-driven beat, outcome and date
 * changes are held back (logged) and picked up by the next load or picker move, because nothing may change in view.
 */
class TNWKWORLD_API FTNWKLoadOnlyChangePolicy final : public IWorldChangePolicy
{
public:
    virtual void SubmitChangeSet(UWorldStateDirector& Director, const FWorldStateChangeSet& ChangeSet) override;
};
