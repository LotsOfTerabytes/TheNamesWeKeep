#include "Atmosphere/TNWKAtmosphereLayers.h"

#include "Atmosphere/TNWKAtmosphereLog.h"

namespace AF = TNWKAtmosphereFields;

namespace
{
	constexpr double DegToRad = UE_DOUBLE_PI / 180.0;
	constexpr double RadToDeg = 180.0 / UE_DOUBLE_PI;

	/** Starting values for art review: low-sun warmth stays well below ember saturation (OKLCh chroma 0.176). */
	const FLinearColor LowSunColour(1.0f, 0.66f, 0.45f, 1.f);
	const FLinearColor HighSunColour(1.0f, 0.96f, 0.91f, 1.f);

	/** Full-moon illuminance at zenith, lux (phase is US-REN-02's). */
	constexpr float MoonZenithLux = 0.25f;

	float Clamp01(float Value) { return FMath::Clamp(Value, 0.f, 1.f); }

	float Wrap360(float Degrees)
	{
		float Wrapped = FMath::Fmod(Degrees, 360.f);
		return Wrapped < 0.f ? Wrapped + 360.f : Wrapped;
	}
}

// ---------------------------------------------------------------------------------------------
// Shared helpers
// ---------------------------------------------------------------------------------------------

void TNWKAtmosphere::ComputeTempSunPosition(const FTNWKAtmosphereDate& Date, float ClockMinutes, float LatitudeDeg,
	float& OutElevationDeg, float& OutAzimuthDeg)
{
	const int32 DayOfYear = Date.IsValid() ? Date.GetDayOfYear() : 108;
	const double Declination = 23.44 * DegToRad * FMath::Sin(2.0 * UE_DOUBLE_PI * (284.0 + DayOfYear) / 365.0);
	const double HourAngle = (WrapMinutes(ClockMinutes) / 60.0 - 12.0) * 15.0 * DegToRad;
	const double Latitude = FMath::Clamp(static_cast<double>(LatitudeDeg), -89.9, 89.9) * DegToRad;

	// Local east, north, up components of the direction to the sun.
	const double East = -FMath::Cos(Declination) * FMath::Sin(HourAngle);
	const double North = FMath::Sin(Declination) * FMath::Cos(Latitude) - FMath::Cos(Declination) * FMath::Cos(HourAngle) * FMath::Sin(Latitude);
	const double Up = FMath::Sin(Declination) * FMath::Sin(Latitude) + FMath::Cos(Declination) * FMath::Cos(HourAngle) * FMath::Cos(Latitude);

	OutElevationDeg = static_cast<float>(FMath::Asin(FMath::Clamp(Up, -1.0, 1.0)) * RadToDeg);
	OutAzimuthDeg = Wrap360(static_cast<float>(FMath::Atan2(East, North) * RadToDeg));
}

float TNWKAtmosphere::ComputeClearSkySunLux(float ElevationDeg)
{
	if (ElevationDeg <= 0.f)
	{
		return 0.f;
	}
	const float SinElevation = FMath::Max(FMath::Sin(ElevationDeg * static_cast<float>(DegToRad)), 0.01f);
	return 128000.f * FMath::Exp(-0.21f / SinElevation);
}

void TNWKAtmosphere::EvaluateCelestial(const FTNWKAtmosphereDate& Date, float ClockMinutes, float LatitudeDeg, FTNWKAtmosphereState& Out)
{
	float Elevation = 0.f;
	float Azimuth = 0.f;
	ComputeTempSunPosition(Date, ClockMinutes, LatitudeDeg, Elevation, Azimuth);

	Out.ClockMinutes = ClockMinutes;
	Out.SunElevationDeg = Elevation;
	Out.SunAzimuthDeg = FTNWKAngle(Azimuth);
	Out.SunIlluminanceLux = ComputeClearSkySunLux(Elevation);
	Out.SunColor = TNWKOKLab::Lerp(LowSunColour, HighSunColour, Clamp01(Elevation / 25.f));

	// TEMP stand-in: the moon opposite the sun at full phase. US-REN-02 places it with Meeus and scales by phase.
	const float MoonElevation = -Elevation;
	Out.MoonElevationDeg = MoonElevation;
	Out.MoonAzimuthDeg = FTNWKAngle(Wrap360(Azimuth + 180.f));
	Out.MoonIlluminanceLux = MoonElevation > 0.f ? MoonZenithLux * FMath::Sin(MoonElevation * static_cast<float>(DegToRad)) : 0.f;
}

void TNWKAtmosphere::ApplyWeather(const FTNWKWeatherInput& Weather, const FTNWKSurfaceAccumulation& Surface,
	const FTNWKAtmosphereState& Base, FTNWKAtmosphereState& Out)
{
	const float Cover = Clamp01(Weather.CloudCover);
	const float Precip = Clamp01(Weather.PrecipitationRate);
	const float Direct = Cover >= FullOvercast ? 0.f : (1.f - 0.9f * FMath::Pow(Cover, 1.5f)) * (1.f - 0.5f * Precip);

	Out.CloudCover = Cover;
	Out.CloudType = static_cast<int32>(Weather.CloudType);
	Out.FogDensity = FMath::Max(Weather.FogDensity, 0.f);
	Out.SunIlluminanceLux = Base.SunIlluminanceLux * Direct;
	Out.MoonIlluminanceLux = Base.MoonIlluminanceLux * Direct;
	Out.SkyLightIntensity = Base.SkyLightIntensity * FMath::Lerp(1.f, 0.55f, Cover);
	Out.WeatherLUTWeight = Clamp01(Weather.LUTWeight);
	Out.WeatherState = static_cast<int32>(Weather.State);
	Out.Wetness = Clamp01(Surface.Wetness);
	Out.SnowAmount = Clamp01(Surface.SnowAmount);
	Out.WindDir = FTNWKAngle(Wrap360(Weather.WindDirectionDeg));
	Out.WindStrength = Clamp01(Weather.WindStrength);
	Out.Temperature = Weather.TemperatureC;
	Out.DustAmount = Clamp01(Weather.DustAmount);
}

void TNWKAtmosphere::ApplySeason(const FTNWKSeasonValues& Values, ETNWKSeasonProfileId Season, FTNWKAtmosphereState& Out)
{
	Out.AerosolHaze = FMath::Max(Values.AerosolHaze, 0.f);
	Out.GroundAlbedo = Values.GroundAlbedo;
	Out.FoliageHue = Values.FoliageHue;
	Out.GrassColour = Values.GrassColour;
	Out.SeasonLUTWeight = Clamp01(Values.GradeLUTWeight);
	Out.SeasonIndex = static_cast<int32>(Season);
	Out.SnowLine = Values.SnowLineMeters;
	Out.FoliageSeason = Clamp01(Values.FoliageSeason);
	Out.AspenGold = Clamp01(Values.AspenGold);
}

FLinearColor TNWKAtmosphere::ComputeGroundBounce(const FTNWKAtmosphereState& State)
{
	// Lambert: radiance = albedo * irradiance / pi. The sky's own share is about a seventh of a clear sun's.
	const float SunUp = FMath::Max(0.f, FMath::Sin(FMath::DegreesToRadians(State.SunElevationDeg)));
	const float MoonUp = FMath::Max(0.f, FMath::Sin(FMath::DegreesToRadians(State.MoonElevationDeg)));
	const float Lux = State.SunIlluminanceLux * (SunUp + 0.14f) + State.MoonIlluminanceLux * (MoonUp + 0.14f);
	FLinearColor Bounce = State.GroundAlbedo * State.SunColor * (Lux / UE_PI);
	Bounce.A = 1.f;
	return Bounce;
}

float TNWKAtmosphere::ComputeNightLift(float SunElevationDeg)
{
	return FMath::Lerp(0.9f, 0.f, Clamp01((SunElevationDeg + 4.f) / 24.f));
}

void TNWKAtmosphere::ComputeExteriorExposure(float SunElevationDeg, float& OutMinEV100, float& OutMaxEV100)
{
	// The eye may open fully once the sun is under the horizon: twilight fades far faster than the old, wider ramp allowed.
	const float Day = Clamp01((SunElevationDeg + 1.f) / 7.f);
	OutMinEV100 = FMath::Lerp(-2.f, 9.f, Day);
	OutMaxEV100 = FMath::Lerp(5.f, 15.f, Day);
}

// ---------------------------------------------------------------------------------------------
// Base (TEMP_BaseLayer)
// ---------------------------------------------------------------------------------------------

FName UTNWKAtmosphereBaseLayer::GetLayerName() const
{
	static const FName Name(TEXT("TEMP_BaseLayer"));
	return Name;
}

FTNWKAtmosphereFieldMask UTNWKAtmosphereBaseLayer::GetDeclaredFields(const FTNWKAtmosphereInputs& Inputs) const
{
	return AF::All;
}

void UTNWKAtmosphereBaseLayer::Evaluate(const FTNWKAtmosphereLayerContext& Context, FTNWKAtmosphereState& Out) const
{
	const FTNWKAtmosphereInputs& Inputs = Context.Inputs;
	Out = FTNWKAtmosphereState();
	TNWKAtmosphere::EvaluateCelestial(Inputs.StoryDate, Inputs.ClockMinutes, Inputs.LatitudeDeg, Out);
	TNWKAtmosphere::ComputeExteriorExposure(Out.SunElevationDeg, Out.ExposureMinEV100, Out.ExposureMaxEV100);
	Out.FireGlow = FMath::Max(Inputs.FireGlow, 0.f);
}

// ---------------------------------------------------------------------------------------------
// Season profile
// ---------------------------------------------------------------------------------------------

FTNWKAtmosphereFieldMask UTNWKAtmosphereSeasonLayer::GetDeclaredFields(const FTNWKAtmosphereInputs& Inputs) const
{
	if (Inputs.ExplicitSeason)
	{
		return AF::Season;
	}
	for (int32 Index = 0; Index < TNWKSeasonProfileCount; ++Index)
	{
		if (Inputs.SeasonValues[Index] && Inputs.SeasonWeights[Index] > 0.f)
		{
			return AF::Season;
		}
	}
	return 0;
}

void UTNWKAtmosphereSeasonLayer::Evaluate(const FTNWKAtmosphereLayerContext& Context, FTNWKAtmosphereState& Out) const
{
	const FTNWKAtmosphereInputs& Inputs = Context.Inputs;
	if (Inputs.ExplicitSeason)
	{
		TNWKAtmosphere::ApplySeason(*Inputs.ExplicitSeason, Inputs.ExplicitSeasonId, Out);
		return;
	}

	float TotalWeight = 0.f;
	for (int32 Index = 0; Index < TNWKSeasonProfileCount; ++Index)
	{
		if (Inputs.SeasonValues[Index])
		{
			TotalWeight += FMath::Max(Inputs.SeasonWeights[Index], 0.f);
		}
	}
	if (TotalWeight <= 0.f)
	{
		return;
	}

	float Haze = 0.f, SnowLine = 0.f, LUT = 0.f, Foliage = 0.f, Aspen = 0.f;
	FVector3f Albedo = FVector3f::ZeroVector, FoliageHue = FVector3f::ZeroVector, Grass = FVector3f::ZeroVector;
	int32 Dominant = 0;
	float DominantWeight = -1.f;
	for (int32 Index = 0; Index < TNWKSeasonProfileCount; ++Index)
	{
		const FTNWKSeasonValues* Values = Inputs.SeasonValues[Index];
		const float Weight = Values ? FMath::Max(Inputs.SeasonWeights[Index], 0.f) / TotalWeight : 0.f;
		if (Weight <= 0.f)
		{
			continue;
		}
		Haze += Weight * Values->AerosolHaze;
		SnowLine += Weight * Values->SnowLineMeters;
		LUT += Weight * Values->GradeLUTWeight;
		Foliage += Weight * Values->FoliageSeason;
		Aspen += Weight * Values->AspenGold;
		Albedo += TNWKOKLab::FromLinear(Values->GroundAlbedo) * Weight;
		FoliageHue += TNWKOKLab::FromLinear(Values->FoliageHue) * Weight;
		Grass += TNWKOKLab::FromLinear(Values->GrassColour) * Weight;
		if (Weight > DominantWeight)
		{
			DominantWeight = Weight;
			Dominant = Index;
		}
	}

	Out.AerosolHaze = FMath::Max(Haze, 0.f);
	Out.SnowLine = SnowLine;
	Out.SeasonLUTWeight = Clamp01(LUT);
	Out.FoliageSeason = Clamp01(Foliage);
	Out.AspenGold = Clamp01(Aspen);
	Out.GroundAlbedo = TNWKOKLab::ToLinear(Albedo);
	Out.FoliageHue = TNWKOKLab::ToLinear(FoliageHue);
	Out.GrassColour = TNWKOKLab::ToLinear(Grass);
	Out.SeasonIndex = Dominant;
}

// ---------------------------------------------------------------------------------------------
// Weather
// ---------------------------------------------------------------------------------------------

FTNWKAtmosphereFieldMask UTNWKAtmosphereWeatherLayer::GetDeclaredFields(const FTNWKAtmosphereInputs& Inputs) const
{
	return AF::Weather;
}

void UTNWKAtmosphereWeatherLayer::Evaluate(const FTNWKAtmosphereLayerContext& Context, FTNWKAtmosphereState& Out) const
{
	TNWKAtmosphere::ApplyWeather(Context.Inputs.Weather, Context.Inputs.Surface, Context.Base, Out);
}

// ---------------------------------------------------------------------------------------------
// Location volume
// ---------------------------------------------------------------------------------------------

FTNWKAtmosphereFieldMask UTNWKAtmosphereLocationLayer::GetDeclaredFields(const FTNWKAtmosphereInputs& Inputs) const
{
	// The valley is the Base exterior clamp; every other location type states its own.
	return Inputs.Location == ETNWKAtmosphereLocation::Valley ? 0 : AF::Exposure;
}

void UTNWKAtmosphereLocationLayer::Evaluate(const FTNWKAtmosphereLayerContext& Context, FTNWKAtmosphereState& Out) const
{
	switch (Context.Inputs.Location)
	{
	case ETNWKAtmosphereLocation::MercyInterior:
		// Interior lamplit, EV100 0 to 8 (US-REN-02 starting values; Mercy has no electric light).
		Out.ExposureMinEV100 = 0.f;
		Out.ExposureMaxEV100 = 8.f;
		break;
	case ETNWKAtmosphereLocation::CountySeat:
	case ETNWKAtmosphereLocation::ContainedMap:
	default:
		TNWKAtmosphere::ComputeExteriorExposure(Context.Base.SunElevationDeg, Out.ExposureMinEV100, Out.ExposureMaxEV100);
		break;
	}
}

// ---------------------------------------------------------------------------------------------
// Mission lock
// ---------------------------------------------------------------------------------------------

FTNWKAtmosphereFieldMask UTNWKAtmosphereMissionLockLayer::GetDeclaredFields(const FTNWKAtmosphereInputs& Inputs) const
{
	const FTNWKMissionLockSpec* Lock = Inputs.MissionLock;
	if (!Lock)
	{
		return 0;
	}
	FTNWKAtmosphereFieldMask Mask = 0;
	if (Lock->ClockMode != ETNWKAtmosphereClockMode::Free)
	{
		Mask |= AF::Bit(ETNWKAtmosphereField::ClockMinutes);
	}
	if (Lock->bLockWeather)
	{
		Mask |= AF::Weather;
	}
	else
	{
		if (Lock->bOverrideCloudCover)
		{
			Mask |= AF::Bit(ETNWKAtmosphereField::CloudCover) | AF::Bit(ETNWKAtmosphereField::SunIlluminanceLux)
				| AF::Bit(ETNWKAtmosphereField::MoonIlluminanceLux) | AF::Bit(ETNWKAtmosphereField::SkyLightIntensity);
		}
		if (Lock->bOverrideDustAmount) { Mask |= AF::Bit(ETNWKAtmosphereField::DustAmount); }
		if (Lock->bOverrideFogDensity) { Mask |= AF::Bit(ETNWKAtmosphereField::FogDensity); }
		if (Lock->bOverrideWindStrength) { Mask |= AF::Bit(ETNWKAtmosphereField::WindStrength); }
	}
	if (Lock->bNoDirectSun)
	{
		Mask |= AF::Bit(ETNWKAtmosphereField::SunIlluminanceLux);
	}
	if (Lock->bLockSeasonProfile && Inputs.SeasonValues[static_cast<int32>(Lock->SeasonProfile)])
	{
		Mask |= AF::Season;
	}
	return Mask;
}

void UTNWKAtmosphereMissionLockLayer::Evaluate(const FTNWKAtmosphereLayerContext& Context, FTNWKAtmosphereState& Out) const
{
	const FTNWKAtmosphereInputs& Inputs = Context.Inputs;
	const FTNWKMissionLockSpec& Lock = *Inputs.MissionLock;

	Out.ClockMinutes = Inputs.ClockMinutes;

	// A locked mission's weather is the lock's alone, so the same beat looks the same every time.
	FTNWKWeatherInput Weather = Lock.bLockWeather ? FTNWKWeatherInput::MakeDefault(Lock.GetWeatherAt(Inputs.ClockMinutes)) : Inputs.Weather;
	if (Lock.bOverrideCloudCover) { Weather.CloudCover = Lock.CloudCover; }
	if (Lock.bOverrideDustAmount) { Weather.DustAmount = Lock.DustAmount; }
	if (Lock.bOverrideFogDensity) { Weather.FogDensity = Lock.FogDensity; }
	if (Lock.bOverrideWindStrength) { Weather.WindStrength = Lock.WindStrength; }
	TNWKAtmosphere::ApplyWeather(Weather, Inputs.Surface, Context.Base, Out);

	if (Lock.bNoDirectSun)
	{
		Out.SunIlluminanceLux = 0.f;
	}

	if (Lock.bLockSeasonProfile)
	{
		if (const FTNWKSeasonValues* Values = Inputs.SeasonValues[static_cast<int32>(Lock.SeasonProfile)])
		{
			TNWKAtmosphere::ApplySeason(*Values, Lock.SeasonProfile, Out);
		}
	}
}

// ---------------------------------------------------------------------------------------------
// Look override
// ---------------------------------------------------------------------------------------------

FTNWKAtmosphereFieldMask UTNWKAtmosphereLookOverrideLayer::GetDeclaredFields(const FTNWKAtmosphereInputs& Inputs) const
{
	const FTNWKLookOverrideRequest* Request = Inputs.LookOverride;
	if (!Request || Inputs.LookOverrideWeight <= 0.f)
	{
		return 0;
	}
	FTNWKAtmosphereFieldMask Mask = AF::Bit(ETNWKAtmosphereField::OverrideWeight);
	if (Request->bFixClock) { Mask |= AF::Bit(ETNWKAtmosphereField::ClockMinutes) | AF::Celestial; }
	if (Request->bFixWeather) { Mask |= AF::Weather; }
	if (Request->bFixSeasonProfile) { Mask |= AF::Season; }
	if (Request->bFixExposure) { Mask |= AF::Exposure; }
	return Mask;
}

void UTNWKAtmosphereLookOverrideLayer::Evaluate(const FTNWKAtmosphereLayerContext& Context, FTNWKAtmosphereState& Out) const
{
	const FTNWKAtmosphereInputs& Inputs = Context.Inputs;
	const FTNWKLookOverrideRequest& Request = *Inputs.LookOverride;

	FTNWKAtmosphereState Target = Context.Below;
	FTNWKAtmosphereState OverrideBase = Context.Base;
	if (Request.bFixClock)
	{
		TNWKAtmosphere::EvaluateCelestial(Request.FixedDate, static_cast<float>(Request.FixedClockMinutes), Inputs.LatitudeDeg, OverrideBase);
		FTNWKAtmosphereState::CopyFields(OverrideBase, Target, AF::Celestial | AF::Bit(ETNWKAtmosphereField::ClockMinutes));
	}
	if (Request.bFixWeather)
	{
		// No surface accumulation from the live valley: the C2_01 insert must reuse P02's frames exactly.
		TNWKAtmosphere::ApplyWeather(FTNWKWeatherInput::MakeDefault(Request.FixedWeather), FTNWKSurfaceAccumulation(), OverrideBase, Target);
	}
	if (Request.bFixSeasonProfile)
	{
		const FTNWKSeasonValues* Values = Inputs.SeasonValues[static_cast<int32>(Request.SeasonProfile)];
		const FTNWKSeasonValues Fallback = Values ? FTNWKSeasonValues() : FTNWKSeasonValues::MakeDefault(Request.SeasonProfile);
		TNWKAtmosphere::ApplySeason(Values ? *Values : Fallback, Request.SeasonProfile, Target);
	}
	if (Request.bFixExposure)
	{
		Target.ExposureMinEV100 = Request.FixedExposureEV100;
		Target.ExposureMaxEV100 = Request.FixedExposureEV100;
	}
	Target.OverrideWeight = FMath::Clamp(Request.LUTWeight, 0.f, 1.f);

	FTNWKAtmosphereState::BlendFields(Context.Below, Target, Inputs.LookOverrideWeight, GetDeclaredFields(Inputs), Out);
}

// ---------------------------------------------------------------------------------------------
// Stack
// ---------------------------------------------------------------------------------------------

void UTNWKAtmosphereStack::InitialiseDefaultLayers()
{
	Layers.Reset();
	AddLayer(NewObject<UTNWKAtmosphereBaseLayer>(this));
	AddLayer(NewObject<UTNWKAtmosphereSeasonLayer>(this));
	AddLayer(NewObject<UTNWKAtmosphereWeatherLayer>(this));
	AddLayer(NewObject<UTNWKAtmosphereLocationLayer>(this));
	AddLayer(NewObject<UTNWKAtmosphereMissionLockLayer>(this));
	AddLayer(NewObject<UTNWKAtmosphereLookOverrideLayer>(this));
}

bool UTNWKAtmosphereStack::AddLayer(UTNWKAtmosphereLayer* Layer)
{
	if (!Layer || Layers.Contains(Layer))
	{
		return false;
	}
	if (Layers.Num() >= MaxLayers)
	{
		UE_LOG(LogTNWKAtmosphere, Error, TEXT("Atmosphere stack is full (%d layers); %s refused."), MaxLayers, *Layer->GetLayerName().ToString());
		return false;
	}
	int32 Insert = Layers.Num();
	for (int32 Index = 0; Index < Layers.Num(); ++Index)
	{
		if (static_cast<uint8>(Layers[Index]->GetSlot()) > static_cast<uint8>(Layer->GetSlot()))
		{
			Insert = Index;
			break;
		}
	}
	Layers.Insert(Layer, Insert);
	return true;
}

void UTNWKAtmosphereStack::MergeLayer(const FTNWKAtmosphereState& LayerOut, FTNWKAtmosphereFieldMask Declared,
	ETNWKAtmosphereSlot Slot, FName LayerName, FTNWKAtmosphereState& State, FTNWKAtmosphereProvenance& Provenance)
{
	const FTNWKAtmosphereFieldMask Mask = Declared & AF::All;
	FTNWKAtmosphereState::CopyFields(LayerOut, State, Mask);
	Provenance.Record(Mask, Slot, LayerName);
}

void UTNWKAtmosphereStack::Evaluate(const FTNWKAtmosphereInputs& Inputs, FTNWKAtmosphereState& OutState, FTNWKAtmosphereProvenance& OutProvenance) const
{
	OutState = FTNWKAtmosphereState();
	OutProvenance.Reset();
	FTNWKAtmosphereState BaseState;

	for (const TObjectPtr<UTNWKAtmosphereLayer>& LayerPtr : Layers)
	{
		const UTNWKAtmosphereLayer* Layer = LayerPtr.Get();
		if (!Layer)
		{
			continue;
		}
		const FTNWKAtmosphereFieldMask Declared = Layer->GetDeclaredFields(Inputs) & AF::All;
		if (Declared == 0)
		{
			continue;
		}
		FTNWKAtmosphereState Scratch = OutState;
		const FTNWKAtmosphereLayerContext Context{ Inputs, BaseState, OutState };
		Layer->Evaluate(Context, Scratch);
		MergeLayer(Scratch, Declared, Layer->GetSlot(), Layer->GetLayerName(), OutState, OutProvenance);
		if (Layer->GetSlot() == ETNWKAtmosphereSlot::Base)
		{
			BaseState = OutState;
		}
	}
}
