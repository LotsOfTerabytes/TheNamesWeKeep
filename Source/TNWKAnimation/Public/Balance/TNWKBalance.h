// The Names We Keep: unofficial fan concept. Original work.
//
// Balance (US-ANI-04, D-CH-02): a bump tips the body, the feet catch it, and only a real blow puts someone down. This is
// the damped model of it, an inverted pendulum with a capture point; the physics bodies of US-ANI-01 can chase the same
// output later. It never performs a death (D-CH-13): while a scene has the body, set bHandsOff and pushes do nothing.

#pragma once

#include "CoreMinimal.h"
#include "Locomotion/TNWKFigurePose.h"
#include "Math/RandomStream.h"

enum class ETNWKBalanceState : uint8
{
    Steady,
    /** Tipped, but the feet are still under the weight. */
    Swaying,
    /** Taking a catching step. */
    Stumbling,
    Falling,
    Down,
    Rising
};

struct TNWKANIMATION_API FTNWKBalanceInput
{
    double DeltaSeconds = 0.0;
    /** Where the body stands and faces. */
    FVector Location = FVector::ZeroVector;
    double YawDegrees = 0.0;
    /** A scene or an authored performance has this body: ease to neutral and ignore pushes. */
    bool bHandsOff = false;

    /** PHY-07. Heat within 2 m makes the person shield their face. */
    bool bHeat = false;
    FVector HeatFrom = FVector::ZeroVector;
    /** Where the wind blows to, with a length from 0 (still) to 1 (a gale). */
    FVector Wind = FVector::ZeroVector;
};

struct TNWKANIMATION_API FTNWKBalanceOutput
{
    ETNWKBalanceState State = ETNWKBalanceState::Steady;
    /** Add to the person's own movement this frame, cm/s: the catching step carries the whole body. */
    FVector RootVelocity = FVector::ZeroVector;
    /** Share of the person's own movement that still counts, 0 to 1. A stumble slows the player; it never takes the stick away. */
    double Control = 1.0;

    /** Trunk, degrees in the body's own frame: pitch below zero leans forward, roll above zero leans right. */
    double LeanPitch = 0.0;
    double LeanRoll = 0.0;
    double Twist = 0.0;
    /** Hips over the feet, body frame, cm. */
    FVector HipOffset = FVector::ZeroVector;
    double Crouch = 0.0;
    /** 0 to 1: arms go out for balance. Hands that hold something ignore it. */
    double ArmsOut = 0.0;
    /** 0 to 1: a forearm up between the face and ShieldFrom (world). */
    double Shield = 0.0;
    FVector ShieldFrom = FVector::ZeroVector;
    /** 0 standing, 1 on the ground. */
    double Down = 0.0;
};

class TNWKANIMATION_API FTNWKBalance
{
public:
    explicit FTNWKBalance(int32 Seed = 0);

    /**
     * A bump, a shove or a blow, as a world impulse in newton seconds against a person of MassKg. Someone brushing past is
     * about 20, a hard shoulder 90, a full tackle 260. HeightCm is where it lands: high pushes tip the trunk, low ones the hips.
     */
    void Push(const FVector& ImpulseNs, double MassKg = 75.0, double HeightCm = 125.0);
    FTNWKBalanceOutput Tick(const FTNWKBalanceInput& In);

    ETNWKBalanceState GetState() const { return State; }
    bool IsUpright() const { return State != ETNWKBalanceState::Falling && State != ETNWKBalanceState::Down && State != ETNWKBalanceState::Rising; }

    /** Speed (cm/s) a push must give the body before it falls instead of stumbling. */
    static constexpr double FallSpeed = 290.0;

private:
    FRandomStream Random;
    /** The weight relative to the feet, and its speed, world, cm. */
    FVector Offset = FVector::ZeroVector;
    FVector Speed = FVector::ZeroVector;
    /** The catching step under way. */
    FVector StepLeft = FVector::ZeroVector;
    double StepSeconds = 0.0;
    /** Where the fall is going, world. */
    FVector FallTowards = FVector::ZeroVector;
    double StateSeconds = 0.0;
    FTNWKSpring TrunkForward;
    FTNWKSpring TrunkRight;
    FTNWKSpring TrunkTwist;
    FTNWKSpring ArmsOut;
    FTNWKSpring Shield;
    FTNWKSpring DownAmount;
    FVector PendingTrunk = FVector::ZeroVector;
    double PendingTwist = 0.0;
    ETNWKBalanceState State = ETNWKBalanceState::Steady;
    bool bWasHandsOff = false;
};
