// The Names We Keep: unofficial fan concept. Original work.

#include "Locomotion/TNWKFigurePose.h"

#include "Components/SceneComponent.h"
#include "Math/RotationMatrix.h"

FTNWKFigureProportions FTNWKFigureProportions::WithAnkles(double InScale)
{
    FTNWKFigureProportions Body;
    Body.AnkleHeight = 8.0;
    Body.Shank -= Body.AnkleHeight;
    Body.Scale = InScale;
    return Body;
}

FTNWKFigurePose FTNWKFigurePose::Blend(const FTNWKFigurePose& A, const FTNWKFigurePose& B, double Alpha)
{
    if (Alpha <= 0.0) { return A; }
    if (Alpha >= 1.0) { return B; }
    FTNWKFigurePose Out;
    Out.SpineLocation = FMath::Lerp(A.SpineLocation, B.SpineLocation, Alpha);
    Out.Spine = FQuat::Slerp(A.Spine, B.Spine, Alpha);
    Out.Neck = FQuat::Slerp(A.Neck, B.Neck, Alpha);
    for (int32 Side = 0; Side < 2; ++Side)
    {
        Out.HipLocation[Side] = FMath::Lerp(A.HipLocation[Side], B.HipLocation[Side], Alpha);
        Out.Hip[Side] = FQuat::Slerp(A.Hip[Side], B.Hip[Side], Alpha);
        Out.Knee[Side] = FQuat::Slerp(A.Knee[Side], B.Knee[Side], Alpha);
        Out.Ankle[Side] = FQuat::Slerp(A.Ankle[Side], B.Ankle[Side], Alpha);
        Out.Shoulder[Side] = FQuat::Slerp(A.Shoulder[Side], B.Shoulder[Side], Alpha);
        Out.Elbow[Side] = FQuat::Slerp(A.Elbow[Side], B.Elbow[Side], Alpha);
    }
    return Out;
}

FVector FTNWKFigurePose::KneeAt(const FTNWKFigureProportions& Body, int32 Side) const
{
    return HipLocation[Side] + Hip[Side].RotateVector(FVector(0.0, 0.0, -Body.Thigh));
}

FVector FTNWKFigurePose::LegEnd(const FTNWKFigureProportions& Body, int32 Side) const
{
    return KneeAt(Body, Side) + (Hip[Side] * Knee[Side]).RotateVector(FVector(0.0, 0.0, -Body.Shank));
}

FVector FTNWKFigurePose::ShoulderAt(const FTNWKFigureProportions& Body, int32 Side) const
{
    return SpineLocation + Spine.RotateVector(FVector(0.0, Side == 0 ? -Body.ShoulderHalfWidth : Body.ShoulderHalfWidth, Body.ShoulderAbove));
}

FVector FTNWKFigurePose::ElbowAt(const FTNWKFigureProportions& Body, int32 Side) const
{
    return ShoulderAt(Body, Side) + (Spine * Shoulder[Side]).RotateVector(FVector(0.0, 0.0, -Body.UpperArm));
}

FVector FTNWKFigurePose::Palm(const FTNWKFigureProportions& Body, int32 Side) const
{
    return ElbowAt(Body, Side) + (Spine * Shoulder[Side] * Elbow[Side]).RotateVector(FVector(0.0, 0.0, -Body.Forearm));
}

FVector FTNWKFigurePose::NeckAt(const FTNWKFigureProportions& Body) const
{
    return SpineLocation + Spine.RotateVector(FVector(0.0, 0.0, Body.NeckAbove));
}

void FTNWKFigureJoints::Wear(const FTNWKFigurePose& Pose) const
{
    if (Spine) { Spine->SetRelativeLocationAndRotation(Pose.SpineLocation, Pose.Spine); }
    if (Neck) { Neck->SetRelativeRotation(Pose.Neck); }
    for (int32 Side = 0; Side < 2; ++Side)
    {
        if (Hip[Side]) { Hip[Side]->SetRelativeLocationAndRotation(Pose.HipLocation[Side], Pose.Hip[Side]); }
        if (Knee[Side]) { Knee[Side]->SetRelativeRotation(Pose.Knee[Side]); }
        if (Ankle[Side]) { Ankle[Side]->SetRelativeRotation(Pose.Ankle[Side]); }
        if (Shoulder[Side]) { Shoulder[Side]->SetRelativeRotation(Pose.Shoulder[Side]); }
        if (Elbow[Side]) { Elbow[Side]->SetRelativeRotation(Pose.Elbow[Side]); }
    }
}

namespace
{
    /** BendSign -1 folds the lower bone back (a knee), +1 forward (an elbow). */
    TNWKLimb::FSolve TNWKSolveLimb(const FVector& ToTarget, double UpperLength, double LowerLength, const FVector& Pole, double BendSign)
    {
        TNWKLimb::FSolve Out;
        const double Longest = UpperLength + LowerLength;
        const double Shortest = FMath::Abs(UpperLength - LowerLength) + 0.5;
        const double Asked = ToTarget.Size();
        if (Asked < 0.01)
        {
            Out.Lower = FRotator(BendSign * 150.0, 0.0, 0.0).Quaternion();
            return Out;
        }
        const double Distance = FMath::Clamp(Asked, Shortest, Longest - 0.001);
        Out.ShortBy = FMath::Max(0.0, Asked - Longest);

        const double CosInner = (UpperLength * UpperLength + LowerLength * LowerLength - Distance * Distance) / (2.0 * UpperLength * LowerLength);
        const double Bend = UE_DOUBLE_PI - FMath::Acos(FMath::Clamp(CosInner, -1.0, 1.0));
        Out.Lower = FRotator(BendSign * FMath::RadiansToDegrees(Bend), 0.0, 0.0).Quaternion();

        // Turn the bent limb as one piece: its end onto the target, its hinge square to the pole.
        const FVector EndHere = FVector(0.0, 0.0, -UpperLength) + Out.Lower.RotateVector(FVector(0.0, 0.0, -LowerLength));
        const FVector UpHere = -EndHere.GetSafeNormal();
        const FVector UpThere = -ToTarget / Asked;
        const FVector Front = -BendSign * Pole;
        FVector Hinge = FVector::CrossProduct(UpThere, Front).GetSafeNormal();
        if (Hinge.IsNearlyZero())
        {
            Hinge = FVector::RightVector;
        }
        const FQuat Here = FRotationMatrix::MakeFromYZ(FVector::RightVector, UpHere).ToQuat();
        const FQuat There = FRotationMatrix::MakeFromYZ(Hinge, UpThere).ToQuat();
        Out.Upper = There * Here.Inverse();
        Out.Upper.Normalize();
        return Out;
    }
}

TNWKLimb::FSolve TNWKLimb::SolveLeg(const FVector& ToTarget, double UpperLength, double LowerLength, const FVector& Pole)
{
    return TNWKSolveLimb(ToTarget, UpperLength, LowerLength, Pole, -1.0);
}

TNWKLimb::FSolve TNWKLimb::SolveArm(const FVector& ToTarget, double UpperLength, double LowerLength, const FVector& Pole)
{
    return TNWKSolveLimb(ToTarget, UpperLength, LowerLength, Pole, 1.0);
}

double FTNWKSpring::Update(double Target, double Frequency, double Damping, double DeltaSeconds)
{
    if (DeltaSeconds <= 0.0) { return Value; }
    // Implicit step: a long frame settles instead of ringing.
    const double Friction = 1.0 + 2.0 * DeltaSeconds * Damping * Frequency;
    const double Pull = DeltaSeconds * Frequency * Frequency;
    const double Scale = 1.0 / (Friction + DeltaSeconds * Pull);
    const double Before = Value;
    Value = (Friction * Before + DeltaSeconds * Rate + DeltaSeconds * Pull * Target) * Scale;
    Rate = (Rate + Pull * (Target - Before)) * Scale;
    return Value;
}
