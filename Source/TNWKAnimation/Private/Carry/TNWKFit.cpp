// The Names We Keep: unofficial fan concept. Original work.

#include "Carry/TNWKFit.h"

namespace
{
    struct FTNWKFitBox
    {
        FVector Centre;
        FVector Long;
        FVector Side;
        double HalfLong;
        double HalfSide;
    };

    bool TNWKFitOverlap(const FTNWKFitBox& A, const FTNWKFitBox& B)
    {
        // Two boxes in plan are apart when any of their four sides separates them.
        const FVector Apart = B.Centre - A.Centre;
        for (const FVector& Axis : { A.Long, A.Side, B.Long, B.Side })
        {
            const double Room = A.HalfLong * FMath::Abs(A.Long | Axis) + A.HalfSide * FMath::Abs(A.Side | Axis)
                + B.HalfLong * FMath::Abs(B.Long | Axis) + B.HalfSide * FMath::Abs(B.Side | Axis);
            if (FMath::Abs(Apart | Axis) >= Room)
            {
                return false;
            }
        }
        return true;
    }

    FTNWKFitBox TNWKFitMakeBox(const FVector& Centre, double YawDegrees, double HalfLong, double HalfSide)
    {
        const FRotator Facing(0.0, YawDegrees, 0.0);
        return { FVector(Centre.X, Centre.Y, 0.0), Facing.RotateVector(FVector::ForwardVector), Facing.RotateVector(FVector::RightVector), HalfLong, HalfSide };
    }
}

double FTNWKCarryShape::WidthAt(double TiltDegrees) const
{
    const double Tilt = FMath::DegreesToRadians(FMath::Abs(TiltDegrees));
    return 2.0 * (HalfSize.Y * FMath::Cos(Tilt) + HalfSize.Z * FMath::Sin(Tilt));
}

double FTNWKCarryShape::HeightAt(double TiltDegrees) const
{
    const double Tilt = FMath::DegreesToRadians(FMath::Abs(TiltDegrees));
    return 2.0 * (HalfSize.Y * FMath::Sin(Tilt) + HalfSize.Z * FMath::Cos(Tilt));
}

ETNWKFitOutcome TNWKFit::Judge(const FTNWKCarryShape& Shape, const FTNWKOpening& Opening)
{
    for (double Tilt = 0.0; Tilt <= Shape.MaxTiltDegrees; Tilt += 2.5)
    {
        if (Shape.WidthAt(Tilt) <= Opening.ClearWidth() && Shape.HeightAt(Tilt) <= Opening.Height)
        {
            return Tilt > 0.0 ? ETNWKFitOutcome::FitsWhenTurned : ETNWKFitOutcome::Fits;
        }
    }
    return ETNWKFitOutcome::DoesNotFit;
}

bool TNWKFit::Touches(const FTNWKCarryShape& Shape, const FVector& Middle, double YawDegrees, double TiltDegrees, const FTNWKOpening& Opening)
{
    const FTNWKFitBox Load = TNWKFitMakeBox(Middle, YawDegrees, Shape.HalfSize.X, Shape.WidthAt(TiltDegrees) * 0.5);
    const FTNWKFitBox People = TNWKFitMakeBox(Middle, YawDegrees, Shape.CarrierReach + 18.0, Shape.CarrierHalfWidth);
    const FVector Along = FRotator(0.0, Opening.YawDegrees, 0.0).RotateVector(FVector::RightVector);
    for (const double Side : { -1.0, 1.0 })
    {
        // The leaf hangs on the left jamb and takes its share from that side.
        const double Edge = Opening.Width * 0.5 - (Side < 0.0 ? Opening.Width - Opening.ClearWidth() : 0.0);
        const FTNWKFitBox Jamb = TNWKFitMakeBox(Opening.Centre + Along * (Side * (Edge + Opening.Wall * 0.5)), Opening.YawDegrees, Opening.Depth * 0.5, Opening.Wall * 0.5);
        if (TNWKFitOverlap(Load, Jamb) || TNWKFitOverlap(People, Jamb))
        {
            return true;
        }
    }
    return false;
}
