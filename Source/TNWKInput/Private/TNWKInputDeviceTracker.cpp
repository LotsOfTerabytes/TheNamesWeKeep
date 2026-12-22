#include "TNWKInputDeviceTracker.h"

#include "TNWKInputActionRegistry.h"

namespace TNWKInputDevicePrivate
{
    constexpr double StickPastDeadZone = 0.1;
    constexpr double StickTravelToSwitch = 0.25;
}

bool FTNWKInputDeviceTracker::SetDevice(ETNWKInputDevice NewDevice)
{
    if (Device == NewDevice)
    {
        return false;
    }
    Device = NewDevice;
    MouseCounts = 0.0;
    MouseWindowStart = -1.0;
    RestingSticks[0] = Sticks[0];
    RestingSticks[1] = Sticks[1];
    return true;
}

bool FTNWKInputDeviceTracker::NoteFamily(ETNWKInputFamily Family)
{
    return SetDevice(Family == ETNWKInputFamily::Gamepad ? ETNWKInputDevice::DualShock4 : ETNWKInputDevice::KeyboardMouse);
}

bool FTNWKInputDeviceTracker::NoteKey(const FKey& Key)
{
    // Stick directions also arrive as button presses, at a threshold that isn't the player's dead zone.
    if (!Key.IsValid() || FTNWKInputActionRegistry::IsStickDirection(Key))
    {
        return false;
    }
    return NoteFamily(FTNWKInputActionRegistry::GetKeyFamily(Key));
}

bool FTNWKInputDeviceTracker::NoteMouseMove(const FVector2D& Counts, double NowSeconds)
{
    if (Device == ETNWKInputDevice::KeyboardMouse)
    {
        return false;
    }
    if (MouseWindowStart < 0.0 || NowSeconds - MouseWindowStart > MouseWindowSeconds)
    {
        MouseWindowStart = NowSeconds;
        MouseCounts = 0.0;
    }
    MouseCounts += Counts.Size();
    return MouseCounts >= MouseCountsToSwitch && SetDevice(ETNWKInputDevice::KeyboardMouse);
}

bool FTNWKInputDeviceTracker::NoteStickAxis(const FKey& AxisKey, float Value, float DeadZone)
{
    int32 Stick = 0;
    if (AxisKey == EKeys::Gamepad_LeftX)
    {
        Sticks[0].X = Value;
    }
    else if (AxisKey == EKeys::Gamepad_LeftY)
    {
        Sticks[0].Y = Value;
    }
    else if (AxisKey == EKeys::Gamepad_RightX)
    {
        Stick = 1;
        Sticks[1].X = Value;
    }
    else if (AxisKey == EKeys::Gamepad_RightY)
    {
        Stick = 1;
        Sticks[1].Y = Value;
    }
    else
    {
        return false;
    }

    const double Length = Sticks[Stick].Size();
    if (Length <= DeadZone)
    {
        RestingSticks[Stick] = FVector2D::ZeroVector;
        return false;
    }
    return Length > DeadZone + TNWKInputDevicePrivate::StickPastDeadZone
        && FVector2D::Distance(Sticks[Stick], RestingSticks[Stick]) > TNWKInputDevicePrivate::StickTravelToSwitch
        && SetDevice(ETNWKInputDevice::DualShock4);
}
