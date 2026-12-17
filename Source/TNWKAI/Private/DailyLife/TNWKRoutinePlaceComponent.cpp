// The Names We Keep: an unofficial fan concept. Original work.

#include "DailyLife/TNWKRoutinePlaceComponent.h"

#include "DailyLife/TNWKDailyLifeSubsystem.h"


UTNWKRoutinePlaceComponent::UTNWKRoutinePlaceComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
    PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UTNWKRoutinePlaceComponent::BeginPlay()
{
    Super::BeginPlay();
    if (UTNWKDailyLifeSubsystem* Subsystem = UTNWKDailyLifeSubsystem::Get(this))
    {
        Subsystem->RegisterPlace(this);
        bRegistered = true;
    }
}

void UTNWKRoutinePlaceComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (bRegistered)
    {
        if (UTNWKDailyLifeSubsystem* Subsystem = UTNWKDailyLifeSubsystem::Get(this))
        {
            Subsystem->UnregisterPlace(this);
        }
        bRegistered = false;
    }
    Super::EndPlay(EndPlayReason);
}

bool UTNWKRoutinePlaceComponent::GetSlotWorldTransform(int32 SlotIndex, FTransform& OutTransform) const
{
    if (!SlotTransforms.IsValidIndex(SlotIndex))
    {
        return false;
    }
    OutTransform = SlotTransforms[SlotIndex] * GetComponentTransform();
    return true;
}
