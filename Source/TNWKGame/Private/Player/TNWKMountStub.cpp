#include "Player/TNWKMountStub.h"

#include "Components/BoxComponent.h"
#include "Player/TNWKFocusTargetComponent.h"

ATNWKMountStub::ATNWKMountStub(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = true;

    USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(Root);

    Body = CreateDefaultSubobject<UBoxComponent>(TEXT("Body"));
    Body->SetupAttachment(Root);
    Body->SetRelativeLocation(FVector(0.0, 0.0, 110.0));
    Body->SetBoxExtent(FVector(110.0, 35.0, 40.0));
    Body->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    Body->SetHiddenInGame(false);
    Body->SetCanEverAffectNavigation(false);

    Saddle = CreateDefaultSubobject<USceneComponent>(TEXT("Saddle"));
    Saddle->SetupAttachment(Root);
    Saddle->SetRelativeLocation(FVector(0.0, 0.0, 150.0));

    MountFocus = CreateDefaultSubobject<UTNWKFocusTargetComponent>(TEXT("MountFocus"));
    MountFocus->SetupAttachment(Root);
    MountFocus->SetRelativeLocation(FVector(0.0, -60.0, 110.0));
    MountFocus->SetRelativeRotation(FRotator(0.0, -90.0, 0.0));
    MountFocus->Kind = ETNWKFocusKind::Mount;
    MountFocus->Range = 250.0f;
    MountFocus->ConeHalfAngleDeg = 80.0f;
}

void ATNWKMountStub::SetRiderInput(const FVector2D& Move)
{
    bHasRider = true;
    RiderInput = Move;
    const float Y = static_cast<float>(Move.Y);
    if (Y < 0.1f)
    {
        Gait = ETNWKMountStubGait::Stand;
    }
    else if (Y < 0.4f)
    {
        Gait = ETNWKMountStubGait::Walk;
    }
    else if (Y < 0.7f)
    {
        Gait = ETNWKMountStubGait::Trot;
    }
    else if (Y < 0.95f)
    {
        Gait = ETNWKMountStubGait::Canter;
    }
    else
    {
        Gait = ETNWKMountStubGait::Gallop;
    }
}

float ATNWKMountStub::GetGaitSpeed(ETNWKMountStubGait InGait)
{
    switch (InGait)
    {
    case ETNWKMountStubGait::Walk:
        return 170.0f;
    case ETNWKMountStubGait::Trot:
        return 350.0f;
    case ETNWKMountStubGait::Canter:
        return 700.0f;
    case ETNWKMountStubGait::Gallop:
        return 1300.0f;
    default:
        return 0.0f;
    }
}

float ATNWKMountStub::ComputeBob(ETNWKMountStubGait InGait, float TimeSeconds)
{
    float Amplitude = 0.0f;
    float Frequency = 0.0f;
    switch (InGait)
    {
    case ETNWKMountStubGait::Walk:
        Amplitude = 2.0f;
        Frequency = 1.8f;
        break;
    case ETNWKMountStubGait::Trot:
        Amplitude = 6.0f;
        Frequency = 2.6f;
        break;
    case ETNWKMountStubGait::Canter:
        Amplitude = 5.0f;
        Frequency = 2.0f;
        break;
    case ETNWKMountStubGait::Gallop:
        Amplitude = 7.0f;
        Frequency = 2.4f;
        break;
    default:
        break;
    }
    return Amplitude * FMath::Sin(2.0f * PI * Frequency * TimeSeconds);
}

void ATNWKMountStub::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    const float Speed = GetGaitSpeed(Gait);
    float YawRate = 0.0f;
    if (bHasRider)
    {
        YawRate = static_cast<float>(RiderInput.X) * TurnRateDegPerSec;
    }
    else if (bAutoDrive && AutoDriveRadius > 1.0f)
    {
        YawRate = FMath::RadiansToDegrees(Speed / AutoDriveRadius);
    }

    if (!bHasRider && !bAutoDrive)
    {
        Velocity = FVector::ZeroVector;
        GaitTime += DeltaSeconds;
        return;
    }

    if (YawRate != 0.0f)
    {
        AddActorWorldRotation(FRotator(0.0f, YawRate * DeltaSeconds, 0.0f));
    }
    const FVector Forward = GetActorForwardVector();
    Velocity = Forward * Speed;
    AddActorWorldOffset(Velocity * DeltaSeconds, false);
    GaitTime += DeltaSeconds;
}

FVector ATNWKMountStub::GetCameraPivotLocation() const
{
    return GetActorLocation() + FVector(0.0, 0.0, PivotHeight);
}

FVector ATNWKMountStub::GetCameraPivotBob() const
{
    return FVector(0.0, 0.0, ComputeBob(Gait, GaitTime));
}

float ATNWKMountStub::GetCameraFacingYaw() const
{
    return static_cast<float>(GetActorRotation().Yaw);
}

FVector ATNWKMountStub::GetCameraTargetVelocity() const
{
    return Velocity;
}
