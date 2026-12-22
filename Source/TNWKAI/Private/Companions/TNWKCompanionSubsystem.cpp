// The Names We Keep: an unofficial fan concept. Original work.

#include "Companions/TNWKCompanionSubsystem.h"

#include "Camera/PlayerCameraManager.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Companions/TNWKCompanionComponent.h"
#include "Companions/TNWKEssentialSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Stats/Stats.h"
#include "TNWKLog.h"

/** Budget 0.5 ms with the essential rules, landing at or under 0.4 ms with four companions (US-AI-03). */
DECLARE_CYCLE_STAT(TEXT("AI Companions Tick"), STAT_TNWKCompanionsTick, STATGROUP_TNWK);

UTNWKCompanionSubsystem* UTNWKCompanionSubsystem::Get(const UObject* WorldContext)
{
    const UWorld* World = GEngine != nullptr ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
    return World != nullptr ? World->GetSubsystem<UTNWKCompanionSubsystem>() : nullptr;
}

bool UTNWKCompanionSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UTNWKCompanionSubsystem::Deinitialize()
{
    Components.Reset();
    Super::Deinitialize();
}

TStatId UTNWKCompanionSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UTNWKCompanionSubsystem, STATGROUP_TNWK);
}

bool UTNWKCompanionSubsystem::AddCompanion(UTNWKCompanionComponent* Companion)
{
    if (Companion == nullptr || !Planner.Add(Companion->PersonId))
    {
        return false;
    }
    Components.Add(Companion);
    return true;
}

void UTNWKCompanionSubsystem::RemoveCompanion(UTNWKCompanionComponent* Companion)
{
    if (Companion != nullptr && Components.Remove(Companion) > 0)
    {
        Planner.Remove(Companion->PersonId);
    }
}

UTNWKCompanionComponent* UTNWKCompanionSubsystem::FindCompanion(FName PersonId) const
{
    for (const TWeakObjectPtr<UTNWKCompanionComponent>& Weak : Components)
    {
        UTNWKCompanionComponent* Companion = Weak.Get();
        if (Companion != nullptr && Companion->PersonId == PersonId)
        {
            return Companion;
        }
    }
    return nullptr;
}

void UTNWKCompanionSubsystem::AddDoorway(FVector Centre, float ThroughYaw, double Width)
{
    FTNWKCompanionDoorway Doorway;
    Doorway.Centre = Centre;
    Doorway.Through = FRotator(0.0f, ThroughYaw, 0.0f).Vector();
    Doorway.HalfWidth = Width * 0.5;
    Planner.AddDoorway(Doorway);
}

void UTNWKCompanionSubsystem::AddKeepClear(FVector Centre, double Radius)
{
    FTNWKKeepClear Place;
    Place.Centre = Centre;
    Place.Radius = Radius;
    Planner.AddKeepClear(Place);
}

bool UTNWKCompanionSubsystem::ReadLeader(float DeltaTime)
{
    const APlayerController* Controller = GetWorld()->GetFirstPlayerController();
    const APlayerCameraManager* Camera = Controller != nullptr ? Controller->PlayerCameraManager.Get() : nullptr;
    const APawn* Pawn = Controller != nullptr ? Controller->GetPawn() : nullptr;
    if (Camera == nullptr || Pawn == nullptr)
    {
        return false;
    }
    const ACharacter* Character = Cast<ACharacter>(Pawn);
    const FVector Feet = Pawn->GetActorLocation() - FVector(0.0, 0.0, Character != nullptr ? Character->GetDefaultHalfHeight() : 0.0f);
    const FVector Moved = Feet - Leader.Location;
    // The first frame is not a cut: whoever has just joined is in view and walks over.
    Leader.bCut = bHasLast && Moved.SizeSquared() > FMath::Square(6000.0);
    // From the ground covered, so it is right on foot, on a horse and on a wagon alike.
    Leader.Velocity = !bHasLast || Leader.bCut || DeltaTime < UE_KINDA_SMALL_NUMBER ? FVector::ZeroVector : FMath::VInterpTo(Leader.Velocity, Moved / DeltaTime, DeltaTime, 12.0f);
    Leader.Location = Feet;
    Leader.Yaw = static_cast<float>(Pawn->GetActorRotation().Yaw);
    Leader.bMounted = Pawn->GetAttachParentActor() != nullptr;
    Leader.ViewLocation = Camera->GetCameraLocation();
    Leader.ViewForward = Camera->GetCameraRotation().Vector();
    Leader.ViewConeCos = FMath::Cos(FMath::DegreesToRadians(FMath::Min(Camera->GetFOVAngle() * 0.5f + 8.0f, 89.0f)));
    const UTNWKEssentialSubsystem* Essential = GetWorld()->GetSubsystem<UTNWKEssentialSubsystem>();
    Leader.bFighting = Essential != nullptr && Essential->GetSpaces().IsInside(Feet);
    bHasLast = true;
    return true;
}

void UTNWKCompanionSubsystem::HoldBack(FTNWKCompanion& Plan, const FTNWKCombatSpaces& Spaces)
{
    if (Plan.Id != FTNWKCombatSpaces::ChildId() || Plan.Mode == ETNWKCompanionMode::Withdraw)
    {
        return;
    }
    // Archie does not follow anyone into a fight (D-CH-15), however the player leads.
    if (Plan.bPlace && !Spaces.MayPlace(Plan.Id, Plan.PlaceAt))
    {
        Plan.bPlace = false;
    }
    const FVector Way = Plan.Target - Plan.Location;
    const FVector Next = Plan.Location + Way.GetClampedToMaxSize(300.0);
    if (Plan.Speed > 0.0f && Spaces.IsInside(Next))
    {
        Plan.Speed = 0.0f;
        Plan.Gait = ETNWKCompanionGait::Stand;
    }
}

void UTNWKCompanionSubsystem::Tick(float DeltaTime)
{
    if (Components.Num() == 0)
    {
        bHasLast = false;
        return;
    }
    SCOPE_CYCLE_COUNTER(STAT_TNWKCompanionsTick);
    if (!ReadLeader(DeltaTime))
    {
        return;
    }

    for (int32 Index = Components.Num() - 1; Index >= 0; --Index)
    {
        const UTNWKCompanionComponent* Companion = Components[Index].Get();
        FTNWKCompanion* Plan = Companion != nullptr ? Planner.Find(Companion->PersonId) : nullptr;
        if (Plan == nullptr)
        {
            Components.RemoveAtSwap(Index, EAllowShrinking::No);
            continue;
        }
        Plan->Location = Companion->GetFeet();
        Plan->Yaw = static_cast<float>(Companion->GetOwner()->GetActorRotation().Yaw);
        Plan->StuckFor = Companion->GetStuckFor();
    }

    const UWorld* World = GetWorld();
    Planner.Update(DeltaTime, Leader, [World](FVector& Point)
    {
        FHitResult Hit;
        const FCollisionQueryParams Params(SCENE_QUERY_STAT(TNWKCompanionPlace), false);
        if (!World->LineTraceSingleByObjectType(Hit, Point + FVector(0.0, 0.0, 200.0), Point - FVector(0.0, 0.0, 400.0), FCollisionObjectQueryParams(ECC_WorldStatic), Params)
            || Hit.bStartPenetrating || Hit.ImpactNormal.Z < 0.7)
        {
            return false;
        }
        Point = Hit.ImpactPoint;
        // Room to stand: nothing solid where a body would be.
        return !World->SweepSingleByObjectType(Hit, Point + FVector(0.0, 0.0, 75.0), Point + FVector(0.0, 0.0, 150.0), FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(32.0f), Params);
    });

    const UTNWKEssentialSubsystem* Essential = World->GetSubsystem<UTNWKEssentialSubsystem>();
    for (const TWeakObjectPtr<UTNWKCompanionComponent>& Weak : Components)
    {
        if (UTNWKCompanionComponent* Companion = Weak.Get())
        {
            if (FTNWKCompanion* Plan = Planner.Find(Companion->PersonId))
            {
                if (Essential != nullptr)
                {
                    HoldBack(*Plan, Essential->GetSpaces());
                }
                Companion->ApplyPlan(*Plan, DeltaTime);
            }
        }
    }

    const int32 Due = Remarks.Update(DeltaTime, Leader, Planner, bTalking);
    if (Due != INDEX_NONE)
    {
        const FTNWKRemarkRule Rule = Remarks.GetRules()[Due];
        OnRemark.Broadcast(Rule.CompanionId, Rule.RemarkId);
    }
}
