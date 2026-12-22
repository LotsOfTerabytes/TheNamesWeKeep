#pragma once

#include "CoreMinimal.h"
#include "ChangePolicy/TNWKWorldChangeQueue.h"
#include "ChangePolicy/TNWKWorldFeed.h"
#include "Subsystems/WorldSubsystem.h"
#include "TNWKWorldChangeSubsystem.generated.h"

class IWorldChangePolicy;

/**
 * The world change policy (US-WLD-03, D-WS-04) and the one place the living world is wired. Every layer, season,
 * variant and mission-set change is submitted here and happens only behind a cover, or after 2 s out of sight.
 *
 * Wiring, once per world: give the World State Director its story view, fill an FTNWKWorldFeed, call Wire, then forward the story's events to the Notify functions.
 * Wire installs the real change policy and the season source on the World State Director, picks the season, resolves
 * the variants and prefetches the next beat's layers. The Notify functions also notify the Director, so the caller
 * doesn't.
 */
UCLASS()
class TNWKWORLD_API UTNWKWorldChangeSubsystem final : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    static UTNWKWorldChangeSubsystem* Get(const UWorld* World);

    //~ UTickableWorldSubsystem
    virtual void Deinitialize() override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;
    /** A cover can be up while the game is paused; its work must still finish. */
    virtual bool IsTickableWhenPaused() const override { return true; }

    /** Owner is watched: once it is destroyed the feed is dropped. */
    void Wire(FTNWKWorldFeed&& InFeed, const UObject* Owner);
    void Unwire();
    bool IsWired() const { return bWired && FeedOwner.IsValid(); }

    //~ Story events
    /** A mission started, completed or failed. */
    void NotifyBeatChanged();
    void NotifyDateChanged();
    void NotifyOutcomeSet();
    /** The player arrived in a zone, after the story recorded it (`enterZone`). */
    void NotifyZoneEntered();
    /** A save restored the story, or a new game began, while the load screen shows. */
    void NotifyStoryLoaded();

    /**
     * Hands over a change. It is applied at once if the screen is covered, otherwise when its trigger allows. A change
     * with an Id already pending replaces it.
     */
    void Submit(FTNWKWorldChange&& Change);
    bool Cancel(FName Id) { return Queue.Cancel(Id); }
    bool IsPending(FName Id) const { return Queue.IsPending(Id); }
    int32 GetPendingCount() const { return Queue.Num(); }

    bool IsCovered() const;
    FName GetRunningMission() const;
    bool GetStoryDate(FDateTime& OutDate) const;
    bool ResolveVariant(FName ObjectId, FName& OutVariantId) const;

    /**
     * Where a layer's changes show, for outcome changes in free roam. Loaded layers are measured; a layer that isn't
     * loaded yet has no measurable bounds, so without this its change waits for a cover.
     */
    void RegisterLayerBounds(FName LayerName, const FBox& Bounds);

    /** The longest cover this world's changes have held, from the first covered frame (criterion 1). */
    double GetLongestHoldSeconds() const { return LongestHoldSeconds; }

protected:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
    friend class FTNWKQueuedLayerPolicy;

    void RefreshSeason(bool bAtLoad);
    void PrefetchNextBeat();
    void BeginOwnCover(bool bSeasonChange);
    void TickCovered();
    void FinishOwnCover();
    void SetStreamingBoost(bool bBoost);
    FBox FindLayerBounds(FName LayerName) const;

    FTNWKWorldFeed Feed;
    TWeakObjectPtr<const UObject> FeedOwner;
    bool bWired = false;

    FTNWKWorldChangeQueue Queue;
    TSharedPtr<IWorldChangePolicy> LayerPolicy;
    TMap<FName, FBox> LayerBounds;
    TArray<FName> PrefetchedLayers;

    /** The cover this subsystem asked for; 0 when it holds none. */
    int32 CoverWork = 0;
    double CoveredSince = -1.0;
    float UncoveredSeconds = 0.0f;
    int32 FramesSinceApply = 0;
    bool bOverrunLogged = false;
    double LongestHoldSeconds = 0.0;

    float SinceSightCheck = 0.0f;
    bool bCutSinceCheck = false;
    bool bBoosted = false;
    bool bBoostBefore = false;
};
