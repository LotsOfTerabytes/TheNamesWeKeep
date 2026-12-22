#include "Wiring/TNWKInputLayerSource.h"

#include "GameFramework/PlayerController.h"
#include "Player/TNWKPlayerCharacter.h"
#include "TNWKInputSubsystem.h"

void UTNWKInputLayerSource::BindToPlayer(APlayerController* PlayerController)
{
    Controller = PlayerController;
    Input = UTNWKInputSubsystem::Get(PlayerController);
    if (Input.IsValid()) { Input->Attach(PlayerController); }
}

void UTNWKInputLayerSource::UnbindFromPlayer(APlayerController* PlayerController)
{
    // After travel the next level's controller may already have it.
    if (Input.IsValid() && Input->IsAttachedTo(PlayerController)) { Input->Detach(); }
    Input.Reset();
    Controller.Reset();
}

void UTNWKInputLayerSource::SampleFrame(float DeltaSeconds, FTNWKPlayerInputFrame& OutFrame)
{
    OutFrame.Reset();
    if (!Input.IsValid()) { return; }
    const APlayerController* PlayerController = Controller.Get();
    const ATNWKPlayerCharacter* Character = PlayerController ? Cast<ATNWKPlayerCharacter>(PlayerController->GetPawn()) : nullptr;
    Input->SetGameplayContext(Character && Character->IsMounted() ? ETNWKInputContext::Riding : ETNWKInputContext::OnFoot);
    Input->SampleFrame(DeltaSeconds, Now);
    if (!Input->IsMenuOpen()) { Translate(Now, OutFrame); } // A menu's Enter is not the game's Use.
}

void UTNWKInputLayerSource::Translate(const FTNWKInputSnapshot& From, FTNWKPlayerInputFrame& To)
{
    using EAction = ETNWKInputAction;
    To.Move = From.Move;
    To.bMoveFromStick = From.bMoveFromStick;
    To.LookGamepadDegrees = From.LookStickDegrees;
    To.LookMouseDegrees = From.LookMouseDegrees;
    To.bInvertAlreadyApplied = true;
    To.Device = From.Device;
    To.ZoomSteps = From.ZoomSteps;

    To.bRunActive = From.Button(EAction::Run).bDown;
    To.bAimActive = From.Button(EAction::Aim).bDown;
    To.bWalkTogglePressed = From.Button(EAction::WalkToggle).bPressed;
    To.bCameraButtonPressed = From.Button(EAction::Camera).bPressed;
    To.bPrimaryPressed = From.Button(EAction::Primary).bPressed;
    To.bPrimaryDown = From.Button(EAction::Primary).bDown;
    To.bBackPressed = From.Button(EAction::Back).bPressed;
    To.bBackDown = From.Button(EAction::Back).bDown;
    To.bAdjustPressed = From.Button(EAction::Adjust).bPressed;
    To.bAdjustDown = From.Button(EAction::Adjust).bDown;
    To.bMountPressed = From.Button(EAction::Mount).bPressed;
    To.bMountDown = From.Button(EAction::Mount).bDown;
    To.bJumpPressed = From.Button(EAction::Jump).bPressed;
    To.bFirePressed = From.Button(EAction::Fire).bPressed;
    To.bFireDown = From.Button(EAction::Fire).bDown;
    To.bHandsPressed = From.Button(EAction::Hands).bPressed;
    To.bHandsDown = From.Button(EAction::Hands).bDown;
    To.bWarnPressed = From.Button(EAction::Warn).bPressed;
    To.bDrawPressed = From.Button(EAction::Draw).bPressed;

    To.bPausePressed = From.Button(EAction::Pause).bPressed;
    To.bMapPressed = From.Button(EAction::Map).bPressed;
    To.bNotebookPressed = From.Button(EAction::Journal).bPressed;
    To.bWhistlePressed = From.Button(EAction::Whistle).bPressed;
    To.bObjectivePressed = From.Button(EAction::Objective).bPressed;
}
