// The Names We Keep: unofficial fan concept. Original work.
//
// The parts of the carry that touch the engine: world collision, and an object's authored fit rules.

#include "Carry/TNWKPairedCarry.h"

#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Interaction/TNWKInteractableDefinition.h"

bool FTNWKWorldCarrySpace::IsBlocked(const FVector& Middle, double YawDegrees, const FVector& HalfSize) const
{
    if (!World)
    {
        return false;
    }
    // Clear of the floor, and slim enough that brushing a wall is allowed and walking into it is not.
    const FVector Box(FMath::Max(HalfSize.X - 13.0, 10.0), FMath::Max(HalfSize.Y - 10.0, 10.0), 34.0);
    const FCollisionQueryParams Params(SCENE_QUERY_STAT(TNWKCarrySpace), false, Ignore);
    return World->OverlapBlockingTestByChannel(Middle + FVector(0.0, 0.0, 66.0), FRotator(0.0, YawDegrees, 0.0).Quaternion(), ECC_WorldStatic,
        FCollisionShape::MakeBox(Box), Params);
}

ETNWKFitOutcome TNWKFit::Judge(const UTNWKInteractableDefinition& Object, const FTNWKCarryShape& Shape, const FTNWKOpening& Opening)
{
    static const FName DoorOn(TEXT("door_on"));
    static const FName DoorOff(TEXT("door_off"));
    const FName State = Opening.bDoorOn ? DoorOn : DoorOff;
    const FTNWKFitRule* Any = nullptr;
    for (const FTNWKFitRule& Rule : Object.FitRules)
    {
        if (Rule.OpeningId != Opening.OpeningId)
        {
            continue;
        }
        if (Rule.OpeningState == State)
        {
            return Rule.Outcome;
        }
        if (Rule.OpeningState.IsNone())
        {
            Any = &Rule;
        }
    }
    return Any ? Any->Outcome : Judge(Shape, Opening);
}
