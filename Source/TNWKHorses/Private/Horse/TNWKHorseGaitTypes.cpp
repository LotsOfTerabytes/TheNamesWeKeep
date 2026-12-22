#include "Horse/TNWKHorseGaitTypes.h"

FTNWKRiderPostureTarget FTNWKRiderPostureTarget::Sanitised() const
{
    FTNWKRiderPostureTarget Result = *this;
    Result.PelvisOffsetCm = PelvisOffsetCm.GetClampedToMaxSize(MaxPelvisOffsetCm);
    Result.LeanIntoTurnScale = FMath::Clamp(LeanIntoTurnScale, 0.0f, 1.0f);
    Result.SlopeCompensation = FMath::Clamp(SlopeCompensation, 0.0f, 1.0f);
    Result.HandsForwardCm = FMath::Max(0.0f, HandsForwardCm);
    return Result;
}

FTNWKGaitSettings FTNWKGaitSettings::MakeDefault(ETNWKHorseGait InGait)
{
    // Proposed starting values (US-HOR-01 technical approach): walk 1.7, trot 3.5, canter 6.0,
    // gallop 13 m/s, tuned later so a no-stop canter from Mercy to Riggs Station takes
    // 8 minutes (MAP_DESIGN.html ride-time targets). Every value is data. Turn rates and
    // accelerations are set so the horse answers its rider at once (first playtest, 21 December 2026).
    FTNWKGaitSettings S;
    S.Gait = InGait;
    FTNWKRiderPostureTarget& P = S.RiderPosture;
    switch (InGait)
    {
    case ETNWKHorseGait::Stand:
        S.SpeedMetresPerSecond = 0.0f; S.AccelerationMetresPerSecondSquared = 1.5f; S.BrakingMetresPerSecondSquared = 4.0f;
        S.TurnRateDegreesPerSecond = 200.0f; S.PaceThreshold = 0.0f; S.MinDwellSeconds = 0.2f; S.StaminaRatePerSecond = 0.03f;
        P.TorsoPitchDegrees = 0.0f; P.LeanIntoTurnScale = 0.2f; P.HandsForwardCm = 0.0f;
        break;
    case ETNWKHorseGait::Walk:
        S.SpeedMetresPerSecond = 1.7f; S.AccelerationMetresPerSecondSquared = 3.0f; S.BrakingMetresPerSecondSquared = 3.0f;
        S.TurnRateDegreesPerSecond = 160.0f; S.PaceThreshold = 0.05f; S.MinDwellSeconds = 0.4f; S.StaminaRatePerSecond = 0.02f;
        P.TorsoPitchDegrees = 3.0f; P.LeanIntoTurnScale = 0.3f; P.HandsForwardCm = 2.0f;
        break;
    case ETNWKHorseGait::Trot:
        S.SpeedMetresPerSecond = 3.5f; S.AccelerationMetresPerSecondSquared = 4.0f; S.BrakingMetresPerSecondSquared = 4.0f;
        S.TurnRateDegreesPerSecond = 130.0f; S.PaceThreshold = 0.35f; S.MinDwellSeconds = 0.5f; S.StaminaRatePerSecond = 0.005f;
        // A sitting trot: the pelvis stays in the saddle (criterion 3), so no posting rise.
        P.TorsoPitchDegrees = 6.0f; P.LeanIntoTurnScale = 0.5f; P.HandsForwardCm = 5.0f;
        break;
    case ETNWKHorseGait::Canter:
        S.SpeedMetresPerSecond = 6.0f; S.AccelerationMetresPerSecondSquared = 4.5f; S.BrakingMetresPerSecondSquared = 5.0f;
        S.TurnRateDegreesPerSecond = 105.0f; S.PaceThreshold = 0.65f; S.MinDwellSeconds = 0.6f; S.StaminaRatePerSecond = -0.002f;
        P.TorsoPitchDegrees = 10.0f; P.LeanIntoTurnScale = 0.7f; P.HandsForwardCm = 8.0f;
        break;
    case ETNWKHorseGait::Gallop:
        S.SpeedMetresPerSecond = 13.0f; S.AccelerationMetresPerSecondSquared = 5.0f; S.BrakingMetresPerSecondSquared = 6.0f;
        S.TurnRateDegreesPerSecond = 80.0f; S.PaceThreshold = 0.9f; S.MinDwellSeconds = 0.8f; S.StaminaRatePerSecond = -0.008f;
        P.PelvisOffsetCm = FVector(0.0f, 0.0f, 1.0f); P.TorsoPitchDegrees = 18.0f; P.LeanIntoTurnScale = 0.85f; P.HandsForwardCm = 14.0f;
        break;
    case ETNWKHorseGait::Stop:
        S.SpeedMetresPerSecond = 0.0f; S.AccelerationMetresPerSecondSquared = 1.0f; S.BrakingMetresPerSecondSquared = 7.0f;
        S.TurnRateDegreesPerSecond = 100.0f; S.PaceThreshold = 0.0f; S.MinDwellSeconds = 0.0f; S.StaminaRatePerSecond = 0.01f;
        P.TorsoPitchDegrees = -8.0f; P.LeanIntoTurnScale = 0.2f; P.HandsForwardCm = 0.0f; P.SlopeCompensation = 0.8f;
        break;
    case ETNWKHorseGait::Back:
        S.SpeedMetresPerSecond = 0.8f; S.AccelerationMetresPerSecondSquared = 1.5f; S.BrakingMetresPerSecondSquared = 3.0f;
        S.TurnRateDegreesPerSecond = 60.0f; S.PaceThreshold = 0.0f; S.MinDwellSeconds = 0.5f; S.StaminaRatePerSecond = 0.01f;
        P.TorsoPitchDegrees = -4.0f; P.LeanIntoTurnScale = 0.1f; P.HandsForwardCm = 0.0f;
        break;
    case ETNWKHorseGait::Rear:
        S.SpeedMetresPerSecond = 0.0f; S.AccelerationMetresPerSecondSquared = 1.0f; S.BrakingMetresPerSecondSquared = 8.0f;
        S.TurnRateDegreesPerSecond = 0.0f; S.PaceThreshold = 0.0f; S.MinDwellSeconds = 0.0f; S.StaminaRatePerSecond = -0.01f;
        // The rider folds forward onto the neck; the seat holds, the torso does the work.
        P.TorsoPitchDegrees = 25.0f; P.LeanIntoTurnScale = 0.0f; P.HandsForwardCm = 15.0f; P.SlopeCompensation = 0.0f;
        break;
    }
    return S;
}

FTNWKGaitSettings FTNWKHorseGaitTable::Get(ETNWKHorseGait Gait) const
{
    for (const FTNWKGaitSettings& Settings : Gaits)
    {
        if (Settings.Gait == Gait)
        {
            FTNWKGaitSettings Result = Settings;
            Result.RiderPosture = Settings.RiderPosture.Sanitised();
            return Result;
        }
    }
    return FTNWKGaitSettings::MakeDefault(Gait);
}

FTNWKHorseGaitTable FTNWKHorseGaitTable::MakeDefault()
{
    FTNWKHorseGaitTable Table;
    const ETNWKHorseGait All[] = {
        ETNWKHorseGait::Stand, ETNWKHorseGait::Walk, ETNWKHorseGait::Trot, ETNWKHorseGait::Canter,
        ETNWKHorseGait::Gallop, ETNWKHorseGait::Stop, ETNWKHorseGait::Back, ETNWKHorseGait::Rear };
    for (ETNWKHorseGait Gait : All)
    {
        Table.Gaits.Add(FTNWKGaitSettings::MakeDefault(Gait));
    }
    return Table;
}
