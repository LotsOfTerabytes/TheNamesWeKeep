#include "Weather/TNWKClimate.h"

#include "Atmosphere/TNWKAtmosphereTypes.h"
#include "WorldState/TNWKWorldStateLog.h"

static_assert(TNWKWeatherCount == TNWKAtmosphereWeatherCount
    && static_cast<int32>(ETNWKWeather::Overcast) == static_cast<int32>(ETNWKAtmosphereWeather::Overcast)
    && static_cast<int32>(ETNWKWeather::Rain) == static_cast<int32>(ETNWKAtmosphereWeather::Rain)
    && static_cast<int32>(ETNWKWeather::HeavySnow) == static_cast<int32>(ETNWKAtmosphereWeather::HeavySnow),
    "ETNWKWeather and the Atmosphere Director's states must stay in the same order.");

namespace TNWKClimateData
{
    constexpr int32 SeasonCount = 4;
    constexpr int32 RegionCount = static_cast<int32>(ETNWKWeatherRegion::Count);

    //                                       Clear  Haze  Fair  Overc Mist  Drizz Rain  Thund LSnow HSnow
    constexpr float SeasonWeights[SeasonCount][TNWKWeatherCount] = {
        /* Spring */                       { 4.0f,  0.5f, 5.0f, 3.0f, 1.0f, 1.5f, 1.2f, 0.4f, 0.0f, 0.0f },
        /* Summer */                       { 6.0f,  2.5f, 4.0f, 1.0f, 0.2f, 0.3f, 0.5f, 1.0f, 0.0f, 0.0f },
        /* Autumn */                       { 5.0f,  1.0f, 3.0f, 3.0f, 1.5f, 1.2f, 1.0f, 0.3f, 0.0f, 0.0f },
        /* Winter: snow only once the story's first snow has come (C5_02). */
                                           { 4.0f,  0.0f, 1.5f, 4.0f, 0.6f, 0.3f, 0.0f, 0.0f, 3.0f, 1.2f } };

    constexpr float RegionScale[RegionCount][TNWKWeatherCount] = {
        /* Valley floor */                 { 1.0f,  1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f },
        /* High pass */                    { 0.8f,  0.5f, 1.0f, 1.3f, 0.5f, 1.0f, 1.2f, 1.5f, 1.4f, 2.0f },
        /* Creek bottom */                 { 1.0f,  0.3f, 1.0f, 1.0f, 3.0f, 1.3f, 1.0f, 0.8f, 1.0f, 0.8f } };

    constexpr float SpellMinutes[TNWKWeatherCount][2] = {
        { 180.0f, 600.0f }, { 120.0f, 360.0f }, { 120.0f, 420.0f }, { 120.0f, 420.0f }, { 60.0f, 180.0f },
        { 45.0f, 150.0f }, { 60.0f, 240.0f }, { 30.0f, 90.0f }, { 90.0f, 300.0f }, { 60.0f, 180.0f } };

    /** 1910 has no climate of its own: summer's (US-WLD-06). */
    int32 SeasonRow(ETNWKWorldSeason Season)
    {
        switch (Season)
        {
        case ETNWKWorldSeason::Spring: return 0;
        case ETNWKWorldSeason::Autumn: return 2;
        case ETNWKWorldSeason::Winter: return 3;
        default: return 1;
        }
    }

    struct FTables
    {
        FTNWKClimateTable Tables[SeasonCount][RegionCount];
        FTNWKWeatherValues Values[TNWKWeatherCount];

        FTables()
        {
            for (int32 SeasonIndex = 0; SeasonIndex < SeasonCount; ++SeasonIndex)
            {
                for (int32 RegionIndex = 0; RegionIndex < RegionCount; ++RegionIndex)
                {
                    FTNWKClimateTable& Table = Tables[SeasonIndex][RegionIndex];
                    for (int32 State = 0; State < TNWKWeatherCount; ++State)
                    {
                        Table.Weights[State] = SeasonWeights[SeasonIndex][State] * RegionScale[RegionIndex][State];
                        Table.MinMinutes[State] = SpellMinutes[State][0];
                        Table.MaxMinutes[State] = SpellMinutes[State][1];
                    }
                }
            }
            const float Usual = FTNWKWeatherInput::MakeDefault(ETNWKAtmosphereWeather::Clear).TemperatureC;
            for (int32 State = 0; State < TNWKWeatherCount; ++State)
            {
                const FTNWKWeatherInput Input = FTNWKWeatherInput::MakeDefault(static_cast<ETNWKAtmosphereWeather>(State));
                const bool bSnow = State == static_cast<int32>(ETNWKWeather::LightSnow) || State == static_cast<int32>(ETNWKWeather::HeavySnow);
                FTNWKWeatherValues& Value = Values[State];
                Value.CloudCover = Input.CloudCover;
                Value.RainRate = bSnow ? 0.0f : Input.PrecipitationRate;
                Value.SnowRate = bSnow ? Input.PrecipitationRate : 0.0f;
                Value.WindStrength = Input.WindStrength;
                Value.FogDensity = Input.FogDensity;
                Value.DustAmount = Input.DustAmount;
                // Snow brings its own cold, clamped where it is used; the others shift the season a little.
                Value.TemperatureOffset = bSnow ? 0.0f : (Input.TemperatureC - Usual) * 0.5f;
            }
        }
    };

    const FTables& Get()
    {
        static const FTables Tables;
        return Tables;
    }
}

const FTNWKClimateTable& TNWKClimate::GetTable(ETNWKWorldSeason Season, ETNWKWeatherRegion Region)
{
    const int32 RegionIndex = FMath::Clamp(static_cast<int32>(Region), 0, TNWKClimateData::RegionCount - 1);
    return TNWKClimateData::Get().Tables[TNWKClimateData::SeasonRow(Season)][RegionIndex];
}

const FTNWKWeatherValues& TNWKClimate::GetValues(ETNWKWeather Weather)
{
    return TNWKClimateData::Get().Values[FMath::Clamp(static_cast<int32>(Weather), 0, TNWKWeatherCount - 1)];
}

FTNWKWeatherMask TNWKClimate::GetStatesForTag(FName Tag)
{
    // US-WLD-06's proposed reading of calendar.json's tags.
    static const TMap<FName, FTNWKWeatherMask> Tags = {
        { TEXT("clear"), static_cast<FTNWKWeatherMask>(Bit(ETNWKWeather::Clear) | Bit(ETNWKWeather::FairCumulus)) },
        { TEXT("overcast"), Bit(ETNWKWeather::Overcast) },
        { TEXT("humid"), Bit(ETNWKWeather::FairCumulus) },
        { TEXT("dust"), Bit(ETNWKWeather::HazyDust) },
        { TEXT("heat_haze"), Bit(ETNWKWeather::HazyDust) },
        { TEXT("dry_wind"), Bit(ETNWKWeather::HazyDust) },
        { TEXT("storm"), Bit(ETNWKWeather::Thunderstorm) },
        { TEXT("rain"), static_cast<FTNWKWeatherMask>(Bit(ETNWKWeather::Drizzle) | Bit(ETNWKWeather::Rain)) },
        { TEXT("snow"), static_cast<FTNWKWeatherMask>(Bit(ETNWKWeather::LightSnow) | Bit(ETNWKWeather::HeavySnow)) },
        { TEXT("clear_cold"), Bit(ETNWKWeather::Clear) },
        { TEXT("winter_clear"), Bit(ETNWKWeather::Clear) },
        { TEXT("summer_still"), Bit(ETNWKWeather::Clear) },
        { TEXT("thaw"), static_cast<FTNWKWeatherMask>(Bit(ETNWKWeather::Overcast) | Bit(ETNWKWeather::Drizzle)) } };
    const FTNWKWeatherMask* Found = Tags.Find(Tag);
    return Found ? *Found : static_cast<FTNWKWeatherMask>(0);
}

FTNWKWeatherMask TNWKClimate::GetAllowedStates(const FTNWKStoryChapter* Chapter)
{
    if (!Chapter)
    {
        return AllStates;
    }
    FTNWKWeatherMask Mask = 0;
    for (const FName& Tag : Chapter->Weather)
    {
        const FTNWKWeatherMask States = GetStatesForTag(Tag);
        if (States == 0)
        {
            UE_LOG(LogTNWKWorldState, Warning, TEXT("calendar.json: chapter %s allows weather '%s', which maps to no state."),
                *Chapter->Id.ToString(), *Tag.ToString());
        }
        Mask = static_cast<FTNWKWeatherMask>(Mask | States);
    }
    return Mask != 0 ? Mask : AllStates;
}

float TNWKClimate::GetTemperature(ETNWKWorldSeason Season, ETNWKWeatherRegion Region, float ClockMinutes)
{
    float Mean = 23.0f;
    switch (Season)
    {
    case ETNWKWorldSeason::Spring: Mean = 12.0f; break;
    case ETNWKWorldSeason::Autumn: Mean = 9.0f; break;
    case ETNWKWorldSeason::Winter: Mean = -4.0f; break;
    case ETNWKWorldSeason::LateSummer1910: Mean = 21.0f; break;
    default: break;
    }
    const float Higher = Region == ETNWKWeatherRegion::HighPass ? -6.0f : Region == ETNWKWeatherRegion::CreekBottom ? -1.5f : 0.0f;
    // Warmest at three in the afternoon, coldest twelve hours later.
    const float Daily = FMath::Cos((ClockMinutes - 900.0f) / 1440.0f * UE_TWO_PI);
    return Mean + Higher + 6.0f * Daily;
}
