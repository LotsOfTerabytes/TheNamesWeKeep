#pragma once

#include "CoreMinimal.h"
#include "Seasons/TNWKStoryCalendar.h"
#include "Weather/TNWKWeatherTypes.h"

/** A set of weather states, one bit each. */
using FTNWKWeatherMask = uint16;

/** One climate table: how likely each state is, and how long it lasts. */
struct TNWKWORLD_API FTNWKClimateTable
{
    /** Relative chance of turning into each state; 0 never happens in this season and region. */
    float Weights[TNWKWeatherCount] = {};
    /** Game minutes. */
    float MinMinutes[TNWKWeatherCount] = {};
    float MaxMinutes[TNWKWeatherCount] = {};
};

/** The climate as code defaults: twelve tables (1910 uses summer), and the calendar's tags as states (§5). */
namespace TNWKClimate
{
    constexpr FTNWKWeatherMask Bit(ETNWKWeather Weather) { return static_cast<FTNWKWeatherMask>(1u << static_cast<uint32>(Weather)); }
    constexpr FTNWKWeatherMask AllStates = static_cast<FTNWKWeatherMask>((1u << TNWKWeatherCount) - 1u);

    TNWKWORLD_API const FTNWKClimateTable& GetTable(ETNWKWorldSeason Season, ETNWKWeatherRegion Region);

    /** One calendar tag (`heat_haze`) as states; 0 for an unknown tag. */
    TNWKWORLD_API FTNWKWeatherMask GetStatesForTag(FName Tag);

    /** Every state a chapter allows; all of them without a chapter. */
    TNWKWORLD_API FTNWKWeatherMask GetAllowedStates(const FTNWKStoryChapter* Chapter);

    /** The usual temperature, in degrees Celsius, before the weather's own offset. */
    TNWKWORLD_API float GetTemperature(ETNWKWorldSeason Season, ETNWKWeatherRegion Region, float ClockMinutes);

    /** The steady values of a state. Cloud, fog, wind and dust are the Atmosphere Director's own defaults. */
    TNWKWORLD_API const FTNWKWeatherValues& GetValues(ETNWKWeather Weather);
}
