#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "WorldState/TNWKWorldChangePolicy.h"
#include "WorldState/TNWKWorldStateResolver.h"
#include "TNWKWorldStateDirector.generated.h"

class UTNWKSpanLayerCatalogue;

DECLARE_MULTICAST_DELEGATE_OneParam(FTNWKOnWorldStateApplied, const FResolvedWorldState&);

/**
 * The World State Director (US-WLD-02): turns the story state into the active span and season layers, diffs them
 * against the last applied state and hands the change set to the change policy. Created only for game worlds, and
 * acts only where the world has authority, even in single player; clients follow the engine's replicated Data Layer
 * state. Layers are derived: the last applied state is a cache rebuilt on load and is never saved.
 *
 * Until US-NAR-01's `IStoryState` exists, the story view is any ITNWKLayerPredicateContext given to SetStoryContext,
 * and the narrative core (or an adapter) calls the Notify functions from its OnBeatChanged, OnOutcomeSet and
 * OnDateChanged events and after a save restores.
 */
UCLASS(Config = Game)
class TNWKWORLD_API UWorldStateDirector final : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    UWorldStateDirector();

    //~ USubsystem / UWorldSubsystem
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;

    /** Uses this catalogue instead of CatalogueAsset; rebuilds it if needed. */
    void SetCatalogue(UTNWKSpanLayerCatalogue* InCatalogue);
    const UTNWKSpanLayerCatalogue* GetCatalogue() const { return Catalogue; }

    /**
     * Sets the story view. When Owner is given, the context is dropped once Owner is destroyed; otherwise the caller
     * guarantees the context outlives this subsystem or clears it with nullptr.
     */
    void SetStoryContext(const ITNWKLayerPredicateContext* InStory, const UObject* InOwner = nullptr);

    /** Replaces the change policy (US-WLD-03). Defaults to FTNWKLoadOnlyChangePolicy. */
    void SetChangePolicy(TSharedPtr<IWorldChangePolicy> InPolicy);

    /** Replaces the season source (US-WLD-05). Defaults to FTNWKLeafSeasonLayerSource (`S_Leaf`). */
    void SetSeasonSource(TSharedPtr<ITNWKSeasonLayerSource> InSource);

    //~ Story events (bound to IStoryState's events by the narrative core or an adapter)
    void NotifyBeatChanged() { Refresh(EWorldStateChangeReason::Beat); }
    void NotifyOutcomeSet() { Refresh(EWorldStateChangeReason::Outcome); }
    void NotifyDateChanged() { Refresh(EWorldStateChangeReason::Date); }
    /** After a save restores story state, or a new game starts: resolves and applies while the load screen shows. */
    void NotifyStoryLoaded() { Refresh(EWorldStateChangeReason::Load); }

    /** Resolves the current story state and, if the layers differ from the last applied set, submits a change set. */
    void Refresh(EWorldStateChangeReason Reason);

    /**
     * Applies a change set now. Called by the change policy once the change cannot be seen. Fails an ensure and
     * does nothing without world authority.
     */
    bool ApplyChangeSet(const FWorldStateChangeSet& ChangeSet);

    //~ Resolver contract (US-WLD-02 scope; consumed by US-QA-02, US-WLD-03, rendering)
    TConstArrayView<FName> GetActiveSpanLayers() const { return LastApplied.SpanLayers; }
    TConstArrayView<FName> GetActiveSeasonLayers() const { return LastApplied.SeasonLayers; }
    const FResolvedWorldState& GetLastAppliedState() const { return LastApplied; }
    /** Resolves any position against the current catalogue and season source, with no world access. */
    FResolvedWorldState ResolveAt(FTNWKBeatPosition Position, const ITNWKLayerPredicateContext& StoryView) const;
    /** Broadcast after a change set is applied; the cover lifts and the Atmosphere Director refreshes on it. */
    FTNWKOnWorldStateApplied& OnWorldStateApplied() { return WorldStateApplied; }

    /** True on a standalone game, a listen server or a dedicated server; false on a client. */
    bool HasWorldAuthority() const;

    /** Development builds: pins the beat for the `tnwk.World.Beat` picker; unset returns to the story's beat. */
    void SetDebugBeatOverride(TOptional<FTNWKBeatPosition> InPosition);
    TOptional<FTNWKBeatPosition> GetDebugBeatOverride() const { return DebugBeatOverride; }

    EWorldStateChangeReason GetLastChangeReason() const { return LastReason; }
    double GetLastChangeTimeSeconds() const { return LastChangeTimeSeconds; }

protected:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
    const ITNWKLayerPredicateContext* GetStoryContext() const;

    /**
     * ===== DATA LAYER APPLY =====
     * The only place the Director touches UDataLayerManager. Removed layers go to Unloaded first so memory falls
     * before it rises, then added layers go to Activated. Rows without a Data Layer asset are logged as "not built"
     * and skipped until their assets exist (M1 builds five; the rest in M4). Season layers have no asset mapping
     * until US-WLD-05.
     */
    void ApplyDataLayerRuntimeStates(const FWorldStateChangeSet& ChangeSet);

    /** Soft path to DA_SpanLayerCatalogue; overridable in DefaultGame.ini. Loaded at world begin play. */
    UPROPERTY(Config)
    TSoftObjectPtr<UTNWKSpanLayerCatalogue> CatalogueAsset;

    UPROPERTY(Transient)
    TObjectPtr<UTNWKSpanLayerCatalogue> Catalogue;

    const ITNWKLayerPredicateContext* Story = nullptr;
    TWeakObjectPtr<const UObject> StoryOwner;
    bool bStoryHasOwner = false;

    TSharedPtr<IWorldChangePolicy> ChangePolicy;
    TSharedPtr<ITNWKSeasonLayerSource> SeasonSource;

    FResolvedWorldState LastApplied;
    bool bHasApplied = false;
    EWorldStateChangeReason LastReason = EWorldStateChangeReason::Load;
    double LastChangeTimeSeconds = 0.0;

    TOptional<FTNWKBeatPosition> DebugBeatOverride;

    FTNWKOnWorldStateApplied WorldStateApplied;
};
