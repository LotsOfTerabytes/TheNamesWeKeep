#include "Wagon/TNWKWagon.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Wagon/TNWKWagonDriveComponent.h"
#include "Wagon/TNWKWagonLoad.h"

ATNWKWagon::ATNWKWagon()
{
    PrimaryActorTick.bCanEverTick = false;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    RootComponent->SetMobility(EComponentMobility::Movable);

    Bed = CreateDefaultSubobject<UBoxComponent>(TEXT("Bed"));
    Bed->SetupAttachment(RootComponent);
    Bed->SetRelativeLocation(FVector(0.0, 0.0, 95.0));
    Bed->InitBoxExtent(FVector(140.0, 60.0, 35.0));
    Bed->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    Bed->SetCanEverAffectNavigation(false);

    Drive = CreateDefaultSubobject<UTNWKWagonDriveComponent>(TEXT("Drive"));

    // Two on the bench, then pairs down the bed: six on a plain wagon, ten with a bench module.
    SeatPlaces = { FVector(100.0, -28.0, 70.0), FVector(100.0, 28.0, 70.0) };
    for (const double Along : { 45.0, 0.0, -45.0, -90.0 })
    {
        SeatPlaces.Add(FVector(Along, -42.0, 85.0));
        SeatPlaces.Add(FVector(Along, 42.0, 85.0));
    }
}

FTransform ATNWKWagon::SeatInWagon(int32 Seat) const
{
    const FVector Place = SeatPlaces[Seat];
    const float Facing = Seat < 2 ? 0.0f : Place.Y < 0.0 ? 90.0f : -90.0f;
    return FTransform(FRotator(0.0f, Facing, 0.0f), Place);
}

FTransform ATNWKWagon::GetSeatTransform(int32 Seat) const
{
    return SeatPlaces.IsValidIndex(Seat) ? SeatInWagon(Seat) * GetActorTransform() : GetActorTransform();
}

bool ATNWKWagon::SeatSomeone(AActor* Person, int32 Seat)
{
    if (!Person || !SeatPlaces.IsValidIndex(Seat))
    {
        return false;
    }
    Person->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
    const FTransform Place = SeatInWagon(Seat);
    Person->SetActorRelativeLocation(Place.GetLocation());
    Person->SetActorRelativeRotation(Place.GetRotation());
    return true;
}

void ATNWKWagon::ReadLoad(const FTNWKConvoyLoad& Load, int32 WagonIndex)
{
    Drive->SetLoadKg(Load.LoadKg(WagonIndex));
}
