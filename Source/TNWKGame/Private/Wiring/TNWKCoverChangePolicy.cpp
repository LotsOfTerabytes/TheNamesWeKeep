#include "Wiring/TNWKCoverChangePolicy.h"

#include "Cover/TNWKCoverSubsystem.h"
#include "Player/TNWKPlayerTypes.h"
#include "WorldState/TNWKWorldStateDirector.h"

const FName FTNWKCoverChangePolicy::WorkName(TEXT("WorldStateLayers"));

FTNWKCoverChangePolicy::FTNWKCoverChangePolicy(UTNWKCoverSubsystem* InCover)
    : Cover(InCover)
{
}

FTNWKCoverChangePolicy::~FTNWKCoverChangePolicy()
{
    if (UTNWKCoverSubsystem* CoverSubsystem = Cover.Get())
    {
        CoverSubsystem->OnCoverEvent.Remove(EventHandle);
        if (Work.IsValid())
        {
            // Never leave a cover held for work that will not happen.
            CoverSubsystem->CompleteWork(Work);
        }
    }
}

void FTNWKCoverChangePolicy::Bind()
{
    if (UTNWKCoverSubsystem* CoverSubsystem = Cover.Get())
    {
        if (!EventHandle.IsValid())
        {
            EventHandle = CoverSubsystem->OnCoverEvent.AddSP(this, &FTNWKCoverChangePolicy::HandleCoverEvent);
        }
    }
}

void FTNWKCoverChangePolicy::SubmitChangeSet(UWorldStateDirector& InDirector, const FWorldStateChangeSet& ChangeSet)
{
    if (ChangeSet.Reason == EWorldStateChangeReason::Load)
    {
        InDirector.ApplyChangeSet(ChangeSet);
        return;
    }
    if (ChangeSet.Reason == EWorldStateChangeReason::Outcome)
    {
        UE_LOG(LogTNWKPlayer, Log, TEXT("World change (Outcome, +%d -%d) held for the next cover; out-of-sight apply is US-WLD-03."),
            ChangeSet.Added.Num(), ChangeSet.Removed.Num());
        return;
    }

    UTNWKCoverSubsystem* CoverSubsystem = Cover.Get();
    if (!CoverSubsystem)
    {
        UE_LOG(LogTNWKPlayer, Warning, TEXT("World change (%s) held: no Cover API, and nothing may change in view."), LexToString(ChangeSet.Reason));
        return;
    }

    Director = &InDirector;
    Pending = ChangeSet;

    const bool bTokenActive = Token.IsValid() && CoverSubsystem->IsTokenActive(Token);
    if (bTokenActive && Work.IsValid())
    {
        // Already waiting on this cover: the newer change set simply replaces the pending one.
    }
    else if (bTokenActive && CoverSubsystem->IsCovered())
    {
        Work = CoverSubsystem->AddPendingWork(Token, WorkName);
    }
    else
    {
        // MissionStartFade is the plain fade; telemetry separates it from mission covers by the work name.
        Token = CoverSubsystem->BeginFade(ETNWKCoverReason::MissionStartFade);
        Work = CoverSubsystem->AddPendingWork(Token, WorkName);
        CoverSubsystem->EndCoverWhenReady(Token);
    }

    if (CoverSubsystem->IsCovered())
    {
        ApplyPending();
    }
}

void FTNWKCoverChangePolicy::HandleCoverEvent(const FTNWKCoverEvent& Event)
{
    if (Event.Token != Token)
    {
        return;
    }
    if (Event.Type == ETNWKCoverEventType::Covered && Pending.IsSet())
    {
        ApplyPending();
    }
    else if (Event.Type == ETNWKCoverEventType::Released)
    {
        Token = FTNWKCoverToken();
    }
}

void FTNWKCoverChangePolicy::ApplyPending()
{
    if (Pending.IsSet())
    {
        if (UWorldStateDirector* WorldDirector = Director.Get())
        {
            WorldDirector->ApplyChangeSet(Pending.GetValue());
        }
        Pending.Reset();
    }
    if (Work.IsValid())
    {
        if (UTNWKCoverSubsystem* CoverSubsystem = Cover.Get())
        {
            CoverSubsystem->CompleteWork(Work);
        }
        Work = FTNWKCoverWorkHandle();
    }
}
