#include "Atmosphere/TNWKAtmosphereTypes.h"

#include "Atmosphere/TNWKAtmosphereLog.h"
#include "Misc/DateTime.h"

DEFINE_LOG_CATEGORY(LogTNWKAtmosphere);

bool FTNWKAtmosphereDate::IsValid() const
{
	return FDateTime::Validate(Year, Month, Day, 0, 0, 0, 0);
}

int32 FTNWKAtmosphereDate::ToDayNumber() const
{
	check(IsValid());
	const FDateTime Date(Year, Month, Day);
	return static_cast<int32>(Date.GetTicks() / ETimespan::TicksPerDay);
}

FTNWKAtmosphereDate FTNWKAtmosphereDate::FromDayNumber(int32 DayNumber)
{
	const FDateTime Date(static_cast<int64>(FMath::Max(DayNumber, 0)) * ETimespan::TicksPerDay);
	return FTNWKAtmosphereDate(Date.GetYear(), Date.GetMonth(), Date.GetDay());
}

int32 FTNWKAtmosphereDate::GetDayOfYear() const
{
	check(IsValid());
	return FDateTime(Year, Month, Day).GetDayOfYear();
}

bool FTNWKAtmosphereDate::Parse(const FString& Text, FTNWKAtmosphereDate& OutDate)
{
	TArray<FString> Parts;
	Text.TrimStartAndEnd().ParseIntoArray(Parts, TEXT("-"));
	if (Parts.Num() != 3 || !Parts[0].IsNumeric() || !Parts[1].IsNumeric() || !Parts[2].IsNumeric())
	{
		return false;
	}
	const FTNWKAtmosphereDate Candidate(FCString::Atoi(*Parts[0]), FCString::Atoi(*Parts[1]), FCString::Atoi(*Parts[2]));
	if (!Candidate.IsValid())
	{
		return false;
	}
	OutDate = Candidate;
	return true;
}

FString FTNWKAtmosphereDate::ToString() const
{
	return FString::Printf(TEXT("%04d-%02d-%02d"), Year, Month, Day);
}

FTNWKWeatherInput FTNWKWeatherInput::MakeDefault(ETNWKAtmosphereWeather State)
{
	// Starting values for art review, one row per §5 state. US-WLD-06's DA_WeatherState_* assets replace them.
	struct FRow
	{
		float Cover;
		ETNWKAtmosphereCloudType Type;
		float Precip;
		float Wind;
		float Fog;
		float TempC;
		float Dust;
	};
	static const FRow Rows[TNWKAtmosphereWeatherCount] =
	{
		/* Clear        */ { 0.05f, ETNWKAtmosphereCloudType::Cumulus,      0.f,  0.15f, 0.008f, 18.f,  0.f },
		/* HazyDust     */ { 0.15f, ETNWKAtmosphereCloudType::Cumulus,      0.f,  0.35f, 0.02f,  24.f,  0.6f },
		/* FairCumulus  */ { 0.35f, ETNWKAtmosphereCloudType::Cumulus,      0.f,  0.25f, 0.01f,  20.f,  0.f },
		/* Overcast     */ { 0.85f, ETNWKAtmosphereCloudType::Stratus,      0.f,  0.25f, 0.015f, 14.f,  0.f },
		/* Mist         */ { 0.7f,  ETNWKAtmosphereCloudType::Stratus,      0.f,  0.05f, 0.08f,  9.f,   0.f },
		/* Drizzle      */ { 0.92f, ETNWKAtmosphereCloudType::Stratus,      0.3f, 0.3f,  0.03f,  11.f,  0.f },
		/* Rain         */ { 1.f,   ETNWKAtmosphereCloudType::Stratus,      0.7f, 0.45f, 0.04f,  12.f,  0.f },
		/* Thunderstorm */ { 1.f,   ETNWKAtmosphereCloudType::Cumulonimbus, 1.f,  0.8f,  0.035f, 16.f,  0.f },
		/* LightSnow    */ { 0.9f,  ETNWKAtmosphereCloudType::Stratus,      0.35f, 0.15f, 0.03f, -2.f,  0.f },
		/* HeavySnow    */ { 1.f,   ETNWKAtmosphereCloudType::Stratus,      0.9f, 0.5f,  0.06f,  -8.f,  0.f },
	};

	const int32 Index = FMath::Clamp(static_cast<int32>(State), 0, TNWKAtmosphereWeatherCount - 1);
	const FRow& Row = Rows[Index];
	FTNWKWeatherInput Result;
	Result.State = State;
	Result.CloudCover = Row.Cover;
	Result.CloudType = Row.Type;
	Result.PrecipitationRate = Row.Precip;
	Result.WindStrength = Row.Wind;
	Result.FogDensity = Row.Fog;
	Result.TemperatureC = Row.TempC;
	Result.DustAmount = Row.Dust;
	Result.LUTWeight = 1.f;
	return Result;
}

FTNWKSeasonValues FTNWKSeasonValues::MakeDefault(ETNWKSeasonProfileId Season)
{
	// Starting values for art review only, authored for this project (never matched to another game's
	// grade). The `SP_*` assets replace them once art direction tunes them against the colour script.
	FTNWKSeasonValues V;
	switch (Season)
	{
	case ETNWKSeasonProfileId::Spring:
		V.AerosolHaze = 0.9f;
		V.FoliageHue = FLinearColor(0.10f, 0.24f, 0.05f, 1.f);
		V.GrassColour = FLinearColor(0.13f, 0.25f, 0.06f, 1.f);
		V.GroundAlbedo = FLinearColor(0.16f, 0.19f, 0.12f, 1.f);
		V.SnowLineMeters = 2600.f;
		V.FoliageSeason = 0.f;
		V.AspenGold = 0.f;
		V.AmbientAudioSet = TEXT("Amb_Spring");
		V.WardrobeSet = TEXT("Wardrobe_Spring");
		break;
	case ETNWKSeasonProfileId::Summer:
		V.AerosolHaze = 1.25f;
		V.FoliageHue = FLinearColor(0.11f, 0.19f, 0.05f, 1.f);
		V.GrassColour = FLinearColor(0.24f, 0.22f, 0.09f, 1.f);
		V.GroundAlbedo = FLinearColor(0.24f, 0.22f, 0.15f, 1.f);
		V.SnowLineMeters = 3600.f;
		V.FoliageSeason = 0.33f;
		V.AspenGold = 0.f;
		V.AmbientAudioSet = TEXT("Amb_Summer");
		V.WardrobeSet = TEXT("Wardrobe_Summer");
		break;
	case ETNWKSeasonProfileId::Autumn:
		V.AerosolHaze = 1.0f;
		V.FoliageHue = FLinearColor(0.20f, 0.16f, 0.05f, 1.f);
		V.GrassColour = FLinearColor(0.26f, 0.21f, 0.10f, 1.f);
		V.GroundAlbedo = FLinearColor(0.22f, 0.19f, 0.13f, 1.f);
		V.SnowLineMeters = 2800.f;
		V.FoliageSeason = 0.66f;
		V.AspenGold = 1.f;
		V.AmbientAudioSet = TEXT("Amb_Autumn");
		V.WardrobeSet = TEXT("Wardrobe_Autumn");
		break;
	case ETNWKSeasonProfileId::Winter:
		V.AerosolHaze = 0.7f;
		V.FoliageHue = FLinearColor(0.08f, 0.11f, 0.07f, 1.f);
		V.GrassColour = FLinearColor(0.18f, 0.17f, 0.12f, 1.f);
		V.GroundAlbedo = FLinearColor(0.6f, 0.62f, 0.66f, 1.f);
		V.SnowLineMeters = 1500.f;
		V.FoliageSeason = 1.f;
		V.AspenGold = 0.f;
		V.AmbientAudioSet = TEXT("Amb_Winter");
		V.WardrobeSet = TEXT("Wardrobe_Winter");
		break;
	case ETNWKSeasonProfileId::LateSummer1910:
		V.AerosolHaze = 1.15f;
		V.FoliageHue = FLinearColor(0.13f, 0.18f, 0.05f, 1.f);
		V.GrassColour = FLinearColor(0.27f, 0.23f, 0.10f, 1.f);
		V.GroundAlbedo = FLinearColor(0.25f, 0.22f, 0.15f, 1.f);
		V.SnowLineMeters = 3600.f;
		V.FoliageSeason = 0.45f;
		V.AspenGold = 0.25f;
		V.AmbientAudioSet = TEXT("Amb_LateSummer1910");
		V.WardrobeSet = TEXT("Wardrobe_1910");
		break;
	default:
		break;
	}
	return V;
}

ETNWKAtmosphereWeather FTNWKMissionLockSpec::GetWeatherAt(float ClockMinutes) const
{
	if (!bThenWeather)
	{
		return Weather;
	}
	// Measured from the lock's clock start so ranges that cross midnight still order correctly.
	const double Start = ClockStartMinutes;
	const double Offset = TNWKAtmosphere::WrapMinutes(ClockMinutes - Start);
	const double ThenOffset = TNWKAtmosphere::WrapMinutes(ThenAtClockMinutes - Start);
	return Offset >= ThenOffset ? ThenWeather : Weather;
}

const TCHAR* TNWKAtmosphere::LexSlot(ETNWKAtmosphereSlot Slot)
{
	switch (Slot)
	{
	case ETNWKAtmosphereSlot::Base: return TEXT("Base");
	case ETNWKAtmosphereSlot::SeasonProfile: return TEXT("SeasonProfile");
	case ETNWKAtmosphereSlot::Weather: return TEXT("Weather");
	case ETNWKAtmosphereSlot::LocationVolume: return TEXT("LocationVolume");
	case ETNWKAtmosphereSlot::MissionLock: return TEXT("MissionLock");
	case ETNWKAtmosphereSlot::LookOverride: return TEXT("LookOverride");
	default: return TEXT("(none)");
	}
}

const TCHAR* TNWKAtmosphere::LexSeason(ETNWKSeasonProfileId Season)
{
	switch (Season)
	{
	case ETNWKSeasonProfileId::Spring: return TEXT("Spring");
	case ETNWKSeasonProfileId::Summer: return TEXT("Summer");
	case ETNWKSeasonProfileId::Autumn: return TEXT("Autumn");
	case ETNWKSeasonProfileId::Winter: return TEXT("Winter");
	case ETNWKSeasonProfileId::LateSummer1910: return TEXT("LateSummer1910");
	default: return TEXT("Unknown");
	}
}

const TCHAR* TNWKAtmosphere::LexWeather(ETNWKAtmosphereWeather Weather)
{
	switch (Weather)
	{
	case ETNWKAtmosphereWeather::Clear: return TEXT("Clear");
	case ETNWKAtmosphereWeather::HazyDust: return TEXT("HazyDust");
	case ETNWKAtmosphereWeather::FairCumulus: return TEXT("FairCumulus");
	case ETNWKAtmosphereWeather::Overcast: return TEXT("Overcast");
	case ETNWKAtmosphereWeather::Mist: return TEXT("Mist");
	case ETNWKAtmosphereWeather::Drizzle: return TEXT("Drizzle");
	case ETNWKAtmosphereWeather::Rain: return TEXT("Rain");
	case ETNWKAtmosphereWeather::Thunderstorm: return TEXT("Thunderstorm");
	case ETNWKAtmosphereWeather::LightSnow: return TEXT("LightSnow");
	case ETNWKAtmosphereWeather::HeavySnow: return TEXT("HeavySnow");
	default: return TEXT("Unknown");
	}
}

const TCHAR* TNWKAtmosphere::LexLocation(ETNWKAtmosphereLocation Location)
{
	switch (Location)
	{
	case ETNWKAtmosphereLocation::Valley: return TEXT("Valley");
	case ETNWKAtmosphereLocation::MercyInterior: return TEXT("MercyInterior");
	case ETNWKAtmosphereLocation::CountySeat: return TEXT("CountySeat");
	case ETNWKAtmosphereLocation::ContainedMap: return TEXT("ContainedMap");
	default: return TEXT("Unknown");
	}
}

bool TNWKAtmosphere::ParseSeason(const FString& Text, ETNWKSeasonProfileId& OutSeason)
{
	for (int32 Index = 0; Index < TNWKSeasonProfileCount; ++Index)
	{
		const ETNWKSeasonProfileId Candidate = static_cast<ETNWKSeasonProfileId>(Index);
		const FString Name = LexSeason(Candidate);
		if (Text.Equals(Name, ESearchCase::IgnoreCase) || Text.Equals(TEXT("SP_") + Name, ESearchCase::IgnoreCase))
		{
			OutSeason = Candidate;
			return true;
		}
	}
	return false;
}

bool TNWKAtmosphere::ParseWeather(const FString& Text, ETNWKAtmosphereWeather& OutWeather)
{
	for (int32 Index = 0; Index < TNWKAtmosphereWeatherCount; ++Index)
	{
		const ETNWKAtmosphereWeather Candidate = static_cast<ETNWKAtmosphereWeather>(Index);
		if (Text.Equals(LexWeather(Candidate), ESearchCase::IgnoreCase))
		{
			OutWeather = Candidate;
			return true;
		}
	}
	return false;
}

bool TNWKAtmosphere::ParseClock(const FString& Text, float& OutMinutes)
{
	FString Hours;
	FString Minutes;
	const FString Trimmed = Text.TrimStartAndEnd();
	if (Trimmed.Split(TEXT(":"), &Hours, &Minutes))
	{
		if (!Hours.IsNumeric() || !Minutes.IsNumeric())
		{
			return false;
		}
		const int32 H = FCString::Atoi(*Hours);
		const int32 M = FCString::Atoi(*Minutes);
		if (H < 0 || H > 23 || M < 0 || M > 59)
		{
			return false;
		}
		OutMinutes = static_cast<float>(H * 60 + M);
		return true;
	}
	if (!Trimmed.IsNumeric())
	{
		return false;
	}
	OutMinutes = static_cast<float>(WrapMinutes(FCString::Atod(*Trimmed)));
	return true;
}

FString TNWKAtmosphere::FormatClock(float Minutes)
{
	const int32 Whole = FMath::FloorToInt32(static_cast<float>(WrapMinutes(Minutes)));
	return FString::Printf(TEXT("%02d:%02d"), Whole / 60, Whole % 60);
}

double TNWKAtmosphere::WrapMinutes(double Minutes)
{
	double Wrapped = FMath::Fmod(Minutes, 1440.0);
	if (Wrapped < 0.0)
	{
		Wrapped += 1440.0;
	}
	return Wrapped >= 1440.0 ? 0.0 : Wrapped;
}
