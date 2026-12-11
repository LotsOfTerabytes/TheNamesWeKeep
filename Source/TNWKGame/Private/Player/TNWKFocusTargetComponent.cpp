#include "Player/TNWKFocusTargetComponent.h"

#include "Engine/World.h"
#include "Player/TNWKFocusTracker.h"

UTNWKFocusTargetComponent::UTNWKFocusTargetComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
    SetMobility(EComponentMobility::Movable);
}

void UTNWKFocusTargetComponent::OnRegister()
{
    Super::OnRegister();
    if (UWorld* World = GetWorld())
    {
        if (World->IsGameWorld())
        {
            if (UTNWKFocusRegistry* Registry = World->GetSubsystem<UTNWKFocusRegistry>())
            {
                Registry->Register(this);
            }
        }
    }
}

void UTNWKFocusTargetComponent::OnUnregister()
{
    if (UWorld* World = GetWorld())
    {
        if (UTNWKFocusRegistry* Registry = World->GetSubsystem<UTNWKFocusRegistry>())
        {
            Registry->Unregister(this);
        }
    }
    Super::OnUnregister();
}

void UTNWKFocusTargetComponent::FillCandidate(FTNWKFocusCandidate& Out) const
{
    Out.Handle = FocusHandle;
    Out.Location = GetComponentLocation();
    Out.ApproachForward = ConeHalfAngleDeg >= 180.0f ? FVector::ZeroVector : GetForwardVector();
    Out.ConeHalfAngleDeg = ConeHalfAngleDeg;
    Out.Range = Range;
    Out.Priority = Priority;
}

void UTNWKFocusRegistry::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Targets.Reserve(128);
}

void UTNWKFocusRegistry::Register(UTNWKFocusTargetComponent* Target)
{
    if (!Target || Target->FocusHandle != 0)
    {
        return;
    }
    Target->FocusHandle = NextHandle++;
    if (NextHandle == 0)
    {
        NextHandle = 1;
    }
    Targets.Add(Target);
}

void UTNWKFocusRegistry::Unregister(UTNWKFocusTargetComponent* Target)
{
    if (!Target || Target->FocusHandle == 0)
    {
        return;
    }
    Targets.RemoveSingleSwap(Target, EAllowShrinking::No);
    Target->FocusHandle = 0;
}

UTNWKFocusTargetComponent* UTNWKFocusRegistry::FindByHandle(uint32 Handle) const
{
    if (Handle == 0)
    {
        return nullptr;
    }
    for (UTNWKFocusTargetComponent* Target : Targets)
    {
        if (Target && Target->FocusHandle == Handle)
        {
            return Target;
        }
    }
    return nullptr;
}
