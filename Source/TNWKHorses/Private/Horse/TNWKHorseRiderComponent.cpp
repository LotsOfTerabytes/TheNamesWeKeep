#include "Horse/TNWKHorseRiderComponent.h"
#include "Horse/TNWKHorse.h"
#include "Horse/TNWKHorseRider.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "TNWKHorseLog.h"

UTNWKHorseRiderComponent::UTNWKHorseRiderComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

ETNWKMountRefusal UTNWKHorseRiderComponent::EvaluateMount(const FTNWKMountQuery& Query)
{
    if (!Query.bRiderImplementsInterface)
    {
        return ETNWKMountRefusal::NotARider;
    }
    if (Query.State != ETNWKMountState::Riderless)
    {
        return Query.State == ETNWKMountState::Mounted ? ETNWKMountRefusal::Occupied : ETNWKMountRefusal::Busy;
    }
    if (Query.Gait == ETNWKHorseGait::Rear)
    {
        return ETNWKMountRefusal::HorseRearing;
    }
    const bool bStill = Query.Gait == ETNWKHorseGait::Stand || Query.Gait == ETNWKHorseGait::Stop;
    if (!bStill || FMath::Abs(Query.GroundSpeedMetresPerSecond) > Query.MaxSpeedMetresPerSecond)
    {
        return ETNWKMountRefusal::HorseMoving;
    }
    if (!Query.bSideClear)
    {
        return ETNWKMountRefusal::SideBlocked;
    }
    return ETNWKMountRefusal::None;
}

ETNWKMountRefusal UTNWKHorseRiderComponent::EvaluateDismount(const FTNWKMountQuery& Query)
{
    if (Query.State != ETNWKMountState::Mounted)
    {
        return Query.State == ETNWKMountState::Riderless ? ETNWKMountRefusal::NoRider : ETNWKMountRefusal::Busy;
    }
    if (Query.Gait == ETNWKHorseGait::Rear)
    {
        return ETNWKMountRefusal::HorseRearing;
    }
    const bool bStill = Query.Gait == ETNWKHorseGait::Stand || Query.Gait == ETNWKHorseGait::Stop;
    if (!bStill || FMath::Abs(Query.GroundSpeedMetresPerSecond) > Query.MaxSpeedMetresPerSecond)
    {
        return ETNWKMountRefusal::HorseMoving;
    }
    if (!Query.bSideClear)
    {
        return ETNWKMountRefusal::SideBlocked;
    }
    return ETNWKMountRefusal::None;
}

ATNWKHorse* UTNWKHorseRiderComponent::GetHorse() const
{
    return Cast<ATNWKHorse>(GetOwner());
}

FTNWKMountQuery UTNWKHorseRiderComponent::MakeQuery(ETNWKMountSide InSide, const AActor* InRider, bool bCheckClearance) const
{
    FTNWKMountQuery Query;
    Query.State = MountState;
    Query.MaxSpeedMetresPerSecond = MaxMountSpeedMetresPerSecond;
    Query.bRiderImplementsInterface = InRider && InRider->GetClass()->ImplementsInterface(UTNWKHorseRider::StaticClass());
    if (const ATNWKHorse* Horse = GetHorse())
    {
        Query.Gait = Horse->GetGait();
        Query.GroundSpeedMetresPerSecond = static_cast<float>(Horse->GetVelocity().Size2D()) / 100.0f;
    }
    Query.bSideClear = !bCheckClearance || IsSideClear(InSide, InRider);
    return Query;
}

bool UTNWKHorseRiderComponent::IsSideClear(ETNWKMountSide InSide, const AActor* IgnoreRider) const
{
    const UWorld* World = GetWorld();
    const AActor* Owner = GetOwner();
    if (!World || !Owner)
    {
        return true;
    }
    FCollisionQueryParams Params(SCENE_QUERY_STAT(TNWKHorseMountClearance), false, Owner);
    if (IgnoreRider)
    {
        Params.AddIgnoredActor(IgnoreRider);
    }
    const FTransform Point = GetMountPointTransform(InSide);
    const FVector Centre = Point.GetLocation() + FVector(0.0f, 0.0f, ClearanceHalfHeightCm);
    return !World->OverlapBlockingTestByChannel(Centre, FQuat::Identity, ECC_Pawn,
        FCollisionShape::MakeCapsule(ClearanceRadiusCm, ClearanceHalfHeightCm), Params);
}

ETNWKMountRefusal UTNWKHorseRiderComponent::CanMount(AActor* InRider, ETNWKMountSide InSide) const
{
    return EvaluateMount(MakeQuery(InSide, InRider, true));
}

ETNWKMountRefusal UTNWKHorseRiderComponent::CanDismount(ETNWKMountSide InSide) const
{
    FTNWKMountQuery Query = MakeQuery(InSide, Rider.Get(), true);
    Query.bRiderImplementsInterface = true;
    return EvaluateDismount(Query);
}

bool UTNWKHorseRiderComponent::BeginMount(AActor* InRider, ETNWKMountSide InSide)
{
    const ETNWKMountRefusal Refusal = CanMount(InRider, InSide);
    if (Refusal != ETNWKMountRefusal::None)
    {
        UE_LOG(LogTNWKHorses, Verbose, TEXT("Mount refused on %s: %d"), *GetNameSafe(GetOwner()), static_cast<int32>(Refusal));
        return false;
    }
    Rider = InRider;
    Side = InSide;
    MountState = ETNWKMountState::Mounting;
    if (ATNWKHorse* Horse = GetHorse())
    {
        Horse->ClearIntents();
    }
    if (ITNWKHorseRider* RiderInterface = Cast<ITNWKHorseRider>(InRider))
    {
        RiderInterface->OnHorseMountBegin(GetHorse(), InSide);
    }
    return true;
}

void UTNWKHorseRiderComponent::CompleteMount()
{
    AActor* SeatedRider = Rider.Get();
    ATNWKHorse* Horse = GetHorse();
    if (MountState != ETNWKMountState::Mounting || !SeatedRider || !Horse)
    {
        CancelMount();
        return;
    }
    USkeletalMeshComponent* Mesh = Horse->GetMesh();
    if (Mesh && Mesh->GetSkinnedAsset() && !Mesh->DoesSocketExist(SaddleSocketName))
    {
        UE_LOG(LogTNWKHorses, Warning, TEXT("%s has no socket %s; the rider attaches to the mesh origin."),
            *GetNameSafe(Horse), *SaddleSocketName.ToString());
    }
    SeatedRider->AttachToComponent(Mesh ? static_cast<USceneComponent*>(Mesh) : Horse->GetRootComponent(),
        FAttachmentTransformRules::SnapToTargetNotIncludingScale, Mesh && Mesh->GetSkinnedAsset() ? SaddleSocketName : FName(NAME_None));
    MountState = ETNWKMountState::Mounted;

    if (ITNWKHorseRider* RiderInterface = Cast<ITNWKHorseRider>(SeatedRider))
    {
        RiderInterface->OnHorseMounted(Horse, Side);
        RiderInterface->ApplyRiderPosture(CurrentPosture);
    }
    Horse->WakeLocomotion();
    OnRiderMounted.Broadcast(SeatedRider, Side);
}

bool UTNWKHorseRiderComponent::BeginDismount(ETNWKMountSide InSide)
{
    if (CanDismount(InSide) != ETNWKMountRefusal::None)
    {
        return false;
    }
    Side = InSide;
    MountState = ETNWKMountState::Dismounting;
    if (ATNWKHorse* Horse = GetHorse())
    {
        Horse->ClearIntents();
    }
    if (ITNWKHorseRider* RiderInterface = Cast<ITNWKHorseRider>(Rider.Get()))
    {
        RiderInterface->OnHorseDismountBegin(GetHorse(), InSide);
    }
    return true;
}

void UTNWKHorseRiderComponent::CompleteDismount()
{
    if (MountState != ETNWKMountState::Dismounting)
    {
        return;
    }
    AActor* LeavingRider = Rider.Get();
    ATNWKHorse* Horse = GetHorse();
    const ETNWKMountSide ExitSide = Side;
    if (LeavingRider)
    {
        LeavingRider->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
        const FTransform Point = GetMountPointTransform(ExitSide);
        LeavingRider->SetActorLocationAndRotation(Point.GetLocation(), Point.GetRotation(), false, nullptr, ETeleportType::TeleportPhysics);
    }
    MountState = ETNWKMountState::Riderless;
    Rider.Reset();

    if (ITNWKHorseRider* RiderInterface = Cast<ITNWKHorseRider>(LeavingRider))
    {
        RiderInterface->OnHorseDismounted(Horse, ExitSide);
    }
    if (Horse)
    {
        Horse->WakeLocomotion(); // one tick to settle, then sleep
    }
    OnRiderDismounted.Broadcast(LeavingRider, ExitSide);
}

bool UTNWKHorseRiderComponent::ThrowRider(const FVector& Landing, ETNWKMountSide InSide)
{
    AActor* Thrown = Rider.Get();
    ATNWKHorse* Horse = GetHorse();
    if (MountState != ETNWKMountState::Mounted || !Thrown || !Horse)
    {
        return false;
    }
    Side = InSide;
    Thrown->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
    Thrown->SetActorLocationAndRotation(Landing, FRotator(0.0, Horse->GetActorRotation().Yaw, 0.0), false, nullptr, ETeleportType::TeleportPhysics);
    MountState = ETNWKMountState::Riderless;
    Rider.Reset();
    if (ITNWKHorseRider* RiderInterface = Cast<ITNWKHorseRider>(Thrown))
    {
        RiderInterface->OnHorseDismounted(Horse, InSide);
    }
    OnRiderDismounted.Broadcast(Thrown, InSide);
    return true;
}

void UTNWKHorseRiderComponent::CancelMount()
{
    if (MountState == ETNWKMountState::Mounting)
    {
        MountState = ETNWKMountState::Riderless;
        Rider.Reset();
    }
}

FTransform UTNWKHorseRiderComponent::GetMountPointTransform(ETNWKMountSide InSide) const
{
    const AActor* Owner = GetOwner();
    if (!Owner)
    {
        return FTransform::Identity;
    }
    FVector Local = LeftMountOffset;
    if (InSide == ETNWKMountSide::Right)
    {
        Local.Y = -Local.Y;
    }
    const FTransform HorseTransform = Owner->GetActorTransform();
    FVector World = HorseTransform.TransformPosition(Local);
    // Stand on the horse's floor height, not its capsule centre.
    if (const ATNWKHorse* Horse = Cast<ATNWKHorse>(Owner))
    {
        if (const UCapsuleComponent* Capsule = Horse->GetCapsuleComponent())
        {
            World.Z -= Capsule->GetScaledCapsuleHalfHeight();
        }
    }
    const FRotator Facing(0.0f, Owner->GetActorRotation().Yaw, 0.0f);
    return FTransform(Facing, World);
}

FTransform UTNWKHorseRiderComponent::GetSaddleTransform() const
{
    const ATNWKHorse* Horse = GetHorse();
    if (!Horse)
    {
        return FTransform::Identity;
    }
    const USkeletalMeshComponent* Mesh = Horse->GetMesh();
    if (Mesh && Mesh->GetSkinnedAsset() && Mesh->DoesSocketExist(SaddleSocketName))
    {
        return Mesh->GetSocketTransform(SaddleSocketName);
    }
    return Mesh ? Mesh->GetComponentTransform() : Horse->GetActorTransform();
}

float UTNWKHorseRiderComponent::MeasurePelvisErrorCm(const FVector& RiderPelvisWorld) const
{
    const FTransform Saddle = GetSaddleTransform();
    const FVector Target = Saddle.TransformPosition(CurrentPosture.PelvisOffsetCm);
    return static_cast<float>(FVector::Distance(Target, RiderPelvisWorld));
}

void UTNWKHorseRiderComponent::ApplyGaitPosture(const FTNWKRiderPostureTarget& Posture)
{
    CurrentPosture = Posture.Sanitised();
    if (MountState != ETNWKMountState::Mounted)
    {
        return;
    }
    if (ITNWKHorseRider* RiderInterface = Cast<ITNWKHorseRider>(Rider.Get()))
    {
        RiderInterface->ApplyRiderPosture(CurrentPosture);
    }
}
