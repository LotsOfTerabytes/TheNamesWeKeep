#include "Player/TNWKPlayerCameraManager.h"

#include "Camera/CameraModifier_CameraShake.h"
#include "Camera/CameraShakeBase.h"
#include "Engine/World.h"
#include "Player/TNWKCameraShakeGate.h"

ATNWKPlayerCameraManager::ATNWKPlayerCameraManager(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    ViewPitchMin = -89.0f;
    ViewPitchMax = 89.0f;
    ViewRollMin = 0.0f;
    ViewRollMax = 0.0f;
}

UCameraShakeBase* ATNWKPlayerCameraManager::StartCameraShake(TSubclassOf<UCameraShakeBase> ShakeClass, float Scale,
    ECameraShakePlaySpace PlaySpace, FRotator UserPlaySpaceRot)
{
    // Route through the params overload so the gate runs exactly once.
    return StartCameraShake(ShakeClass, FAddCameraShakeParams(Scale, PlaySpace, UserPlaySpaceRot));
}

UCameraShakeBase* ATNWKPlayerCameraManager::StartCameraShake(TSubclassOf<UCameraShakeBase> ShakeClass, const FAddCameraShakeParams& Params)
{
    float Gated = 0.0f;
    if (UWorld* World = GetWorld())
    {
        if (UTNWKCameraShakeGate* Gate = World->GetSubsystem<UTNWKCameraShakeGate>())
        {
            Gated = Gate->Gate(Params.Scale);
        }
    }
    if (Gated <= 0.0f || !ShakeClass)
    {
        return nullptr;
    }
    FAddCameraShakeParams GatedParams = Params;
    GatedParams.Scale = Gated;
    return Super::StartCameraShake(ShakeClass, GatedParams);
}

void ATNWKPlayerCameraManager::UpdateViewTarget(FTViewTarget& OutVT, float DeltaTime)
{
    Super::UpdateViewTarget(OutVT, DeltaTime);
    OutVT.POV.Rotation.Roll = 0.0;
}
