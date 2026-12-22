#include "Player/TNWKDefaultPlayerInputSource.h"

#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedPlayerInput.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"

namespace
{
    void AddDeadZone(FEnhancedActionKeyMapping& Mapping, UObject* Outer, float Lower)
    {
        UInputModifierDeadZone* DeadZone = NewObject<UInputModifierDeadZone>(Outer);
        DeadZone->LowerThreshold = Lower;
        DeadZone->UpperThreshold = 1.0f;
        DeadZone->Type = EDeadZoneType::Radial;
        Mapping.Modifiers.Add(DeadZone);
    }

    void MapDirectionKey(UInputMappingContext* Context, const UInputAction* Action, const FKey& Key, bool bSwizzleToY, bool bNegate)
    {
        FEnhancedActionKeyMapping& Mapping = Context->MapKey(Action, Key);
        if (bSwizzleToY)
        {
            UInputModifierSwizzleAxis* Swizzle = NewObject<UInputModifierSwizzleAxis>(Context);
            Swizzle->Order = EInputAxisSwizzle::YXZ;
            Mapping.Modifiers.Add(Swizzle);
        }
        if (bNegate)
        {
            Mapping.Modifiers.Add(NewObject<UInputModifierNegate>(Context));
        }
    }

    float ResponseCurve(float Value)
    {
        return FMath::Sign(Value) * Value * Value;
    }
}

UInputAction* UTNWKDefaultPlayerInputSource::MakeAction(const TCHAR* Name, bool bAxis2D)
{
    UInputAction* Action = NewObject<UInputAction>(this, FName(Name));
    // W with S, or two fingers on one direction, must add up rather than the last key winning.
    Action->AccumulationBehavior = EInputActionAccumulationBehavior::Cumulative;
    Action->ValueType = bAxis2D ? EInputActionValueType::Axis2D : EInputActionValueType::Boolean;
    return Action;
}

void UTNWKDefaultPlayerInputSource::BindToPlayer(APlayerController* PlayerController)
{
    Controller = PlayerController;
    if (!PlayerController)
    {
        return;
    }

    if (!Context)
    {
        MoveStick = MakeAction(TEXT("IA_TEMP_MoveStick"), true);
        MoveKeys = MakeAction(TEXT("IA_TEMP_MoveKeys"), true);
        LookStick = MakeAction(TEXT("IA_TEMP_LookStick"), true);
        LookMouse = MakeAction(TEXT("IA_TEMP_LookMouse"), true);
        Run = MakeAction(TEXT("IA_TEMP_Run"), false);
        WalkToggle = MakeAction(TEXT("IA_TEMP_WalkToggle"), false);
        Aim = MakeAction(TEXT("IA_TEMP_Aim"), false);
        CameraButton = MakeAction(TEXT("IA_TEMP_CameraButton"), false);
        Primary = MakeAction(TEXT("IA_TEMP_Primary"), false);
        Back = MakeAction(TEXT("IA_TEMP_Back"), false);
        Adjust = MakeAction(TEXT("IA_TEMP_Adjust"), false);
        Mount = MakeAction(TEXT("IA_TEMP_Mount"), false);
        Jump = MakeAction(TEXT("IA_TEMP_Jump"), false);
        Zoom = MakeAction(TEXT("IA_TEMP_Zoom"), true);

        Context = NewObject<UInputMappingContext>(this, TEXT("IMC_TEMP_PlayerDefault"));

        AddDeadZone(Context->MapKey(MoveStick, EKeys::Gamepad_Left2D), Context, 0.15f);
        AddDeadZone(Context->MapKey(LookStick, EKeys::Gamepad_Right2D), Context, 0.12f);
        Context->MapKey(LookMouse, EKeys::Mouse2D);

        MapDirectionKey(Context, MoveKeys, EKeys::W, true, false);
        MapDirectionKey(Context, MoveKeys, EKeys::S, true, true);
        MapDirectionKey(Context, MoveKeys, EKeys::D, false, false);
        MapDirectionKey(Context, MoveKeys, EKeys::A, false, true);

        Context->MapKey(Run, EKeys::LeftShift);
        Context->MapKey(WalkToggle, EKeys::LeftControl);
        Context->MapKey(Aim, EKeys::Gamepad_LeftTriggerAxis);
        Context->MapKey(Aim, EKeys::RightMouseButton);
        Context->MapKey(CameraButton, EKeys::Gamepad_RightThumbstick);
        Context->MapKey(CameraButton, EKeys::MiddleMouseButton);
        Context->MapKey(CameraButton, EKeys::V);
        Context->MapKey(Primary, EKeys::Gamepad_FaceButton_Bottom);
        Context->MapKey(Primary, EKeys::E);
        Context->MapKey(Back, EKeys::Gamepad_FaceButton_Right);
        Context->MapKey(Back, EKeys::Q);
        Context->MapKey(Adjust, EKeys::Gamepad_FaceButton_Left);
        Context->MapKey(Adjust, EKeys::R);
        Context->MapKey(Mount, EKeys::Gamepad_FaceButton_Top);
        Context->MapKey(Mount, EKeys::F);
        Context->MapKey(Jump, EKeys::Gamepad_DPad_Down);
        Context->MapKey(Jump, EKeys::SpaceBar);
        Context->MapKey(Zoom, EKeys::MouseWheelAxis);
    }

    if (const ULocalPlayer* LocalPlayer = PlayerController->GetLocalPlayer())
    {
        if (UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
        {
            Subsystem->AddMappingContext(Context, 0);
        }
    }
}

void UTNWKDefaultPlayerInputSource::UnbindFromPlayer(APlayerController* PlayerController)
{
    if (PlayerController && Context)
    {
        if (const ULocalPlayer* LocalPlayer = PlayerController->GetLocalPlayer())
        {
            if (UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
            {
                Subsystem->RemoveMappingContext(Context);
            }
        }
    }
    Controller.Reset();
}

bool UTNWKDefaultPlayerInputSource::ReadBool(const UEnhancedPlayerInput* Input, const UInputAction* Action) const
{
    return Input && Action && Input->GetActionValue(Action).Get<bool>();
}

FVector2D UTNWKDefaultPlayerInputSource::ReadAxis2D(const UEnhancedPlayerInput* Input, const UInputAction* Action) const
{
    return (Input && Action) ? Input->GetActionValue(Action).Get<FVector2D>() : FVector2D::ZeroVector;
}

void UTNWKDefaultPlayerInputSource::SampleFrame(float DeltaSeconds, FTNWKPlayerInputFrame& OutFrame)
{
    OutFrame.Reset();
    const APlayerController* PC = Controller.Get();
    const UEnhancedPlayerInput* Input = PC ? Cast<UEnhancedPlayerInput>(PC->PlayerInput) : nullptr;
    if (!Input)
    {
        return;
    }

    // Movement: the stick keeps its deflection (walk, jog, run); keys are full deflection.
    const FVector2D Stick = ReadAxis2D(Input, MoveStick);
    const FVector2D Keys = ReadAxis2D(Input, MoveKeys);
    if (!Keys.IsNearlyZero())
    {
        OutFrame.Move = Keys.GetSafeNormal();
        OutFrame.bMoveFromStick = false;
        LastDevice = ETNWKInputDevice::KeyboardMouse;
    }
    else if (!Stick.IsNearlyZero())
    {
        OutFrame.Move = Stick.GetClampedToMaxSize(1.0);
        OutFrame.bMoveFromStick = true;
        LastDevice = ETNWKInputDevice::DualShock4;
    }

    // Look: stick as a rate with a squared response; mouse raw counts to degrees.
    const FVector2D LookPad = ReadAxis2D(Input, LookStick);
    if (!LookPad.IsNearlyZero())
    {
        OutFrame.LookGamepadDegrees.X = ResponseCurve(static_cast<float>(LookPad.X)) * GamepadYawRate * DeltaSeconds;
        OutFrame.LookGamepadDegrees.Y = ResponseCurve(static_cast<float>(LookPad.Y)) * GamepadPitchRate * DeltaSeconds;
        LastDevice = ETNWKInputDevice::DualShock4;
    }
    const FVector2D Mouse = ReadAxis2D(Input, LookMouse);
    if (!Mouse.IsNearlyZero())
    {
        // Degrees per count and nothing else: no smoothing, no acceleration, no frame time, no field of view.
        OutFrame.LookMouseDegrees = FVector2D(Mouse.X, Mouse.Y * MousePitchScale) * MouseDegreesPerCount;
        LastDevice = ETNWKInputDevice::KeyboardMouse;
    }
    OutFrame.bInvertAlreadyApplied = false;
    OutFrame.Device = LastDevice;

    // Buttons: edges detected here; holds resolved as hold or toggle, never repeated presses.
    const bool bRun = ReadBool(Input, Run);
    const bool bWalk = ReadBool(Input, WalkToggle);
    const bool bAim = ReadBool(Input, Aim);
    const bool bCamera = ReadBool(Input, CameraButton);
    const bool bPrimary = ReadBool(Input, Primary);
    const bool bBack = ReadBool(Input, Back);
    const bool bAdjust = ReadBool(Input, Adjust);
    const bool bMount = ReadBool(Input, Mount);
    const bool bJump = ReadBool(Input, Jump);

    if (bRunToggle)
    {
        if (bRun && !bPrevRun)
        {
            bRunLatched = !bRunLatched;
        }
        if (OutFrame.Move.IsNearlyZero())
        {
            bRunLatched = false;
        }
        OutFrame.bRunActive = bRunLatched;
    }
    else
    {
        OutFrame.bRunActive = bRun;
    }

    if (bAimToggle)
    {
        if (bAim && !bPrevAim)
        {
            bAimLatched = !bAimLatched;
        }
        OutFrame.bAimActive = bAimLatched;
    }
    else
    {
        OutFrame.bAimActive = bAim;
    }

    OutFrame.bWalkTogglePressed = bWalk && !bPrevWalk;
    OutFrame.bCameraButtonPressed = bCamera && !bPrevCamera;
    OutFrame.bPrimaryPressed = bPrimary && !bPrevPrimary;
    OutFrame.bPrimaryDown = bPrimary;
    OutFrame.bBackPressed = bBack && !bPrevBack;
    OutFrame.bBackDown = bBack;
    OutFrame.bAdjustPressed = bAdjust && !bPrevAdjust;
    OutFrame.bAdjustDown = bAdjust;
    OutFrame.bMountPressed = bMount && !bPrevMount;
    OutFrame.bMountDown = bMount;
    OutFrame.bJumpPressed = bJump && !bPrevJump;
    OutFrame.ZoomSteps = static_cast<float>(ReadAxis2D(Input, Zoom).X);

    bPrevRun = bRun;
    bPrevWalk = bWalk;
    bPrevAim = bAim;
    bPrevCamera = bCamera;
    bPrevPrimary = bPrimary;
    bPrevBack = bBack;
    bPrevAdjust = bAdjust;
    bPrevMount = bMount;
    bPrevJump = bJump;
}
