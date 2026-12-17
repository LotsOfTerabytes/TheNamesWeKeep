#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Player/TNWKFocusTracker.h"
#include "TNWKInteractionFocusComponent.generated.h"

class UTNWKFocusTargetComponent;
class UTNWKInteractableComponent;

/**
 * The focus changed. NewFocus and OldFocus are a UTNWKInteractableComponent (US-ANI-02), a UTNWKFocusTargetComponent
 * (mounts, people, prototype props), or null.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTNWKOnFocusChanged, USceneComponent*, NewFocus, USceneComponent*, OldFocus);

/**
 * Chooses the focused thing within 2.5 m from approach cones and camera forward, with 0.2 s hysteresis, and
 * publishes OnFocusChanged for US-UI-01's prompts (player pawn and camera contract). Candidates are US-ANI-02's
 * interactables (from UTNWKInteractableSubsystem::FindNearby, cone from the best approach point) and any
 * UTNWKFocusTargetComponent. Assist mode widens the cones (INT-14). Ticks after physics; scratch arrays are
 * reserved once, so there is no per-frame allocation.
 */
UCLASS(ClassGroup = (TNWK), meta = (BlueprintSpawnableComponent))
class TNWKGAME_API UTNWKInteractionFocusComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UTNWKInteractionFocusComponent();

    virtual void BeginPlay() override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

    /** Fires the frame focus changes. Either argument may be null. */
    UPROPERTY(BlueprintAssignable, Category = "TNWK|Focus")
    FTNWKOnFocusChanged OnFocusChanged;

    UFUNCTION(BlueprintPure, Category = "TNWK|Focus")
    USceneComponent* GetFocusedComponent() const { return Focused.Get(); }

    /** The focused interactable: the focused component itself, or one on the focused actor. */
    UFUNCTION(BlueprintPure, Category = "TNWK|Focus")
    UTNWKInteractableComponent* GetFocusedInteractable() const;

    /** The focused prototype target (mounts, people), if the focus is one. */
    UFUNCTION(BlueprintPure, Category = "TNWK|Focus")
    UTNWKFocusTargetComponent* GetFocusedTarget() const;

    /** INT-14's assist mode, set from US-UI-05's accessibility settings. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Focus")
    void SetAssistMode(bool bInAssist) { bAssistMode = bInAssist; }

    UFUNCTION(BlueprintPure, Category = "TNWK|Focus")
    bool IsAssistMode() const { return bAssistMode; }

    /** Suspend focus (mounted, in a scene); clears the current focus at once. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Focus")
    void SetFocusSuspended(bool bSuspended);

    /** Scoring and hysteresis; plain data so the tracker stays testable without UObjects. */
    FTNWKFocusTuning Tuning;

    /** Broad-phase radius (cm) for candidate scans. */
    UPROPERTY(EditAnywhere, Category = "Focus", meta = (ClampMin = "100"))
    float ScanRadius = 400.0f;

    /** Focus range for interactables (cm): 2.5 m per US-GPL-07. */
    UPROPERTY(EditAnywhere, Category = "Focus", meta = (ClampMin = "50"))
    float InteractableRange = 250.0f;

    /** Approach cone half-angle around an interactable's best approach point (degrees). */
    UPROPERTY(EditAnywhere, Category = "Focus", meta = (ClampMin = "10", ClampMax = "180"))
    float InteractableConeDeg = 75.0f;

    /** Most candidates scored per frame (US-GPL-07 capacity: 64, the C2_03 supper table). */
    static constexpr int32 MaxCandidates = 64;
    static constexpr int32 MaxInteractables = 32;

    /** Handle for an interactable candidate: top bit set so it never meets a focus-registry handle. */
    static uint32 MakeInteractableHandle(const UObject* Component);

private:
    void SetFocused(USceneComponent* NewFocus);
    USceneComponent* FindComponentForHandle(uint32 Handle) const;

    UPROPERTY(EditAnywhere, Category = "Focus")
    bool bAssistMode = false;

    bool bSuspended = false;

    TWeakObjectPtr<USceneComponent> Focused;
    FTNWKFocusTracker Tracker;
    TArray<FTNWKFocusCandidate, TInlineAllocator<MaxCandidates>> Scratch;
    /** This frame's interactables (raw, valid for the tick only). */
    TArray<UTNWKInteractableComponent*> InteractableScratch;
};
