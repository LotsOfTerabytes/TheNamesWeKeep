#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPtr.h"
#include "TNWKAtmosphereTypes.generated.h"

class UCurveFloat;

/**
 * Inputs and data shapes of the Atmosphere Director (US-REN-01, WORLD_STREAMING_ARCHITECTURE.md §4).
 * Type names carry "Atmosphere" so they never collide with the world-streaming department's own
 * season and weather types (US-WLD-05, US-WLD-06), which feed these through adapters.
 */

/** The five season profiles of §4 (`SP_Spring` ... `SP_LateSummer1910`). */
UENUM(BlueprintType)
enum class ETNWKSeasonProfileId : uint8
{
	Spring,
	Summer,
	Autumn,
	Winter,
	LateSummer1910,
	Count UMETA(Hidden)
};

inline constexpr int32 TNWKSeasonProfileCount = static_cast<int32>(ETNWKSeasonProfileId::Count);

/** The ten weather states of §5 (Weather Controller). */
UENUM(BlueprintType)
enum class ETNWKAtmosphereWeather : uint8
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

inline constexpr int32 TNWKAtmosphereWeatherCount = static_cast<int32>(ETNWKAtmosphereWeather::Count);

/** Location volume types of §4. */
UENUM(BlueprintType)
enum class ETNWKAtmosphereLocation : uint8
{
	Valley,
	MercyInterior,
	CountySeat,
	ContainedMap,
	Count UMETA(Hidden)
};

/** The six precedence slots, evaluated in this order; a later slot wins only on the fields it declares. */
UENUM(BlueprintType)
enum class ETNWKAtmosphereSlot : uint8
{
	Base,
	SeasonProfile,
	Weather,
	LocationVolume,
	MissionLock,
	LookOverride,
	Count UMETA(Hidden)
};

inline constexpr int32 TNWKAtmosphereSlotCount = static_cast<int32>(ETNWKAtmosphereSlot::Count);

/** How a mission lock holds the clock (§4 lock table). */
UENUM(BlueprintType)
enum class ETNWKAtmosphereClockMode : uint8
{
	/** The clock runs free at the default rate. */
	Free,
	/** The clock runs at the default rate inside [Start, End] and holds at End. */
	Range,
	/** The clock is held at Start. */
	Fixed,
	/** The clock plays from Start to End, on the curve if one is set, otherwise at the default rate, then holds. */
	Scripted
};

UENUM(BlueprintType)
enum class ETNWKAtmosphereCloudType : uint8
{
	None,
	Cumulus,
	Stratus,
	Cumulonimbus
};

/**
 * A story calendar date. The story's own dates come from `world-state/data/calendar.json` through
 * `ITNWKStoryDateSource`; this struct only carries them into the director.
 */
USTRUCT(BlueprintType)
struct TNWKRENDER_API FTNWKAtmosphereDate
{
	GENERATED_BODY()

	/** Defaults to the calendar's `startDate`, 1903-04-18. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Atmosphere")
	int32 Year = 1903;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Atmosphere", meta = (ClampMin = "1", ClampMax = "12"))
	int32 Month = 4;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Atmosphere", meta = (ClampMin = "1", ClampMax = "31"))
	int32 Day = 18;

	FTNWKAtmosphereDate() = default;
	FTNWKAtmosphereDate(int32 InYear, int32 InMonth, int32 InDay)
		: Year(InYear), Month(InMonth), Day(InDay)
	{
	}

	bool IsValid() const;

	/** Days since 0001-01-01 (proleptic Gregorian). Requires IsValid(). */
	int32 ToDayNumber() const;
	static FTNWKAtmosphereDate FromDayNumber(int32 DayNumber);

	/** Day of the year, 1 to 366. Requires IsValid(). */
	int32 GetDayOfYear() const;

	/** Parses YYYY-MM-DD. */
	static bool Parse(const FString& Text, FTNWKAtmosphereDate& OutDate);
	FString ToString() const;

	bool operator==(const FTNWKAtmosphereDate& Other) const
	{
		return Year == Other.Year && Month == Other.Month && Day == Other.Day;
	}
	bool operator!=(const FTNWKAtmosphereDate& Other) const { return !(*this == Other); }
	bool operator<(const FTNWKAtmosphereDate& Other) const
	{
		if (Year != Other.Year) { return Year < Other.Year; }
		if (Month != Other.Month) { return Month < Other.Month; }
		return Day < Other.Day;
	}
};

/** Weather state as the Weather Controller (US-WLD-06) hands it over; it never sets light itself. */
USTRUCT(BlueprintType)
struct TNWKRENDER_API FTNWKWeatherInput
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather")
	ETNWKAtmosphereWeather State = ETNWKAtmosphereWeather::Clear;

	/** 0 clear sky to 1 full overcast. At or above 0.98 the director zeroes direct sun. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather", meta = (ClampMin = "0", ClampMax = "1"))
	float CloudCover = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather")
	ETNWKAtmosphereCloudType CloudType = ETNWKAtmosphereCloudType::Cumulus;

	/** 0 to 1, for consumers of the effective weather (particles, audio); not a light input. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather", meta = (ClampMin = "0", ClampMax = "1"))
	float PrecipitationRate = 0.f;

	/** Direction the wind blows toward, degrees clockwise from north (+X). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather")
	float WindDirectionDeg = 90.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather", meta = (ClampMin = "0", ClampMax = "1"))
	float WindStrength = 0.2f;

	/** Exponential height fog density, engine units. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather", meta = (ClampMin = "0"))
	float FogDensity = 0.01f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather")
	float TemperatureC = 15.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather", meta = (ClampMin = "0", ClampMax = "1"))
	float DustAmount = 0.f;

	/** Strength of this state's weather LUT in the grade (US-REN-04 composes the LUT). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather", meta = (ClampMin = "0", ClampMax = "1"))
	float LUTWeight = 1.f;

	/** Starting values per state; the Weather Controller's `DA_WeatherState_*` assets replace them. */
	static FTNWKWeatherInput MakeDefault(ETNWKAtmosphereWeather State);
};

/** Saved surface accumulation (D-WS-06), owned by US-WLD-06 and handed to the director. */
USTRUCT(BlueprintType)
struct TNWKRENDER_API FTNWKSurfaceAccumulation
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather", meta = (ClampMin = "0", ClampMax = "1"))
	float Wetness = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weather", meta = (ClampMin = "0", ClampMax = "1"))
	float SnowAmount = 0.f;
};

/** The values of one season profile (§4 item 2). Colours are linear. */
USTRUCT(BlueprintType)
struct TNWKRENDER_API FTNWKSeasonValues
{
	GENERATED_BODY()

	/** Multiplier on Sky Atmosphere Mie scattering. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Season", meta = (ClampMin = "0"))
	float AerosolHaze = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Season")
	FLinearColor FoliageHue = FLinearColor(0.12f, 0.22f, 0.06f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Season")
	FLinearColor GrassColour = FLinearColor(0.16f, 0.22f, 0.07f, 1.f);

	/** Feeds the sun-bounce fill tint (US-REN-03). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Season")
	FLinearColor GroundAlbedo = FLinearColor(0.18f, 0.2f, 0.14f, 1.f);

	/** Snow line, metres above the valley datum. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Season")
	float SnowLineMeters = 3200.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Season", meta = (ClampMin = "0", ClampMax = "1"))
	float GradeLUTWeight = 1.f;

	/** `MPC_World.FoliageSeason`: 0 spring, 0.33 summer, 0.66 autumn, 1 winter. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Season", meta = (ClampMin = "0", ClampMax = "1"))
	float FoliageSeason = 0.f;

	/** `MPC_World.AspenGold`: 0 green to 1 full gold. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Season", meta = (ClampMin = "0", ClampMax = "1"))
	float AspenGold = 0.f;

	/** Read by audio-dialogue; the director passes it through and never interprets it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Season")
	FName AmbientAudioSet;

	/** Read by ai-behaviour for NPC wardrobe; passed through. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Season")
	FName WardrobeSet;

	/** Starting values for art review per profile, used when the `SP_*` asset is missing. */
	static FTNWKSeasonValues MakeDefault(ETNWKSeasonProfileId Season);
};

/** One row of §4's mission lock table, as data. */
USTRUCT(BlueprintType)
struct TNWKRENDER_API FTNWKMissionLockSpec
{
	GENERATED_BODY()

	/** The bible's mission ID, exactly (`P01`, `C4_04` ...). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lock")
	FName MissionId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lock|Clock")
	ETNWKAtmosphereClockMode ClockMode = ETNWKAtmosphereClockMode::Free;

	/** Game minutes since midnight. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lock|Clock", meta = (ClampMin = "0", ClampMax = "1439"))
	int32 ClockStartMinutes = 0;

	/** Game minutes since midnight; may be earlier than Start to cross midnight (C5_04, 22:00 to 02:00). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lock|Clock", meta = (ClampMin = "0", ClampMax = "1439"))
	int32 ClockEndMinutes = 0;

	/** Scripted only: game minutes after Start (Y) against real seconds since the lock (X), such as `TC_P01_Supper`. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lock|Clock")
	TSoftObjectPtr<UCurveFloat> ClockCurve;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lock|Weather")
	bool bLockWeather = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lock|Weather", meta = (EditCondition = "bLockWeather"))
	ETNWKAtmosphereWeather Weather = ETNWKAtmosphereWeather::Clear;

	/** For rows such as C3_03 "Haze, then clear": switch to ThenWeather once the clock passes ThenAtClockMinutes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lock|Weather", meta = (EditCondition = "bLockWeather", ScriptName = "HasThenWeather"))
	bool bThenWeather = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lock|Weather", meta = (EditCondition = "bThenWeather"))
	ETNWKAtmosphereWeather ThenWeather = ETNWKAtmosphereWeather::Clear;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lock|Weather", meta = (EditCondition = "bThenWeather"))
	int32 ThenAtClockMinutes = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lock|Weather")
	bool bOverrideCloudCover = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lock|Weather", meta = (EditCondition = "bOverrideCloudCover", ClampMin = "0", ClampMax = "1"))
	float CloudCover = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lock|Weather")
	bool bOverrideDustAmount = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lock|Weather", meta = (EditCondition = "bOverrideDustAmount", ClampMin = "0", ClampMax = "1"))
	float DustAmount = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lock|Weather")
	bool bOverrideFogDensity = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lock|Weather", meta = (EditCondition = "bOverrideFogDensity", ClampMin = "0"))
	float FogDensity = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lock|Weather")
	bool bOverrideWindStrength = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lock|Weather", meta = (EditCondition = "bOverrideWindStrength", ClampMin = "0", ClampMax = "1"))
	float WindStrength = 0.f;

	/** Direct sun at the ground is 0 lux in every frame (C2_02, C4_04). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lock|Light")
	bool bNoDirectSun = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lock|Season")
	bool bLockSeasonProfile = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lock|Season", meta = (EditCondition = "bLockSeasonProfile"))
	ETNWKSeasonProfileId SeasonProfile = ETNWKSeasonProfileId::Spring;

	/** The lock table's notes column, for reviewers. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lock")
	FString Notes;

	/** The weather this lock wants at the given clock time; requires bLockWeather. */
	ETNWKAtmosphereWeather GetWeatherAt(float ClockMinutes) const;
};

/**
 * A look-override request (§4 override registry). The fields are the only things an override may
 * change: clock, weather, season, fixed exposure and LUT. There is deliberately no field for blur,
 * sepia, vignette or grain. US-REN-04 adds `UTNWKLookOverride` assets that fill this request.
 */
USTRUCT(BlueprintType)
struct TNWKRENDER_API FTNWKLookOverrideRequest
{
	GENERATED_BODY()

	/** Must be a registry entry; today only `LO_Memory1891`. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Override")
	FName OverrideName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Override")
	bool bFixClock = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Override", meta = (EditCondition = "bFixClock", ClampMin = "0", ClampMax = "1439"))
	int32 FixedClockMinutes = 0;

	/** The date the fixed clock is evaluated on, so the C2_01 insert reuses P02's frames exactly. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Override", meta = (EditCondition = "bFixClock"))
	FTNWKAtmosphereDate FixedDate;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Override")
	bool bFixWeather = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Override", meta = (EditCondition = "bFixWeather"))
	ETNWKAtmosphereWeather FixedWeather = ETNWKAtmosphereWeather::Clear;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Override")
	bool bFixSeasonProfile = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Override", meta = (EditCondition = "bFixSeasonProfile"))
	ETNWKSeasonProfileId SeasonProfile = ETNWKSeasonProfileId::Winter;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Override")
	bool bFixExposure = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Override", meta = (EditCondition = "bFixExposure"))
	float FixedExposureEV100 = 0.f;

	/** Weight of the override's own LUT in the grade (US-REN-04). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Override", meta = (ClampMin = "0", ClampMax = "1"))
	float LUTWeight = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Override", meta = (ClampMin = "0"))
	float BlendInSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Override", meta = (ClampMin = "0"))
	float BlendOutSeconds = 0.f;
};

namespace TNWKAtmosphere
{
	TNWKRENDER_API const TCHAR* LexSlot(ETNWKAtmosphereSlot Slot);
	TNWKRENDER_API const TCHAR* LexSeason(ETNWKSeasonProfileId Season);
	TNWKRENDER_API const TCHAR* LexWeather(ETNWKAtmosphereWeather Weather);
	TNWKRENDER_API const TCHAR* LexLocation(ETNWKAtmosphereLocation Location);
	TNWKRENDER_API bool ParseSeason(const FString& Text, ETNWKSeasonProfileId& OutSeason);
	TNWKRENDER_API bool ParseWeather(const FString& Text, ETNWKAtmosphereWeather& OutWeather);

	/** "HH:MM" or plain game minutes. */
	TNWKRENDER_API bool ParseClock(const FString& Text, float& OutMinutes);
	TNWKRENDER_API FString FormatClock(float Minutes);

	/** Wraps game minutes into [0, 1440). */
	TNWKRENDER_API double WrapMinutes(double Minutes);
}
