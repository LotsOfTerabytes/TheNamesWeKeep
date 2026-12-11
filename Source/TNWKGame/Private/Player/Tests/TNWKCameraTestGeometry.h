#pragma once

#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Player/TNWKCameraRig.h"

/**
 * Analytic geometry for camera tests: axis-aligned boxes, swept by a sphere as a segment against each box
 * grown by the radius (conservative at corners, which only makes the camera safer). No world, no physics.
 */
struct FTNWKTestGeometry
{
    TArray<FBox> Boxes;

    bool Sweep(const FVector& Start, const FVector& End, float Radius, float& OutFraction) const
    {
        bool bHit = false;
        float Best = 1.0f;
        const FVector D = End - Start;
        for (const FBox& Box : Boxes)
        {
            const FBox Grown = Box.ExpandBy(Radius);
            float TMin = 0.0f;
            float TMax = 1.0f;
            bool bMiss = false;
            for (int32 Axis = 0; Axis < 3 && !bMiss; ++Axis)
            {
                const double S = Start[Axis];
                const double Dir = D[Axis];
                const double Lo = Grown.Min[Axis];
                const double Hi = Grown.Max[Axis];
                if (FMath::Abs(Dir) < 1.0e-8)
                {
                    bMiss = S < Lo || S > Hi;
                    continue;
                }
                double T1 = (Lo - S) / Dir;
                double T2 = (Hi - S) / Dir;
                if (T1 > T2)
                {
                    Swap(T1, T2);
                }
                TMin = FMath::Max(TMin, static_cast<float>(T1));
                TMax = FMath::Min(TMax, static_cast<float>(T2));
                bMiss = TMin > TMax;
            }
            if (!bMiss && TMin < Best)
            {
                Best = TMin;
                bHit = true;
            }
        }
        if (bHit)
        {
            OutFraction = Best;
        }
        return bHit;
    }

    /** Shortest distance from a point to any box. */
    float Clearance(const FVector& Point) const
    {
        double Best = TNumericLimits<double>::Max();
        for (const FBox& Box : Boxes)
        {
            Best = FMath::Min(Best, FMath::Sqrt(Box.ComputeSquaredDistanceToPoint(Point)));
        }
        return static_cast<float>(Best);
    }
};

#endif
