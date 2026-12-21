#include "TNWKFramePacingPolicy.h"

namespace
{
    bool MatchesNominalRefresh(FTNWKDisplayRefreshRate RefreshRate, uint32 NominalHz)
    {
        // A 0.1% band includes NTSC modes and the reference panel's pixel-clock rational.
        // At 30 fps this allows about 0.033 ms of cadence drift from the nominal interval.
        const uint64 ScaledRefresh = uint64(RefreshRate.Numerator) * 1000;
        const uint64 Nominal = uint64(NominalHz) * RefreshRate.Denominator;
        return RefreshRate.Denominator != 0 &&
            ScaledRefresh >= Nominal * 999 && ScaledRefresh <= Nominal * 1001;
    }

    int32 GetNominalRefresh(FTNWKDisplayRefreshRate RefreshRate)
    {
        if (MatchesNominalRefresh(RefreshRate, 60))
        {
            return 60;
        }
        if (MatchesNominalRefresh(RefreshRate, 120))
        {
            return 120;
        }
        return 0;
    }
}

FTNWKFramePacingDecision FTNWKFramePacingPolicy::Choose(FTNWKDisplayRefreshRate RefreshRate, int32 TargetFramesPerSecond)
{
    FTNWKFramePacingDecision Decision;
    if (TargetFramesPerSecond <= 0)
    {
        return Decision;
    }

    Decision.TargetFramesPerSecond = TargetFramesPerSecond;
    Decision.FrameIntervalSeconds = 1.0 / TargetFramesPerSecond;
    const int32 NominalRefresh = GetNominalRefresh(RefreshRate);
    const int32 Interval = NominalRefresh / TargetFramesPerSecond;
    if (Interval >= 1 && Interval <= 4 && NominalRefresh % TargetFramesPerSecond == 0)
    {
        Decision.Method = ETNWKFramePacingMethod::DisplaySync;
        Decision.PresentInterval = Interval;
    }
    return Decision;
}
