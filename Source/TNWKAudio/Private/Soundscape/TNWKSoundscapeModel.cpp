// The Names We Keep: unofficial fan concept.
#include "Soundscape/TNWKSoundscapeModel.h"

namespace TNWKSoundscapeModel
{
    // Half an hour of story is a minute of play: nobody hears an hour change, only that it has.
    constexpr float RampHours = 0.5f;

    float Smooth(float X)
    {
        X = FMath::Clamp(X, 0.f, 1.f);
        return X * X * (3.f - 2.f * X);
    }

    /** 1 between two hours, which may pass midnight, with a ramp inside each end. */
    float Between(float Hour, float From, float To)
    {
        const float Length = To > From ? To - From : To - From + 24.f;
        const float Into = FMath::Fmod(Hour - From + 48.f, 24.f);
        return Into >= Length ? 0.f : Smooth(Into / RampHours) * Smooth((Length - Into) / RampHours);
    }

    struct FSeasonRow
    {
        float Dawn;
        float Dusk;
        float Songbirds;
        float Insects;
        float Crickets;
    };

    const FSeasonRow& Row(ETNWKSoundSeason Season)
    {
        static constexpr FSeasonRow Rows[] =
        {
            { 6.0f, 19.0f, 1.0f, 0.15f, 0.45f }, // Spring
            { 5.0f, 20.5f, 0.7f, 1.0f, 1.0f },   // Summer
            { 6.5f, 18.0f, 0.3f, 0.25f, 0.55f }, // Autumn
            { 7.5f, 17.0f, 0.0f, 0.0f, 0.0f }    // Winter
        };
        return Rows[FMath::Clamp(static_cast<int32>(Season), 0, 3)];
    }

    FTNWKSoundscapeMix Resolve(const FTNWKSoundscapeContext& Context)
    {
        using ELayer = ETNWKSoundLayer;
        FTNWKSoundscapeMix Out;
        const FSeasonRow& Year = Row(Context.Season);
        const float Rain = FMath::Clamp(Context.Rain, 0.f, 1.f);
        const float Snow = FMath::Clamp(Context.Snow, 0.f, 1.f);
        const float Wind = FMath::Clamp(Context.Wind, 0.f, 1.f);
        const bool bInside = Context.Place == ETNWKSoundPlace::Interior;
        const bool bMemory = Context.Place == ETNWKSoundPlace::Memory1891;
        const bool bTown = Context.Place == ETNWKSoundPlace::Town;

        // Buildings and the rise behind them keep the worst of it off the yard.
        const float Open = Context.Place == ETNWKSoundPlace::Valley ? 1.f : 0.75f;
        Out[ELayer::Wind] = Open * (0.12f + 0.88f * Wind) * (1.f - 0.35f * Snow);
        Out[ELayer::Rain] = bInside ? 0.f : Rain;
        Out[ELayer::RainRoof] = bInside ? Rain : 0.f;
        Out.Muffle = bInside ? 1.f : 0.f;

        // Water carries about 60 m, and freezes quieter.
        float Water = Context.Place == ETNWKSoundPlace::Creek ? 1.f : 0.f;
        if (Context.WaterDistanceCm >= 0.f) { Water = Smooth(1.f - Context.WaterDistanceCm / 6000.f); }
        Out[ELayer::Creek] = Water * (Context.Season == ETNWKSoundSeason::Winter ? 0.45f : 1.f);

        // Nothing small sings in the rain, the snow or a gale.
        const float Fair = Smooth(1.f - 6.f * Rain) * Smooth(1.f - 6.f * Snow) * Smooth(1.6f - 1.6f * Wind);
        const float Night = Between(Context.Hour, Year.Dusk, Year.Dawn);
        const float Day = Between(Context.Hour, Year.Dawn - 0.5f, Year.Dusk);
        const float Heat = Between(Context.Hour, 10.f, 18.f);
        const float Early = Between(Context.Hour, Year.Dawn - 0.5f, Year.Dawn + 3.f);
        Out[ELayer::Insects] = Fair * Year.Insects * Heat;
        Out[ELayer::Crickets] = Fair * Year.Crickets * Night;

        // Black Creek is a memory of one night: weather, water and crickets, and nothing calls out over it.
        if (bMemory) { return Out; }
        const float Country = bTown ? 0.25f : 1.f;
        Out[ELayer::Songbirds] = Fair * Year.Songbirds * Country * Day * (0.4f + 0.6f * Early);
        Out[ELayer::Raven] = Smooth(1.f - 2.f * Rain) * Day * Country * (Context.Season == ETNWKSoundSeason::Winter ? 1.f : 0.5f);
        Out[ELayer::Owl] = Fair * Country * Between(Context.Hour, Year.Dusk + 1.f, Year.Dawn - 0.5f);
        Out[ELayer::Coyote] = Fair * Country * Between(Context.Hour, Year.Dusk + 1.5f, Year.Dawn - 1.f) * (Context.Place == ETNWKSoundPlace::Valley ? 1.f : 0.6f);
        return Out;
    }
}

bool FTNWKSoundscapeContext::SetWeather(FName Weather)
{
    struct FWeatherRow
    {
        const TCHAR* Name;
        float Wind;
        float Rain;
        float Snow;
    };
    static constexpr FWeatherRow Rows[] =
    {
        { TEXT("Clear"), 0.20f, 0.f, 0.f },
        { TEXT("HazyDust"), 0.45f, 0.f, 0.f },
        { TEXT("FairCumulus"), 0.30f, 0.f, 0.f },
        { TEXT("Overcast"), 0.40f, 0.f, 0.f },
        { TEXT("Mist"), 0.05f, 0.f, 0.f },
        { TEXT("Drizzle"), 0.25f, 0.25f, 0.f },
        { TEXT("Rain"), 0.45f, 0.65f, 0.f },
        { TEXT("Thunderstorm"), 0.85f, 1.f, 0.f },
        { TEXT("LightSnow"), 0.20f, 0.f, 0.4f },
        { TEXT("HeavySnow"), 0.65f, 0.f, 1.f }
    };
    for (const FWeatherRow& Each : Rows)
    {
        if (Weather == FName(Each.Name))
        {
            Wind = Each.Wind;
            Rain = Each.Rain;
            Snow = Each.Snow;
            return true;
        }
    }
    return false;
}
