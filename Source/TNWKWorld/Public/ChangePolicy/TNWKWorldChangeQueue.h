#pragma once

#include "CoreMinimal.h"
#include "ChangePolicy/TNWKWorldView.h"
#include "Templates/Function.h"

/** When a change may be applied, weakest wait first. A replaced change keeps the later of the two (§2, change policy). */
enum class ETNWKChangeTrigger : uint8
{
    /** Once its bounds have been outside every view, or beyond 60 m, for 2 s; any cover also applies it. */
    OutOfSight,
    /** At the next cover, whoever raises it. */
    NextCover,
    /** Behind a cover of its own if the screen isn't covered already. */
    RequestCover
};

TNWKWORLD_API const TCHAR* LexToString(ETNWKChangeTrigger Trigger);

struct FTNWKWorldChange
{
    /** What changes (a layer set, an object ID, a mission set). A second change with the same Id replaces the first. */
    FName Id;
    ETNWKChangeTrigger Trigger = ETNWKChangeTrigger::NextCover;
    /** The part of the world that will change. OutOfSight without valid bounds waits for a cover instead. */
    FBox Bounds = FBox(ForceInit);
    TFunction<void()> Apply;
    bool bSeasonChange = false;
};

/** Pending world changes and the rule that decides when each may happen. No world access, so tests drive it directly. */
class TNWKWORLD_API FTNWKWorldChangeQueue
{
public:
    static constexpr float SecondsOutOfSight = 2.0f;
    static constexpr int32 ExpectedCapacity = 512;

    FTNWKWorldChangeQueue();

    void Submit(FTNWKWorldChange&& Change);
    bool Cancel(FName Id);
    bool IsPending(FName Id) const;
    int32 Num() const { return Entries.Num(); }
    void Reset() { Entries.Reset(); }

    /** True if anything is waiting for a cover of its own. */
    bool WantsCover(bool& bOutSeasonChange) const;

    /** Applies everything, in the order submitted: the screen is covered. Returns how many. */
    int32 ApplyAll();

    /**
     * Advances the out-of-sight timers by Seconds and applies what has been unseen long enough. A camera cut restarts
     * every timer. Returns how many.
     */
    int32 AdvanceOutOfSight(float Seconds, TConstArrayView<FTNWKWorldView> Views, bool bCut);

private:
    struct FEntry
    {
        FTNWKWorldChange Change;
        float UnseenSeconds = 0.0f;
        double SubmittedAt = 0.0;
    };

    TArray<FEntry> Entries;
    /** Scratch, kept so a check allocates nothing. */
    TArray<FTNWKWorldChange> Ready;
};
