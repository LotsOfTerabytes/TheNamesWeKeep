// The Names We Keep: an unofficial fan concept. Original work.
// US-AI-01 Mercy daily life: a named place, optionally with resident slots, placed in a level.
//
// Interim object source for test maps (TM_AI_MercyDay, TM_AI_Supper) until character-animation's
// interactable subsystem lists resident-usable slots by interactable ID. Put it on, or beside, the
// interactable actor; InteractableId must match the interactable definition's ID (INT-11).

#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "TNWKRoutinePlaceComponent.generated.h"

UCLASS(ClassGroup = (TNWK), meta = (BlueprintSpawnableComponent, DisplayName = "TNWK Routine Place"))
class TNWKAI_API UTNWKRoutinePlaceComponent : public USceneComponent
{
    GENERATED_BODY()

public:
    UTNWKRoutinePlaceComponent();

    /** Place ID used by schedules, for example "mercy.yard.tubs". May be empty when only slots are offered. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Daily Life")
    FName PlaceId;

    /** Interactable whose slots this marker offers, for example "mercy.yard.tubs". Empty: a place only. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Daily Life")
    FName InteractableId;

    /** Where a resident stands or sits for each slot, relative to this component. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Daily Life", meta = (MakeEditWidget))
    TArray<FTransform> SlotTransforms;

    /** Slot I in world space; false if out of range. */
    bool GetSlotWorldTransform(int32 SlotIndex, FTransform& OutTransform) const;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    bool bRegistered = false;
};
