#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "WorldState/TNWKBeatPosition.h"
#include "WorldState/TNWKLayerPredicate.h"
#include "WorldState/TNWKSpanLayerCatalogue.h"

/**
 * The derived world state at one beat (US-WLD-02): active span layers and season layers, each sorted by name.
 * Never saved. The hash is session-local (built from FName hashes) and exists only to compare with the last
 * applied state.
 */
struct TNWKWORLD_API FResolvedWorldState
{
    TArray<FName, TInlineAllocator<32>> SpanLayers;
    TArray<FName, TInlineAllocator<4>> SeasonLayers;
    uint32 Hash = 0;
    FTNWKBeatPosition Position;

    /** Same layers (the position may differ). */
    bool HasSameLayers(const FResolvedWorldState& Other) const
    {
        return Hash == Other.Hash && SpanLayers == Other.SpanLayers && SeasonLayers == Other.SeasonLayers;
    }

    void RecomputeHash();
};

/**
 * Supplies the season layers (`S_Leaf`, `S_Bare`, `S_Snowpack`) for the story's date. US-WLD-05's Season Controller
 * replaces the M1 source. It takes the story view, not a date, until US-NAR-01 publishes `StoryDate`.
 */
class TNWKWORLD_API ITNWKSeasonLayerSource
{
public:
    virtual ~ITNWKSeasonLayerSource() = default;
    virtual void GetSeasonLayers(const ITNWKLayerPredicateContext& Story, TArray<FName, TInlineAllocator<4>>& OutLayers) const = 0;
};

/** M1 season source: always `S_Leaf`. */
class TNWKWORLD_API FTNWKLeafSeasonLayerSource final : public ITNWKSeasonLayerSource
{
public:
    virtual void GetSeasonLayers(const ITNWKLayerPredicateContext& Story, TArray<FName, TInlineAllocator<4>>& OutLayers) const override;
};

/** Two layers of one exclusivity group active together. */
struct TNWKWORLD_API FTNWKExclusivityViolation
{
    FGameplayTag Group;
    FName LayerA;
    FName LayerB;
    /** The shared positions [SharedFrom, SharedTo). */
    FTNWKBeatPosition SharedFrom;
    FTNWKBeatPosition SharedTo;
    /** The flag and fact values under which both are active; empty when both are unconditional. */
    FString Condition;

    /** "Mercy.Build: L_A and L_B are both active at [C1_02, C1_04+) when …". Ordinals when no order is given. */
    FString Describe(TConstArrayView<FName> MissionOrder = TConstArrayView<FName>()) const;
};

struct FTNWKResolveOptions
{
    /** Adds season layers when set. */
    const ITNWKSeasonLayerSource* Seasons = nullptr;
    /**
     * When set, exclusivity violations are reported here and nothing asserts. When null, a violation logs an error
     * and fails an ensure in non-Shipping builds (the runtime assertion).
     */
    TArray<FTNWKExclusivityViolation>* OutViolations = nullptr;
    /** Mission order for readable positions in messages; optional. */
    TConstArrayView<FName> MissionOrder;
};

/**
 * The pure span-layer resolver (US-WLD-02). No world access and no heap allocation at today's catalogue size, so it
 * serves headless sweeps (US-QA-02) as well as the World State Director.
 */
class TNWKWORLD_API FWorldStateResolver
{
public:
    /**
     * Resolves the active layers at Position. SortedRows must be sorted by From (UTNWKSpanLayerCatalogue keeps them
     * so). Binary-searches the last row whose From <= Position, keeps rows whose span contains Position and whose
     * predicate holds, and sorts names lexically.
     */
    static FResolvedWorldState Resolve(
        TConstArrayView<FTNWKSpanLayerRow> SortedRows,
        FTNWKBeatPosition Position,
        const ITNWKLayerPredicateContext& Story,
        const FTNWKResolveOptions& Options = FTNWKResolveOptions());

    /** Resolves against a built catalogue; messages use the catalogue's mission order. */
    static FResolvedWorldState Resolve(
        const UTNWKSpanLayerCatalogue& Catalogue,
        FTNWKBeatPosition Position,
        const ITNWKLayerPredicateContext& Story,
        const ITNWKSeasonLayerSource* Seasons = nullptr);

    /**
     * The exhaustive exclusivity check: for every pair of rows in one group whose spans intersect, enumerates every
     * combination of the flag and fact values their predicates read (each value they name, one other value, and
     * unset) and reports any combination under which both are active. Exhaustive because a predicate can only
     * distinguish the values it names.
     */
    static void FindExclusivityViolations(TConstArrayView<FTNWKSpanLayerRow> SortedRows, TArray<FTNWKExclusivityViolation>& OutViolations);

    /** Above this many value combinations for one pair, the check reports the pair instead of enumerating. */
    static constexpr int64 MaxCombinationsPerPair = 1 << 16;
};
