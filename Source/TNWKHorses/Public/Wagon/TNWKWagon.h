#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TNWKWagon.generated.h"

class UBoxComponent;
class UTNWKWagonDriveComponent;
struct FTNWKConvoyLoad;

/**
 * A freight wagon (HRS-07): the drive, a solid bed, and places to sit. It has no look of its own yet; meshes attach to
 * the root and are handed to the drive as wheels, front axle and team. Seats open are the convoy plan's, never counted here.
 */
UCLASS(Blueprintable)
class TNWKHORSES_API ATNWKWagon : public AActor
{
    GENERATED_BODY()

public:
    ATNWKWagon();

    UFUNCTION(BlueprintPure, Category = "Wagon")
    UTNWKWagonDriveComponent* GetDrive() const { return Drive; }

    /** Seat places in the wagon's own space, feet height: the driver, the bench beside them, then the bed from the front. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wagon")
    TArray<FVector> SeatPlaces;

    /** World transform of a seat. Seats 0 and 1 face forward; those in the bed face inward. */
    UFUNCTION(BlueprintPure, Category = "Wagon")
    FTransform GetSeatTransform(int32 Seat) const;

    /** Fastens someone to a seat, so they ride and lean with the bed. The caller sets their pose. False for no such seat. */
    UFUNCTION(BlueprintCallable, Category = "Wagon")
    bool SeatSomeone(AActor* Person, int32 Seat);

    /** Reads this wagon's weight from the convoy after anyone boards or anything is loaded. */
    void ReadLoad(const FTNWKConvoyLoad& Load, int32 WagonIndex);

private:
    FTransform SeatInWagon(int32 Seat) const;

    UPROPERTY(VisibleAnywhere, Category = "Wagon")
    TObjectPtr<UBoxComponent> Bed;

    UPROPERTY(VisibleAnywhere, Category = "Wagon")
    TObjectPtr<UTNWKWagonDriveComponent> Drive;
};
