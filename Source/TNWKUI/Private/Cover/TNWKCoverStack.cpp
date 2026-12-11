#include "Cover/TNWKCoverStack.h"

#include "UObject/Class.h"

namespace TNWKCoverStackPrivate
{
    static const FTNWKCoverCard EmptyCard;
}

FTNWKCoverStack::FTNWKCoverStack()
{
    Entries.Reserve(DesignCapacity);
    Work.Reserve(DesignCapacity);
    PendingEvents.Reserve(16);
}

FTNWKCoverToken FTNWKCoverStack::Begin(ETNWKCoverReason Reason, const FTNWKCoverCard& Card,
    const FTNWKCoverOptions& Options, const FTNWKCoverTiming& Timing, double Now)
{
    FEntry& Entry = Entries.AddDefaulted_GetRef();
    Entry.Token.Id = NextTokenId++;
    Entry.Reason = Reason;
    Entry.Card = Card;
    Entry.Options = Options;
    Entry.Timing = Timing;
    Entry.BeganAt = Now;
    Entry.StaleClockFrom = Now;

    if (Phase == ETNWKCoverPhase::Covered)
    {
        // The screen is already opaque: the new consumer is covered from this moment.
        Entry.CoveredAt = Now;
    }
    else if (Phase == ETNWKCoverPhase::Clear || Phase == ETNWKCoverPhase::Revealing)
    {
        StartCovering();
    }

    PushEvent(ETNWKCoverEventType::Began, Entry, Now);
    if (Card.Kind != ETNWKCoverCardKind::None)
    {
        PushEvent(ETNWKCoverEventType::CardShown, Entry, Now);
    }
    RefreshDisplay();
    return Entry.Token;
}

FTNWKCoverWorkHandle FTNWKCoverStack::AddPendingWork(FTNWKCoverToken Token, FName Name, double Now)
{
    FTNWKCoverWorkHandle Handle;
    FEntry* Entry = FindEntry(Token);
    if (Entry == nullptr)
    {
        return Handle;
    }

    Handle.Id = NextWorkId++;
    FWork& Item = Work.AddDefaulted_GetRef();
    Item.Handle = Handle;
    Item.Token = Token;
    Item.Name = Name;
    Item.AddedAt = Now;

    FTNWKCoverWorkRecord& Record = Entry->WorkLog.AddDefaulted_GetRef();
    Record.Name = Name;
    Record.AddedAt = Now;
    Entry->StaleClockFrom = Now;
    return Handle;
}

bool FTNWKCoverStack::CompleteWork(FTNWKCoverWorkHandle Handle, double Now)
{
    if (!Handle.IsValid())
    {
        return false;
    }

    const int32 Index = Work.IndexOfByPredicate([Handle](const FWork& Item) { return Item.Handle == Handle; });
    if (Index == INDEX_NONE)
    {
        return false;
    }

    const FWork Item = Work[Index];
    Work.RemoveAtSwap(Index, EAllowShrinking::No);

    if (FEntry* Entry = FindEntry(Item.Token))
    {
        Entry->StaleClockFrom = Now;
        for (FTNWKCoverWorkRecord& Record : Entry->WorkLog)
        {
            if (Record.Name == Item.Name && Record.AddedAt == Item.AddedAt && Record.CompletedAt < 0.0)
            {
                Record.CompletedAt = Now;
                break;
            }
        }
    }
    return true;
}

bool FTNWKCoverStack::EndWhenReady(FTNWKCoverToken Token)
{
    FEntry* Entry = FindEntry(Token);
    if (Entry == nullptr)
    {
        return false;
    }
    Entry->bEndRequested = true;
    return true;
}

bool FTNWKCoverStack::UpdateCard(FTNWKCoverToken Token, const FTNWKCoverCard& Card)
{
    FEntry* Entry = FindEntry(Token);
    if (Entry == nullptr)
    {
        return false;
    }
    Entry->Card = Card;
    ++DisplayRevision;
    RefreshDisplay();
    return true;
}

bool FTNWKCoverStack::MarkPlayerAnswered(FTNWKCoverToken Token, double Now)
{
    FEntry* Entry = FindEntry(Token);
    if (Entry == nullptr)
    {
        return false;
    }
    Entry->Options.bAwaitingPlayer = false;
    Entry->StaleClockFrom = Now;
    return true;
}

void FTNWKCoverStack::Advance(const FTNWKCoverFrame& Frame)
{
    const double Delta = bHasLastNow ? FMath::Max(0.0, Frame.Now - LastNow) : 0.0;
    LastNow = Frame.Now;
    bHasLastNow = true;

    if (Phase == ETNWKCoverPhase::Covering)
    {
        AdvanceCovering(Frame, Delta);
    }

    if (Phase == ETNWKCoverPhase::Covered)
    {
        AdvanceCovered(Frame.Now);
    }
    else if (Phase == ETNWKCoverPhase::Revealing)
    {
        AdvanceRevealing(Frame.Now, Delta);
    }
}

void FTNWKCoverStack::Reset()
{
    Entries.Reset();
    Work.Reset();
    PendingEvents.Reset();
    PendingRecords.Reset();
    Phase = ETNWKCoverPhase::Clear;
    Alpha = 0.0f;
    bOpaqueRequested = false;
    OpaqueSerialFloor = 0;
    RevealPrimeFramesLeft = 0;
    RevealCard = FTNWKCoverCard();
    DisplayedToken = FTNWKCoverToken();
    ++DisplayRevision;
}

bool FTNWKCoverStack::ShouldSuspendWorldRendering() const
{
    if (Phase != ETNWKCoverPhase::Covered)
    {
        return false;
    }
    for (const FEntry& Entry : Entries)
    {
        if (Entry.Options.bKeepWorldRendering)
        {
            return false;
        }
    }
    return true;
}

bool FTNWKCoverStack::IsTokenActive(FTNWKCoverToken Token) const
{
    return FindEntry(Token) != nullptr;
}

int32 FTNWKCoverStack::GetPendingWorkCount(FTNWKCoverToken Token) const
{
    int32 Count = 0;
    for (const FWork& Item : Work)
    {
        Count += Item.Token == Token ? 1 : 0;
    }
    return Count;
}

TArray<FName> FTNWKCoverStack::GetPendingWorkNames(FTNWKCoverToken Token) const
{
    TArray<FName> Names;
    for (const FWork& Item : Work)
    {
        if (Item.Token == Token)
        {
            Names.Add(Item.Name);
        }
    }
    return Names;
}

const FTNWKCoverCard& FTNWKCoverStack::GetDisplayedCard() const
{
    if (const FEntry* Entry = FindEntry(DisplayedToken))
    {
        return Entry->Card;
    }
    if (Phase == ETNWKCoverPhase::Revealing)
    {
        return RevealCard;
    }
    return TNWKCoverStackPrivate::EmptyCard;
}

FTNWKCoverToken FTNWKCoverStack::GetDisplayedToken() const
{
    return DisplayedToken;
}

float FTNWKCoverStack::GetCurrentFadeInSeconds() const
{
    return Entries.Num() > 0 ? Entries.Last().Timing.FadeInSeconds : 0.0f;
}

TArray<FTNWKCoverEvent> FTNWKCoverStack::ConsumeEvents()
{
    TArray<FTNWKCoverEvent> Out = MoveTemp(PendingEvents);
    PendingEvents.Reset();
    return Out;
}

TArray<FTNWKCoverRecord> FTNWKCoverStack::ConsumeRecords()
{
    TArray<FTNWKCoverRecord> Out = MoveTemp(PendingRecords);
    PendingRecords.Reset();
    return Out;
}

void FTNWKCoverStack::GetDebugLines(TArray<FString>& OutLines, double Now) const
{
    OutLines.Add(FString::Printf(TEXT("Cover phase=%s alpha=%.3f tokens=%d work=%d suspendWorld=%s"),
        *UEnum::GetValueAsString(Phase), Alpha, Entries.Num(), Work.Num(),
        ShouldSuspendWorldRendering() ? TEXT("yes") : TEXT("no")));

    for (const FEntry& Entry : Entries)
    {
        const double Covered = Entry.CoveredAt >= 0.0 ? Now - Entry.CoveredAt : 0.0;
        OutLines.Add(FString::Printf(TEXT("  token %d %s card=%s covered=%.2fs end=%s limit=%.1fs minHold=%.1fs%s"),
            Entry.Token.Id, TNWKCover::ReasonName(Entry.Reason), *UEnum::GetValueAsString(Entry.Card.Kind),
            Covered, Entry.bEndRequested ? TEXT("requested") : TEXT("no"), Entry.Timing.HoldLimitSeconds,
            Entry.Timing.MinHoldSeconds, Entry.bOverrunReported ? TEXT(" OVERRUN") : TEXT("")));
        for (const FWork& Item : Work)
        {
            if (Item.Token == Entry.Token)
            {
                OutLines.Add(FString::Printf(TEXT("    pending %s (%.2fs)"), *Item.Name.ToString(), Now - Item.AddedAt));
            }
        }
    }
}

FTNWKCoverStack::FEntry* FTNWKCoverStack::FindEntry(FTNWKCoverToken Token)
{
    if (!Token.IsValid())
    {
        return nullptr;
    }
    return Entries.FindByPredicate([Token](const FEntry& Entry) { return Entry.Token == Token; });
}

const FTNWKCoverStack::FEntry* FTNWKCoverStack::FindEntry(FTNWKCoverToken Token) const
{
    if (!Token.IsValid())
    {
        return nullptr;
    }
    return Entries.FindByPredicate([Token](const FEntry& Entry) { return Entry.Token == Token; });
}

void FTNWKCoverStack::StartCovering()
{
    if (Phase != ETNWKCoverPhase::Covering)
    {
        Phase = ETNWKCoverPhase::Covering;
        bOpaqueRequested = false;
        RevealPrimeFramesLeft = 0;
    }
}

void FTNWKCoverStack::AdvanceCovering(const FTNWKCoverFrame& Frame, double Delta)
{
    const float FadeIn = GetCurrentFadeInSeconds();
    if (Alpha < 1.0f)
    {
        Alpha = FadeIn <= 0.0f ? 1.0f : FMath::Min(1.0f, Alpha + static_cast<float>(Delta / FadeIn));
    }

    if (!bOpaqueRequested)
    {
        if (Alpha >= 1.0f)
        {
            // Every paint after this one is at full alpha. Only a presented paint newer than this serial counts.
            bOpaqueRequested = true;
            OpaqueSerialFloor = Frame.LatestPaintSerial;
        }
        return;
    }

    if (Frame.PresentedSerial > OpaqueSerialFloor && Frame.PresentedAlpha >= OpaqueThreshold)
    {
        Phase = ETNWKCoverPhase::Covered;
        for (FEntry& Entry : Entries)
        {
            if (Entry.CoveredAt < 0.0)
            {
                Entry.CoveredAt = Frame.Now;
                Entry.StaleClockFrom = FMath::Max(Entry.StaleClockFrom, Frame.Now);
                PushEvent(ETNWKCoverEventType::Covered, Entry, Frame.Now);
            }
        }
    }
}

void FTNWKCoverStack::AdvanceCovered(double Now)
{
    for (int32 Index = Entries.Num() - 1; Index >= 0; --Index)
    {
        FEntry& Entry = Entries[Index];
        if (Entry.CoveredAt < 0.0)
        {
            Entry.CoveredAt = Now;
        }

        const double Held = Now - Entry.CoveredAt;
        const int32 PendingCount = GetPendingWorkCount(Entry.Token);

        if (Entry.bEndRequested && PendingCount == 0 && Held >= Entry.Timing.MinHoldSeconds)
        {
            ReleaseEntry(Index, Now);
            continue;
        }

        if (PendingCount > 0 && Entry.Timing.HoldLimitSeconds > 0.0f && Held > Entry.Timing.HoldLimitSeconds
            && !Entry.bOverrunReported)
        {
            Entry.bOverrunReported = true;
            PushEvent(ETNWKCoverEventType::Overrun, Entry, Now);
        }

        if (!Entry.bEndRequested && PendingCount == 0 && !Entry.Options.bAwaitingPlayer && !Entry.bStaleReported
            && Entry.Timing.StaleSeconds > 0.0f && Now - Entry.StaleClockFrom > Entry.Timing.StaleSeconds)
        {
            Entry.bStaleReported = true;
            PushEvent(ETNWKCoverEventType::Stale, Entry, Now);
        }
    }

    if (Entries.Num() == 0)
    {
        Phase = ETNWKCoverPhase::Revealing;
        RevealPrimeFramesLeft = RevealPrimeFrames;
        FTNWKCoverEvent Event;
        Event.Type = ETNWKCoverEventType::RevealStarted;
        Event.Time = Now;
        PendingEvents.Add(MoveTemp(Event));
    }
}

void FTNWKCoverStack::AdvanceRevealing(double Now, double Delta)
{
    if (RevealPrimeFramesLeft > 0)
    {
        --RevealPrimeFramesLeft;
        return;
    }

    Alpha = RevealSeconds <= 0.0f ? 0.0f : FMath::Max(0.0f, Alpha - static_cast<float>(Delta / RevealSeconds));
    if (Alpha <= 0.0f)
    {
        Alpha = 0.0f;
        Phase = ETNWKCoverPhase::Clear;
        bOpaqueRequested = false;
        RevealCard = FTNWKCoverCard();
        DisplayedToken = FTNWKCoverToken();
        ++DisplayRevision;

        FTNWKCoverEvent Event;
        Event.Type = ETNWKCoverEventType::Revealed;
        Event.Time = Now;
        PendingEvents.Add(MoveTemp(Event));
    }
}

void FTNWKCoverStack::ReleaseEntry(int32 Index, double Now)
{
    const FEntry Entry = Entries[Index];
    Entries.RemoveAt(Index, 1, EAllowShrinking::No);

    // The last token out sets the reveal time and leaves its card on screen while it fades.
    if (Entries.Num() == 0)
    {
        RevealSeconds = Entry.Timing.RevealSeconds;
        if (Entry.Token == DisplayedToken)
        {
            RevealCard = Entry.Card;
        }
    }

    FTNWKCoverEvent Event;
    Event.Type = ETNWKCoverEventType::Released;
    Event.Token = Entry.Token;
    Event.Reason = Entry.Reason;
    Event.CardKind = Entry.Card.Kind;
    Event.Time = Now;
    Event.CoveredSeconds = Entry.CoveredAt >= 0.0 ? Now - Entry.CoveredAt : 0.0;
    Event.HoldLimitSeconds = Entry.Timing.HoldLimitSeconds;
    PendingEvents.Add(MoveTemp(Event));

    FTNWKCoverRecord& Record = PendingRecords.AddDefaulted_GetRef();
    Record.Token = Entry.Token;
    Record.Reason = Entry.Reason;
    Record.CardKind = Entry.Card.Kind;
    Record.BeganAt = Entry.BeganAt;
    Record.CoveredAt = Entry.CoveredAt;
    Record.ReleasedAt = Now;
    Record.HoldLimitSeconds = Entry.Timing.HoldLimitSeconds;
    Record.bOverran = Entry.bOverrunReported;
    Record.Work = Entry.WorkLog;

    // A released token's card stays visible if it was the last; otherwise the next newest card takes over.
    if (Entries.Num() > 0)
    {
        RefreshDisplay();
    }
}

void FTNWKCoverStack::PushEvent(ETNWKCoverEventType Type, const FEntry& Entry, double Now)
{
    FTNWKCoverEvent& Event = PendingEvents.AddDefaulted_GetRef();
    Event.Type = Type;
    Event.Token = Entry.Token;
    Event.Reason = Entry.Reason;
    Event.CardKind = Entry.Card.Kind;
    Event.Time = Now;
    Event.CoveredSeconds = Entry.CoveredAt >= 0.0 ? Now - Entry.CoveredAt : 0.0;
    Event.HoldLimitSeconds = Entry.Timing.HoldLimitSeconds;
    if (Type == ETNWKCoverEventType::Overrun)
    {
        Event.PendingWork = GetPendingWorkNames(Entry.Token);
    }
}

void FTNWKCoverStack::RefreshDisplay()
{
    FTNWKCoverToken Newest;
    for (int32 Index = Entries.Num() - 1; Index >= 0; --Index)
    {
        if (Entries[Index].Card.Kind != ETNWKCoverCardKind::None)
        {
            Newest = Entries[Index].Token;
            break;
        }
    }

    if (Newest != DisplayedToken)
    {
        DisplayedToken = Newest;
        ++DisplayRevision;
    }
}
