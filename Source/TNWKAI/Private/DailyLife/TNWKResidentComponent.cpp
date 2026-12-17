// The Names We Keep: an unofficial fan concept. Original work.

#include "DailyLife/TNWKResidentComponent.h"

#include "AIController.h"
#include "DailyLife/TNWKDailyLifeLog.h"
#include "DailyLife/TNWKDailyLifeSubsystem.h"
#include "DailyLife/TNWKResidentSchedule.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "Navigation/PathFollowingComponent.h"


UTNWKResidentComponent::UTNWKResidentComponent()
{
    // The daily-life subsystem drives residents at their significance rate; no per-component tick.
    PrimaryComponentTick.bCanEverTick = false;
    PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UTNWKResidentComponent::BeginPlay()
{
    Super::BeginPlay();
    if (Schedule == nullptr)
    {
        UE_LOG(LogTNWKDailyLife, Warning, TEXT("%s has a resident component without a schedule."), *GetNameSafe(GetOwner()));
        return;
    }
    if (UTNWKDailyLifeSubsystem* Subsystem = UTNWKDailyLifeSubsystem::Get(this))
    {
        bRegistered = Subsystem->RegisterResident(this);
    }
}

void UTNWKResidentComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (bRegistered)
    {
        if (UTNWKDailyLifeSubsystem* Subsystem = UTNWKDailyLifeSubsystem::Get(this))
        {
            Subsystem->UnregisterResident(this);
        }
        bRegistered = false;
    }
    Super::EndPlay(EndPlayReason);
}

FName UTNWKResidentComponent::GetResidentId() const
{
    return Schedule != nullptr ? Schedule->Data.ResidentId : NAME_None;
}

const FTNWKResidentScheduleData* UTNWKResidentComponent::GetScheduleData() const
{
    return Schedule != nullptr ? &Schedule->Data : nullptr;
}

FVector UTNWKResidentComponent::GetAgentLocation() const
{
    const AActor* Owner = GetOwner();
    return Owner != nullptr ? Owner->GetActorLocation() : FVector::ZeroVector;
}

void UTNWKResidentComponent::ReceiveOrder(const FTNWKActivityOrder& Order, bool bPlaceImmediately)
{
    if (Phase == ETNWKRoutinePhase::Performing || Phase == ETNWKRoutinePhase::Travelling)
    {
        StopMoving();
        if (Phase == ETNWKRoutinePhase::Performing)
        {
            OnActivityEnded.Broadcast(CurrentOrder);
        }
    }

    CurrentOrder = Order;
    TravelSeconds = 0.0f;

    AActor* Owner = GetOwner();
    if (Owner == nullptr)
    {
        return;
    }

    if (bPlaceImmediately && Order.bHasTarget)
    {
        // Unseen (spawn, thaw or cover): stand where the schedule puts the resident.
        Owner->SetActorLocationAndRotation(Order.Target.GetLocation(), Order.Target.GetRotation(), false, nullptr, ETeleportType::TeleportPhysics);
        Arrive();
        return;
    }

    if (!Order.bHasTarget || IsNearTarget())
    {
        Arrive();
        return;
    }
    BeginTravel();
}

void UTNWKResidentComponent::BeginTravel()
{
    Phase = ETNWKRoutinePhase::Travelling;
    const APawn* Pawn = Cast<APawn>(GetOwner());
    AAIController* Controller = Pawn != nullptr ? Cast<AAIController>(Pawn->GetController()) : nullptr;
    if (Controller == nullptr)
    {
        // No AI controller (a test map stand-in): arrive at once rather than slide through the world.
        Arrive();
        return;
    }
    const EPathFollowingRequestResult::Type Result = Controller->MoveToLocation(CurrentOrder.Target.GetLocation(), AcceptanceRadius);
    if (Result == EPathFollowingRequestResult::Failed)
    {
        UE_LOG(LogTNWKDailyLife, Verbose, TEXT("%s found no path to %s; performing where it stands."),
            *GetResidentId().ToString(), *CurrentOrder.Place.ToString());
        Arrive();
    }
    else if (Result == EPathFollowingRequestResult::AlreadyAtGoal)
    {
        Arrive();
    }
}

void UTNWKResidentComponent::Arrive()
{
    Phase = ETNWKRoutinePhase::Performing;
    OnActivityStarted.Broadcast(CurrentOrder);
}

void UTNWKResidentComponent::StopMoving()
{
    const APawn* Pawn = Cast<APawn>(GetOwner());
    if (AAIController* Controller = Pawn != nullptr ? Cast<AAIController>(Pawn->GetController()) : nullptr)
    {
        Controller->StopMovement();
    }
}

bool UTNWKResidentComponent::IsNearTarget() const
{
    const FVector Here = GetAgentLocation();
    return FVector::DistSquared2D(Here, CurrentOrder.Target.GetLocation()) <= FMath::Square(static_cast<double>(AcceptanceRadius) * 1.5);
}

void UTNWKResidentComponent::UpdateRoutine(float DeltaSeconds, ETNWKSignificanceTier Tier)
{
    if (Phase != ETNWKRoutinePhase::Travelling)
    {
        return;
    }

    TravelSeconds += DeltaSeconds;
    const APawn* Pawn = Cast<APawn>(GetOwner());
    const AAIController* Controller = Pawn != nullptr ? Cast<AAIController>(Pawn->GetController()) : nullptr;
    const bool bStopped = Controller == nullptr || Controller->GetMoveStatus() == EPathFollowingStatus::Idle;
    if (IsNearTarget() || bStopped || TravelSeconds >= TravelTimeoutSeconds)
    {
        StopMoving();
        Arrive();
    }
}

void UTNWKResidentComponent::SetPresent(bool bPresent)
{
    AActor* Owner = GetOwner();
    if (Owner != nullptr)
    {
        // The director calls this only while the resident is unseen (D-WS-04), so nobody vanishes in view.
        Owner->SetActorHiddenInGame(!bPresent);
        Owner->SetActorEnableCollision(bPresent);
    }
    if (!bPresent)
    {
        StopMoving();
        CurrentOrder = FTNWKActivityOrder();
        Phase = ETNWKRoutinePhase::Absent;
    }
    else
    {
        Phase = ETNWKRoutinePhase::Idle;
    }
    OnPresenceChanged.Broadcast(bPresent);
}

void UTNWKResidentComponent::SetYielded(bool bYielded, ETNWKYieldReason Reason, bool bKeepSlot)
{
    if (bYielded)
    {
        StopMoving();
        // Animation sets down anything held at its last stable state (INT-10) before the new owner takes over.
        OnRoutineInterrupted.Broadcast(Reason);
        if (!bKeepSlot)
        {
            CurrentOrder = FTNWKActivityOrder();
        }
        Phase = ETNWKRoutinePhase::Yielded;
    }
    else
    {
        Phase = ETNWKRoutinePhase::Idle;
        OnRoutineResumed.Broadcast(Reason);
    }
}
