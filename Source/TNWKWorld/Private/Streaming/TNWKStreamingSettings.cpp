#include "Streaming/TNWKStreamingSettings.h"
#include "TNWKPlatformTypes.h"

float UTNWKStreamingSettings::DefaultRangeScale(ETNWKPreset Preset)
{
    switch (Preset)
    {
    case ETNWKPreset::Lowest:
        return 0.5f;
    case ETNWKPreset::High:
        return 1.f;
    default:
        return 0.75f;
    }
}

float UTNWKStreamingSettings::GetRangeScale(ETNWKPreset Preset) const
{
    float Scale = LaptopRangeScale;
    if (Preset == ETNWKPreset::Lowest)
    {
        Scale = LowestRangeScale;
    }
    else if (Preset == ETNWKPreset::High)
    {
        Scale = HighRangeScale;
    }
    return FMath::IsFinite(Scale) && Scale > 0.f && Scale <= 1.f ? Scale : DefaultRangeScale(Preset);
}
