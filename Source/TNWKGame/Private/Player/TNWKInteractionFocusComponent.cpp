#include "Player/TNWKInteractionFocusComponent.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Player/TNWKFocusTargetComponent.h"
#include "Player/TNWKGameplayCameraComponent.h"
#include "TNWKLog.h"

DECLARE_CYCLE_STAT(TEXT("Player focus"), STAT_TNWKPlayerFocus, STATGROUP_TNWK);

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

void UTNWKInteractionFocusComponent::SetFocused(UTNWKFocusTargetComponent* NewFocus)
{
    UTNWKFocusTargetComponent* Old = Focused.Get();
    if (Old == NewFocus)
    {
        return;
    }
    Focused = NewFocus;
    OnFocusChanged.Broadcast(NewFocus, Old);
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
    const UTNWKFocusRegistry* Registry = World->GetSubsystem<UTNWKFocusRegistry>();
    if (!Registry)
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
    const double ScanRadiusSq = FMath::Square(static_cast<double>(ScanRadius));
    for (const UTNWKFocusTargetComponent* Target : Registry->GetTargets())
    {
        if (!Target || !Target->IsFocusEnabled() || Target->GetOwner() == Owner)
        {
            continue;
        }
        if (FVector::DistSquared(Target->GetComponentLocation(), Viewer.Location) > ScanRadiusSq)
        {
            continue;
        }
        if (Scratch.Num() >= MaxCandidates)
        {
            break;
        }
        Target->FillCandidate(Scratch.AddDefaulted_GetRef());
    }

    if (Tracker.Update(Scratch, Viewer, bAssistMode, DeltaTime, Tuning) || (Tracker.GetCurrent() == 0 && Focused.IsValid()))
    {
        SetFocused(Registry->FindByHandle(Tracker.GetCurrent()));
    }
}
