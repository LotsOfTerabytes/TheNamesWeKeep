#pragma once

#include "TNWKInputTypes.h"

/**
 * Which device the player is using. A press switches at once. A mouse needs 4 counts within 0.1 s, and a stick
 * must both leave its dead zone and move from where it rested when the player left it, so a drifting stick or a
 * nudged mouse can't flick the prompts back and forth (INP-03).
 *
 * Every Note function returns true when the device changed.
 */
class TNWKINPUT_API FTNWKInputDeviceTracker
{
public:
    static constexpr double MouseCountsToSwitch = 4.0;
    static constexpr double MouseWindowSeconds = 0.1;

    ETNWKInputDevice GetDevice() const { return Device; }

    /** Keyboard and mouse until something is used. */
    ETNWKInputFamily GetFamily() const
    {
        return Device == ETNWKInputDevice::DualShock4 ? ETNWKInputFamily::Gamepad : ETNWKInputFamily::KeyboardMouse;
    }

    /** A key, mouse button or controller button went down. Don't report auto-repeat. */
    bool NoteKey(const FKey& Key);
    bool NoteFamily(ETNWKInputFamily Family);
    bool NoteMouseMove(const FVector2D& Counts, double NowSeconds);

    /** One stick axis, raw -1..1. Other keys are ignored. */
    bool NoteStickAxis(const FKey& AxisKey, float Value, float DeadZone);

private:
    bool SetDevice(ETNWKInputDevice NewDevice);

    ETNWKInputDevice Device = ETNWKInputDevice::Unknown;
    double MouseWindowStart = -1.0;
    double MouseCounts = 0.0;
    /** Left, then right. */
    FVector2D Sticks[2] = { FVector2D::ZeroVector, FVector2D::ZeroVector };
    FVector2D RestingSticks[2] = { FVector2D::ZeroVector, FVector2D::ZeroVector };
};
