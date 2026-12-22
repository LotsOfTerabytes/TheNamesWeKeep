#include "Atmosphere/TNWKCloudLook.h"

#include "Atmosphere/TNWKAtmosphereState.h"
#include "Atmosphere/TNWKSolarModel.h"

FTNWKCloudLook FTNWKCloudLook::Compute(const FTNWKAtmosphereState& State)
{
	FTNWKCloudLook Look;
	const float SkyLux = TNWKSolarLight::GetSkyLux(State.SunElevationDeg);
	const float Cover = FMath::Clamp(State.CloudCover, 0.f, 1.f);

	// Clouds sit high enough to keep the sun a little after the valley has lost it. The colour stops reddening before
	// it nears ember.
	const float CloudSun = State.SunElevationDeg + 3.f;
	const float Reach = FMath::SmoothStep(0.f, 4.f, CloudSun);
	const FLinearColor Sun = TNWKSolarLight::SunTopColour()
		* TNWKSolarLight::GetAirTransmittance(FMath::Max(CloudSun, 6.f)) * (TNWKSolarLight::SunTopLux * Reach);
	const FLinearColor Moon = State.MoonColor * State.MoonIlluminanceLux;
	const FLinearColor Sky = FLinearColor(0.86f, 0.98f, 1.2f, 1.f) * SkyLux;

	// The thicker the cover, the less of the sun comes through to the side people see.
	const float Through = FMath::Lerp(0.5f, 0.06f, Cover);
	Look.Lit = ((Sun + Moon) * Through + Sky * 0.7f) * (1.f / UE_PI);
	Look.Shade = ((Sun + Moon) * (Through * 0.2f) + Sky * 0.5f) * (1.f / UE_PI);
	Look.Lit.A = 1.f;
	Look.Shade.A = 1.f;
	Look.StarGlow = 0.05f * (1.f - FMath::SmoothStep(-12.f, -6.f, State.SunElevationDeg)) * (1.f - 0.6f * State.MoonDisc);
	return Look;
}
