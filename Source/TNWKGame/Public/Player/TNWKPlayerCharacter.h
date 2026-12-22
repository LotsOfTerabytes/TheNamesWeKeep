#pragma once

#include "CoreMinimal.h"
#include "Engine/TimerHandle.h"
#include "GameFramework/Character.h"
#include "Horse/TNWKHorseGaitTypes.h"
#include "Horse/TNWKHorseRider.h"
#include "Horse/TNWKHorseTypes.h"
#include "Interaction/TNWKInteractionTypes.h"
#include "Interaction/TNWKInteractor.h"
#include "Player/TNWKCameraTarget.h"
#include "Player/TNWKPlayerTypes.h"
#include "TNWKPlayerCharacter.generated.h"

class ATNWKHorse;
class ATNWKMountStub;
class UStaticMeshComponent;
class UTNWKGameplayCameraComponent;
class UTNWKInteractableComponent;
class UTNWKInteractionFocusComponent;
class UTNWKPlayableCharacterDefinition;

DECLARE_MULTICAST_DELEGATE_TwoParams(FTNWKOnProtagonistChanged, ETNWKPlayableCharacter /*New*/, ETNWKPlayableCharacter /*Old*/);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTNWKOnVerbRequested, ETNWKVerbRole, Role, USceneComponent*, FocusedComponent);
/** The focused interactable's available verbs changed (US-UI-01 draws the prompts). Interactable may be null. */
DECLARE_MULTICAST_DELEGATE_TwoParams(FTNWKOnFocusVerbsChanged, UTNWKInteractableComponent* /*Interactable*/, const TArray<FTNWKAvailableVerb>& /*Verbs*/);

/** Asks the Cover API (ui-ux, US-UI-04) whether the screen is covered. Bound by the wiring; unbound in tests. */
DECLARE_DELEGATE_RetVal_OneParam(bool, FTNWKIsCoveredQuery, const UWorld*);

/** Receives the controller's locomotion intent (US-ANI-03's adapter binds this). */
DECLARE_DELEGATE_OneParam(FTNWKLocomotionIntentHandler, const FTNWKLocomotionIntent&);

/**
 * The controlled character, Amos or Nell (player pawn and camera contract, US-GPL-07), and the player's
 * ITNWKInteractor for US-ANI-02's interactables.
 *
 * Movement: the input frame becomes a locomotion intent handed to US-ANI-03; until ANI-03 binds
 * LocomotionIntentHandler, Character Movement moves the capsule from it. A TEMP_ body (an engine cylinder)
 * shows the capsule until a definition supplies a mesh; it never ships (D-CH-16).
 *
 * Verbs: each button role's press and release go to the focused interactable's verb with that role
 * (PressVerb / ReleaseVerb); hold time and toggle come from the player's setting, never from repeated presses
 * (D-CH-08). A verb with a CloseView framing moves the camera to it until the verb completes, is cancelled,
 * paused or interrupted.
 *
 * Horses: the character is US-HOR-01's ITNWKHorseRider. Triangle or F near an ATNWKHorse mounts it through the
 * horse's rider component; with no horse near, ATNWKMountStub is the fallback. There is no mount animation yet,
 * so a timeout completes the mount or dismount (or cancels it if the horse moved away). While riding, the stick
 * holds pace and steer (never a tap count), and the camera's Mounted profile follows the rider: the pivot is the
 * horse's capsule at saddle height, with the saddle's movement as head bob only when the comfort option is on.
 */
UCLASS(Config = Game)
class TNWKGAME_API ATNWKPlayerCharacter : public ACharacter, public ITNWKCameraTarget, public ITNWKInteractor, public ITNWKHorseRider
{
    GENERATED_BODY()

public:
    ATNWKPlayerCharacter(const FObjectInitializer& ObjectInitializer);

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    // ITNWKCameraTarget
    virtual FVector GetCameraPivotLocation() const override;
    virtual FVector GetCameraPivotBob() const override;
    virtual float GetCameraFacingYaw() const override;
    virtual FVector GetCameraTargetVelocity() const override;

    // ITNWKInteractor
    virtual ETNWKInteractorKind GetInteractorKind() const override { return ETNWKInteractorKind::Player; }
    virtual FTNWKHoldSettings GetHoldSettings() const override;

    // ITNWKHorseRider
    virtual FName GetRiderCharacterId() const override;
    virtual void OnHorseMountBegin(ATNWKHorse* Horse, ETNWKMountSide Side) override;
    virtual void OnHorseMounted(ATNWKHorse* Horse, ETNWKMountSide Side) override;
    virtual void OnHorseDismountBegin(ATNWKHorse* Horse, ETNWKMountSide Side) override;
    virtual void OnHorseDismounted(ATNWKHorse* Horse, ETNWKMountSide Side) override;
    virtual void ApplyRiderPosture(const FTNWKRiderPostureTarget& Posture) override;

    /** Mounts the nearest free horse within MountSearchRadius. False if none, or if it refused. */
    bool TryMountNearbyHorse();
    /** Starts a dismount to whichever side is clear. */
    bool TryDismountHorse();

    ATNWKHorse* GetHorse() const { return CurrentHorse.Get(); }
    const FTNWKRiderPostureTarget& GetRiderPosture() const { return RiderPosture; }

    /** The player's hold time and toggle choice (US-UI-05 sets it; 0.3 to 2.0 s, default 0.8 s). */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Player")
    void SetHoldSettings(const FTNWKHoldSettings& InHold) { PlayerHold = InHold; }

    /** Turns one input frame into a locomotion intent, relative to the camera's yaw. */
    void ApplyInputFrame(const FTNWKPlayerInputFrame& Frame, float CameraYaw);

    /** Routes the four verb buttons' presses and releases (interactables first, then mounts and the broadcast). */
    void UpdateVerbButtons(const FTNWKPlayerInputFrame& Frame);

    /** Releases every held verb (a scene takes control). Mandatory holds pause with their progress kept. */
    void ReleaseAllVerbs();

    /** Stops at once (scene takes control): the intent drops to idle the same frame. */
    void StopLocomotion();

    /** Walk, jog or run from stick deflection; on keys, jog unless the walk toggle or run key says otherwise. */
    static ETNWKMoveGait ResolveGait(float Magnitude, bool bFromStick, bool bWalkToggled, bool bRunActive);

    static ETNWKButtonRole ToButtonRole(ETNWKVerbRole VerbRole);

    const FTNWKLocomotionIntent& GetLocomotionIntent() const { return Intent; }

    FTNWKLocomotionIntentHandler LocomotionIntentHandler;

    // ---- Protagonist ----

    UFUNCTION(BlueprintPure, Category = "TNWK|Player")
    ETNWKPlayableCharacter GetProtagonist() const { return Protagonist; }

    /** Swap Amos and Nell. Refused unless the Cover API says the screen is covered (D-WS-04). */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Player")
    bool SwapProtagonist(ETNWKPlayableCharacter NewProtagonist);

    FTNWKOnProtagonistChanged OnProtagonistChanged;

    /** Bound by the wiring to the Cover API's IsCovered. */
    static FTNWKIsCoveredQuery IsCoveredQuery;

    // ---- Verbs and focus ----

    /** A role was pressed and no interactable verb took it: Mount toggles the stub; every role is broadcast. */
    void RequestVerb(ETNWKVerbRole VerbRole);

    UPROPERTY(BlueprintAssignable, Category = "TNWK|Player")
    FTNWKOnVerbRequested OnVerbRequested;

    FTNWKOnFocusVerbsChanged OnFocusVerbsChanged;

    /** The focused interactable's verbs as last queried (refreshed on focus and interaction events). */
    const TArray<FTNWKAvailableVerb>& GetFocusedVerbs() const { return FocusedVerbs; }

    // ---- Aim and mount ----

    void SetAiming(bool bAim);
    bool IsAiming() const { return bAiming; }

    bool MountStub(ATNWKMountStub* Mount);
    void Dismount();

    UFUNCTION(BlueprintPure, Category = "TNWK|Player")
    bool IsMounted() const { return CurrentMount.IsValid() || CurrentHorse.IsValid() || PendingHorse.IsValid(); }

    /** Seconds before a mount or dismount with no animation callback completes (or cancels). */
    UPROPERTY(EditAnywhere, Category = "Player|Horse", meta = (ClampMin = "0.1", ClampMax = "5"))
    float MountTimeoutSeconds = 0.35f;

    /** How far (cm) Triangle looks for a horse to mount. */
    UPROPERTY(EditAnywhere, Category = "Player|Horse", meta = (ClampMin = "50"))
    float MountSearchRadius = 300.0f;

    /** Pace on keys without the run key held (full pace with it). The stick's deflection is the pace. */
    UPROPERTY(EditAnywhere, Category = "Player|Horse", meta = (ClampMin = "0.1", ClampMax = "1"))
    float KeyboardPace = 0.7f;

    /** Pace with the walk toggle on. */
    float KeyboardWalkPace = 0.2f;

    UTNWKGameplayCameraComponent* GetGameplayCamera() const { return GameplayCamera; }
    UTNWKInteractionFocusComponent* GetFocus() const { return Focus; }

protected:
    void ApplyDefinition(ETNWKPlayableCharacter Which);
    const UTNWKPlayableCharacterDefinition* GetDefinition(ETNWKPlayableCharacter Which) const;

    UFUNCTION()
    void HandleFocusChanged(USceneComponent* NewFocus, USceneComponent* OldFocus);

    void HandleInteractionEvent(const FTNWKInteractionEvent& Event);
    void RefreshFocusedVerbs();
    bool TryPressInteractable(ETNWKVerbRole VerbRole);
    void ReleaseHeldVerb(ETNWKVerbRole VerbRole);

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Player")
    TObjectPtr<UTNWKGameplayCameraComponent> GameplayCamera;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Player")
    TObjectPtr<UTNWKInteractionFocusComponent> Focus;

    /** TEMP_ capsule body for the proof of concept; hidden once a definition supplies a mesh. */
    UPROPERTY(VisibleAnywhere, Category = "Player")
    TObjectPtr<UStaticMeshComponent> TempBody;

    UPROPERTY(EditDefaultsOnly, Category = "Player")
    TObjectPtr<UTNWKPlayableCharacterDefinition> AmosDefinition;

    UPROPERTY(EditDefaultsOnly, Category = "Player")
    TObjectPtr<UTNWKPlayableCharacterDefinition> NellDefinition;

    UPROPERTY(EditAnywhere, Category = "Player")
    ETNWKPlayableCharacter Protagonist = ETNWKPlayableCharacter::Amos;

    UPROPERTY(EditAnywhere, Category = "Player")
    FTNWKHoldSettings PlayerHold;

private:
    static constexpr int32 RoleCount = 4;

    FTNWKLocomotionIntent Intent;
    bool bWalkToggled = false;
    bool bAiming = false;
    bool bDismountWanted = false;
    float DismountPatience = 0.0f;
    TWeakObjectPtr<ATNWKMountStub> CurrentMount;

    void HandleMountTimeout();
    void HandleDismountTimeout();
    void RestoreOnFoot();

    TWeakObjectPtr<ATNWKHorse> CurrentHorse;
    TWeakObjectPtr<ATNWKHorse> PendingHorse;
    FTimerHandle MountTimer;
    FTNWKRiderPostureTarget RiderPosture;
    /** Saddle height above the horse's capsule, measured when seated: the stable camera pivot. */
    float SaddleHeightOffset = 0.0f;

    TWeakObjectPtr<UTNWKInteractableComponent> FocusedInteractable;
    TArray<FTNWKAvailableVerb> FocusedVerbs;

    /** The verb each role's button is holding, and on which interactable. */
    FName HeldVerb[RoleCount];
    TWeakObjectPtr<UTNWKInteractableComponent> HeldInteractable[RoleCount];
    bool bPrevDown[RoleCount] = { false, false, false, false };

    /** The verb whose CloseView the camera shows. */
    FName CloseViewVerb;
    FDelegateHandle InteractionEventHandle;
};
