#include "Player/TNWKPlayerController.h"

#include "EnhancedPlayerInput.h"
#include "Player/TNWKGameplayCameraComponent.h"
#include "Player/TNWKPlayerCameraManager.h"
#include "Player/TNWKPlayerCharacter.h"
#include "TNWKLog.h"
#include "Wiring/TNWKInputLayerSource.h"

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
        SetInputSource(NewObject<UTNWKInputLayerSource>(this, TEXT("InputLayerSource")));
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
    if (ATNWKPlayerCharacter* PlayerCharacter = GetPlayerCharacter())
    {
        PlayerCharacter->SetAiming(false);
        PlayerCharacter->ReleaseAllVerbs();
        PlayerCharacter->StopLocomotion();
    }
}

void ATNWKPlayerController::ResumeControlFromScene(const FTNWKCameraView& FinalSceneView, float BlendBackSeconds)
{
    ATNWKPlayerCharacter* PlayerCharacter = GetPlayerCharacter();
    if (PlayerCharacter)
    {
        // Cut the view target back with no camera-manager blend: the gameplay camera starts on the scene's view.
        SetViewTarget(PlayerCharacter);
        PlayerCharacter->GetGameplayCamera()->ResetToView(FinalSceneView, BlendBackSeconds);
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
        Frame.LookGamepadDegrees *= StickLookScale;
    }

    ATNWKPlayerCharacter* PlayerCharacter = GetPlayerCharacter();
    if (!PlayerCharacter || bSceneHasControl)
    {
        return;
    }
    UTNWKGameplayCameraComponent* Camera = PlayerCharacter->GetGameplayCamera();

    PlayerCharacter->SetAiming(Frame.bAimActive);
    if (Frame.bCameraButtonPressed)
    {
        if (PlayerCharacter->IsAiming())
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
    Camera->AddZoom(Frame.ZoomSteps);
    SetControlRotation(Camera->GetCameraFacing());

    // Presses and releases go to the focused interactable's verbs (US-ANI-02), then to mounts and the broadcast.
    PlayerCharacter->UpdateVerbButtons(Frame);

    PlayerCharacter->ApplyInputFrame(Frame, static_cast<float>(Camera->GetCameraFacing().Yaw));
}
