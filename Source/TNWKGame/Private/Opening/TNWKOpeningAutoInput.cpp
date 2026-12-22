#include "Opening/TNWKOpeningAutoInput.h"

#include "Camera/PlayerCameraManager.h"
#include "Engine/GameInstance.h"
#include "FrontEnd/TNWKFrontEndSubsystem.h"
#include "Horse/TNWKHorse.h"
#include "Opening/TNWKOpeningDirector.h"
#include "Opening/TNWKSolid.h"
#include "Play/TNWKPlayHudSubsystem.h"
#include "Player/TNWKPlayerCharacter.h"
#include "Player/TNWKPlayerController.h"

void UTNWKOpeningAutoInput::Setup(ATNWKOpeningDirector* InDirector, ATNWKPlayerController* InController)
{
    Director = InDirector;
    Controller = InController;
}

FVector UTNWKOpeningAutoInput::StepTowards(const ATNWKPlayerCharacter& Amos, const FVector& Goal, float DeltaSeconds)
{
    const FVector Feet = Amos.GetActorLocation() - FVector(0, 0, 88);
    SincePlan += DeltaSeconds;
    if (Way.IsEmpty() || FVector::Dist2D(Goal, WayTo) > 40.0 || SincePlan > 1.2f)
    {
        // His own breadth and a little: a way too tight for him is no way.
        Way = TNWKSolid::FindWay(*Amos.GetWorld(), Feet, FVector(Goal.X, Goal.Y, Feet.Z), 36.0);
        WayTo = Goal;
        SincePlan = 0.0f;
    }
    while (Way.Num() > 1 && FVector::Dist2D(Way[0], Feet) < 22.0) { Way.RemoveAt(0); }
    return Way.Num() > 1 ? Way[0] : Goal;
}

void UTNWKOpeningAutoInput::SampleFrame(float DeltaSeconds, FTNWKPlayerInputFrame& OutFrame)
{
    OutFrame.Reset();
    OutFrame.Device = ETNWKInputDevice::KeyboardMouse;
    const ATNWKPlayerController* PC = Controller.Get();
    const ATNWKPlayerCharacter* Amos = PC ? PC->GetPlayerCharacter() : nullptr;
    if (!Director.IsValid() || !Amos)
    {
        return;
    }
    const FTNWKOpeningGoal& Goal = Director->GetGoal();
    const ATNWKHorse* Horse = Amos->GetHorse();
    if (Goal.MoveTo.IsSet())
    {
        const FVector From = Horse ? Horse->GetActorLocation() : Amos->GetActorLocation();
        const FVector To = Goal.MoveTo.GetValue() - From;
        const double Away = To.Size2D();
        if (Horse)
        {
            // Push towards the goal as the camera sees it, and slow before it.
            if (Away > Goal.StopWithin)
            {
                const float Off = FMath::FindDeltaAngleDegrees(static_cast<float>(Horse->GetActorRotation().Yaw), static_cast<float>(To.Rotation().Yaw));
                const float CameraYaw = PC->PlayerCameraManager ? static_cast<float>(PC->PlayerCameraManager->GetCameraRotation().Yaw) : 0.0f;
                const FVector Local = FRotator(0, -CameraYaw, 0).RotateVector(To.GetSafeNormal2D());
                OutFrame.bMoveFromStick = true;
                OutFrame.Move = FVector2D(Local.Y, Local.X) * (Away > 1500.0 && FMath::Abs(Off) < 40.0f ? 0.6 : 0.25);
            }
        }
        else if (Away > Goal.StopWithin)
        {
            const float CameraYaw = PC->PlayerCameraManager ? static_cast<float>(PC->PlayerCameraManager->GetCameraRotation().Yaw) : 0.0f;
            const FVector Next = StepTowards(*Amos, Goal.MoveTo.GetValue(), DeltaSeconds) - From;
            const FVector Local = FRotator(0, -CameraYaw, 0).RotateVector(Next.GetSafeNormal2D());
            OutFrame.Move = FVector2D(Local.Y, Local.X);
            // A sped-up run covers half a metre a frame: ease off near a waypoint instead of stepping over it.
            const double Stride = FMath::Max(1.0, 350.0 * DeltaSeconds);
            if (const double Near = FMath::Min(Away, Next.Size2D()); Near < Stride * 2.0)
            {
                OutFrame.bMoveFromStick = true;
                OutFrame.Move *= FMath::Clamp(Near / (Stride * 2.0), 0.2, 1.0);
            }
        }
    }
    if (Goal.MoveTo.IsSet() && PC->PlayerCameraManager)
    {
        // Look where the goal is, at the pace of a hand on a mouse.
        const float Want = static_cast<float>((Goal.MoveTo.GetValue() - (Horse ? Horse->GetActorLocation() : Amos->GetActorLocation())).Rotation().Yaw);
        const float Turn = FMath::FindDeltaAngleDegrees(static_cast<float>(PC->PlayerCameraManager->GetCameraRotation().Yaw), Want);
        OutFrame.LookMouseDegrees.X = FMath::Clamp(Turn, -200.0f * DeltaSeconds, 200.0f * DeltaSeconds);
    }
    if (Goal.LookAt.IsSet() && PC->PlayerCameraManager)
    {
        const FRotator Now = PC->PlayerCameraManager->GetCameraRotation();
        const FRotator Want = (Goal.LookAt.GetValue() - PC->PlayerCameraManager->GetCameraLocation()).Rotation();
        const float Most = 200.0f * DeltaSeconds;
        OutFrame.LookMouseDegrees.X = FMath::Clamp(FMath::FindDeltaAngleDegrees(static_cast<float>(Now.Yaw), static_cast<float>(Want.Yaw)), -Most, Most);
        OutFrame.LookMouseDegrees.Y = FMath::Clamp(FMath::FindDeltaAngleDegrees(static_cast<float>(Now.Pitch), static_cast<float>(Want.Pitch)), -Most, Most);
    }
    OutFrame.bAimActive = Goal.bAim;
    SinceTap += DeltaSeconds;
    const bool bMayTap = SinceTap > 0.6f;
    const UGameInstance* Game = Director->GetGameInstance();
    if (Goal.bHoldPrimary && Game->GetSubsystem<UTNWKFrontEndSubsystem>()->GetSettings().bToggleHolds)
    {
        // One press starts it, and pressing again would stop it: press only while nothing is moving.
        const TOptional<FTNWKPlayPrompt>& Up = Game->GetSubsystem<UTNWKPlayHudSubsystem>()->GetPrompt();
        if (bMayTap && !(Up.IsSet() && Up->Progress > 0.0f))
        {
            OutFrame.bPrimaryPressed = OutFrame.bPrimaryDown = true;
            SinceTap = 0.0f;
        }
    }
    else if (Goal.bHoldPrimary)
    {
        OutFrame.bPrimaryPressed = !bHeld;
        OutFrame.bPrimaryDown = true;
    }
    else if (Goal.bTapPrimary && bMayTap)
    {
        OutFrame.bPrimaryPressed = OutFrame.bPrimaryDown = true;
        SinceTap = 0.0f;
    }
    bHeld = Goal.bHoldPrimary;
    if (bMayTap && (Goal.bTapFire || Goal.bTapHands || Goal.bTapWarn || Goal.bTapAdjust))
    {
        OutFrame.bFirePressed = Goal.bTapFire;
        OutFrame.bHandsPressed = OutFrame.bHandsDown = Goal.bTapHands;
        OutFrame.bWarnPressed = Goal.bTapWarn;
        OutFrame.bAdjustPressed = Goal.bTapAdjust;
        SinceTap = 0.0f;
    }
    if (Goal.bTapMount && bMayTap)
    {
        OutFrame.bMountPressed = OutFrame.bMountDown = true;
        SinceTap = 0.0f;
    }
}
