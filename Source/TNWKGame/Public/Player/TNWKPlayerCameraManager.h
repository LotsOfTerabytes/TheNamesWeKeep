#pragma once

#include "CoreMinimal.h"
#include "Camera/PlayerCameraManager.h"
#include "TNWKPlayerCameraManager.generated.h"

/**
 * Enforces two gameplay camera rules for whatever the view target is: roll is always 0 after modifiers and
 * shakes (criterion 3), and every shake passes UTNWKCameraShakeGate, so "shake off" means zero amplitude.
 * No slow motion, letterbox or aim snap lives here or anywhere in the camera.
 */
UCLASS()
class TNWKGAME_API ATNWKPlayerCameraManager : public APlayerCameraManager
{
    GENERATED_BODY()

public:
    ATNWKPlayerCameraManager(const FObjectInitializer& ObjectInitializer);

    virtual UCameraShakeBase* StartCameraShake(TSubclassOf<UCameraShakeBase> ShakeClass, float Scale = 1.f,
        ECameraShakePlaySpace PlaySpace = ECameraShakePlaySpace::CameraLocal, FRotator UserPlaySpaceRot = FRotator::ZeroRotator) override;
    virtual UCameraShakeBase* StartCameraShake(TSubclassOf<UCameraShakeBase> ShakeClass, const FAddCameraShakeParams& Params) override;

protected:
    virtual void UpdateViewTarget(FTViewTarget& OutVT, float DeltaTime) override;
};
