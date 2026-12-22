#pragma once

#include "CoreMinimal.h"
#include "TNWKWeatherTypes.generated.h"

/** The ten weather states (WORLD_STREAMING_ARCHITECTURE.md §5), in the order the Atmosphere Director keeps its own. */
UENUM(BlueprintType)
enum class ETNWKWeather : uint8
{
    Clear,
    HazyDust,
    FairCumulus,
    Overcast,
    Mist,
    Drizzle,
    Rain,
    Thunderstorm,
    LightSnow,
    HeavySnow,
    Count UMETA(Hidden)
};

inline constexpr int32 TNWKWeatherCount = static_cast<int32>(ETNWKWeather::Count);

/** Climate regions (§5). The player's region picks the table for the next change, never for the current weather. */
UENUM(BlueprintType)
enum class ETNWKWeatherRegion : uint8
{
    ValleyFloor,
    HighPass,
    CreekBottom,
    Count UMETA(Hidden)
};

/** A named wind for missions that want one. */
UENUM(BlueprintType)
enum class ETNWKWindForce : uint8
{
    /** Whatever the weather brings. */
    Forecast,
    Calm,
    Light,
    Fresh,
    Strong
};

TNWKWORLD_API const TCHAR* LexToString(ETNWKWeather Weather);
TNWKWORLD_API const TCHAR* LexToString(ETNWKWeatherRegion Region);
/** Ignores case: packaged builds lose the capitals of names. */
TNWKWORLD_API bool LexTryParseString(ETNWKWeather& OutWeather, const TCHAR* Text);

/** One state's steady values. */
struct TNWKWORLD_API FTNWKWeatherValues
{
    float CloudCover = 0.05f;
    float RainRate = 0.0f;
    float SnowRate = 0.0f;
    float WindStrength = 0.15f;
    float FogDensity = 0.008f;
    float DustAmount = 0.0f;
    /** Degrees this weather adds to the season's temperature. */
    float TemperatureOffset = 0.0f;
};

/** The weather at one moment, blended. What audio, horses, daily life and dialogue read. */
USTRUCT(BlueprintType)
struct TNWKWORLD_API FTNWKWeatherNow
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "TNWK|Weather")
    ETNWKWeather State = ETNWKWeather::Clear;

    /** The state being turned into; equal to State while the weather is settled. */
    UPROPERTY(BlueprintReadOnly, Category = "TNWK|Weather")
    ETNWKWeather Target = ETNWKWeather::Clear;

    /** 0 to 1 through the change. Clouds move first, then wind, then precipitation. */
    UPROPERTY(BlueprintReadOnly, Category = "TNWK|Weather")
    float Transition = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category = "TNWK|Weather")
    float CloudCover = 0.05f;

    /** 0 to 1. Rain and snow are separate so sleet can blend. */
    UPROPERTY(BlueprintReadOnly, Category = "TNWK|Weather")
    float RainRate = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category = "TNWK|Weather")
    float SnowRate = 0.0f;

    /** Degrees clockwise from north (+X) the wind blows toward. */
    UPROPERTY(BlueprintReadOnly, Category = "TNWK|Weather")
    float WindDirectionDeg = 90.0f;

    /** 0 calm to 1 gale, without gusts. */
    UPROPERTY(BlueprintReadOnly, Category = "TNWK|Weather")
    float WindStrength = 0.15f;

    UPROPERTY(BlueprintReadOnly, Category = "TNWK|Weather")
    float FogDensity = 0.008f;

    UPROPERTY(BlueprintReadOnly, Category = "TNWK|Weather")
    float DustAmount = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category = "TNWK|Weather")
    float TemperatureC = 15.0f;

    /** 0 dry to 1 soaked. Eaves drip above 0.3. */
    UPROPERTY(BlueprintReadOnly, Category = "TNWK|Weather")
    float Wetness = 0.0f;

    /** 0 bare to 1 deep. */
    UPROPERTY(BlueprintReadOnly, Category = "TNWK|Weather")
    float SnowAmount = 0.0f;

    bool IsChanging() const { return State != Target; }
    bool IsRaining() const { return RainRate > 0.02f; }
    bool IsSnowing() const { return SnowRate > 0.02f; }
};

/** The wind at one place and moment, gusts included. */
struct TNWKWORLD_API FTNWKWind
{
    /** Unit vector the wind blows toward. */
    FVector Direction = FVector::RightVector;
    /** 0 to 1. */
    float Strength = 0.0f;
    float SpeedMetersPerSecond = 0.0f;

    FVector GetVelocity() const { return Direction * (SpeedMetersPerSecond * 100.0); }
};

/**
 * What a save holds (US-NAR-03's `world.weather` and `world.surface`; D-WS-06). The seed alone rebuilds the length of
 * the current spell and everything after it, so a loaded game has the weather it would have had.
 */
struct TNWKWORLD_API FTNWKWeatherSave
{
    ETNWKWeather State = ETNWKWeather::Clear;
    /** Equal to State while settled. */
    ETNWKWeather Target = ETNWKWeather::Clear;
    /** While changing: how far through the change. While settled: how far through the spell. */
    double Progress = 0.0;
    int32 Seed = 0;
    double Wetness = 0.0;
    double SnowAmount = 0.0;
};
