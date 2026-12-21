#include "Player/TNWKCameraVolume.h"

#include "Components/BrushComponent.h"
#include "Player/TNWKGameplayCameraComponent.h"

ATNWKCameraVolume::ATNWKCameraVolume(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    PrimaryActorTick.bCanEverTick = false;
    if (UBrushComponent* BrushShape = GetBrushComponent())
    {
        BrushShape->SetCollisionProfileName(TEXT("Trigger"));
        BrushShape->SetGenerateOverlapEvents(true);
    }
}

void ATNWKCameraVolume::NotifyActorBeginOverlap(AActor* OtherActor)
{
    Super::NotifyActorBeginOverlap(OtherActor);
    if (!OtherActor)
    {
        return;
    }
    if (UTNWKGameplayCameraComponent* Camera = OtherActor->FindComponentByClass<UTNWKGameplayCameraComponent>())
    {
        Occupants.AddUnique(OtherActor);
        Camera->PushVolume(this);
    }
}

void ATNWKCameraVolume::NotifyActorEndOverlap(AActor* OtherActor)
{
    Super::NotifyActorEndOverlap(OtherActor);
    if (!OtherActor)
    {
        return;
    }
    if (UTNWKGameplayCameraComponent* Camera = OtherActor->FindComponentByClass<UTNWKGameplayCameraComponent>())
    {
        Occupants.Remove(OtherActor);
        Camera->PopVolume(this);
    }
}

void ATNWKCameraVolume::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    // A volume streamed out with the player inside must not leave a stale mode request behind.
    for (const TWeakObjectPtr<AActor>& Occupant : Occupants)
    {
        if (AActor* Actor = Occupant.Get())
        {
            if (UTNWKGameplayCameraComponent* Camera = Actor->FindComponentByClass<UTNWKGameplayCameraComponent>())
            {
                Camera->PopVolume(this);
            }
        }
    }
    Occupants.Reset();
    Super::EndPlay(EndPlayReason);
}
