#include "ChangePolicy/TNWKWorldChangeQueue.h"

#include "HAL/PlatformTime.h"
#include "WorldState/TNWKWorldStateLog.h"

const TCHAR* LexToString(ETNWKChangeTrigger Trigger)
{
    switch (Trigger)
    {
    case ETNWKChangeTrigger::OutOfSight: return TEXT("OutOfSight");
    case ETNWKChangeTrigger::NextCover: return TEXT("NextCover");
    case ETNWKChangeTrigger::RequestCover: return TEXT("RequestCover");
    default: return TEXT("Unknown");
    }
}

FTNWKWorldChangeQueue::FTNWKWorldChangeQueue()
{
    Entries.Reserve(64);
    Ready.Reserve(64);
}

void FTNWKWorldChangeQueue::Submit(FTNWKWorldChange&& Change)
{
    if (Change.Trigger == ETNWKChangeTrigger::OutOfSight && !Change.Bounds.IsValid)
    {
        Change.Trigger = ETNWKChangeTrigger::NextCover;
    }

    FEntry* Entry = Entries.FindByPredicate([&Change](const FEntry& Other) { return Other.Change.Id == Change.Id; });
    if (Entry)
    {
        // The newer change stands for both, so it waits for whichever rule is stricter.
        Change.Trigger = FMath::Max(Change.Trigger, Entry->Change.Trigger);
        Change.bSeasonChange |= Entry->Change.bSeasonChange;
        if (Entry->Change.Bounds.IsValid)
        {
            Change.Bounds += Entry->Change.Bounds;
        }
    }
    else
    {
        Entry = &Entries.AddDefaulted_GetRef();
        Entry->SubmittedAt = FPlatformTime::Seconds();
        if (Entries.Num() == ExpectedCapacity + 1)
        {
            UE_LOG(LogTNWKWorldState, Warning, TEXT("More than %d world changes are pending; the queue was sized for that many."), ExpectedCapacity);
        }
    }
    Entry->Change = MoveTemp(Change);
    Entry->UnseenSeconds = 0.0f;
}

bool FTNWKWorldChangeQueue::Cancel(FName Id)
{
    return Entries.RemoveAll([Id](const FEntry& Entry) { return Entry.Change.Id == Id; }) > 0;
}

bool FTNWKWorldChangeQueue::IsPending(FName Id) const
{
    return Entries.ContainsByPredicate([Id](const FEntry& Entry) { return Entry.Change.Id == Id; });
}

bool FTNWKWorldChangeQueue::WantsCover(bool& bOutSeasonChange) const
{
    bool bWants = false;
    bOutSeasonChange = false;
    for (const FEntry& Entry : Entries)
    {
        bWants |= Entry.Change.Trigger == ETNWKChangeTrigger::RequestCover;
        bOutSeasonChange |= Entry.Change.bSeasonChange;
    }
    return bWants;
}

int32 FTNWKWorldChangeQueue::ApplyAll()
{
    // Taken out first: an Apply may submit again.
    TArray<FEntry> Taken = MoveTemp(Entries);
    Entries.Reset();
    for (FEntry& Entry : Taken)
    {
        UE_LOG(LogTNWKWorldState, Verbose, TEXT("%s applied under cover after %.1f s."),
            *Entry.Change.Id.ToString(), FPlatformTime::Seconds() - Entry.SubmittedAt);
        if (Entry.Change.Apply)
        {
            Entry.Change.Apply();
        }
    }
    return Taken.Num();
}

int32 FTNWKWorldChangeQueue::AdvanceOutOfSight(float Seconds, TConstArrayView<FTNWKWorldView> Views, bool bCut)
{
    Ready.Reset();
    for (int32 Index = 0; Index < Entries.Num();)
    {
        FEntry& Entry = Entries[Index];
        if (Entry.Change.Trigger != ETNWKChangeTrigger::OutOfSight)
        {
            ++Index;
            continue;
        }
        const bool bSeen = TNWKWorldViews::AnyCanSee(Views, Entry.Change.Bounds);
        Entry.UnseenSeconds = bSeen || bCut ? 0.0f : Entry.UnseenSeconds + Seconds;
        if (Entry.UnseenSeconds < SecondsOutOfSight)
        {
            ++Index;
            continue;
        }
        UE_LOG(LogTNWKWorldState, Verbose, TEXT("%s applied out of sight after %.1f s."),
            *Entry.Change.Id.ToString(), FPlatformTime::Seconds() - Entry.SubmittedAt);
        Ready.Add(MoveTemp(Entry.Change));
        Entries.RemoveAt(Index);
    }
    const int32 Count = Ready.Num();
    if (Count > 0)
    {
        TArray<FTNWKWorldChange> Applying = MoveTemp(Ready);
        for (FTNWKWorldChange& Change : Applying)
        {
            if (Change.Apply)
            {
                Change.Apply();
            }
        }
    }
    return Count;
}
