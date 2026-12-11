#include "WorldState/TNWKWorldChangePolicy.h"

#include "WorldState/TNWKWorldStateDirector.h"
#include "WorldState/TNWKWorldStateLog.h"

const TCHAR* LexToString(EWorldStateChangeReason Reason)
{
    switch (Reason)
    {
    case EWorldStateChangeReason::Beat:
        return TEXT("Beat");
    case EWorldStateChangeReason::Outcome:
        return TEXT("Outcome");
    case EWorldStateChangeReason::Date:
        return TEXT("Date");
    case EWorldStateChangeReason::Load:
        return TEXT("Load");
    case EWorldStateChangeReason::Debug:
        return TEXT("Debug");
    default:
        return TEXT("Unknown");
    }
}

namespace TNWKWorldChangePolicy
{
    /** Merge-walks two lexically sorted name lists. */
    template <typename FromArrayType, typename ToArrayType>
    void DiffSorted(const FromArrayType& From, const ToArrayType& To, FWorldStateChangeSet& Out)
    {
        int32 FromIndex = 0;
        int32 ToIndex = 0;
        while (FromIndex < From.Num() || ToIndex < To.Num())
        {
            if (ToIndex >= To.Num())
            {
                Out.Removed.Add(From[FromIndex++]);
            }
            else if (FromIndex >= From.Num())
            {
                Out.Added.Add(To[ToIndex++]);
            }
            else if (From[FromIndex] == To[ToIndex])
            {
                ++FromIndex;
                ++ToIndex;
            }
            else if (From[FromIndex].LexicalLess(To[ToIndex]))
            {
                Out.Removed.Add(From[FromIndex++]);
            }
            else
            {
                Out.Added.Add(To[ToIndex++]);
            }
        }
    }
}

FWorldStateChangeSet FWorldStateChangeSet::Make(const FResolvedWorldState& From, const FResolvedWorldState& To, EWorldStateChangeReason InReason)
{
    FWorldStateChangeSet ChangeSet;
    ChangeSet.Reason = InReason;
    ChangeSet.Target = To;
    TNWKWorldChangePolicy::DiffSorted(From.SpanLayers, To.SpanLayers, ChangeSet);
    TNWKWorldChangePolicy::DiffSorted(From.SeasonLayers, To.SeasonLayers, ChangeSet);
    return ChangeSet;
}

void FTNWKLoadOnlyChangePolicy::SubmitChangeSet(UWorldStateDirector& Director, const FWorldStateChangeSet& ChangeSet)
{
    if (ChangeSet.Reason == EWorldStateChangeReason::Load || ChangeSet.Reason == EWorldStateChangeReason::Debug)
    {
        Director.ApplyChangeSet(ChangeSet);
        return;
    }

    UE_LOG(LogTNWKWorldState, Log,
        TEXT("Change set (%s, +%d -%d) held until the next load or beat-picker move: the M1 policy has no cover yet (US-WLD-03)."),
        LexToString(ChangeSet.Reason), ChangeSet.Added.Num(), ChangeSet.Removed.Num());
}
