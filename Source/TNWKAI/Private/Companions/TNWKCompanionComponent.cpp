// The Names We Keep: an unofficial fan concept. Original work.

#include "Companions/TNWKCompanionComponent.h"

#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Companions/TNWKCompanionPlanner.h"
#include "Companions/TNWKCompanionSubsystem.h"
#include "DailyLife/TNWKDailyLifeSubsystem.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

UTNWKCompanionComponent::UTNWKCompanionComponent()
{
    // The companion subsystem drives it.
    PrimaryComponentTick.bCanEverTick = false;
}

bool UTNWKCompanionComponent::Join()
{
    if (bJoined)
    {
        return true;
    }
    UTNWKCompanionSubsystem* Companions = UTNWKCompanionSubsystem::Get(this);
    bJoined = Companions != nullptr && Companions->AddCompanion(this);
    if (bJoined)
    {
        if (UTNWKDailyLifeSubsystem* DailyLife = UTNWKDailyLifeSubsystem::Get(this))
        {
            RoutineToken = DailyLife->IsOnRoster(PersonId) ? DailyLife->PushYield(PersonId, ETNWKYieldReason::Mission) : INDEX_NONE;
        }
        if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
        {
            Character->GetCharacterMovement()->bRunPhysicsWithNoController = true;
        }
    }
    return bJoined;
}

bool UTNWKCompanionComponent::Follow()
{
    if (!Join())
    {
        return false;
    }
    UTNWKCompanionSubsystem::Get(this)->GetPlanner().Follow(PersonId);
    return true;
}

bool UTNWKCompanionComponent::WaitHere()
{
    return GetOwner() != nullptr && WaitAt(GetFeet(), static_cast<float>(GetOwner()->GetActorRotation().Yaw));
}

bool UTNWKCompanionComponent::WaitAt(FVector Location, float FaceYaw)
{
    if (!Join())
    {
        return false;
    }
    UTNWKCompanionSubsystem::Get(this)->GetPlanner().Wait(PersonId, Location, FaceYaw);
    return true;
}

bool UTNWKCompanionComponent::WithdrawTo(FVector Location, float WithdrawSpeed)
{
    const bool bWasWithThem = bJoined;
    if (!Join())
    {
        return false;
    }
    FTNWKCompanionPlanner& Planner = UTNWKCompanionSubsystem::Get(this)->GetPlanner();
    const FTNWKCompanion* Plan = Planner.Find(PersonId);
    if (Plan != nullptr && Plan->Mode != ETNWKCompanionMode::Withdraw)
    {
        BeforeWithdraw.Reset();
        if (bWasWithThem)
        {
            BeforeWithdraw = *Plan;
        }
    }
    Planner.Withdraw(PersonId, Location, WithdrawSpeed);
    return true;
}

void UTNWKCompanionComponent::EndWithdraw()
{
    const UTNWKCompanionSubsystem* Companions = UTNWKCompanionSubsystem::Get(this);
    const FTNWKCompanion* Plan = bJoined && Companions != nullptr ? Companions->GetPlanner().Find(PersonId) : nullptr;
    if (Plan == nullptr || Plan->Mode != ETNWKCompanionMode::Withdraw)
    {
        return; // Someone has given them something else to do since.
    }
    if (!BeforeWithdraw.IsSet())
    {
        Leave();
    }
    else if (BeforeWithdraw->Mode == ETNWKCompanionMode::Wait)
    {
        WaitAt(BeforeWithdraw->WaitAt, BeforeWithdraw->WaitYaw);
    }
    else
    {
        Follow();
    }
}

void UTNWKCompanionComponent::SetYielded(bool bYielded)
{
    if (bJoined)
    {
        if (UTNWKCompanionSubsystem* Companions = UTNWKCompanionSubsystem::Get(this))
        {
            Companions->GetPlanner().Yield(PersonId, bYielded);
        }
    }
}

void UTNWKCompanionComponent::Leave()
{
    if (!bJoined)
    {
        return;
    }
    bJoined = false;
    Gait = ETNWKCompanionGait::Stand;
    Speed = 0.0f;
    if (UTNWKCompanionSubsystem* Companions = UTNWKCompanionSubsystem::Get(this))
    {
        Companions->RemoveCompanion(this);
    }
    if (RoutineToken != INDEX_NONE)
    {
        if (UTNWKDailyLifeSubsystem* DailyLife = UTNWKDailyLifeSubsystem::Get(this))
        {
            DailyLife->PopYield(RoutineToken);
        }
        RoutineToken = INDEX_NONE;
    }
}

void UTNWKCompanionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    Leave();
    Super::EndPlay(EndPlayReason);
}

float UTNWKCompanionComponent::FeetBelowOrigin() const
{
    const ACharacter* Character = Cast<ACharacter>(GetOwner());
    return Character != nullptr ? Character->GetDefaultHalfHeight() : 0.0f;
}

FVector UTNWKCompanionComponent::GetFeet() const
{
    const AActor* Owner = GetOwner();
    return Owner != nullptr ? Owner->GetActorLocation() - FVector(0.0, 0.0, FeetBelowOrigin()) : FVector::ZeroVector;
}

void UTNWKCompanionComponent::ApplyPlan(const FTNWKCompanion& Plan, float DeltaSeconds)
{
    AActor* Owner = GetOwner();
    if (Owner == nullptr || Owner->GetAttachParentActor() != nullptr || Plan.Mode == ETNWKCompanionMode::Yielded)
    {
        Speed = 0.0f;
        StuckFor = 0.0f;
        Gait = ETNWKCompanionGait::Stand;
        return;
    }
    if (Plan.bPlace)
    {
        // Out of sight at both ends, or under cover (D-WS-04).
        Owner->SetActorLocationAndRotation(Plan.PlaceAt + FVector(0.0, 0.0, FeetBelowOrigin()), FRotator(0.0f, Plan.FaceYaw, 0.0f), false, nullptr, ETeleportType::TeleportPhysics);
        Speed = 0.0f;
        StuckFor = 0.0f;
        return;
    }

    // Quick enough to change pace with the player inside half a second.
    Speed = FMath::FInterpConstantTo(Speed, Plan.Speed, DeltaSeconds, 950.0f);
    Gait = FTNWKCompanionPlanner::GaitFor(Speed);
    const FVector To = Plan.Target - GetFeet();
    const double Distance = To.Size2D();
    if (Speed > 1.0f && Distance > 1.0)
    {
        const FVector Way = To.GetSafeNormal2D();
        if (ACharacter* Character = Cast<ACharacter>(Owner))
        {
            Character->GetCharacterMovement()->MaxWalkSpeed = Speed;
            Character->AddMovementInput(Way, 1.0f, true);
            StuckFor = Character->GetVelocity().Size2D() < Speed * 0.2f ? StuckFor + DeltaSeconds : 0.0f;
        }
        else
        {
            MoveAlongGround(*Owner, Way, FMath::Min(static_cast<double>(Speed * DeltaSeconds), Distance), DeltaSeconds);
        }
    }
    else
    {
        StuckFor = 0.0f;
    }
    const FRotator Face(0.0f, Plan.FaceYaw, 0.0f);
    Owner->SetActorRotation(FMath::RInterpTo(FRotator(0.0, Owner->GetActorRotation().Yaw, 0.0), Face, DeltaSeconds, Speed > 1.0f ? 9.0f : 4.0f));
}

void UTNWKCompanionComponent::MoveAlongGround(AActor& Owner, const FVector& Way, double Distance, float DeltaSeconds)
{
    const UWorld* World = GetWorld();
    FCollisionQueryParams Params(SCENE_QUERY_STAT(TNWKCompanionMove), false, &Owner);
    const FCollisionObjectQueryParams Walls(ECC_WorldStatic);
    const FCollisionShape Body = FCollisionShape::MakeSphere(27.0f);
    const FVector Start = Owner.GetActorLocation();
    const FVector Chest(0.0, 0.0, 85.0);

    FVector Step = Way * Distance;
    FHitResult Hit;
    for (int32 Pass = 0; Pass < 2; ++Pass)
    {
        // Feel a little further than the step, so they turn along a wall before touching it.
        const FVector Reach = Step + Step.GetSafeNormal() * 12.0;
        if (!World->SweepSingleByObjectType(Hit, Start + Chest, Start + Chest + Reach, FQuat::Identity, Walls, Body, Params) || Hit.bStartPenetrating)
        {
            break;
        }
        const FVector Out = FVector(Hit.ImpactNormal.X, Hit.ImpactNormal.Y, 0.0).GetSafeNormal();
        const double Into = FVector::DotProduct(Step, Out);
        Step = Pass == 0 ? Step - Out * FMath::Min(Into, 0.0) : FVector::ZeroVector;
    }
    StuckFor = Step.Size2D() < Distance * 0.3 ? StuckFor + DeltaSeconds : 0.0f;

    FVector End = Start + Step;
    if (World->LineTraceSingleByObjectType(Hit, End + FVector(0.0, 0.0, 65.0), End - FVector(0.0, 0.0, 140.0), Walls, Params) && !Hit.bStartPenetrating && Hit.ImpactNormal.Z > 0.6)
    {
        End.Z = FMath::FInterpTo(Start.Z, Hit.ImpactPoint.Z, static_cast<double>(DeltaSeconds), 14.0);
    }
    Owner.SetActorLocation(End);
}
