#include "Player/TNWKCameraComfortSettings.h"

void FTNWKCameraComfort::Sanitise()
{
    HorizontalFOV = FMath::Clamp(FMath::IsFinite(HorizontalFOV) ? HorizontalFOV : 80.0f, 70.0f, 100.0f);
    ShakeScale = FMath::Clamp(FMath::IsFinite(ShakeScale) ? ShakeScale : 1.0f, 0.0f, 1.0f);
    if (static_cast<uint8>(Distance) > static_cast<uint8>(ETNWKCameraDistance::Far))
    {
        Distance = ETNWKCameraDistance::Standard;
    }
    if (static_cast<uint8>(ShakeMode) > static_cast<uint8>(ETNWKCameraShakeMode::Scaled))
    {
        ShakeMode = ETNWKCameraShakeMode::Scaled;
    }
}

float FTNWKCameraComfort::GetDistanceScale() const
{
    switch (Distance)
    {
    case ETNWKCameraDistance::Near:
        return 0.85f;
    case ETNWKCameraDistance::Far:
        return 1.2f;
    default:
        return 1.0f;
    }
}

float FTNWKCameraComfort::GetEffectiveShakeScale(float RequestedScale) const
{
    if (ShakeMode == ETNWKCameraShakeMode::Off || !FMath::IsFinite(RequestedScale))
    {
        return 0.0f;
    }
    return FMath::Max(0.0f, RequestedScale) * FMath::Clamp(ShakeScale, 0.0f, 1.0f);
}

bool FTNWKCameraComfort::operator==(const FTNWKCameraComfort& Other) const
{
    return HorizontalFOV == Other.HorizontalFOV
        && Distance == Other.Distance
        && ShakeMode == Other.ShakeMode
        && ShakeScale == Other.ShakeScale
        && bHeadBob == Other.bHeadBob
        && bInvertXGamepad == Other.bInvertXGamepad
        && bInvertYGamepad == Other.bInvertYGamepad
        && bInvertXMouse == Other.bInvertXMouse
        && bInvertYMouse == Other.bInvertYMouse
        && bAutoRecentre == Other.bAutoRecentre;
}

UTNWKCameraComfortSettings* UTNWKCameraComfortSettings::Get()
{
    return GetMutableDefault<UTNWKCameraComfortSettings>();
}

void UTNWKCameraComfortSettings::SetComfort(const FTNWKCameraComfort& NewComfort, bool bPersist)
{
    FTNWKCameraComfort Clean = NewComfort;
    Clean.Sanitise();
    Comfort = Clean;
    if (bPersist)
    {
        SaveConfig();
    }
    OnComfortChanged.Broadcast(Comfort);
}
