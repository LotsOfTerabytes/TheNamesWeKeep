#pragma once

#include "CoreMinimal.h"

// World Partition source positions and pawn velocities are in Unreal centimeters.
struct FTNWKStreamingPrediction
{
    static constexpr double LeadSeconds = 2.0;
    static constexpr double SettlingSeconds = 0.5;

    void Advance(const FVector& Velocity, double DeltaSeconds)
    {
        if (DeltaSeconds <= 0.0 || !FMath::IsFinite(DeltaSeconds) || Velocity.ContainsNaN())
        {
            return;
        }

        // Reach 98% of a sustained new velocity in 0.5 seconds, independent of tick rate.
        const double Alpha = 1.0 - FMath::Exp(-4.0 * DeltaSeconds / SettlingSeconds);
        SmoothedVelocity = FMath::Lerp(SmoothedVelocity, Velocity, Alpha);

        const double SpeedSquared = Velocity.SizeSquared();
        bActive = bActive ? SpeedSquared >= FMath::Square(900.0) : SpeedSquared > FMath::Square(1000.0);
    }

    FVector LeadOffset() const
    {
        return SmoothedVelocity * LeadSeconds;
    }

    FVector SmoothedVelocity = FVector::ZeroVector;
    bool bActive = false;
};
