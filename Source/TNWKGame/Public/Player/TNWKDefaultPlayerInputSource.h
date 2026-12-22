#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Player/TNWKPlayerInputSource.h"
#include "TNWKDefaultPlayerInputSource.generated.h"

class UInputAction;
class UInputMappingContext;
class UEnhancedPlayerInput;

/**
 * No longer in play: UTNWKInputLayerSource replaced it. Kept as the record of the feel the owner approved, which
 * TNWK.Game.PlayerOptions.MouseFeel holds the input layer to.
 *
 * TEMP stand-in for US-ENG-05: builds Enhanced Input actions and one mapping context in code (no assets), so the
 * proof of concept walks Amos with a gamepad (a DualShock 4 through Steam Input or ENG-05's HID layer arrives on
 * the standard gamepad keys) or keyboard and mouse. Replaced by an adapter over ENG-05's IMC_Gameplay_DS4,
 * IMC_Gameplay_KBM, remapping and UTNWKHoldOrToggleTrigger; nothing here is final layout.
 *
 * Default bindings (INP-02 roles):
 *  - Move: left stick / W A S D. Look: right stick / mouse (raw, no acceleration).
 *  - Primary verb: Cross / E. Back: Circle / Q. Adjust: Square / R. Mount: Triangle / F.
 *  - Aim: L2 / right mouse. Camera button (recentre, or swap shoulder while aiming): R3 / middle mouse / V.
 *  - Jump: D-pad down / Space. Camera distance: mouse wheel.
 *  - Run: full stick deflection / Left Shift held. Walk toggle: Left Ctrl.
 */
UCLASS(Transient)
class TNWKGAME_API UTNWKDefaultPlayerInputSource : public UObject, public ITNWKPlayerInputSource
{
    GENERATED_BODY()

public:
    virtual void BindToPlayer(APlayerController* PlayerController) override;
    virtual void UnbindFromPlayer(APlayerController* PlayerController) override;
    virtual void SampleFrame(float DeltaSeconds, FTNWKPlayerInputFrame& OutFrame) override;

    /** Gamepad look rates at full deflection (degrees per second), with a squared response curve. */
    float GamepadYawRate = 220.0f;
    float GamepadPitchRate = 140.0f;

    /** Mouse degrees per count, so 18 cm of desk turns right round at 1000 DPI. Raw: DefaultInput.ini takes off the 0.07 the engine puts on every mouse axis. */
    float MouseDegreesPerCount = 0.05f;

    /** Vertical look as a share of horizontal, so a small hand movement does not throw the view at the sky. */
    float MousePitchScale = 0.8f;

    /** Hold-or-toggle stand-ins for ENG-05's trigger (D-CH-08: never more than one press). */
    bool bAimToggle = false;
    bool bRunToggle = false;

private:
    UInputAction* MakeAction(const TCHAR* Name, bool bAxis2D);
    bool ReadBool(const UEnhancedPlayerInput* Input, const UInputAction* Action) const;
    FVector2D ReadAxis2D(const UEnhancedPlayerInput* Input, const UInputAction* Action) const;

    TWeakObjectPtr<APlayerController> Controller;

    UPROPERTY(Transient)
    TObjectPtr<UInputMappingContext> Context;

    UPROPERTY(Transient)
    TObjectPtr<UInputAction> MoveStick;
    UPROPERTY(Transient)
    TObjectPtr<UInputAction> MoveKeys;
    UPROPERTY(Transient)
    TObjectPtr<UInputAction> LookStick;
    UPROPERTY(Transient)
    TObjectPtr<UInputAction> LookMouse;
    UPROPERTY(Transient)
    TObjectPtr<UInputAction> Run;
    UPROPERTY(Transient)
    TObjectPtr<UInputAction> WalkToggle;
    UPROPERTY(Transient)
    TObjectPtr<UInputAction> Aim;
    UPROPERTY(Transient)
    TObjectPtr<UInputAction> CameraButton;
    UPROPERTY(Transient)
    TObjectPtr<UInputAction> Primary;
    UPROPERTY(Transient)
    TObjectPtr<UInputAction> Back;
    UPROPERTY(Transient)
    TObjectPtr<UInputAction> Adjust;
    UPROPERTY(Transient)
    TObjectPtr<UInputAction> Mount;
    UPROPERTY(Transient)
    TObjectPtr<UInputAction> Jump;
    UPROPERTY(Transient)
    TObjectPtr<UInputAction> Zoom;

    bool bPrevRun = false;
    bool bPrevWalk = false;
    bool bPrevAim = false;
    bool bPrevCamera = false;
    bool bPrevPrimary = false;
    bool bPrevBack = false;
    bool bPrevAdjust = false;
    bool bPrevMount = false;
    bool bPrevJump = false;
    bool bAimLatched = false;
    bool bRunLatched = false;
    ETNWKInputDevice LastDevice = ETNWKInputDevice::Unknown;
};
