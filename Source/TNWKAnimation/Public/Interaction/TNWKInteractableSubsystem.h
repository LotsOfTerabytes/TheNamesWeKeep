// The Names We Keep: unofficial fan concept. Original work.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Interaction/TNWKInteractableComponent.h"
#include "Interaction/TNWKInteractionTypes.h"
#include "TNWKInteractableSubsystem.generated.h"

class UTNWKVerbTable;

/**
 * The one entry point other departments use for interactables (US-ANI-02): spatial queries,
 * verbs for prompts, slot claims and the event stream used for prompts, barks and rumble.
 * Smart Object claiming (INT-11) will also route through here, so an engine patch that changes
 * Smart Objects touches one class.
 */
UCLASS()
class TNWKANIMATION_API UTNWKInteractableSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    void RegisterInteractable(UTNWKInteractableComponent* Component);
    void UnregisterInteractable(UTNWKInteractableComponent* Component);

    /** Bound interactables within Radius (cm; 0 uses the settings default), nearest first. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Interaction")
    void FindNearby(const FVector& WorldLocation, float RadiusCm, TArray<UTNWKInteractableComponent*>& OutComponents, int32 MaxResults = 16) const;

    UFUNCTION(BlueprintCallable, Category = "TNWK|Interaction")
    void GetAvailableVerbs(UTNWKInteractableComponent* Component, const FTNWKInteractorContext& Interactor, TArray<FTNWKAvailableVerb>& OutVerbs) const;

    UFUNCTION(BlueprintCallable, Category = "TNWK|Interaction")
    bool ClaimSlot(UTNWKInteractableComponent* Component, const FTNWKInteractorContext& Interactor, FName SlotId);

    UFUNCTION(BlueprintCallable, Category = "TNWK|Interaction")
    bool ReleaseSlot(UTNWKInteractableComponent* Component, UObject* Interactor, FName SlotId);

    /** DA_VerbTable from the project settings, held for the world's lifetime. */
    const UTNWKVerbTable* GetVerbTable() const { return VerbTable; }

    UFUNCTION(BlueprintPure, Category = "TNWK|Interaction")
    int32 GetRegisteredCount() const { return Registered.Num(); }

    /** Every interactable's events (OnInteractionStarted, Stable, Interrupted, Completed, LoadBlocked, ConstraintReleased, SmallContact). */
    UPROPERTY(BlueprintAssignable, Category = "TNWK|Interaction")
    FTNWKInteractionEventSignature OnAnyInteractionEvent;

    FTNWKInteractionEventNative& OnInteractionEvent() { return InteractionEvent; }

    /** Called by components; forwards to both streams. */
    void BroadcastEvent(const FTNWKInteractionEvent& Event);

protected:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
    UPROPERTY(Transient)
    TObjectPtr<UTNWKVerbTable> VerbTable = nullptr;

    TArray<TWeakObjectPtr<UTNWKInteractableComponent>> Registered;
    FTNWKInteractionEventNative InteractionEvent;
};
