#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Player/TNWKCameraTarget.h"
#include "Player/TNWKPlayerTypes.h"
#include "TNWKPlayerCharacter.generated.h"

class ATNWKMountStub;
class UStaticMeshComponent;
class UTNWKFocusTargetComponent;
class UTNWKGameplayCameraComponent;
class UTNWKInteractionFocusComponent;
class UTNWKPlayableCharacterDefinition;

DECLARE_MULTICAST_DELEGATE_TwoParams(FTNWKOnProtagonistChanged, ETNWKPlayableCharacter /*New*/, ETNWKPlayableCharacter /*Old*/);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTNWKOnVerbRequested, ETNWKVerbRole, Role, UTNWKFocusTargetComponent*, FocusedTarget);

/** Asks the Cover API (ui-ux, US-UI-04) whether the screen is covered. Bound by ui-ux; unbound in the prototype. */
DECLARE_DELEGATE_RetVal_OneParam(bool, FTNWKIsCoveredQuery, const UWorld*);

/** Receives the controller's locomotion intent (US-ANI-03's adapter binds this). */
DECLARE_DELEGATE_OneParam(FTNWKLocomotionIntentHandler, const FTNWKLocomotionIntent&);

/**
 * The controlled character, Amos or Nell (player pawn and camera contract, US-GPL-07).
 *
 * The character turns the controller's input frame into a locomotion intent and hands it to US-ANI-03. Until
 * ANI-03's motion matching binds LocomotionIntentHandler, the stand-in path feeds Character Movement with the
 * gait's speed, which is enough for the proof of concept. A TEMP_ body (an engine cylinder) shows the capsule
 * until a definition supplies a mesh; it never ships (D-CH-16).
 */
UCLASS(Config = Game)
class TNWKGAME_API ATNWKPlayerCharacter : public ACharacter, public ITNWKCameraTarget
{
    GENERATED_BODY()

public:
    ATNWKPlayerCharacter(const FObjectInitializer& ObjectInitializer);

    virtual void BeginPlay() override;

    // ITNWKCameraTarget
    virtual FVector GetCameraPivotLocation() const override;
    virtual FVector GetCameraPivotBob() const override { return FVector::ZeroVector; }
    virtual float GetCameraFacingYaw() const override;
    virtual FVector GetCameraTargetVelocity() const override;

    /** Turns one input frame into a locomotion intent, relative to the camera's yaw. */
    void ApplyInputFrame(const FTNWKPlayerInputFrame& Frame, float CameraYaw);

    /** Stops at once (scene takes control): the intent drops to idle the same frame. */
    void StopLocomotion();

    /** Walk, jog or run from stick deflection; on keys, jog unless the walk toggle or run key says otherwise. */
    static ETNWKMoveGait ResolveGait(float Magnitude, bool bFromStick, bool bWalkToggled, bool bRunActive);

    const FTNWKLocomotionIntent& GetLocomotionIntent() const { return Intent; }

    FTNWKLocomotionIntentHandler LocomotionIntentHandler;

    // ---- Protagonist ----

    UFUNCTION(BlueprintPure, Category = "TNWK|Player")
    ETNWKPlayableCharacter GetProtagonist() const { return Protagonist; }

    /** Swap Amos and Nell. Refused unless the Cover API says the screen is covered (D-WS-04). */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Player")
    bool SwapProtagonist(ETNWKPlayableCharacter NewProtagonist);

    FTNWKOnProtagonistChanged OnProtagonistChanged;

    /** ui-ux binds this to the Cover API's IsCovered. */
    static FTNWKIsCoveredQuery IsCoveredQuery;

    // ---- Verbs and focus ----

    /** A button role was pressed: Mount toggles the stub; every role is broadcast for interactables and prompts. */
    void RequestVerb(ETNWKVerbRole Role);

    UPROPERTY(BlueprintAssignable, Category = "TNWK|Player")
    FTNWKOnVerbRequested OnVerbRequested;

    // ---- Aim and mount ----

    void SetAiming(bool bAim);
    bool IsAiming() const { return bAiming; }

    bool MountStub(ATNWKMountStub* Mount);
    void Dismount();

    UFUNCTION(BlueprintPure, Category = "TNWK|Player")
    bool IsMounted() const { return CurrentMount.IsValid(); }

    UTNWKGameplayCameraComponent* GetGameplayCamera() const { return GameplayCamera; }
    UTNWKInteractionFocusComponent* GetFocus() const { return Focus; }

protected:
    void ApplyDefinition(ETNWKPlayableCharacter Which);
    const UTNWKPlayableCharacterDefinition* GetDefinition(ETNWKPlayableCharacter Which) const;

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

private:
    FTNWKLocomotionIntent Intent;
    bool bWalkToggled = false;
    bool bAiming = false;
    TWeakObjectPtr<ATNWKMountStub> CurrentMount;
};
