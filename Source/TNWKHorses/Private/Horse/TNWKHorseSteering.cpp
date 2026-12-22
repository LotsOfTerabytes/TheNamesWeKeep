#include "Horse/TNWKHorseSteering.h"

namespace TNWKHorseSteeringTuning
{
    /** Slowest speed held through the sharpest turn: a stepping turn, almost on the spot. */
    static constexpr float SharpTurnFloorMetresPerSecond = 0.7f;
    static constexpr float SharpTurnSpeedShare = 0.25f;
    static constexpr float HindFeetBehindCm = 58.0f;
    static constexpr float RearPitchDegrees = 34.0f;
    static constexpr float GravityMetresPerSecondSquared = 9.81f;
}

float FTNWKHorseSteering::HeadingError(float FromYaw, float ToYaw)
{
    return static_cast<float>(FRotator::NormalizeAxis(static_cast<double>(ToYaw) - static_cast<double>(FromYaw)));
}

float FTNWKHorseSteering::PeakYawRate(const FTNWKHorseGaitTable& Table, float SpeedMetresPerSecond)
{
    const float Speed = FMath::Abs(SpeedMetresPerSecond);
    const ETNWKHorseGait Forward[] = { ETNWKHorseGait::Walk, ETNWKHorseGait::Trot, ETNWKHorseGait::Canter, ETNWKHorseGait::Gallop };
    float LowSpeed = 0.0f;
    float LowRate = Table.Get(ETNWKHorseGait::Stand).TurnRateDegreesPerSecond;
    for (ETNWKHorseGait Gait : Forward)
    {
        const FTNWKGaitSettings Settings = Table.Get(Gait);
        if (Speed <= Settings.SpeedMetresPerSecond)
        {
            const float Span = FMath::Max(Settings.SpeedMetresPerSecond - LowSpeed, UE_KINDA_SMALL_NUMBER);
            return FMath::Lerp(LowRate, Settings.TurnRateDegreesPerSecond, FMath::Clamp((Speed - LowSpeed) / Span, 0.0f, 1.0f));
        }
        LowSpeed = Settings.SpeedMetresPerSecond;
        LowRate = Settings.TurnRateDegreesPerSecond;
    }
    return LowRate;
}

float FTNWKHorseSteering::AdvanceTowardHeading(float CurrentRate, float HeadingErrorDegrees, float PeakRate, float EaseSeconds, float DeltaSeconds)
{
    if (DeltaSeconds <= 0.0f || PeakRate <= 0.0f)
    {
        return 0.0f;
    }
    const float Error = FMath::Abs(HeadingErrorDegrees);
    const float Acceleration = PeakRate / FMath::Max(EaseSeconds, 0.01f);
    // The fastest rate that can still ease out in the angle left, so the turn settles instead of swinging past.
    const float Settling = FMath::Min(FMath::Sqrt(Acceleration * Error), Error * 8.0f);
    const float Wanted = FMath::Sign(HeadingErrorDegrees) * FMath::Min(PeakRate, Settling);
    float Rate = FMath::FInterpConstantTo(CurrentRate, Wanted, DeltaSeconds, Acceleration);
    if (Rate * HeadingErrorDegrees > 0.0f)
    {
        Rate = FMath::Sign(Rate) * FMath::Min(FMath::Abs(Rate), Error / DeltaSeconds);
    }
    return Rate;
}

float FTNWKHorseSteering::AdvanceTowardRate(float CurrentRate, float WantedRate, float PeakRate, float EaseSeconds, float DeltaSeconds)
{
    const float Peak = FMath::Max(PeakRate, FMath::Max(FMath::Abs(WantedRate), 1.0f));
    return FMath::FInterpConstantTo(CurrentRate, WantedRate, DeltaSeconds, Peak / FMath::Max(EaseSeconds, 0.01f));
}

float FTNWKHorseSteering::TurnSpeedCap(float AskedSpeedMetresPerSecond, float HeadingErrorDegrees)
{
    const float Asked = FMath::Max(0.0f, AskedSpeedMetresPerSecond);
    const float Sharpness = FMath::SmoothStep(FreeTurnDegrees, SharpTurnDegrees, FMath::Abs(HeadingErrorDegrees));
    const float Slowest = FMath::Min(Asked, FMath::Max(TNWKHorseSteeringTuning::SharpTurnFloorMetresPerSecond,
        Asked * TNWKHorseSteeringTuning::SharpTurnSpeedShare));
    return FMath::Lerp(Asked, Slowest, Sharpness);
}

float FTNWKHorseSteering::SlopeSpeedScale(float SlopePitchDegrees)
{
    // Up: shortens stride as the hill steepens. Down: free on a gentle grade, then careful.
    return SlopePitchDegrees >= 0.0f
        ? FMath::GetMappedRangeValueClamped(FVector2f(8.0f, 28.0f), FVector2f(1.0f, 0.55f), SlopePitchDegrees)
        : FMath::GetMappedRangeValueClamped(FVector2f(10.0f, 28.0f), FVector2f(1.0f, 0.6f), -SlopePitchDegrees);
}

float FTNWKHorseSteering::PaceCeilingForSpeed(const FTNWKHorseGaitTable& Table, float SpeedCapMetresPerSecond)
{
    // A gait stretches about a quarter above its usual speed before the horse needs the next one.
    const ETNWKHorseGait Slower[] = { ETNWKHorseGait::Walk, ETNWKHorseGait::Trot, ETNWKHorseGait::Canter };
    for (ETNWKHorseGait Gait : Slower)
    {
        const FTNWKGaitSettings Settings = Table.Get(Gait);
        if (Settings.SpeedMetresPerSecond >= SpeedCapMetresPerSecond * 0.8f)
        {
            return Settings.PaceThreshold;
        }
    }
    return 1.0f;
}

float FTNWKHorseSteering::LeanForTurn(float ForwardSpeedMetresPerSecond, float YawRateDegreesPerSecond)
{
    const float Sideways = ForwardSpeedMetresPerSecond * FMath::DegreesToRadians(YawRateDegreesPerSecond)
        / TNWKHorseSteeringTuning::GravityMetresPerSecondSquared;
    return FMath::Clamp(Sideways * 8.0f, -MaxLeanDegrees, MaxLeanDegrees);
}

FTransform FTNWKHorseSteering::BodyPose(float LeanDegrees, float PitchDegrees, float RearAlpha, float CapsuleHalfHeightCm)
{
    const FVector Ground(0.0, 0.0, -CapsuleHalfHeightCm);
    const FVector HindFeet(-TNWKHorseSteeringTuning::HindFeetBehindCm, 0.0, -CapsuleHalfHeightCm);
    const FQuat Terrain = FRotator(PitchDegrees, 0.0f, LeanDegrees).Quaternion();
    const FQuat Rear = FRotator(FMath::Clamp(RearAlpha, 0.0f, 1.0f) * TNWKHorseSteeringTuning::RearPitchDegrees, 0.0f, 0.0f).Quaternion();
    const FVector Reared = HindFeet - Rear.RotateVector(HindFeet);
    return FTransform(Terrain * Rear, Ground + Terrain.RotateVector(Reared - Ground));
}
