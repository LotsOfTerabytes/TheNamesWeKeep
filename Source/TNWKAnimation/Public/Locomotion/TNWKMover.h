// The Names We Keep: unofficial fan concept. Original work.
//
// How a person gets from here to there (US-ANI-03): quick to start, honest about weight, exact on arrival. Used for
// residents and companions, and for the player's last steps to something they are about to use (INT-03).

#pragma once

#include "CoreMinimal.h"
#include "Interaction/TNWKInteractionTypes.h"

class UTNWKInteractableComponent;

/** What a load does to whoever carries it (INT-07). Curves on mass, never on a mission or an object's name. */
struct TNWKANIMATION_API FTNWKLoadFeel
{
    /** Fastest the carrier may go, cm/s. */
    double MaxSpeed = 1000.0;
    /** Multiplies acceleration and braking. */
    double Quickness = 1.0;
    double StrideScale = 1.0;
    double StanceScale = 1.0;
    /** How far the hips sink, cm. */
    double Crouch = 0.0;
    /** Degrees the back leans away from a load held in front. */
    double LeanBack = 0.0;

    /** KgHere is this person's share: half the table, all of the crate. */
    static FTNWKLoadFeel For(double KgHere, ETNWKSizeClass Size);
};

struct TNWKANIMATION_API FTNWKMoveInput
{
    /** Where the person really is now, after collision. */
    FVector Location = FVector::ZeroVector;
    double YawDegrees = 0.0;
    double DeltaSeconds = 0.0;

    /** True walks to Destination and stops on it; false follows DesiredVelocity. */
    bool bGoTo = false;
    FVector Destination = FVector::ZeroVector;
    double Speed = 140.0;
    FVector DesiredVelocity = FVector::ZeroVector;

    /** Ends (or, without a destination, stays) facing this way. Otherwise the person faces where they walk. */
    bool bFace = false;
    double FaceYawDegrees = 0.0;

    double LoadKg = 0.0;
    ETNWKSizeClass LoadSize = ETNWKSizeClass::Small;
};

struct TNWKANIMATION_API FTNWKMoveOutput
{
    /** Put the person here this frame (sweep if there is collision; a blocked sweep is noticed). */
    FVector Location = FVector::ZeroVector;
    double YawDegrees = 0.0;
    FVector Velocity = FVector::ZeroVector;
    /** What the person is trying to do: pass it to the body, which leans into it at once. */
    FVector WantedVelocity = FVector::ZeroVector;
    double RemainingCm = 0.0;
    /** On the destination and facing the right way. */
    bool bArrived = false;
    /** Something has stood in the way for more than half a second. */
    bool bBlocked = false;
};

/** One person's movement. Height is left alone: the caller keeps feet on the ground. */
class TNWKANIMATION_API FTNWKMover
{
public:
    FTNWKMoveOutput Tick(const FTNWKMoveInput& In);
    void Reset() { *this = FTNWKMover(); }

private:
    FVector Velocity = FVector::ZeroVector;
    FVector LastPlace = FVector::ZeroVector;
    double LastStep = 0.0;
    double TurnRate = 0.0;
    double StuckSeconds = 0.0;
    bool bStarted = false;
};

/** Where to stand and which way to face before the hands reach. */
struct TNWKANIMATION_API FTNWKApproachMark
{
    FVector Location = FVector::ZeroVector;
    double YawDegrees = 0.0;
    FName PointId;
    bool bValid = false;

    /** The best approach point of an interactable for someone standing at From. */
    static FTNWKApproachMark For(const UTNWKInteractableComponent& Object, const FVector& From, FName SlotId = NAME_None);
    /** No authored point: stand StandOff cm from Target on the side the person is already on, facing it. */
    static FTNWKApproachMark Facing(const FVector& Target, const FVector& From, double StandOffCm = 55.0);
};

/** Walks someone the last steps to a mark and turns them to face it, with no snap and no timer that can fail. */
class TNWKANIMATION_API FTNWKApproach
{
public:
    void Begin(const FTNWKApproachMark& InMark);
    void Cancel() { bActive = false; }
    bool IsActive() const { return bActive; }
    const FTNWKApproachMark& GetMark() const { return Mark; }

    /** Set the person's place from the result. Ends when it reports bArrived or bBlocked. */
    FTNWKMoveOutput Tick(const FVector& Location, double YawDegrees, double DeltaSeconds, double LoadKg = 0.0,
        ETNWKSizeClass LoadSize = ETNWKSizeClass::Small);

private:
    FTNWKApproachMark Mark;
    FTNWKMover Mover;
    bool bActive = false;
};
