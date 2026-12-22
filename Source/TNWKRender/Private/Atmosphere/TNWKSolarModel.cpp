#include "Atmosphere/TNWKSolarModel.h"

namespace TNWKSolarMaths
{
	double SinDeg(double Degrees) { return FMath::Sin(FMath::DegreesToRadians(Degrees)); }
	double CosDeg(double Degrees) { return FMath::Cos(FMath::DegreesToRadians(Degrees)); }

	double Wrap(double Degrees)
	{
		const double Wrapped = FMath::Fmod(Degrees, 360.0);
		return Wrapped < 0.0 ? Wrapped + 360.0 : Wrapped;
	}

	double Centuries(double JulianDate) { return (JulianDate - 2451545.0) / 36525.0; }

	double Obliquity(double T)
	{
		const double Seconds = 21.448 - T * (46.815 + T * (0.00059 - T * 0.001813));
		return 23.0 + (26.0 + Seconds / 60.0) / 60.0 + 0.00256 * CosDeg(125.04 - 1934.136 * T);
	}

	/** Apparent ecliptic longitude, declination and the equation of time (minutes). */
	void Sun(double T, double& OutLongitude, double& OutDeclination, double& OutEquationOfTime)
	{
		const double MeanLongitude = Wrap(280.46646 + T * (36000.76983 + T * 0.0003032));
		const double Anomaly = 357.52911 + T * (35999.05029 - 0.0001537 * T);
		const double Eccentricity = 0.016708634 - T * (0.000042037 + 0.0000001267 * T);
		const double Centre = SinDeg(Anomaly) * (1.914602 - T * (0.004817 + 0.000014 * T))
			+ SinDeg(2.0 * Anomaly) * (0.019993 - 0.000101 * T) + SinDeg(3.0 * Anomaly) * 0.000289;
		OutLongitude = MeanLongitude + Centre - 0.00569 - 0.00478 * SinDeg(125.04 - 1934.136 * T);

		const double Tilt = Obliquity(T);
		OutDeclination = FMath::RadiansToDegrees(FMath::Asin(SinDeg(Tilt) * SinDeg(OutLongitude)));

		const double Y = FMath::Square(FMath::Tan(FMath::DegreesToRadians(Tilt * 0.5)));
		const double Radians = Y * SinDeg(2.0 * MeanLongitude) - 2.0 * Eccentricity * SinDeg(Anomaly)
			+ 4.0 * Eccentricity * Y * SinDeg(Anomaly) * CosDeg(2.0 * MeanLongitude)
			- 0.5 * Y * Y * SinDeg(4.0 * MeanLongitude) - 1.25 * Eccentricity * Eccentricity * SinDeg(2.0 * Anomaly);
		OutEquationOfTime = 4.0 * FMath::RadiansToDegrees(Radians);
	}

	FTNWKSkyPosition ToHorizon(double HourAngle, double Declination, double Latitude)
	{
		const double SafeLatitude = FMath::Clamp(Latitude, -89.9, 89.9);
		const double Up = SinDeg(Declination) * SinDeg(SafeLatitude) + CosDeg(Declination) * CosDeg(HourAngle) * CosDeg(SafeLatitude);
		const double East = -CosDeg(Declination) * SinDeg(HourAngle);
		const double North = SinDeg(Declination) * CosDeg(SafeLatitude) - CosDeg(Declination) * CosDeg(HourAngle) * SinDeg(SafeLatitude);
		return FTNWKSkyPosition::FromDirection(FVector(North, East, Up));
	}

	double Smooth(double From, double To, double Value)
	{
		const double Alpha = FMath::Clamp((Value - From) / (To - From), 0.0, 1.0);
		return Alpha * Alpha * (3.0 - 2.0 * Alpha);
	}
}

FVector FTNWKSkyPosition::ToDirection() const
{
	const double Flat = TNWKSolarMaths::CosDeg(ElevationDeg);
	return FVector(Flat * TNWKSolarMaths::CosDeg(AzimuthDeg), Flat * TNWKSolarMaths::SinDeg(AzimuthDeg), TNWKSolarMaths::SinDeg(ElevationDeg));
}

FTNWKSkyPosition FTNWKSkyPosition::FromDirection(const FVector& Direction)
{
	FTNWKSkyPosition Result;
	const FVector Unit = Direction.GetSafeNormal();
	Result.ElevationDeg = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Unit.Z, -1.0, 1.0)));
	Result.AzimuthDeg = TNWKSolarMaths::Wrap(FMath::RadiansToDegrees(FMath::Atan2(Unit.Y, Unit.X)));
	return Result;
}

double FTNWKSolarModel::GetJulianDate(const FTNWKAtmosphereDate& Date, double ClockMinutes)
{
	// 1 January 2000, 00:00 is Julian date 2451544.5.
	const int32 Days = Date.ToDayNumber() - FTNWKAtmosphereDate(2000, 1, 1).ToDayNumber();
	return 2451544.5 + Days + ClockMinutes / 1440.0;
}

FTNWKSkyPosition FTNWKSolarModel::GetSun(const FTNWKAtmosphereDate& Date, double ClockMinutes, double LatitudeDeg)
{
	const FTNWKAtmosphereDate Safe = Date.IsValid() ? Date : FTNWKAtmosphereDate();
	double Longitude = 0.0;
	double Declination = 0.0;
	double EquationOfTime = 0.0;
	TNWKSolarMaths::Sun(TNWKSolarMaths::Centuries(GetJulianDate(Safe, ClockMinutes)), Longitude, Declination, EquationOfTime);
	return TNWKSolarMaths::ToHorizon((ClockMinutes + EquationOfTime) / 4.0 - 180.0, Declination, LatitudeDeg);
}

FTNWKMoon FTNWKSolarModel::GetMoon(const FTNWKAtmosphereDate& Date, double ClockMinutes, double LatitudeDeg)
{
	using namespace TNWKSolarMaths;
	const FTNWKAtmosphereDate Safe = Date.IsValid() ? Date : FTNWKAtmosphereDate();
	const double JulianDate = GetJulianDate(Safe, ClockMinutes);
	const double T = Centuries(JulianDate);

	const double Longitude = 218.32 + 481267.881 * T
		+ 6.29 * SinDeg(135.0 + 477198.87 * T) - 1.27 * SinDeg(259.3 - 413335.36 * T)
		+ 0.66 * SinDeg(235.7 + 890534.22 * T) + 0.21 * SinDeg(269.9 + 954397.74 * T)
		- 0.19 * SinDeg(357.5 + 35999.05 * T) - 0.11 * SinDeg(186.5 + 966404.03 * T);
	const double Latitude = 5.13 * SinDeg(93.3 + 483202.02 * T) + 0.28 * SinDeg(228.2 + 960400.89 * T)
		- 0.28 * SinDeg(318.3 + 6003.15 * T) - 0.17 * SinDeg(217.6 - 407332.21 * T);
	const double Parallax = 0.9508 + 0.0518 * CosDeg(135.0 + 477198.87 * T) + 0.0095 * CosDeg(259.3 - 413335.36 * T);

	const double Tilt = Obliquity(T);
	const double X = CosDeg(Latitude) * CosDeg(Longitude);
	const double Y = CosDeg(Tilt) * CosDeg(Latitude) * SinDeg(Longitude) - SinDeg(Tilt) * SinDeg(Latitude);
	const double Z = SinDeg(Tilt) * CosDeg(Latitude) * SinDeg(Longitude) + CosDeg(Tilt) * SinDeg(Latitude);
	const double RightAscension = FMath::RadiansToDegrees(FMath::Atan2(Y, X));
	const double Declination = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Z, -1.0, 1.0)));
	const double SiderealTime = 280.46061837 + 360.98564736629 * (JulianDate - 2451545.0);

	FTNWKMoon Moon;
	Moon.Position = ToHorizon(Wrap(SiderealTime - RightAscension), Declination, LatitudeDeg);
	Moon.Position.ElevationDeg -= Parallax * CosDeg(Moon.Position.ElevationDeg); // Seen from the ground, not the Earth's centre.

	double SunLongitude = 0.0;
	double SunDeclination = 0.0;
	double EquationOfTime = 0.0;
	Sun(T, SunLongitude, SunDeclination, EquationOfTime);
	const double CosElongation = FMath::Clamp(CosDeg(Latitude) * CosDeg(Longitude - SunLongitude), -1.0, 1.0);
	Moon.ElongationDeg = FMath::RadiansToDegrees(FMath::Acos(CosElongation));
	Moon.LitFraction = (1.0 - CosElongation) * 0.5;
	return Moon;
}

FLinearColor TNWKSolarLight::SunTopColour()
{
	return FLinearColor(1.f, 0.97f, 0.93f, 1.f);
}

FLinearColor TNWKSolarLight::GetAirTransmittance(float ElevationDeg)
{
	// The same walk through the air as the engine's FAtmosphereSetup::GetTransmittanceAtGroundLevel, with the default
	// Rayleigh, Mie and ozone of USkyAtmosphereComponent, so what the director states is what the renderer lights with.
	constexpr double BottomKm = 6360.0;
	constexpr double TopKm = 6420.0;
	constexpr double StartKm = BottomKm + 0.5;
	constexpr int32 Steps = 15;
	const double Elevation = FMath::DegreesToRadians(FMath::Clamp(static_cast<double>(ElevationDeg), 0.0, 90.0));
	const double Rise = FMath::Sin(Elevation);
	const double Length = -StartKm * Rise + FMath::Sqrt(StartKm * StartKm * (Rise * Rise - 1.0) + TopKm * TopKm);
	const double StepKm = Length / Steps;

	double Rayleigh = 0.0;
	double Mie = 0.0;
	double Ozone = 0.0;
	for (int32 Step = 0; Step < Steps; ++Step)
	{
		const double Along = StepKm * Step;
		const double Height = FMath::Sqrt(StartKm * StartKm + Along * Along + 2.0 * StartKm * Along * Rise) - BottomKm;
		Rayleigh += StepKm * FMath::Exp(-Height / 8.0);
		Mie += StepKm * FMath::Exp(-Height / 1.2);
		Ozone += StepKm * FMath::Max(0.0, 1.0 - FMath::Abs(Height - 25.0) / 15.0);
	}
	const auto Through = [Rayleigh, Mie, Ozone](double Scatter, double Absorb)
	{
		return static_cast<float>(FMath::Exp(-(Rayleigh * Scatter + Mie * (0.003996 + 0.000444) + Ozone * Absorb)));
	};
	return FLinearColor(Through(0.005802, 0.000650), Through(0.013558, 0.001881), Through(0.033100, 0.000085), 1.f);
}

float TNWKSolarLight::GetRidgeShare(float SunElevationDeg)
{
	return static_cast<float>(TNWKSolarMaths::Smooth(1.0, 6.0, SunElevationDeg));
}

float TNWKSolarLight::GetTwilightShare(float SunElevationDeg)
{
	return static_cast<float>(TNWKSolarMaths::Smooth(-18.0, -13.0, SunElevationDeg));
}

float TNWKSolarLight::GetSkyLux(float SunElevationDeg)
{
	struct FPoint { float Elevation; float LogLux; };
	static const FPoint Points[] = {
		{ -18.f, -3.1f }, { -12.f, -2.0f }, { -9.f, -0.8f }, { -6.f, 0.53f }, { -3.f, 1.78f }, { 0.f, 2.78f },
		{ 5.f, 3.54f }, { 10.f, 3.78f }, { 30.f, 4.04f }, { 60.f, 4.18f }, { 90.f, 4.2f } };
	constexpr int32 Count = UE_ARRAY_COUNT(Points);
	if (SunElevationDeg <= Points[0].Elevation)
	{
		return FMath::Pow(10.f, Points[0].LogLux);
	}
	for (int32 Index = 1; Index < Count; ++Index)
	{
		if (SunElevationDeg <= Points[Index].Elevation)
		{
			const float Alpha = (SunElevationDeg - Points[Index - 1].Elevation) / (Points[Index].Elevation - Points[Index - 1].Elevation);
			return FMath::Pow(10.f, FMath::Lerp(Points[Index - 1].LogLux, Points[Index].LogLux, Alpha));
		}
	}
	return FMath::Pow(10.f, Points[Count - 1].LogLux);
}

float TNWKSolarLight::GetMoonTopLux(double ElongationDeg)
{
	// Moonlight falls off far faster than the lit part of the disc: a half moon gives about a tenth of a full one.
	const double Phase = FMath::Clamp(180.0 - ElongationDeg, 0.0, 180.0);
	return static_cast<float>(0.3 * FMath::Pow(10.0, -0.4 * (0.026 * Phase + 4.0e-9 * FMath::Pow(Phase, 4.0))));
}

float TNWKSolarLight::GetNightKeyLux(float SunElevationDeg)
{
	return SunElevationDeg < 0.f ? 0.25f * FMath::Sin(FMath::DegreesToRadians(FMath::Min(-SunElevationDeg, 90.f))) : 0.f;
}

FLinearColor TNWKSolarLight::MoonColour()
{
	// Moonlight is really a little warmer than sunlight; people see it as cool, and so does the colour script.
	return FLinearColor(0.55f, 0.74f, 1.f, 1.f);
}
