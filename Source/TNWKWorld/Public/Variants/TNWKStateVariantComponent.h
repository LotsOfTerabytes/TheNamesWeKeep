#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/EngineTypes.h"
#include "TNWKStateVariantComponent.generated.h"

class UPrimitiveComponent;
class USceneComponent;
class UStaticMesh;

/** What one `objects.json` variant looks like on this actor. Every field that is set applies. */
USTRUCT(BlueprintType)
struct TNWKWORLD_API FTNWKStateVariantAction
{
    GENERATED_BODY()

    /** The variant's id in objects.json (`folded_card`). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TNWK|Variant")
    FName VariantId;

    /** Components, by name, shown in this variant. Components named by other variants only are hidden. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TNWK|Variant")
    TArray<FName> ShowComponents;

    /** Swaps the target component's mesh. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TNWK|Variant")
    TSoftObjectPtr<UStaticMesh> Mesh;

    /** objects.json's asset `none`: nothing is there. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TNWK|Variant")
    bool bHideTarget = false;

    /** A material scalar on the target component. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TNWK|Variant")
    FName ScalarParameter;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TNWK|Variant")
    float ScalarValue = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TNWK|Variant")
    bool bMoveTarget = false;

    /** Relative transform of the target component. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TNWK|Variant", meta = (EditCondition = "bMoveTarget"))
    FTransform Transform;

    /** Components given from code by AddVariant. */
    UPROPERTY(Transient)
    TArray<TObjectPtr<USceneComponent>> Components;
};

/**
 * Shows the variant of one `world-state/data/objects.json` object the story calls for (US-WLD-04). It never judges
 * conditions: UTNWKVariantSubsystem asks IStoryState which variant shows and when the swap may be seen.
 *
 * From code: AddVariant for each id, then RegisterComponent. The variant for now shows from the first frame.
 */
UCLASS(ClassGroup = (TNWK), meta = (BlueprintSpawnableComponent))
class TNWKWORLD_API UTNWKStateVariantComponent final : public UActorComponent
{
    GENERATED_BODY()

public:
    UTNWKStateVariantComponent();

    /** The object's id in objects.json (`mercy.fund_jar`). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TNWK|Variant")
    FName ObjectId;

    /** The component that mesh, scalar, hide and transform act on. None: the actor's root. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TNWK|Variant")
    FName TargetComponent;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TNWK|Variant", meta = (TitleProperty = "VariantId"))
    TArray<FTNWKStateVariantAction> Variants;

    /** This variant shows these components, and hides those the other variants name. An empty list shows nothing. */
    void AddVariant(FName VariantId, TConstArrayView<USceneComponent*> Components);

    /** Shows a variant now. For the subsystem and tests; everything else goes through the change policy. */
    bool ShowVariant(FName VariantId);

    FName GetShownVariant() const { return ShownVariant; }

    /** Everything of the actor's that a swap could change. */
    FBox GetVariantBounds() const;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    void GatherShown(const FTNWKStateVariantAction& Action, TArray<USceneComponent*, TInlineAllocator<8>>& OutComponents) const;
    USceneComponent* FindOwned(FName ComponentName) const;
    void SetShown(USceneComponent& Component, bool bShown);

    FName ShownVariant;
    /** The collision each hidden part had, given back when it shows again. */
    TMap<TWeakObjectPtr<UPrimitiveComponent>, TEnumAsByte<ECollisionEnabled::Type>> HiddenCollision;
};
