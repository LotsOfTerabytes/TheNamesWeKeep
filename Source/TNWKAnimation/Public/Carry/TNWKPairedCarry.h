// The Names We Keep: unofficial fan concept. Original work.
//
// Two people, one object (US-ANI-05, INT-04, INT-05, INT-10). The player drives one end; the partner reads where that end is
// going and keeps up; the load turns with a weight of its own, stops at what it cannot pass and is always set down gently.
// Nothing here can be failed: no timer, no dropped load (INT-13).

#pragma once

#include "Carry/TNWKFit.h"
#include "Containers/ArrayView.h"
#include "CoreMinimal.h"
#include "Locomotion/TNWKFigurePose.h"
#include "Locomotion/TNWKGroundProbe.h"

class AActor;
class UWorld;

/** Walls and furniture other than the openings given by hand. */
class TNWKANIMATION_API ITNWKCarrySpace
{
public:
    virtual ~ITNWKCarrySpace() = default;
    /** HalfSize is the box round the load and both carriers; Middle is on the ground. */
    virtual bool IsBlocked(const FVector& Middle, double YawDegrees, const FVector& HalfSize) const = 0;
};

/** The real world, by box overlap against world-static collision, a little smaller than the load so a scrape is allowed. */
class TNWKANIMATION_API FTNWKWorldCarrySpace : public ITNWKCarrySpace
{
public:
    FTNWKWorldCarrySpace(const UWorld* InWorld, const AActor* InIgnore)
        : World(InWorld), Ignore(InIgnore)
    {
    }
    virtual bool IsBlocked(const FVector& Middle, double YawDegrees, const FVector& HalfSize) const override;

private:
    const UWorld* World;
    const AActor* Ignore;
};

enum class ETNWKCarryPhase : uint8
{
    /** On the ground, stable: where an interrupted carry resumes from. */
    Down,
    Lifting,
    Carried,
    SettingDown
};

struct TNWKANIMATION_API FTNWKCarryInput
{
    double DeltaSeconds = 0.0;
    /** The stick or keys times a speed, world. */
    FVector WantedVelocity = FVector::ZeroVector;
    /** The Turn verb, held: the load tilts about its length. */
    bool bTurn = false;
    /** The whole load. Each carrier has half. */
    double LoadKg = 45.0;
    ETNWKSizeClass LoadSize = ETNWKSizeClass::Long;
    /** Doorways the load may meet, and anything else solid. Both optional. */
    TConstArrayView<FTNWKOpening> Openings;
    const ITNWKCarrySpace* Space = nullptr;
    const ITNWKGroundProbe* Ground = nullptr;
};

/** Where one carrier is, ready for an FTNWKBodyInput. */
struct TNWKANIMATION_API FTNWKCarrierPlace
{
    FVector Location = FVector::ZeroVector;
    double YawDegrees = 0.0;
    FVector WantedVelocity = FVector::ZeroVector;
    /** Side 0 the left palm, 1 the right, world. */
    FVector HandAt[2] = { FVector::ZeroVector, FVector::ZeroVector };
};

struct TNWKANIMATION_API FTNWKCarryOutput
{
    ETNWKCarryPhase Phase = ETNWKCarryPhase::Down;
    /** Put the object here: its origin is on the floor under its middle, X along its length. */
    FTransform Load;
    /** 0 the lead (the player, at the load's -X end), 1 the partner. */
    FTNWKCarrierPlace Carrier[2];
    /** Hands on the load. False once it is down. */
    bool bHolding = false;
    /** The load has just met something it cannot pass: bark, rumble and UTNWKInteractableComponent::ReportLoadBlocked. True for one frame. */
    bool bBlockedNow = false;
    /** The opening that stopped it, or None for a wall. */
    FName BlockedBy;
    /** It has just touched the ground. */
    bool bSetDownNow = false;
    double TiltDegrees = 0.0;
    /** How far the partner is behind where the load wants them, seconds at the present speed. */
    double PartnerLag = 0.0;
    /** Speed of the load towards the ground, cm/s. */
    double SinkSpeed = 0.0;
};

class TNWKANIMATION_API FTNWKPairedCarry
{
public:
    /** Both carriers are at their ends of a load whose middle is on the ground at Middle. The lead stands at its -X end. */
    void Begin(const FTNWKCarryShape& InShape, const FVector& Middle, double YawDegrees);
    /** Set it down, for any reason: the player's choice, a threat or a scene. Always gentle; Begin again resumes from there. */
    void SetDown();
    const FTNWKCarryOutput& Tick(const FTNWKCarryInput& In);

    ETNWKCarryPhase GetPhase() const { return Phase; }
    bool IsActive() const { return Phase != ETNWKCarryPhase::Down; }
    const FTNWKCarryOutput& GetOutput() const { return Out; }

private:
    bool IsFree(const FTNWKCarryInput& In, const FVector& LeadAt, double Yaw, double Tilt, FName* OutBlocker) const;
    FVector MiddleFor(const FVector& LeadAt, double Yaw) const;
    void FillOutput(const FTNWKCarryInput& In, double Step);
    void StandOn(const FTNWKCarryInput& In, int32 Who, const FVector& At, double Step);

    FTNWKCarryShape Shape;
    FTNWKCarryOutput Out;
    ETNWKCarryPhase Phase = ETNWKCarryPhase::Down;
    FVector Lead = FVector::ZeroVector;
    FVector LeadVelocity = FVector::ZeroVector;
    FVector Partner = FVector::ZeroVector;
    /** The partner's reading of where the lead is taking them. */
    FVector Expected = FVector::ZeroVector;
    double LoadYaw = 0.0;
    double YawRate = 0.0;
    double PhaseSeconds = 0.0;
    double Lifted = 0.0;
    double Gone = 0.0;
    double Floor[2] = { 0.0, 0.0 };
    FVector FloorAskedAt[2] = { FVector::ZeroVector, FVector::ZeroVector };
    double FloorFound[2] = { 0.0, 0.0 };
    FTNWKSpring Tilt;
    /** Both flinch and shift their grip when the load stops short. */
    double Reaction = 0.0;
    double ClearSeconds = 1.0;
    bool bWasStopped = false;
};
