#pragma once

#include "CoreMinimal.h"
#include "Atmosphere/TNWKAtmosphereTypes.h"

/** A direction in the sky: degrees above the horizon and clockwise from north. */
struct TNWKRENDER_API FTNWKSkyPosition
{
	double ElevationDeg = 0.0;
	double AzimuthDeg = 0.0;

	/** Unit vector toward the body: +X north, +Y east, +Z up. */
	FVector ToDirection() const;
	static FTNWKSkyPosition FromDirection(const FVector& Direction);
};

struct TNWKRENDER_API FTNWKMoon
{
	FTNWKSkyPosition Position;
	/** Angle between sun and moon seen from the ground: 0 new, 180 full. */
	double ElongationDeg = 0.0;
	/** Lit part of the disc, 0 to 1. */
	double LitFraction = 0.0;
};

/**
 * `FTNWKSolarModel` (US-REN-02): sun and moon from the date, the clock and a latitude.
 *
 * The clock is local mean solar time, so noon on the clock is within the equation of time (at most about
 * 16 minutes) of the sun's highest point; no longitude is needed for a fictional valley. Sun: the NOAA
 * series (Meeus). Moon: the low-precision Meeus series, about 0.3 degrees. Geometric positions, without
 * refraction. Any date from 1891 to 1910 and any latitude; no allocation.
 */
struct TNWKRENDER_API FTNWKSolarModel
{
	static FTNWKSkyPosition GetSun(const FTNWKAtmosphereDate& Date, double ClockMinutes, double LatitudeDeg);
	static FTNWKMoon GetMoon(const FTNWKAtmosphereDate& Date, double ClockMinutes, double LatitudeDeg);

	static double GetJulianDate(const FTNWKAtmosphereDate& Date, double ClockMinutes);
};

/** Light arriving from the sun, the moon and the twilight sky, shared by the director, lamps and clouds. */
namespace TNWKSolarLight
{
	/** The sun above the air, as handed to Sky Atmosphere, which dims and reddens it on the way down. */
	inline constexpr float SunTopLux = 105000.f;
	TNWKRENDER_API FLinearColor SunTopColour();

	/**
	 * Direct sun on the ground is never redder than it is at this height, so a sunset stays well below ember
	 * (VISUAL_REQUIREMENTS.html, colour rules). The rig gives Sky Atmosphere the same limit; the sky itself still reddens.
	 */
	inline constexpr float MinGroundColourElevationDeg = 8.f;

	/** What the engine's Sky Atmosphere lets through to the ground from this height, with its default air. */
	TNWKRENDER_API FLinearColor GetAirTransmittance(float ElevationDeg);

	/** 1 in full sun, 0 once the sun is behind the ridge that rings the valley (it clears it at about 6 degrees). */
	TNWKRENDER_API float GetRidgeShare(float SunElevationDeg);

	/** 1 while the sun still lights the upper air, easing to 0 as astronomical night begins. */
	TNWKRENDER_API float GetTwilightShare(float SunElevationDeg);

	/** Clear-sky light from the sky alone (no direct sun) on open ground, lux, day through dusk to starlight. */
	TNWKRENDER_API float GetSkyLux(float SunElevationDeg);

	/** Moonlight above the air for a phase, lux; about 0.3 at full moon. */
	TNWKRENDER_API float GetMoonTopLux(double ElongationDeg);

	/**
	 * The least light any night gives. A real night without a moon is black on a screen, so a soft key opposite the
	 * sun stands in for it: the same light the yard was tuned under, whatever the calendar says about the moon.
	 */
	TNWKRENDER_API float GetNightKeyLux(float SunElevationDeg);

	TNWKRENDER_API FLinearColor MoonColour();
}
