#include "Wiring/TNWKScenePlayerCamera.h"

#include "Camera/CameraTypes.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "Player/TNWKGameplayCameraComponent.h"
#include "Player/TNWKPlayerCharacter.h"
#include "Player/TNWKPlayerController.h"

FTNWKScenePlayerCamera::FTNWKScenePlayerCamera(UWorld* InWorld)
    : World(InWorld)
{
}

ATNWKPlayerController* FTNWKScenePlayerCamera::FindController() const
{
    const UWorld* CurrentWorld = World.Get();
    return CurrentWorld ? Cast<ATNWKPlayerController>(CurrentWorld->GetFirstPlayerController()) : nullptr;
}

void FTNWKScenePlayerCamera::TakeCamera(FName SceneId)
{
    ATNWKPlayerController* Controller = FindController();
    if (!Controller)
    {
        return;
    }
    if (const ATNWKPlayerCharacter* Character = Controller->GetPlayerCharacter())
    {
        TakenView = Character->GetGameplayCamera()->GetLiveView();
    }
    Controller->ReleaseControlToScene();
    bTaken = true;
    UE_LOG(LogTNWKPlayer, Log, TEXT("Scene %s took the player camera."), *SceneId.ToString());
}

void FTNWKScenePlayerCamera::HandBackCamera(FName SceneId)
{
    ATNWKPlayerController* Controller = FindController();
    if (!Controller || !bTaken)
    {
        bTaken = false;
        return;
    }
    bTaken = false;

    // The cache still holds the last rendered frame: the scene's final camera.
    FTNWKCameraView FinalView = TakenView;
    if (const APlayerCameraManager* CameraManager = Controller->PlayerCameraManager)
    {
        const FMinimalViewInfo& Cached = CameraManager->GetCameraCacheView();
        FinalView.Location = Cached.Location;
        FinalView.Rotation = Cached.Rotation;
        FinalView.FieldOfView = Cached.FOV;
    }
    Controller->ResumeControlFromScene(FinalView, BlendBackSeconds);
    UE_LOG(LogTNWKPlayer, Log, TEXT("Scene %s handed the player camera back."), *SceneId.ToString());
}
