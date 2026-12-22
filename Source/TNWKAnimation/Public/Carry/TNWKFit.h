// The Names We Keep: unofficial fan concept. Original work.
//
// Does it go through the door? (US-ANI-05, INT-05.) A carried box against a framed opening, as exact plan geometry.

#pragma once

#include "CoreMinimal.h"
#include "Interaction/TNWKInteractionTypes.h"

class UTNWKInteractableDefinition;

/** A framed opening in a wall. YawDegrees points through it. */
struct TNWKANIMATION_API FTNWKOpening
{
    FName OpeningId;
    FVector Centre = FVector::ZeroVector;
    double YawDegrees = 0.0;
    /** Between the jambs, cm: P01's door is 34 inches. */
    double Width = 86.4;
    double Height = 205.0;
    /** Thickness of the wall. */
    double Depth = 14.0;
    /** What the door takes from the width while it still hangs in the frame. */
    double LeafTakes = 10.0;
    bool bDoorOn = false;
    /** How far the wall runs on each side of the opening. */
    double Wall = 300.0;

    double ClearWidth() const { return bDoorOn ? Width - LeafTakes : Width; }
};

/** A long load and the two people on its ends. */
struct TNWKANIMATION_API FTNWKCarryShape
{
    /** Half length (between the carriers), half width and half height of the load. The default is the reading room's table. */
    FVector HalfSize = FVector(95.0, 40.0, 37.0);
    /** From the middle of the load to each carrier's feet. */
    double CarrierReach = 125.0;
    double CarrierHalfWidth = 22.0;
    /** Palms: this far in from the ends, this far to each side, and this high on the load above its feet. */
    double GripInset = 2.0;
    double GripAside = 30.0;
    double GripHeight = 72.0;
    double MaxTiltDegrees = 60.0;

    /** Width and height across the load when it is tilted about its length. */
    double WidthAt(double TiltDegrees) const;
    double HeightAt(double TiltDegrees) const;
};

namespace TNWKFit
{
    /** Straight on, ignoring who carries it. */
    TNWKANIMATION_API ETNWKFitOutcome Judge(const FTNWKCarryShape& Shape, const FTNWKOpening& Opening);
    /** The object's own rule for this opening when it has one (OpeningState None or door_on/door_off), or the measured answer. */
    TNWKANIMATION_API ETNWKFitOutcome Judge(const UTNWKInteractableDefinition& Object, const FTNWKCarryShape& Shape, const FTNWKOpening& Opening);
    /** True when the load or a carrier would be inside the frame or its wall. Middle is the load's middle in plan. */
    TNWKANIMATION_API bool Touches(const FTNWKCarryShape& Shape, const FVector& Middle, double YawDegrees, double TiltDegrees, const FTNWKOpening& Opening);
}
