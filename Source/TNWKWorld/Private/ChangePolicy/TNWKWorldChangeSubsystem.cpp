#include "ChangePolicy/TNWKWorldChangeSubsystem.h"

#include "ChangePolicy/TNWKWorldDataLayers.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/PlatformTime.h"
#include "Seasons/TNWKSeasonController.h"
#include "Templates/SharedPointer.h"
#include "TNWKLog.h"
#include "UObject/WeakObjectPtrTemplates.h"
#include "Variants/TNWKMissionSetSubsystem.h"
#include "Variants/TNWKVariantSubsystem.h"
#include "WorldState/TNWKSpanLayerCatalogue.h"
#include "WorldState/TNWKWorldChangePolicy.h"
#include "WorldState/TNWKWorldStateDirector.h"
#include "WorldState/TNWKWorldStateLog.h"

DECLARE_CYCLE_STAT(TEXT("TNWK World Change Policy"), STAT_TNWKWorldChangePolicy, STATGROUP_TNWK);

namespace TNWKWorldChanges
{
    const FName LayersId(TEXT("WorldStateLayers"));
    const FName CoverWorkName(TEXT("WorldChanges"));

    /** Out-of-sight checks run at 10 Hz. */
    constexpr float SightCheckSeconds = 0.1f;
    /** WORLD_STREAMING_ARCHITECTURE.md, Load times: a cover swap, and a season change behind its card. */
    constexpr double HoldLimitSeconds = 1.5;
    /** Streaming that never settles must not leave the player behind a black screen. */
    constexpr double GiveUpSeconds = 15.0;
    /** The partition reads a changed layer on its next update, so completion means nothing before then. */
    constexpr int32 FramesBeforeStreamingCheck = 3;
    /** Prefetched layers kept in memory; 120 MB at today's layer sizes. */
    constexpr int32 MaxPrefetchedLayers = 4;
}

/** The World State Director's change policy: layer sets go through the queue under one id, so the newest set wins. */
class FTNWKQueuedLayerPolicy final : public IWorldChangePolicy, public TSharedFromThis<FTNWKQueuedLayerPolicy>
{
public:
    explicit FTNWKQueuedLayerPolicy(UTNWKWorldChangeSubsystem* InChanges)
        : Changes(InChanges)
    {
    }

    virtual void SubmitChangeSet(UWorldStateDirector& Director, const FWorldStateChangeSet& ChangeSet) override
    {
        UTNWKWorldChangeSubsystem* Subsystem = Changes.Get();
        if (!Subsystem || bApplying || ChangeSet.Reason == EWorldStateChangeReason::Load)
        {
            if (Subsystem && !bApplying)
            {
                Subsystem->Cancel(TNWKWorldChanges::LayersId);
            }
            Director.ApplyChangeSet(ChangeSet);
            return;
        }

        FTNWKWorldChange Change;
        Change.Id = TNWKWorldChanges::LayersId;
        switch (ChangeSet.Reason)
        {
        case EWorldStateChangeReason::Outcome:
            Change.Trigger = ETNWKChangeTrigger::OutOfSight;
            for (const TArray<FName, TInlineAllocator<16>>* Names : { &ChangeSet.Removed, &ChangeSet.Added })
            {
                for (const FName& LayerName : *Names)
                {
                    const FBox Bounds = Subsystem->FindLayerBounds(LayerName);
                    if (!Bounds.IsValid)
                    {
                        // Somewhere unknown: only a cover is safe.
                        Change.Trigger = ETNWKChangeTrigger::NextCover;
                    }
                    Change.Bounds += Bounds;
                }
            }
            break;
        case EWorldStateChangeReason::Date:
            Change.Trigger = ETNWKChangeTrigger::NextCover;
            break;
        default:
            Change.Trigger = ETNWKChangeTrigger::RequestCover;
            break;
        }
        const TWeakObjectPtr<UWorldStateDirector> WeakDirector = &Director;
        const TWeakPtr<FTNWKQueuedLayerPolicy> WeakPolicy = AsWeak();
        const EWorldStateChangeReason Reason = ChangeSet.Reason;
        Change.Apply = [WeakDirector, WeakPolicy, Reason]()
        {
            const TSharedPtr<FTNWKQueuedLayerPolicy> Policy = WeakPolicy.Pin();
            UWorldStateDirector* Target = WeakDirector.Get();
            if (Policy && Target)
            {
                // Resolved again now: the story may have moved on, or back, while this waited.
                const TGuardValue<bool> Guard(Policy->bApplying, true);
                Target->Refresh(Reason);
            }
        };
        Subsystem->Submit(MoveTemp(Change));
    }

private:
    TWeakObjectPtr<UTNWKWorldChangeSubsystem> Changes;
    bool bApplying = false;
};

UTNWKWorldChangeSubsystem* UTNWKWorldChangeSubsystem::Get(const UWorld* World)
{
    return World ? World->GetSubsystem<UTNWKWorldChangeSubsystem>() : nullptr;
}

bool UTNWKWorldChangeSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UTNWKWorldChangeSubsystem::Deinitialize()
{
    Unwire();
    LayerBounds.Reset();
    Super::Deinitialize();
}

TStatId UTNWKWorldChangeSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UTNWKWorldChangeSubsystem, STATGROUP_Tickables);
}

void UTNWKWorldChangeSubsystem::Wire(FTNWKWorldFeed&& InFeed, const UObject* Owner)
{
    Unwire();
    Feed = MoveTemp(InFeed);
    FeedOwner = Owner;
    bWired = true;

    UWorldStateDirector* Director = GetWorld()->GetSubsystem<UWorldStateDirector>();
    UTNWKSeasonController* Seasons = GetWorld()->GetSubsystem<UTNWKSeasonController>();
    if (Director)
    {
        LayerPolicy = MakeShared<FTNWKQueuedLayerPolicy>(this);
        Director->SetChangePolicy(LayerPolicy);
        if (Seasons)
        {
            Director->SetSeasonSource(Seasons->MakeLayerSource());
        }
    }
    NotifyStoryLoaded();
}

void UTNWKWorldChangeSubsystem::Unwire()
{
    if (!bWired)
    {
        return;
    }
    bWired = false;
    if (UWorldStateDirector* Director = GetWorld() ? GetWorld()->GetSubsystem<UWorldStateDirector>() : nullptr)
    {
        Director->SetChangePolicy(nullptr);
        Director->SetSeasonSource(MakeShared<FTNWKLeafSeasonLayerSource>());
    }
    if (CoverWork != 0 && Feed.CompleteCoverWork && FeedOwner.IsValid())
    {
        // Never leave a cover held for work that will not happen.
        Feed.CompleteCoverWork(CoverWork);
    }
    CoverWork = 0;
    CoveredSince = -1.0;
    SetStreamingBoost(false);
    Queue.Reset();
    PrefetchedLayers.Reset();
    LayerPolicy.Reset();
    Feed = FTNWKWorldFeed();
    FeedOwner.Reset();
}

// ---------------------------------------------------------------------------------------------------------------------
// Story events
// ---------------------------------------------------------------------------------------------------------------------

void UTNWKWorldChangeSubsystem::NotifyStoryLoaded()
{
    // The load screen is up. Applied, not dropped: a mission set waiting to go must still go.
    Queue.ApplyAll();
    RefreshSeason(true);
    if (UWorldStateDirector* Director = GetWorld()->GetSubsystem<UWorldStateDirector>())
    {
        Director->NotifyStoryLoaded();
    }
    if (UTNWKVariantSubsystem* Variants = GetWorld()->GetSubsystem<UTNWKVariantSubsystem>())
    {
        Variants->RefreshAll(true);
    }
    if (UTNWKMissionSetSubsystem* Sets = GetWorld()->GetSubsystem<UTNWKMissionSetSubsystem>())
    {
        Sets->ReleaseFinishedMissions();
    }
    PrefetchNextBeat();
}

void UTNWKWorldChangeSubsystem::NotifyBeatChanged()
{
    RefreshSeason(false);
    if (UTNWKMissionSetSubsystem* Sets = GetWorld()->GetSubsystem<UTNWKMissionSetSubsystem>())
    {
        Sets->ReleaseFinishedMissions();
    }
    if (UWorldStateDirector* Director = GetWorld()->GetSubsystem<UWorldStateDirector>())
    {
        Director->NotifyBeatChanged();
    }
    if (UTNWKVariantSubsystem* Variants = GetWorld()->GetSubsystem<UTNWKVariantSubsystem>())
    {
        Variants->RefreshAll(false);
    }
    PrefetchNextBeat();
}

void UTNWKWorldChangeSubsystem::NotifyDateChanged()
{
    RefreshSeason(false);
    if (UWorldStateDirector* Director = GetWorld()->GetSubsystem<UWorldStateDirector>())
    {
        Director->NotifyDateChanged();
    }
}

void UTNWKWorldChangeSubsystem::NotifyOutcomeSet()
{
    if (UWorldStateDirector* Director = GetWorld()->GetSubsystem<UWorldStateDirector>())
    {
        Director->NotifyOutcomeSet();
    }
    if (UTNWKVariantSubsystem* Variants = GetWorld()->GetSubsystem<UTNWKVariantSubsystem>())
    {
        Variants->RefreshAll(false);
    }
}

void UTNWKWorldChangeSubsystem::NotifyZoneEntered()
{
    if (UTNWKVariantSubsystem* Variants = GetWorld()->GetSubsystem<UTNWKVariantSubsystem>())
    {
        Variants->RefreshAll(false);
    }
}

void UTNWKWorldChangeSubsystem::RefreshSeason(bool bAtLoad)
{
    FDateTime Date;
    UTNWKSeasonController* Seasons = GetWorld()->GetSubsystem<UTNWKSeasonController>();
    if (Seasons && GetStoryDate(Date))
    {
        Seasons->SetStory(Date, GetRunningMission(), bAtLoad);
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Feed
// ---------------------------------------------------------------------------------------------------------------------

bool UTNWKWorldChangeSubsystem::IsCovered() const
{
    return IsWired() && Feed.IsCovered && Feed.IsCovered();
}

FName UTNWKWorldChangeSubsystem::GetRunningMission() const
{
    return IsWired() && Feed.RunningMission ? Feed.RunningMission() : NAME_None;
}

bool UTNWKWorldChangeSubsystem::GetStoryDate(FDateTime& OutDate) const
{
    return IsWired() && Feed.StoryDate && Feed.StoryDate(OutDate);
}

bool UTNWKWorldChangeSubsystem::ResolveVariant(FName ObjectId, FName& OutVariantId) const
{
    return IsWired() && Feed.ResolveVariant && Feed.ResolveVariant(ObjectId, OutVariantId);
}

// ---------------------------------------------------------------------------------------------------------------------
// Policy
// ---------------------------------------------------------------------------------------------------------------------

void UTNWKWorldChangeSubsystem::Submit(FTNWKWorldChange&& Change)
{
    // Small objects swap at once; anything else streams, so somebody's cover must wait for it.
    const bool bStreams = Change.Trigger != ETNWKChangeTrigger::OutOfSight;
    const bool bSeason = Change.bSeasonChange;
    const bool bNow = IsCovered();
    Queue.Submit(MoveTemp(Change));
    if (bNow)
    {
        if (bStreams && CoverWork == 0)
        {
            BeginOwnCover(bSeason);
        }
        Queue.ApplyAll();
        FramesSinceApply = 0;
        return;
    }
    bool bSeasonChange = false;
    if (CoverWork == 0 && Queue.WantsCover(bSeasonChange))
    {
        BeginOwnCover(bSeasonChange);
    }
}

void UTNWKWorldChangeSubsystem::BeginOwnCover(bool bSeasonChange)
{
    if (!IsWired() || !Feed.BeginCoverWork)
    {
        UE_LOG(LogTNWKWorldState, Log, TEXT("%d world changes wait for a cover: no Cover API is wired, and nothing may change in view."), Queue.Num());
        return;
    }
    CoverWork = Feed.BeginCoverWork(TNWKWorldChanges::CoverWorkName, bSeasonChange);
    CoveredSince = -1.0;
    UncoveredSeconds = 0.0f;
    FramesSinceApply = 0;
    bOverrunLogged = false;
}

void UTNWKWorldChangeSubsystem::Tick(float DeltaTime)
{
    SCOPE_CYCLE_COUNTER(STAT_TNWKWorldChangePolicy);
    if (Queue.Num() == 0 && CoverWork == 0)
    {
        bCutSinceCheck = false;
        SinceSightCheck = 0.0f;
        return;
    }
    if (IsCovered())
    {
        TickCovered();
        return;
    }
    if (CoverWork != 0)
    {
        // Asked for, but the screen never covered, or it cleared early: don't hold a cover for ever.
        UncoveredSeconds += DeltaTime;
        if (UncoveredSeconds > TNWKWorldChanges::GiveUpSeconds)
        {
            UE_LOG(LogTNWKWorldState, Warning, TEXT("[WLD.CoverBudget] The cover asked for never came; %d world changes wait for the next one."), Queue.Num());
            FinishOwnCover();
        }
    }
    SinceSightCheck += DeltaTime;
    if (Queue.Num() == 0)
    {
        return;
    }
    FTNWKWorldViews Views;
    bool bCut = false;
    TNWKWorldViews::Gather(*GetWorld(), Views, bCut);
    bCutSinceCheck |= bCut;
    if (SinceSightCheck >= TNWKWorldChanges::SightCheckSeconds)
    {
        Queue.AdvanceOutOfSight(SinceSightCheck, Views, bCutSinceCheck);
        SinceSightCheck = 0.0f;
        bCutSinceCheck = false;
    }
}

void UTNWKWorldChangeSubsystem::TickCovered()
{
    UncoveredSeconds = 0.0f;
    if (Queue.Num() > 0)
    {
        bool bSeasonChange = false;
        Queue.WantsCover(bSeasonChange);
        if (CoverWork == 0)
        {
            // Somebody else's cover: it waits for what is about to stream.
            BeginOwnCover(bSeasonChange);
        }
        SetStreamingBoost(CoverWork != 0);
        Queue.ApplyAll();
        FramesSinceApply = 0;
    }
    if (CoverWork == 0)
    {
        return;
    }

    const double Now = FPlatformTime::Seconds();
    if (CoveredSince < 0.0)
    {
        CoveredSince = Now;
    }
    const double Held = Now - CoveredSince;
    ++FramesSinceApply;
    const bool bSettled = FramesSinceApply > TNWKWorldChanges::FramesBeforeStreamingCheck && TNWKWorldDataLayers::IsStreamingComplete(*GetWorld());
    if (!bSettled && Held < TNWKWorldChanges::GiveUpSeconds)
    {
        if (Held > TNWKWorldChanges::HoldLimitSeconds && !bOverrunLogged)
        {
            bOverrunLogged = true;
            UE_LOG(LogTNWKWorldState, Warning, TEXT("[WLD.CoverBudget] World changes have held the cover for %.1f s and are still streaming."), Held);
        }
        return;
    }
    if (!bSettled)
    {
        UE_LOG(LogTNWKWorldState, Error, TEXT("[WLD.CoverBudget] Streaming did not settle in %.0f s; the cover is released."), Held);
    }
    LongestHoldSeconds = FMath::Max(LongestHoldSeconds, Held);
    FinishOwnCover();
}

void UTNWKWorldChangeSubsystem::FinishOwnCover()
{
    const int32 Finished = CoverWork;
    CoverWork = 0;
    CoveredSince = -1.0;
    UncoveredSeconds = 0.0f;
    SetStreamingBoost(false);
    if (Feed.CompleteCoverWork && Finished != 0)
    {
        Feed.CompleteCoverWork(Finished);
    }
}

void UTNWKWorldChangeSubsystem::SetStreamingBoost(bool bBoost)
{
    if (bBoost == bBoosted)
    {
        return;
    }
    AWorldSettings* Settings = GetWorld() ? GetWorld()->GetWorldSettings(false, false) : nullptr;
    if (!Settings)
    {
        return;
    }
    // The engine's own switch for "nobody is watching the frame rate": longer level-streaming slices each frame.
    if (bBoost)
    {
        bBoostBefore = Settings->bHighPriorityLoadingLocal != 0;
        Settings->bHighPriorityLoadingLocal = true;
    }
    else
    {
        Settings->bHighPriorityLoadingLocal = bBoostBefore;
    }
    bBoosted = bBoost;
}

// ---------------------------------------------------------------------------------------------------------------------
// Layers
// ---------------------------------------------------------------------------------------------------------------------

void UTNWKWorldChangeSubsystem::RegisterLayerBounds(FName LayerName, const FBox& Bounds)
{
    LayerBounds.Add(LayerName, Bounds);
}

FBox UTNWKWorldChangeSubsystem::FindLayerBounds(FName LayerName) const
{
    if (const FBox* Registered = LayerBounds.Find(LayerName))
    {
        return *Registered;
    }
    return TNWKWorldDataLayers::GetLoadedBounds(*GetWorld(), LayerName);
}

void UTNWKWorldChangeSubsystem::PrefetchNextBeat()
{
    const UWorldStateDirector* Director = GetWorld()->GetSubsystem<UWorldStateDirector>();
    const UTNWKSpanLayerCatalogue* Catalogue = Director ? Director->GetCatalogue() : nullptr;
    if (!IsWired() || !Feed.StoryView || !Catalogue || !Catalogue->IsBuilt() || !Director->HasWorldAuthority())
    {
        return;
    }
    const FTNWKBeatPosition Now = Feed.StoryView->GetBeatPosition();
    if (!Now.IsValid())
    {
        return;
    }

    // The end of the running mission and the start of the next one: the two swaps the player reaches next.
    TArray<FName, TInlineAllocator<16>> Wanted;
    for (int32 Step = 1; Step <= 2; ++Step)
    {
        const FResolvedWorldState Next = Director->ResolveAt(FTNWKBeatPosition(Now.Ordinal + Step), *Feed.StoryView);
        for (const FName& LayerName : Next.SpanLayers)
        {
            const FTNWKSpanLayerRow* Row = Catalogue->FindRow(LayerName);
            // A layer behind an outcome that isn't decided yet loads inside its cover instead.
            const bool bUndecided = Row && Row->Predicate.AllOf.ContainsByPredicate([this](const FTNWKLayerPredicateTerm& Term)
            {
                FName Value;
                return !Term.IsFactTerm() && !Feed.StoryView->TryGetFlag(Term.Key, Value);
            });
            if (!bUndecided && !Director->GetActiveSpanLayers().Contains(LayerName) && Wanted.Num() < TNWKWorldChanges::MaxPrefetchedLayers)
            {
                Wanted.AddUnique(LayerName);
            }
        }
    }

    for (const FName& LayerName : PrefetchedLayers)
    {
        // Only what is still waiting: a layer that has been activated since belongs to the Director.
        if (!Wanted.Contains(LayerName) && TNWKWorldDataLayers::GetState(*GetWorld(), LayerName) == EDataLayerRuntimeState::Loaded)
        {
            TNWKWorldDataLayers::SetState(*GetWorld(), LayerName, EDataLayerRuntimeState::Unloaded);
        }
    }
    PrefetchedLayers.Reset();
    for (const FName& LayerName : Wanted)
    {
        const EDataLayerRuntimeState State = TNWKWorldDataLayers::GetState(*GetWorld(), LayerName);
        if (State == EDataLayerRuntimeState::Loaded
            || (State == EDataLayerRuntimeState::Unloaded && TNWKWorldDataLayers::SetState(*GetWorld(), LayerName, EDataLayerRuntimeState::Loaded)))
        {
            PrefetchedLayers.Add(LayerName);
        }
    }
}
