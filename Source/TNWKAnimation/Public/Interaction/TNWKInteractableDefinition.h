// The Names We Keep: unofficial fan concept. Original work.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Interaction/TNWKInteractionTypes.h"
#include "TNWKInteractableDefinition.generated.h"

class UTNWKVerbTable;

/**
 * Everything a character needs to use an object, as data on the object (D-CH-04, INT-01).
 * Shared by every instance: a hundred benches reference one definition. Runtime state
 * (current state, claims, resume points) lives on UTNWKInteractableComponent, never here.
 *
 * The starting schema is the prop_table_reading_room record in
 * CHARACTER_PIPELINE_REQUIREMENTS.md section 4. Content lint calls Validate.
 */
UCLASS(BlueprintType, meta = (DisplayName = "TNWK Interactable Definition"))
class TNWKANIMATION_API UTNWKInteractableDefinition : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    /** Asset Manager type. Register it under PrimaryAssetTypesToScan for /Game/Interactables. */
    static const FPrimaryAssetType PrimaryAssetType;

    /** Design id, for example prop_table_reading_room. Never names a mission. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
    FName InteractableId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body", meta = (ClampMin = "0.0", Units = "Kilograms"))
    float MassKg = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Body")
    ETNWKSizeClass SizeClass = ETNWKSizeClass::TwoHanded;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Verbs", meta = (TitleProperty = "VerbId"))
    TArray<FTNWKVerbSpec> Verbs;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hands", meta = (TitleProperty = "HandleId"))
    TArray<FTNWKHandle> Handles;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hands", meta = (TitleProperty = "PointId"))
    TArray<FTNWKApproachPoint> ApproachPoints;

    /** One per carrier; two for paired carry (INT-04). Each slot with a paired clip (CAP-03). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Carriers", meta = (TitleProperty = "SlotId"))
    TArray<FTNWKCarrierSlot> CarrierSlots;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Constraints", meta = (TitleProperty = "ConstraintId"))
    TArray<FTNWKConstraintLink> Constraints;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "States", meta = (TitleProperty = "StateId"))
    TArray<FTNWKStateDefinition> States;

    /** None when the object has no states. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "States")
    FName InitialState;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "States")
    TArray<FTNWKStateTransition> Transitions;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fit", meta = (TitleProperty = "OpeningId"))
    TArray<FTNWKFitRule> FitRules;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Close view", meta = (TitleProperty = "FramingId"))
    TArray<FTNWKCloseViewFraming> CloseViews;

    /** Contact tags this object may raise through OnSmallContact; empty accepts any tag. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Small hand work")
    TArray<FName> ContactTags;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Assist")
    FTNWKAssistSnap AssistSnap;

    // Lookups. All return null or INDEX_NONE when not found.
    const FTNWKVerbSpec* FindVerb(FName VerbId) const;
    const FTNWKHandle* FindHandle(FName HandleId) const;
    const FTNWKApproachPoint* FindApproachPoint(FName PointId) const;
    const FTNWKCarrierSlot* FindCarrierSlot(FName SlotId) const;
    const FTNWKConstraintLink* FindConstraint(FName ConstraintId) const;
    const FTNWKStateDefinition* FindState(FName StateId) const;

    /** Framing for a verb, falling back to the default (VerbId None) framing. */
    const FTNWKCloseViewFraming* FindCloseView(FName VerbId) const;

    /** Transition from FromState driven by VerbId with Trigger; a specific From wins over None (any). */
    const FTNWKStateTransition* FindVerbTransition(FName FromState, FName VerbId, ETNWKTransitionTrigger Trigger,
        const TArray<FName>* ReleasedConstraints = nullptr) const;

    /**
     * Rank of a transition from FromState given the released constraints (null ignores
     * constraint guards); INDEX_NONE when it does not apply. Specific From states and more
     * guards rank higher.
     */
    static int32 RankTransition(const FTNWKStateTransition& Transition, FName FromState, const TArray<FName>* ReleasedConstraints);

    /** Script transition from FromState to ToState. */
    const FTNWKStateTransition* FindScriptTransition(FName FromState, FName ToState) const;

    /** Mandatory from the spec or from the verb table row (INT-13). */
    bool IsVerbMandatory(const FTNWKVerbSpec& Spec, const UTNWKVerbTable* VerbTable) const;

    /**
     * Content-lint entry point. Appends every finding (rule, asset, message, fix) and returns
     * true when there is no error. VerbTable may be null, which is itself a warning.
     */
    bool Validate(const UTNWKVerbTable* VerbTable, TArray<FTNWKValidationIssue>& OutIssues) const;

    UFUNCTION(BlueprintCallable, Category = "TNWK|Interaction", meta = (DisplayName = "Validate Interactable"))
    bool ValidateForBlueprint(const UTNWKVerbTable* VerbTable, TArray<FTNWKValidationIssue>& OutIssues) const
    {
        return Validate(VerbTable, OutIssues);
    }

    virtual FPrimaryAssetId GetPrimaryAssetId() const override;

#if WITH_EDITOR
    /** Runs Validate on save and in the Data Validation tools, so the save warns (criterion 3). */
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
