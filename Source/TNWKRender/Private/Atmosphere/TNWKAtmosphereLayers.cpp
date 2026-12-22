#include "Atmosphere/TNWKAtmosphereLayers.h"

#include "Atmosphere/TNWKAtmosphereLog.h"
#include "Atmosphere/TNWKSolarModel.h"

namespace AF = TNWKAtmosphereFields;

namespace
{
	float Clamp01(float Value) { return FMath::Clamp(Value, 0.f, 1.f); }

	const FTNWKExposureRanges& ExposureOf(const FTNWKAtmosphereInputs& Inputs)
	{
		static const FTNWKExposureRanges Defaults;
		return Inputs.Exposure ? *Inputs.Exposure : Defaults;
	}

	float Wrap360(float Degrees)
	{
		float Wrapped = FMath::Fmod(Degrees, 360.f);
		return Wrapped < 0.f ? Wrapped + 360.f : Wrapped;
	}
}

// ---------------------------------------------------------------------------------------------
// Shared helpers
// ---------------------------------------------------------------------------------------------

void TNWKAtmosphere::EvaluateCelestial(const FTNWKAtmosphereDate& Date, float ClockMinutes, float LatitudeDeg, FTNWKAtmosphereState& Out)
{
	const FTNWKSkyPosition Sun = FTNWKSolarModel::GetSun(Date, ClockMinutes, LatitudeDeg);
	const float SunElevation = static_cast<float>(Sun.ElevationDeg);
	const FLinearColor AtGround = TNWKSolarLight::SunTopColour()
		* TNWKSolarLight::GetAirTransmittance(FMath::Max(SunElevation, TNWKSolarLight::MinGroundColourElevationDeg));

	Out.ClockMinutes = ClockMinutes;
	Out.SunElevationDeg = SunElevation;
	Out.SunAzimuthDeg = FTNWKAngle(static_cast<float>(Sun.AzimuthDeg));
	Out.SkySunLux = TNWKSolarLight::SunTopLux * TNWKSolarLight::GetTwilightShare(SunElevation);
	Out.SunClearLux = TNWKSolarLight::SunTopLux * AtGround.GetLuminance();
	Out.SunIlluminanceLux = Out.SunClearLux * TNWKSolarLight::GetRidgeShare(SunElevation);
	Out.SunColor = AtGround * (1.f / FMath::Max(FMath::Max3(AtGround.R, AtGround.G, AtGround.B), UE_SMALL_NUMBER));
	Out.SunColor.A = 1.f;

	// One light plays the moon and, when there is none worth the name, a soft key from the side of the sky away from
	// the sun. It turns toward the real moon as that climbs clear of the ridge; it casts no shadow, so the turn is
	// not seen, and the disc appears only once the light has arrived behind it. A low light falls more thinly on the
	// ground, so it strengthens as it dips: the yard is never darker than under the key alone.
	const FTNWKMoon Moon = FTNWKSolarModel::GetMoon(Date, ClockMinutes, LatitudeDeg);
	const float MoonUp = FMath::SmoothStep(10.f, 25.f, static_cast<float>(Moon.Position.ElevationDeg))
		* FMath::SmoothStep(0.12f, 0.3f, static_cast<float>(Moon.LitFraction));
	const float Dark = 1.f - FMath::SmoothStep(-2.f, 3.f, SunElevation);
	const float MoonLux = TNWKSolarLight::GetMoonTopLux(Moon.ElongationDeg) * MoonUp * Dark;
	const FVector TowardMoon = Moon.Position.ToDirection();
	const FVector Turned = FMath::Lerp(-Sun.ToDirection(), TowardMoon, static_cast<double>(MoonUp));
	const FTNWKSkyPosition Placed = FTNWKSkyPosition::FromDirection(Turned.IsNearlyZero(1.e-3) ? TowardMoon : Turned);
	const float KeyHeight = FMath::Sin(FMath::DegreesToRadians(FMath::Max(-SunElevation, 0.f)));
	const float PlacedHeight = FMath::Sin(FMath::DegreesToRadians(FMath::Max(static_cast<float>(Placed.ElevationDeg), 1.f)));
	const float KeyLux = TNWKSolarLight::GetNightKeyLux(SunElevation) * FMath::Clamp(KeyHeight / PlacedHeight, 1.f, 2.5f);
	const float Lux = FMath::Max(MoonLux, KeyLux);

	Out.MoonElevationDeg = static_cast<float>(Placed.ElevationDeg);
	Out.MoonAzimuthDeg = FTNWKAngle(static_cast<float>(Placed.AzimuthDeg));
	Out.MoonColor = TNWKSolarLight::MoonColour();
	Out.MoonIlluminanceLux = Lux / Out.MoonColor.GetLuminance(); // The colour takes some light away; the strength gives it back.
	Out.MoonDisc = Lux > 0.f ? FMath::SmoothStep(0.8f, 1.f, MoonUp) * MoonLux / Lux : 0.f;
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
	// Cloud hides the moon but not all of its light: a covered night is dim, never black.
	Out.MoonIlluminanceLux = Base.MoonIlluminanceLux * FMath::Max(Direct, FMath::Lerp(1.f, 0.4f, Cover));
	Out.MoonDisc = Base.MoonDisc * (1.f - Clamp01(Cover * 1.4f));
	// The sky goes on being lit from above under cloud; it loses its blue. Strongest by day: at dusk the grey would turn pink.
	const float Grey = Cover * Cover * FMath::Lerp(0.3f, 1.f, Clamp01(Base.SunElevationDeg / 20.f));
	Out.SkyTint = FMath::Lerp(FLinearColor::White, FLinearColor(2.1f, 1.2f, 0.6f, 1.f), Grey) * (1.f - 0.35f * Precip);
	Out.SkyTint.A = 1.f;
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
	// Lambert: radiance = albedo * irradiance / pi.
	const float SunUp = FMath::Max(0.f, FMath::Sin(FMath::DegreesToRadians(State.SunElevationDeg)));
	const float MoonUp = FMath::Max(0.f, FMath::Sin(FMath::DegreesToRadians(State.MoonElevationDeg)));
	const float SkyLux = TNWKSolarLight::GetSkyLux(State.SunElevationDeg) + State.MoonIlluminanceLux * (MoonUp + 0.14f);
	const FLinearColor Light = State.SunColor * (State.SunIlluminanceLux * SunUp) + FLinearColor::White * SkyLux;
	FLinearColor Bounce = State.GroundAlbedo * Light * (1.f / UE_PI);
	Bounce.A = 1.f;
	return Bounce;
}

float TNWKAtmosphere::ComputeNightLift(float SunElevationDeg)
{
	return FMath::Lerp(0.9f, 0.f, Clamp01((SunElevationDeg + 4.f) / 24.f));
}

void TNWKAtmosphere::ComputeExteriorExposure(const FTNWKExposureRanges& Ranges, float SunElevationDeg, float& OutMinEV100, float& OutMaxEV100)
{
	// The eye may open fully once the sun is under the horizon: twilight fades far faster than the old, wider ramp allowed.
	const float Day = Clamp01((SunElevationDeg + 1.f) / 7.f);
	OutMinEV100 = FMath::Lerp(Ranges.ExteriorNight.MinEV100, Ranges.ExteriorDay.MinEV100, Day);
	// It must also be free to close while the dusk sky is still bright, or the afterglow burns out.
	const float Glow = Clamp01((SunElevationDeg + 8.f) / 14.f);
	OutMaxEV100 = FMath::Lerp(Ranges.ExteriorNight.MaxEV100, Ranges.ExteriorDay.MaxEV100, Glow);
}

// ---------------------------------------------------------------------------------------------
// Base
// ---------------------------------------------------------------------------------------------

FName UTNWKAtmosphereBaseLayer::GetLayerName() const
{
	static const FName Name(TEXT("SolarBase"));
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
	TNWKAtmosphere::ComputeExteriorExposure(ExposureOf(Inputs), Out.SunElevationDeg, Out.ExposureMinEV100, Out.ExposureMaxEV100);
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
	switch (Inputs.Location)
	{
	case ETNWKAtmosphereLocation::Valley: return 0;
	case ETNWKAtmosphereLocation::MercyInterior: return AF::Exposure | AF::Bit(ETNWKAtmosphereField::SkyLightShare);
	default: return AF::Exposure;
	}
}

void UTNWKAtmosphereLocationLayer::Evaluate(const FTNWKAtmosphereLayerContext& Context, FTNWKAtmosphereState& Out) const
{
	const FTNWKExposureRanges& Ranges = ExposureOf(Context.Inputs);
	switch (Context.Inputs.Location)
	{
	case ETNWKAtmosphereLocation::MercyInterior:
		Out.ExposureMinEV100 = Ranges.InteriorLamplit.MinEV100;
		Out.ExposureMaxEV100 = Ranges.InteriorLamplit.MaxEV100;
		// The sky light has no walls to stop it. Indoors only the few hundredths a small window lets in may arrive,
		// so a lamp still lights the table at dusk. A night sky is too weak to matter indoors, and the yard seen through
		// the door must stay as bright as it is outside.
		Out.SkyLightShare = FMath::Lerp(1.f, Ranges.InteriorSkyShare, FMath::SmoothStep(-8.f, 0.f, Context.Base.SunElevationDeg));
		break;
	case ETNWKAtmosphereLocation::CountySeat:
	case ETNWKAtmosphereLocation::ContainedMap:
	default:
		TNWKAtmosphere::ComputeExteriorExposure(Ranges, Context.Base.SunElevationDeg, Out.ExposureMinEV100, Out.ExposureMaxEV100);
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
			Mask |= AF::Cloud;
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
