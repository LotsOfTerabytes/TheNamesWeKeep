#include "Behaviour/TNWKHorseTemper.h"

float FTNWKHorseTemper::WhistleRangeMetres(float Bond)
{
    // Proposed: 80 m for a horse that hardly knows you, 300 m for one that does. Trust is slow to show at first.
    return 80.0f + 220.0f * FMath::Pow(FMath::Clamp(Bond, 0.0f, 1.0f), 1.5f);
}

float FTNWKHorseTemper::ResponseSeconds(float Bond)
{
    return FMath::Lerp(0.6f, 0.25f, FMath::Clamp(Bond, 0.0f, 1.0f));
}

float FTNWKHorseTemper::NerveAgainst(float Bond, bool bRidden, float Spirit)
{
    const float Nerve = FMath::Lerp(0.33f, 0.76f, FMath::Clamp(Bond, 0.0f, 1.0f)) + 0.12f * FMath::Clamp(Spirit, -1.0f, 1.0f);
    return Nerve * (bRidden ? 1.2f : 1.0f);
}

float FTNWKHorseTemper::SettlingPerSecond(float Bond, bool bBeingCalmed)
{
    return FMath::Lerp(0.10f, 0.25f, FMath::Clamp(Bond, 0.0f, 1.0f)) * (bBeingCalmed ? 3.0f : 1.0f);
}

float FTNWKHorseTemper::BondGain(ETNWKHorseCare Care, float Bond, float SecondsSinceSameCare)
{
    float Gain = 0.0f;
    float RestSeconds = 1.0f;
    switch (Care)
    {
    case ETNWKHorseCare::Groom: Gain = 0.05f; RestSeconds = 600.0f; break;
    case ETNWKHorseCare::Feed:  Gain = 0.04f; RestSeconds = 600.0f; break;
    case ETNWKHorseCare::Calm:  Gain = 0.02f; RestSeconds = 60.0f; break;
    case ETNWKHorseCare::Ride:  Gain = 0.006f; break;
    }
    const float Fresh = FMath::Lerp(0.05f, 1.0f, FMath::Clamp(SecondsSinceSameCare / RestSeconds, 0.0f, 1.0f));
    return Gain * Fresh * (1.0f - 0.6f * FMath::Clamp(Bond, 0.0f, 1.0f));
}

float FTNWKHorseTemper::Reaching(float Strength, float DistanceMetres, float RangeMetres)
{
    return RangeMetres > 0.0f
        ? FMath::Clamp(Strength, 0.0f, 1.0f) * FMath::Clamp(1.0f - DistanceMetres / RangeMetres, 0.0f, 1.0f)
        : 0.0f;
}

float FTNWKHorseTemper::FireStandoffMetres(float Strength, bool bLed)
{
    return (bLed ? 12.0f : 30.0f) * FMath::Clamp(Strength, 0.0f, 1.0f);
}

ETNWKHorseMood FTNWKHorseFright::Startle(float Reaching, float Nerve)
{
    if (Reaching <= 0.0f)
    {
        return ETNWKHorseMood::Settled;
    }
    // A single bang counts for itself; several close together build.
    Level = FMath::Min(1.5f, FMath::Max(Level + 0.25f * Reaching, Reaching));
    const float Ratio = Level / FMath::Max(Nerve, 0.05f);
    if (Ratio < 0.4f)
    {
        return ETNWKHorseMood::Settled;
    }
    if (Ratio < 1.0f || SinceReaction < 2.0f)
    {
        return ETNWKHorseMood::Alert;
    }
    SinceReaction = 0.0f;
    return Ratio < 1.45f ? ETNWKHorseMood::Shying : Ratio < 1.85f ? ETNWKHorseMood::Bolting : ETNWKHorseMood::Rearing;
}

void FTNWKHorseFright::Settle(float DeltaSeconds, float PerSecond)
{
    Level = FMath::Max(0.0f, Level - PerSecond * DeltaSeconds);
    SinceReaction = FMath::Min(SinceReaction + DeltaSeconds, 100.0f);
}

bool FTNWKThrowSafety::IsSafe(const FTNWKThrowLanding& Landing)
{
    return !Landing.bBlocked && !Landing.bInFire
        && FMath::Abs(Landing.DropMetres) <= MaxDropMetres
        && Landing.WaterDepthMetres <= MaxWaterMetres
        && Landing.SecondsToTrain >= MinTrainSeconds;
}
