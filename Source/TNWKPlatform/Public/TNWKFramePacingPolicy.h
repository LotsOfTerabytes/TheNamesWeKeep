#pragma once

#include "CoreMinimal.h"

struct FTNWKDisplayRefreshRate
{
    uint32 Numerator = 0;
    uint32 Denominator = 0;
};

enum class ETNWKFramePacingMethod : uint8
{
    FrameTimeLimiter,
    DisplaySync
};

struct FTNWKFramePacingDecision
{
    ETNWKFramePacingMethod Method = ETNWKFramePacingMethod::FrameTimeLimiter;
    int32 TargetFramesPerSecond = 0;
    int32 PresentInterval = 0;
    double FrameIntervalSeconds = 0.0;
};

/** Uses the active render profile's cap, including temporary benchmark profiles. */
struct TNWKPLATFORM_API FTNWKFramePacingPolicy
{
    static FTNWKFramePacingDecision Choose(FTNWKDisplayRefreshRate RefreshRate, int32 TargetFramesPerSecond);
};
