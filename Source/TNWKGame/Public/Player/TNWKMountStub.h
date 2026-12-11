#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Player/TNWKCameraTarget.h"
#include "TNWKMountStub.generated.h"

class UBoxComponent;
class UTNWKFocusTargetComponent;

UENUM(BlueprintType)
enum class ETNWKMountStubGait : uint8
{
    Stand,
    Walk,
    Trot,
    Canter,
    Gallop
};

/**
 * A grey-box stand-in for a horse, so the mounted camera profile is proven before US-HOR-01 (1.7 to 13 m/s).
 * Prototype only: never placed in a shipping map. Replaced by US-HOR-01's horse, which the camera follows
 * through ITNWKCameraTarget or its actor fallback.
 */
UCLASS(NotBlueprintable)
class TNWKGAME_API ATNWKMountStub : public AActor, public ITNWKCameraTarget
{
    GENERATED_BODY()

public:
    ATNWKMountStub(const FObjectInitializer& ObjectInitializer);

    virtual void Tick(float DeltaSeconds) override;

    // ITNWKCameraTarget
    virtual FVector GetCameraPivotLocation() const override;
    virtual FVector GetCameraPivotBob() const override;
    virtual float GetCameraFacingYaw() const override;
    virtual FVector GetCameraTargetVelocity() const override;
    virtual ETNWKCameraMode GetPreferredCameraMode() const override { return ETNWKCameraMode::Mounted; }

    /** Rider input: Y chooses the gait by deflection, X turns. Zero stops. */
    void SetRiderInput(const FVector2D& Move);

    /** The rider has dismounted: stop unless auto-driving. */
    void ClearRider() { bHasRider = false; RiderInput = FVector2D::ZeroVector; Gait = ETNWKMountStubGait::Stand; }

    UFUNCTION(BlueprintCallable, Category = "TNWK|Mount")
    void SetGait(ETNWKMountStubGait NewGait) { Gait = NewGait; }

    UFUNCTION(BlueprintPure, Category = "TNWK|Mount")
    ETNWKMountStubGait GetGait() const { return Gait; }

    /** Where the rider attaches. */
    USceneComponent* GetSaddle() const { return Saddle; }

    /** Speed in cm/s for a gait: walk 170, trot 350, canter 700, gallop 1300. */
    static float GetGaitSpeed(ETNWKMountStubGait InGait);

    /** Vertical bob (cm) at a gait and time. Pure, for TNWK.Camera.Mounted. */
    static float ComputeBob(ETNWKMountStubGait InGait, float TimeSeconds);

protected:
    UPROPERTY(VisibleAnywhere, Category = "Mount")
    TObjectPtr<UBoxComponent> Body;

    UPROPERTY(VisibleAnywhere, Category = "Mount")
    TObjectPtr<USceneComponent> Saddle;

    UPROPERTY(VisibleAnywhere, Category = "Mount")
    TObjectPtr<UTNWKFocusTargetComponent> MountFocus;

    UPROPERTY(EditAnywhere, Category = "Mount")
    ETNWKMountStubGait Gait = ETNWKMountStubGait::Stand;

    /** When no rider steers, drive in a circle of this radius (cm) for the camera gauntlet. 0 drives straight. */
    UPROPERTY(EditAnywhere, Category = "Mount", meta = (ClampMin = "0"))
    float AutoDriveRadius = 0.0f;

    UPROPERTY(EditAnywhere, Category = "Mount")
    bool bAutoDrive = false;

    /** Saddle pivot height above the actor origin (cm). */
    UPROPERTY(EditAnywhere, Category = "Mount")
    float PivotHeight = 160.0f;

    UPROPERTY(EditAnywhere, Category = "Mount")
    float TurnRateDegPerSec = 70.0f;

private:
    FVector2D RiderInput = FVector2D::ZeroVector;
    bool bHasRider = false;
    float GaitTime = 0.0f;
    FVector Velocity = FVector::ZeroVector;
};
