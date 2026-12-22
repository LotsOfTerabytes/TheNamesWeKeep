// The Names We Keep: unofficial fan concept. Original work.
//
// The joints every procedural system here drives (US-ANI-03): a trunk, a head, two legs and two arms. Limbs hang along
// -Z at rest and the body faces +X, with side 0 the left (-Y) and side 1 the right (+Y). A set of plain scene components
// can wear a pose today; a Control Rig can read the same struct once US-ANI-01's skeleton exists.

#pragma once

#include "CoreMinimal.h"

class USceneComponent;

/** Lengths of a body, in cm, before Scale. The defaults match the grey-box people. */
struct TNWKANIMATION_API FTNWKFigureProportions
{
    /** Trunk pivot and hip height above the ground, standing straight. */
    double SpineHeight = 92.0;
    double HipHeight = 88.0;
    double HipHalfWidth = 9.0;
    double Thigh = 43.0;
    /** Knee to the end of the leg: the sole when there is no ankle joint, the ankle when there is one. */
    double Shank = 45.0;
    /** Ankle above the sole. Zero without an ankle joint. */
    double AnkleHeight = 0.0;
    /** How far the ball of the foot sits in front of the end of the leg; the heel rises around it. */
    double BallAhead = 12.0;
    /** Neck and shoulders above the trunk pivot. */
    double NeckAbove = 52.0;
    double ShoulderAbove = 44.0;
    double ShoulderHalfWidth = 22.5;
    double UpperArm = 28.0;
    /** Elbow to the palm. */
    double Forearm = 28.0;
    /** The figure component's own scale, so feet and hands meet the world. */
    double Scale = 1.0;

    /** A figure whose foot is a separate joint, 8 cm above the sole. Shank plus ankle is still 45 cm. */
    static FTNWKFigureProportions WithAnkles(double InScale = 1.0);
    bool HasAnkles() const { return AnkleHeight > 0.0; }
    double LegLength() const { return Thigh + Shank; }
    double ArmLength() const { return UpperArm + Forearm; }
};

/** Joint rotations relative to each joint's parent, and the two pivots that move, in figure space (feet at the origin, facing +X). */
struct TNWKANIMATION_API FTNWKFigurePose
{
    FVector SpineLocation = FVector(0.0, 0.0, 92.0);
    FQuat Spine = FQuat::Identity;
    /** Child of the spine. */
    FQuat Neck = FQuat::Identity;
    FVector HipLocation[2] = { FVector(0.0, -9.0, 88.0), FVector(0.0, 9.0, 88.0) };
    FQuat Hip[2] = { FQuat::Identity, FQuat::Identity };
    FQuat Knee[2] = { FQuat::Identity, FQuat::Identity };
    FQuat Ankle[2] = { FQuat::Identity, FQuat::Identity };
    /** Children of the spine. */
    FQuat Shoulder[2] = { FQuat::Identity, FQuat::Identity };
    FQuat Elbow[2] = { FQuat::Identity, FQuat::Identity };

    /** Eases every joint from A to B. Alpha 0 is A. */
    static FTNWKFigurePose Blend(const FTNWKFigurePose& A, const FTNWKFigurePose& B, double Alpha);

    /** End of the leg (sole or ankle), the palm, the knee, the elbow and the head pivot, in figure space before Scale. */
    FVector LegEnd(const FTNWKFigureProportions& Body, int32 Side) const;
    FVector KneeAt(const FTNWKFigureProportions& Body, int32 Side) const;
    FVector Palm(const FTNWKFigureProportions& Body, int32 Side) const;
    FVector ElbowAt(const FTNWKFigureProportions& Body, int32 Side) const;
    FVector ShoulderAt(const FTNWKFigureProportions& Body, int32 Side) const;
    FVector NeckAt(const FTNWKFigureProportions& Body) const;
};

/** Scene components that wear a pose. Null entries are skipped, so a figure without ankles or a horse's rider still works. */
struct TNWKANIMATION_API FTNWKFigureJoints
{
    USceneComponent* Spine = nullptr;
    USceneComponent* Neck = nullptr;
    USceneComponent* Hip[2] = { nullptr, nullptr };
    USceneComponent* Knee[2] = { nullptr, nullptr };
    USceneComponent* Ankle[2] = { nullptr, nullptr };
    USceneComponent* Shoulder[2] = { nullptr, nullptr };
    USceneComponent* Elbow[2] = { nullptr, nullptr };

    void Wear(const FTNWKFigurePose& Pose) const;
};

/** Two-bone inverse kinematics for limbs that hang along -Z and hinge about their own Y. */
namespace TNWKLimb
{
    struct FSolve
    {
        /** First joint, relative to the frame the target was given in; second joint, relative to the first. */
        FQuat Upper = FQuat::Identity;
        FQuat Lower = FQuat::Identity;
        /** How far the target lies beyond reach, cm. Zero when the limb lands on it. */
        double ShortBy = 0.0;
    };

    /** A knee: bulges towards Pole. ToTarget runs from the hip to the end of the leg. */
    TNWKANIMATION_API FSolve SolveLeg(const FVector& ToTarget, double UpperLength, double LowerLength, const FVector& Pole);
    /** An elbow: bulges towards Pole. ToTarget runs from the shoulder to the palm. */
    TNWKANIMATION_API FSolve SolveArm(const FVector& ToTarget, double UpperLength, double LowerLength, const FVector& Pole);
}

/** A damped spring that stays stable at any frame time. Damping 1 settles without overshoot; below 1 it overshoots a little. */
struct TNWKANIMATION_API FTNWKSpring
{
    double Value = 0.0;
    double Rate = 0.0;

    double Update(double Target, double Frequency, double Damping, double DeltaSeconds);
    void Reset(double To) { Value = To; Rate = 0.0; }
};
