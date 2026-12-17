#include "Player/TNWKInteractionFocusComponent.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Interaction/TNWKInteractableComponent.h"
#include "Interaction/TNWKInteractableSubsystem.h"
#include "Player/TNWKFocusTargetComponent.h"
#include "Player/TNWKGameplayCameraComponent.h"
#include "TNWKLog.h"

DECLARE_CYCLE_STAT(TEXT("Player focus"), STAT_TNWKPlayerFocus, STATGROUP_TNWK);

namespace
{
    constexpr uint32 InteractableHandleBit = 0x80000000u;
}

UTNWKInteractionFocusComponent::UTNWKInteractionFocusComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = true;
    PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UTNWKInteractionFocusComponent::BeginPlay()
{
    Super::BeginPlay();
    Scratch.Reserve(MaxCandidates);
    InteractableScratch.Reserve(MaxInteractables);
}

uint32 UTNWKInteractionFocusComponent::MakeInteractableHandle(const UObject* Component)
{
    return Component ? (InteractableHandleBit | (Component->GetUniqueID() & ~InteractableHandleBit)) : 0u;
}

UTNWKInteractableComponent* UTNWKInteractionFocusComponent::GetFocusedInteractable() const
{
    USceneComponent* Component = Focused.Get();
    if (!Component)
    {
        return nullptr;
    }
    if (UTNWKInteractableComponent* Interactable = Cast<UTNWKInteractableComponent>(Component))
    {
        return Interactable;
    }
    const AActor* Owner = Component->GetOwner();
    return Owner ? Owner->FindComponentByClass<UTNWKInteractableComponent>() : nullptr;
}

UTNWKFocusTargetComponent* UTNWKInteractionFocusComponent::GetFocusedTarget() const
{
    return Cast<UTNWKFocusTargetComponent>(Focused.Get());
}

void UTNWKInteractionFocusComponent::SetFocusSuspended(bool bInSuspended)
{
    bSuspended = bInSuspended;
    if (bSuspended)
    {
        Tracker.Clear();
        SetFocused(nullptr);
    }
}

void UTNWKInteractionFocusComponent::SetFocused(USceneComponent* NewFocus)
{
    USceneComponent* Old = Focused.Get();
    if (Old == NewFocus)
    {
        return;
    }
    Focused = NewFocus;
    OnFocusChanged.Broadcast(NewFocus, Old);
}

USceneComponent* UTNWKInteractionFocusComponent::FindComponentForHandle(uint32 Handle) const
{
    if (Handle == 0)
    {
        return nullptr;
    }
    if ((Handle & InteractableHandleBit) != 0)
    {
        for (UTNWKInteractableComponent* Interactable : InteractableScratch)
        {
            if (MakeInteractableHandle(Interactable) == Handle)
            {
                return Interactable;
            }
        }
        return nullptr;
    }
    const UWorld* World = GetWorld();
    const UTNWKFocusRegistry* Registry = World ? World->GetSubsystem<UTNWKFocusRegistry>() : nullptr;
    return Registry ? Registry->FindByHandle(Handle) : nullptr;
}

void UTNWKInteractionFocusComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    SCOPE_CYCLE_COUNTER(STAT_TNWKPlayerFocus);
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    const AActor* Owner = GetOwner();
    const UWorld* World = GetWorld();
    if (bSuspended || !Owner || !World)
    {
        return;
    }

    FTNWKFocusViewer Viewer;
    Viewer.Location = Owner->GetActorLocation();
    Viewer.Forward = Owner->GetActorForwardVector();
    Viewer.CameraForward = Viewer.Forward;
    if (const UTNWKGameplayCameraComponent* Camera = Owner->FindComponentByClass<UTNWKGameplayCameraComponent>())
    {
        Viewer.CameraForward = Camera->GetCameraFacing().Vector();
    }

    Scratch.Reset();
    InteractableScratch.Reset();

    // US-ANI-02 interactables: the cone opens toward the best approach point.
    if (const UTNWKInteractableSubsystem* Interactables = World->GetSubsystem<UTNWKInteractableSubsystem>())
    {
        Interactables->FindNearby(Viewer.Location, ScanRadius, InteractableScratch, MaxInteractables);
        for (const UTNWKInteractableComponent* Interactable : InteractableScratch)
        {
            if (!Interactable || !Interactable->GetDefinition() || Interactable->GetOwner() == Owner || Scratch.Num() >= MaxCandidates)
            {
                continue;
            }
            FTNWKFocusCandidate& Candidate = Scratch.AddDefaulted_GetRef();
            Candidate.Handle = MakeInteractableHandle(Interactable);
            Candidate.Location = Interactable->GetComponentLocation();
            Candidate.Range = InteractableRange;
            Candidate.ConeHalfAngleDeg = InteractableConeDeg;
            FName PointId;
            FTransform Approach;
            if (Interactable->FindBestApproachPoint(Viewer.Location, NAME_None, PointId, Approach))
            {
                Candidate.ApproachForward = (Approach.GetLocation() - Candidate.Location).GetSafeNormal2D();
            }
        }
    }

    // Prototype focus targets (mounts, people).
    if (const UTNWKFocusRegistry* Registry = World->GetSubsystem<UTNWKFocusRegistry>())
    {
        const double ScanRadiusSq = FMath::Square(static_cast<double>(ScanRadius));
        for (const UTNWKFocusTargetComponent* Target : Registry->GetTargets())
        {
            if (Scratch.Num() >= MaxCandidates)
            {
                break;
            }
            if (!Target || !Target->IsFocusEnabled() || Target->GetOwner() == Owner)
            {
                continue;
            }
            if (FVector::DistSquared(Target->GetComponentLocation(), Viewer.Location) > ScanRadiusSq)
            {
                continue;
            }
            Target->FillCandidate(Scratch.AddDefaulted_GetRef());
        }
    }

    if (Tracker.Update(Scratch, Viewer, bAssistMode, DeltaTime, Tuning) || (Tracker.GetCurrent() == 0 && Focused.IsValid()))
    {
        SetFocused(FindComponentForHandle(Tracker.GetCurrent()));
    }
}
