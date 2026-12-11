// The Names We Keep: unofficial fan concept. Original work.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Interaction/TNWKInteractionTypes.h"
#include "TNWKVerbTable.generated.h"

/**
 * One verb from the interface spec (DESIGN.md, INT-12): plain words, never a moral label.
 * Row names are stable ids referenced by every interactable definition.
 */
USTRUCT(BlueprintType)
struct TNWKANIMATION_API FTNWKVerbRow
{
    GENERATED_BODY()

    /** Stable id, for example Carry, Turn, LiftThePins, LiftTheBar, Brace, Drop, SetDown, Fold, Walk. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Verb")
    FName VerbId;

    /** Prompt text shown under "Hold" or "Toggle", for example "Lift the pins". */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Verb")
    FText PromptText;

    /** Default button role (INP-02). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Verb")
    ETNWKButtonRole DefaultRole = ETNWKButtonRole::Primary;

    /** Hold class a definition starts from when it adds this verb. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Verb")
    ETNWKHoldClass DefaultHoldClass = ETNWKHoldClass::Hold;

    /** INT-13: every use of this verb is mandatory (no failure outcome, release pauses). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Verb")
    bool bMandatory = false;
};

/**
 * DA_VerbTable: the verb vocabulary every interactable draws from (US-ANI-02 scope; US-ANI-08
 * adds Sort, Clean, Set, Tap, Mark, Lay down, Place, Stow as rows, not code).
 */
UCLASS(BlueprintType)
class TNWKANIMATION_API UTNWKVerbTable : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Verbs", meta = (TitleProperty = "VerbId"))
    TArray<FTNWKVerbRow> Verbs;

    /** Finds a row by id. O(1) after the first call; rebuilt when the asset is edited. */
    const FTNWKVerbRow* FindVerb(FName VerbId) const;

    UFUNCTION(BlueprintPure, Category = "TNWK|Interaction")
    bool HasVerb(FName VerbId) const { return FindVerb(VerbId) != nullptr; }

    /** Checks the table itself: missing or duplicate ids, empty prompt text. */
    bool Validate(TArray<FTNWKValidationIssue>& OutIssues) const;

    /** Drops the lookup cache; call after changing Verbs from code. */
    void InvalidateCache() const;

    virtual void PostLoad() override;
#if WITH_EDITOR
    virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

private:
    void BuildCache() const;

    mutable TMap<FName, int32> IndexById;
    mutable bool bCacheBuilt = false;
};
