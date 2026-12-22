#include "Weather/TNWKWeatherTypes.h"

const TCHAR* LexToString(ETNWKWeather Weather)
{
    switch (Weather)
    {
    case ETNWKWeather::Clear: return TEXT("Clear");
    case ETNWKWeather::HazyDust: return TEXT("HazyDust");
    case ETNWKWeather::FairCumulus: return TEXT("FairCumulus");
    case ETNWKWeather::Overcast: return TEXT("Overcast");
    case ETNWKWeather::Mist: return TEXT("Mist");
    case ETNWKWeather::Drizzle: return TEXT("Drizzle");
    case ETNWKWeather::Rain: return TEXT("Rain");
    case ETNWKWeather::Thunderstorm: return TEXT("Thunderstorm");
    case ETNWKWeather::LightSnow: return TEXT("LightSnow");
    case ETNWKWeather::HeavySnow: return TEXT("HeavySnow");
    default: return TEXT("Unknown");
    }
}

const TCHAR* LexToString(ETNWKWeatherRegion Region)
{
    switch (Region)
    {
    case ETNWKWeatherRegion::ValleyFloor: return TEXT("ValleyFloor");
    case ETNWKWeatherRegion::HighPass: return TEXT("HighPass");
    case ETNWKWeatherRegion::CreekBottom: return TEXT("CreekBottom");
    default: return TEXT("Unknown");
    }
}

bool LexTryParseString(ETNWKWeather& OutWeather, const TCHAR* Text)
{
    for (int32 Index = 0; Index < TNWKWeatherCount; ++Index)
    {
        const ETNWKWeather Candidate = static_cast<ETNWKWeather>(Index);
        if (FCString::Stricmp(Text, LexToString(Candidate)) == 0)
        {
            OutWeather = Candidate;
            return true;
        }
    }
    return false;
}
