#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "WorldState/TNWKBeatPosition.h"
#include "WorldState/TNWKLayerPredicate.h"
#include "TNWKSpanLayerCatalogue.generated.h"

class UDataLayerAsset;

/**
 * One span layer `L_<Area>_<State>`: active while From <= beat < To and its predicate holds
 * (WORLD_STREAMING_ARCHITECTURE.md §2, layer catalogue). Each actor sits in exactly one span layer.
 */
USTRUCT(BlueprintType)
struct TNWKWORLD_API FTNWKSpanLayerRow
{
    GENERATED_BODY()

    /** `L_<Area>_<State>`, the same name `world-state/data/objects.json` uses (`L_Mercy_PressRoom`). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TNWK|World")
    FName Name;

    /** The runtime Data Layer. Rows without one are "not built" (M1 builds five; the rest land in M4). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TNWK|World")
    TSoftObjectPtr<UDataLayerAsset> Layer;

    /** Exclusivity group, a tag under `World.Layer.Group`. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TNWK|World", meta = (Categories = "World.Layer.Group"))
    FGameplayTag Group;

    /** Span start as authored: `P01`, `C1_04+` or `END`. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TNWK|World")
    FString FromText;

    /** Span end (exclusive) as authored. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TNWK|World")
    FString ToText;

    /** Parsed once when the catalogue loads; never authored. */
    UPROPERTY(VisibleAnywhere, Transient, BlueprintReadOnly, Category = "TNWK|World")
    FTNWKBeatPosition From;

    UPROPERTY(VisibleAnywhere, Transient, BlueprintReadOnly, Category = "TNWK|World")
    FTNWKBeatPosition To;

    /** Optional outcome predicate; empty means always. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TNWK|World")
    FTNWKLayerPredicate Predicate;

    bool Contains(FTNWKBeatPosition Position) const { return From <= Position && Position < To; }
};

/**
 * `DA_SpanLayerCatalogue` (US-WLD-02): every span layer with its Data Layer, group, span and predicate.
 *
 * Authors keep rows in any order; the catalogue parses the bounds against `RequiredMissionOrder` and keeps a sorted
 * copy (by From, then name) for the resolver's binary search. Rows can be filled from code in tests.
 */
UCLASS(BlueprintType)
class TNWKWORLD_API UTNWKSpanLayerCatalogue : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    /** The bible's required-mission order (P01 … E04), imported from world-state/data/missions.json. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TNWK|World")
    TArray<FName> RequiredMissionOrder;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TNWK|World", meta = (TitleProperty = "Name"))
    TArray<FTNWKSpanLayerRow> Rows;

    /**
     * Parses every row's bounds, checks names, groups, spans, predicates and exclusivity, and rebuilds the sorted
     * rows. Returns false and appends one line per problem when anything fails; the resolver then sees no rows.
     */
    bool Rebuild(TArray<FString>* OutErrors = nullptr);

    bool IsBuilt() const { return bBuilt; }

    /** Rows sorted by From, then name; empty until a successful Rebuild. */
    TConstArrayView<FTNWKSpanLayerRow> GetSortedRows() const { return SortedRows; }

    const FTNWKSpanLayerRow* FindRow(FName LayerName) const;

    /**
     * The shared parse and validation step, usable without an asset: parses the authored bounds, validates each
     * row and the whole set (including the exhaustive exclusivity check), and writes the sorted rows.
     */
    static bool BuildSortedRows(
        TConstArrayView<FName> MissionOrder,
        TConstArrayView<FTNWKSpanLayerRow> AuthoredRows,
        TArray<FTNWKSpanLayerRow>& OutSortedRows,
        TArray<FString>& OutErrors);

    /** True for `L_<Area>_<State>`: letters and digits, an area, then a state that may contain underscores. */
    static bool IsValidLayerName(FName LayerName);

    //~ UObject
    virtual void PostLoad() override;
#if WITH_EDITOR
    virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
    virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

private:
    UPROPERTY(Transient)
    TArray<FTNWKSpanLayerRow> SortedRows;

    TMap<FName, int32> SortedIndexByName;
    bool bBuilt = false;
};
