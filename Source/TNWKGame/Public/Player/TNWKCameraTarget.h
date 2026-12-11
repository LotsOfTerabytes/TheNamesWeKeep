#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Player/TNWKPlayerTypes.h"
#include "TNWKCameraTarget.generated.h"

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UTNWKCameraTarget : public UInterface
{
    GENERATED_BODY()
};

/**
 * What the gameplay camera follows: the player character on foot, ATNWKMountStub now, the horse after US-HOR-01.
 * An actor that does not implement this is still followable through the camera's fallback (actor location,
 * bounds height, yaw and velocity), so lower modules need not depend on TNWKGame.
 */
class TNWKGAME_API ITNWKCameraTarget
{
    GENERATED_BODY()

public:
    /** Stabilised pivot in world space, without gait bob. */
    virtual FVector GetCameraPivotLocation() const = 0;

    /** Gait bob at the pivot this frame (world space). Added only when the player's head-bob option is on. */
    virtual FVector GetCameraPivotBob() const { return FVector::ZeroVector; }

    /** Facing yaw (degrees): the auto-recentre goal. */
    virtual float GetCameraFacingYaw() const = 0;

    virtual FVector GetCameraTargetVelocity() const = 0;

    /** The mode this target asks for: OnFoot for people, Mounted for horses. */
    virtual ETNWKCameraMode GetPreferredCameraMode() const { return ETNWKCameraMode::OnFoot; }
};
