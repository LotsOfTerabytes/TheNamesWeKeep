#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "Logging/LogMacros.h"
#include "TNWKPlatformTypes.h"
#include "TNWKInputTypes.generated.h"

TNWKINPUT_API DECLARE_LOG_CATEGORY_EXTERN(LogTNWKInput, Log, All);

/**
 * Every action the game reads (US-ENG-05). Roles follow INP-02: one button per role. Append new actions before
 * Count and give them a row in FTNWKInputActionRegistry; saves use the registry's text ID, never this number.
 */
UENUM(BlueprintType)
enum class ETNWKInputAction : uint8
{
    /** Analog stick move. Keys use the four directions below. */
    Move,
    MoveForward,
    MoveBack,
    MoveLeft,
    MoveRight,
    /** Mouse or stick look. */
    Look,
    Run,
    WalkToggle,
    /** Cross: the primary verb. Confirm in menus. */
    Primary,
    /** Circle: set down or back out. */
    Back,
    /** Square: turn or adjust a load. */
    Adjust,
    /** Triangle: mount, dismount, doors. */
    Mount,
    Aim,
    /** R3: recentre, or swap shoulder while aiming. */
    Camera,
    Whistle,
    Map,
    Journal,
    Pause,
    /** Look at the thing worth noticing. */
    Focus,
    Jump,
    /** Show the objective line again. */
    Objective,
    /** Mouse wheel: the camera closer or further. */
    Zoom,
    /** R2 or the left mouse button: a shot with a weapon raised; without one, the same as Hands (US-GPL-02). */
    Fire,
    /** R1: a press shoves, a hold takes hold, a press at a run tackles. */
    Hands,
    /** Call out to whoever is in front, to stop. */
    Warn,
    /** Draw, or put it away. */
    Draw,
    Count UMETA(Hidden)
};

/** Shared is on in every gameplay context. OnFoot, Riding and Carry exclude each other. Menu excludes them all. */
UENUM(BlueprintType)
enum class ETNWKInputContext : uint8
{
    Shared,
    OnFoot,
    Riding,
    Carry,
    Menu,
    Count UMETA(Hidden)
};

UENUM(BlueprintType)
enum class ETNWKInputFamily : uint8
{
    KeyboardMouse,
    Gamepad,
    Count UMETA(Hidden)
};

UENUM(BlueprintType)
enum class ETNWKHoldMode : uint8
{
    /** Active while the button is held. */
    Hold,
    /** One press on, the next press off. Never more than one press (D-CH-08). */
    Toggle
};

/** Which symbols a controller shows. A DualShock 4 through Steam Input looks like any pad to Windows, so it is a choice. */
UENUM(BlueprintType)
enum class ETNWKGlyphStyle : uint8
{
    DualShock4,
    GenericPad
};

inline constexpr int32 TNWKInputActionCount = static_cast<int32>(ETNWKInputAction::Count);
inline constexpr int32 TNWKInputContextCount = static_cast<int32>(ETNWKInputContext::Count);
inline constexpr int32 TNWKInputFamilyCount = static_cast<int32>(ETNWKInputFamily::Count);
/** Bindings per action, per context, per device family. */
inline constexpr int32 TNWKInputSlotCount = 2;

/** One button this frame, with hold or toggle already resolved. */
struct FTNWKButtonState
{
    bool bPressed = false;
    bool bReleased = false;
    bool bDown = false;
};

/** One frame of input in final units. Filled in place; never allocates. */
struct FTNWKInputSnapshot
{
    /** X right, Y forward, length 0..1, dead zone applied. */
    FVector2D Move = FVector2D::ZeroVector;
    bool bMoveFromStick = false;

    /** Degrees to turn this frame: X yaw right, Y pitch up. Sensitivity and invert are applied. */
    FVector2D LookStickDegrees = FVector2D::ZeroVector;
    FVector2D LookMouseDegrees = FVector2D::ZeroVector;

    /** Wheel notches: positive brings the camera closer. */
    float ZoomSteps = 0.0f;

    ETNWKInputDevice Device = ETNWKInputDevice::Unknown;
    FTNWKButtonState Buttons[TNWKInputActionCount];

    const FTNWKButtonState& Button(ETNWKInputAction Action) const { return Buttons[static_cast<int32>(Action)]; }
};
