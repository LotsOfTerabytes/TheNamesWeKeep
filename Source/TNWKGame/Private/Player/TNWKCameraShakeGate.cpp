#include "Player/TNWKCameraShakeGate.h"

#include "Player/TNWKCameraComfortSettings.h"

void FTNWKShakeLog::Record(float GatedScale)
{
    ++Requests;
    if (GatedScale > 0.0f)
    {
        ++Played;
        TotalAmplitude += GatedScale;
        MaxAmplitude = FMath::Max(MaxAmplitude, GatedScale);
    }
}

float UTNWKCameraShakeGate::ComputeScale(const FTNWKCameraComfort& Comfort, float RequestedScale)
{
    return Comfort.GetEffectiveShakeScale(RequestedScale);
}

float UTNWKCameraShakeGate::Gate(float RequestedScale)
{
    const float Scale = ComputeScale(UTNWKCameraComfortSettings::Get()->GetComfort(), RequestedScale);
    Log.Record(Scale);
    return Scale;
}
