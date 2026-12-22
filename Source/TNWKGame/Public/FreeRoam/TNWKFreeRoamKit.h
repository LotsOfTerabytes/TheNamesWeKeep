// The Names We Keep: unofficial fan concept. Free roam (US-GPL-08): ready-made small things to do. Each returns a definition
// that already works; change any field before AddActivity. Every line of text here is New detail for the writers.

#pragma once

#include "CoreMinimal.h"
#include "FreeRoam/TNWKFreeRoamActivity.h"

class AActor;
class UTNWKFreeRoamDirector;

namespace TNWKFreeRoamKit
{
    /** The bare parts: an ID, what kind, a verb and a place. */
    TNWKGAME_API UTNWKFreeRoamActivity* Make(UObject* Outer, FName Id, ETNWKRoamActivityKind Kind, const FText& Verb, const FVector& At);

    TNWKGAME_API UTNWKFreeRoamActivity* WaterHorse(UObject* Outer, const FVector& Trough);
    /** Follows the horse: a hand on its neck. No bond is shown or counted (D-CH-10). */
    TNWKGAME_API UTNWKFreeRoamActivity* SettleHorse(UObject* Outer, AActor* Horse);
    TNWKGAME_API UTNWKFreeRoamActivity* WashFace(UObject* Outer, const FVector& Trough);
    TNWKGAME_API UTNWKFreeRoamActivity* FillBucket(UObject* Outer, const FVector& WaterTower);
    TNWKGAME_API UTNWKFreeRoamActivity* FillTrough(UObject* Outer, const FVector& Trough);
    TNWKGAME_API UTNWKFreeRoamActivity* SplitWood(UObject* Outer, const FVector& Block);
    TNWKGAME_API UTNWKFreeRoamActivity* TakeFirewood(UObject* Outer, const FVector& Pile);
    TNWKGAME_API UTNWKFreeRoamActivity* StackFirewood(UObject* Outer, const FVector& ByTheStove);
    TNWKGAME_API UTNWKFreeRoamActivity* Sit(UObject* Outer, FName Id, const FText& Verb, const FVector& Seat, float Yaw);
    TNWKGAME_API UTNWKFreeRoamActivity* SitByFire(UObject* Outer, const FVector& Seat, float Yaw);
    /** Names the places that can be seen from here, and writes them in the notebook as heard of. */
    TNWKGAME_API UTNWKFreeRoamActivity* LookOverValley(UObject* Outer, const FVector& At, float Yaw);
    TNWKGAME_API UTNWKFreeRoamActivity* LookAlongSpur(UObject* Outer, const FVector& At, float Yaw);
    TNWKGAME_API UTNWKFreeRoamActivity* SkipStones(UObject* Outer, const FVector& Bank);
    TNWKGAME_API UTNWKFreeRoamActivity* PourCoffee(UObject* Outer, const FVector& Stove);
    TNWKGAME_API UTNWKFreeRoamActivity* LookAtCalendar(UObject* Outer, const FVector& Calendar);
    /** The notice wall's eviction notice, from P02 until C1_05 changes the wall (objects.json). */
    TNWKGAME_API UTNWKFreeRoamActivity* ReadEvictionNotice(UObject* Outer, const FVector& Wall);
    /** Names and directions from the director's own roads. RoadNode is where the post stands. */
    TNWKGAME_API UTNWKFreeRoamActivity* ReadSignpost(UTNWKFreeRoamDirector& Roam, const FVector& Post, FName RoadNode, const TArray<FName>& Towards);
    TNWKGAME_API UTNWKFreeRoamActivity* LieDown(UObject* Outer, const FVector& Bedroll);

    /** Where things stand in Mercy's yard. The defaults fit the grey-box yard with the reading room at (0, 1200). */
    struct TNWKGAME_API FMercySpots
    {
        FVector Trough = FVector(-760, -1180, 0);
        FVector WaterTower = FVector(-1500, 900, 0);
        FVector ChoppingBlock = FVector(620, 1120, 0);
        FVector Woodpile = FVector(620, 1330, 0);
        FVector Stove = FVector(300, 1010, 0);
        FVector Step = FVector(255, 850, 0);
        FVector FireSeat = FVector(310, 85, 0);
        FVector Lookout = FVector(-1900, -1900, 0);
        FVector OldSpur = FVector(-1900, 350, 0);
        FVector Signpost = FVector(-300, 2300, 0);
        FVector NoticeWall = FVector(-255, 850, 0);
        FVector Calendar = FVector(180, 1480, 0);
        FVector Bedroll = FVector(290, 1330, 0);
        /** Set it when Sunday Pool exists. */
        TOptional<FVector> SundayPool;
        AActor* Horse = nullptr;
        /** The settlement's middle and size, for the edges of free roam while it is kept to Mercy. */
        FVector Centre = FVector(0, 300, 0);
        float Inner = 4200.0f;
        float Outer = 6000.0f;
    };

    /** All of the above, the place Mercy, its edges, and a start for every mission. Returns how many activities. */
    TNWKGAME_API int32 RegisterMercy(UTNWKFreeRoamDirector& Roam, const FMercySpots& Spots);
}
