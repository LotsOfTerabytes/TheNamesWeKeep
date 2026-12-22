#pragma once

#include "CoreMinimal.h"
#include "Logging/LogMacros.h"
#include "TNWKPlatformTypes.h"
#include "TNWKPlayerTypes.generated.h"

TNWKGAME_API DECLARE_LOG_CATEGORY_EXTERN(LogTNWKPlayer, Log, All);

/** The two playable protagonists. Swaps happen only under the Cover API (D-WS-04). */
UENUM(BlueprintType)
enum class ETNWKPlayableCharacter : uint8
{
    Amos,
    Nell
};

/**
 * Gameplay camera modes (US-GPL-07). The resolved mode is the highest-priority active request, in the order
 * given by UTNWKGameplayCameraComponent::ResolveMode (Memory1891, Close, Aim, Talk, Carry, Mounted, Interior, OnFoot).
 */
UENUM(BlueprintType)
enum class ETNWKCameraMode : uint8
{
    OnFoot,
    Interior,
    Carry,
    Mounted,
    Aim,
    Talk,
    Memory1891,
    /** An interactable's CloseView framing (pins, card, envelopes). */
    Close,
    Count UMETA(Hidden)
};

inline constexpr int32 TNWKCameraModeCount = static_cast<int32>(ETNWKCameraMode::Count);

UENUM(BlueprintType)
enum class ETNWKMoveGait : uint8
{
    Idle,
    Walk,
    Jog,
    Run
};

/** Button roles from INP-02. The layout itself belongs to US-ENG-05 and character-animation. */
UENUM(BlueprintType)
enum class ETNWKVerbRole : uint8
{
    /** Cross, or E on the keyboard: hold the primary verb. */
    Primary,
    /** Circle: set down or back out. */
    Back,
    /** Square: turn or adjust a load. */
    Adjust,
    /** Triangle: mount, dismount, doors. */
    Mount
};

/** A camera pose. Roll is always zero in gameplay (US-GPL-07 criterion 3). */
USTRUCT(BlueprintType)
struct TNWKGAME_API FTNWKCameraView
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
    FVector Location = FVector::ZeroVector;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
    FRotator Rotation = FRotator::ZeroRotator;

    /** Horizontal field of view in degrees. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
    float FieldOfView = 80.0f;

    /** Blends location and FOV linearly and rotation by quaternion slerp; the result never rolls. */
    static FTNWKCameraView Blend(const FTNWKCameraView& From, const FTNWKCameraView& To, float Alpha);

    /** Largest of the location distance (cm) and rotation angle (degrees) between two views, for jump tests. */
    static void Difference(const FTNWKCameraView& A, const FTNWKCameraView& B, float& OutDistanceCm, float& OutAngleDeg);
};

/**
 * A close framing for small hand work, read from an interactable's CloseView block (interactable data contract).
 * Until US-ANI-02 and US-ANI-08 land, focus targets carry this struct directly.
 */
USTRUCT(BlueprintType)
struct TNWKGAME_API FTNWKCameraCloseFraming
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
    bool bValid = false;

    /** Pivot relative to the subject, in the subject's space (cm). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
    FVector PivotOffset = FVector(0.0, 0.0, 0.0);

    /** Boom length from the pivot (cm). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "20", ClampMax = "300"))
    float Distance = 90.0f;

    /** Added to the player's comfort FOV (degrees). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "-30", ClampMax = "10"))
    float FOVOffset = -10.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0.1", ClampMax = "1.5"))
    float BlendTime = 0.5f;
};

/** The locomotion intent the controller hands to US-ANI-03. The controller never moves the capsule itself. */
USTRUCT(BlueprintType)
struct TNWKGAME_API FTNWKLocomotionIntent
{
    GENERATED_BODY()

    /** Unit world direction on the ground plane, or zero when idle. */
    UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
    FVector WorldDirection = FVector::ZeroVector;

    /** Stick deflection 0..1 after the dead zone; 1 for keys. */
    UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
    float Magnitude = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
    ETNWKMoveGait Gait = ETNWKMoveGait::Idle;

    /** Speed for the gait (cm/s), from the playable character definition. */
    UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
    float DesiredSpeed = 0.0f;

    /** Camera yaw this frame, for strafing while aiming. */
    UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
    float CameraYaw = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
    bool bStrafe = false;

    UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
    bool bFromStick = false;
};

/**
 * One frame of player input, already through US-ENG-05's dead zones, hold-or-toggle triggers and sensitivity.
 * Plain data: filled in place every frame, no allocation.
 */
USTRUCT(BlueprintType)
struct TNWKGAME_API FTNWKPlayerInputFrame
{
    GENERATED_BODY()

    /** X right, Y forward, each -1..1, radial dead zone applied. */
    UPROPERTY(BlueprintReadOnly, Category = "Input")
    FVector2D Move = FVector2D::ZeroVector;

    UPROPERTY(BlueprintReadOnly, Category = "Input")
    bool bMoveFromStick = false;

    /** Look this frame in degrees from the right stick (X yaw right, Y pitch up), before comfort invert. */
    UPROPERTY(BlueprintReadOnly, Category = "Input")
    FVector2D LookGamepadDegrees = FVector2D::ZeroVector;

    /** Look this frame in degrees from the mouse, raw with no acceleration, before comfort invert. */
    UPROPERTY(BlueprintReadOnly, Category = "Input")
    FVector2D LookMouseDegrees = FVector2D::ZeroVector;

    /** True when the source already applied invert (US-ENG-05's modifiers), so the camera must not apply it again. */
    UPROPERTY(BlueprintReadOnly, Category = "Input")
    bool bInvertAlreadyApplied = false;

    UPROPERTY(BlueprintReadOnly, Category = "Input")
    ETNWKInputDevice Device = ETNWKInputDevice::Unknown;

    /** Run, already resolved from hold or toggle. */
    UPROPERTY(BlueprintReadOnly, Category = "Input")
    bool bRunActive = false;

    UPROPERTY(BlueprintReadOnly, Category = "Input")
    bool bWalkTogglePressed = false;

    /** Aim, already resolved from hold or toggle. */
    UPROPERTY(BlueprintReadOnly, Category = "Input")
    bool bAimActive = false;

    /** R3 or its key: swaps shoulder while aiming, recentres otherwise. One press, never repeated. */
    UPROPERTY(BlueprintReadOnly, Category = "Input")
    bool bCameraButtonPressed = false;

    UPROPERTY(BlueprintReadOnly, Category = "Input")
    bool bPrimaryPressed = false;

    UPROPERTY(BlueprintReadOnly, Category = "Input")
    bool bPrimaryDown = false;

    UPROPERTY(BlueprintReadOnly, Category = "Input")
    bool bBackPressed = false;

    UPROPERTY(BlueprintReadOnly, Category = "Input")
    bool bBackDown = false;

    UPROPERTY(BlueprintReadOnly, Category = "Input")
    bool bAdjustPressed = false;

    UPROPERTY(BlueprintReadOnly, Category = "Input")
    bool bAdjustDown = false;

    UPROPERTY(BlueprintReadOnly, Category = "Input")
    bool bMountPressed = false;

    UPROPERTY(BlueprintReadOnly, Category = "Input")
    bool bMountDown = false;

    UPROPERTY(BlueprintReadOnly, Category = "Input")
    bool bJumpPressed = false;

    /** A shot with a weapon raised; without one, the same as Hands (US-GPL-02). */
    UPROPERTY(BlueprintReadOnly, Category = "Input")
    bool bFirePressed = false;

    UPROPERTY(BlueprintReadOnly, Category = "Input")
    bool bFireDown = false;

    UPROPERTY(BlueprintReadOnly, Category = "Input")
    bool bHandsPressed = false;

    UPROPERTY(BlueprintReadOnly, Category = "Input")
    bool bHandsDown = false;

    UPROPERTY(BlueprintReadOnly, Category = "Input")
    bool bWarnPressed = false;

    UPROPERTY(BlueprintReadOnly, Category = "Input")
    bool bDrawPressed = false;

    UPROPERTY(BlueprintReadOnly, Category = "Input")
    bool bPausePressed = false;

    UPROPERTY(BlueprintReadOnly, Category = "Input")
    bool bMapPressed = false;

    UPROPERTY(BlueprintReadOnly, Category = "Input")
    bool bNotebookPressed = false;

    UPROPERTY(BlueprintReadOnly, Category = "Input")
    bool bWhistlePressed = false;

    UPROPERTY(BlueprintReadOnly, Category = "Input")
    bool bObjectivePressed = false;

    /** Mouse wheel notches this frame: positive brings the camera closer. */
    UPROPERTY(BlueprintReadOnly, Category = "Input")
    float ZoomSteps = 0.0f;

    bool HasLookInput() const
    {
        return !LookGamepadDegrees.IsNearlyZero(1.0e-4) || !LookMouseDegrees.IsNearlyZero(1.0e-4);
    }

    void Reset() { *this = FTNWKPlayerInputFrame(); }
};
