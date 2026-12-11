#include "Player/TNWKPlayerController.h"

#include "EnhancedPlayerInput.h"
#include "Player/TNWKDefaultPlayerInputSource.h"
#include "Player/TNWKGameplayCameraComponent.h"
#include "Player/TNWKPlayerCameraManager.h"
#include "Player/TNWKPlayerCharacter.h"
#include "TNWKLog.h"

DECLARE_CYCLE_STAT(TEXT("Player controller"), STAT_TNWKPlayerController, STATGROUP_TNWK);

ATNWKPlayerController::ATNWKPlayerController(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    // Enhanced Input needs its player input class; set here so Config/ needs no change.
    OverridePlayerInputClass = UEnhancedPlayerInput::StaticClass();
    PlayerCameraManagerClass = ATNWKPlayerCameraManager::StaticClass();
}

ATNWKPlayerCharacter* ATNWKPlayerController::GetPlayerCharacter() const
{
    return Cast<ATNWKPlayerCharacter>(GetPawn());
}

void ATNWKPlayerController::SetInputSource(UObject* Source)
{
    ITNWKPlayerInputSource* AsSource = Cast<ITNWKPlayerInputSource>(Source);
    if (Source && !AsSource)
    {
        UE_LOG(LogTNWKPlayer, Warning, TEXT("SetInputSource: %s does not implement ITNWKPlayerInputSource."), *GetNameSafe(Source));
        return;
    }
    if (InputSource && bBound)
    {
        InputSource->UnbindFromPlayer(this);
    }
    InputSourceObject = Source;
    InputSource = AsSource;
    bBound = false;
    Frame.Reset();
    if (InputSource && GetLocalPlayer())
    {
        InputSource->BindToPlayer(this);
        bBound = true;
    }
}

void ATNWKPlayerController::EnsureInputSource()
{
    if (!InputSource)
    {
        SetInputSource(NewObject<UTNWKDefaultPlayerInputSource>(this, TEXT("TEMP_DefaultPlayerInputSource")));
    }
    else if (!bBound && GetLocalPlayer())
    {
        InputSource->BindToPlayer(this);
        bBound = true;
    }
}

void ATNWKPlayerController::ReceivedPlayer()
{
    Super::ReceivedPlayer();
    EnsureInputSource();
}

void ATNWKPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (InputSource && bBound)
    {
        InputSource->UnbindFromPlayer(this);
        bBound = false;
    }
    Super::EndPlay(EndPlayReason);
}

void ATNWKPlayerController::ReleaseControlToScene()
{
    bSceneHasControl = true;
    Frame.Reset();
    if (ATNWKPlayerCharacter* Character = GetPlayerCharacter())
    {
        Character->SetAiming(false);
        Character->StopLocomotion();
    }
}

void ATNWKPlayerController::ResumeControlFromScene(const FTNWKCameraView& FinalSceneView, float BlendBackSeconds)
{
    ATNWKPlayerCharacter* Character = GetPlayerCharacter();
    if (Character)
    {
        // Cut the view target back with no camera-manager blend: the gameplay camera starts on the scene's view.
        SetViewTarget(Character);
        Character->GetGameplayCamera()->ResetToView(FinalSceneView, BlendBackSeconds);
    }
    bSceneHasControl = false;
    Frame.Reset();
}

void ATNWKPlayerController::PlayerTick(float DeltaTime)
{
    Super::PlayerTick(DeltaTime);
    SCOPE_CYCLE_COUNTER(STAT_TNWKPlayerController);

    if (bSceneHasControl || !InputSource || IsPaused())
    {
        Frame.Reset();
    }
    else
    {
        InputSource->SampleFrame(DeltaTime, Frame);
    }

    ATNWKPlayerCharacter* Character = GetPlayerCharacter();
    if (!Character || bSceneHasControl)
    {
        return;
    }
    UTNWKGameplayCameraComponent* Camera = Character->GetGameplayCamera();

    Character->SetAiming(Frame.bAimActive);
    if (Frame.bCameraButtonPressed)
    {
        if (Character->IsAiming())
        {
            Camera->SwapShoulder();
        }
        else
        {
            Camera->RequestRecentre();
        }
    }

    // Look applies the frame it is sampled; control rotation follows the camera so aim and movement agree.
    Camera->AddLookInput(Frame);
    SetControlRotation(Camera->GetCameraFacing());

    if (Frame.bPrimaryPressed)
    {
        Character->RequestVerb(ETNWKVerbRole::Primary);
    }
    if (Frame.bBackPressed)
    {
        Character->RequestVerb(ETNWKVerbRole::Back);
    }
    if (Frame.bAdjustPressed)
    {
        Character->RequestVerb(ETNWKVerbRole::Adjust);
    }
    if (Frame.bMountPressed)
    {
        Character->RequestVerb(ETNWKVerbRole::Mount);
    }

    Character->ApplyInputFrame(Frame, static_cast<float>(Camera->GetCameraFacing().Yaw));
}
