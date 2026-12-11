#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Player/TNWKFocusTracker.h"
#include "TNWKInteractionFocusComponent.generated.h"

class UTNWKFocusTargetComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTNWKOnFocusChanged, UTNWKFocusTargetComponent*, NewFocus, UTNWKFocusTargetComponent*, OldFocus);

/**
 * Chooses the focused interactable within 2.5 m from approach cones and camera forward, with 0.2 s hysteresis,
 * and publishes OnFocusChanged for US-UI-01's prompts (player pawn and camera contract). Assist mode widens
 * the cones (INT-14). Ticks after physics; no per-frame allocation (candidate scratch sized for 64).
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
    UTNWKFocusTargetComponent* GetFocusedTarget() const { return Focused.Get(); }

    /** INT-14's assist mode, set from US-UI-05's accessibility settings. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Focus")
    void SetAssistMode(bool bInAssist) { bAssistMode = bInAssist; }

    UFUNCTION(BlueprintPure, Category = "TNWK|Focus")
    bool IsAssistMode() const { return bAssistMode; }

    /** Suspend focus (mounted, in a scene, carrying with the hands full); clears the current focus at once. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Focus")
    void SetFocusSuspended(bool bSuspended);

    /** Scoring and hysteresis; plain data so the tracker stays testable without UObjects. */
    FTNWKFocusTuning Tuning;

    /** Broad-phase radius (cm) for the registry scan; targets beyond it are not scored. */
    UPROPERTY(EditAnywhere, Category = "Focus", meta = (ClampMin = "100"))
    float ScanRadius = 400.0f;

    /** Most candidates scored per frame (US-GPL-07 capacity: 64, the C2_03 supper table). */
    static constexpr int32 MaxCandidates = 64;

private:
    void SetFocused(UTNWKFocusTargetComponent* NewFocus);

    UPROPERTY(EditAnywhere, Category = "Focus")
    bool bAssistMode = false;

    bool bSuspended = false;

    TWeakObjectPtr<UTNWKFocusTargetComponent> Focused;
    FTNWKFocusTracker Tracker;
    TArray<FTNWKFocusCandidate, TInlineAllocator<MaxCandidates>> Scratch;
};
