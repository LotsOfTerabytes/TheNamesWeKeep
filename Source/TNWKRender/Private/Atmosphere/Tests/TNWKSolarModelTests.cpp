#include "Atmosphere/TNWKAtmosphereLayers.h"
#include "Atmosphere/TNWKCloudLook.h"
#include "Atmosphere/TNWKSolarModel.h"
#include "Lamps/TNWKLampPreset.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#define TNWK_SOLAR_TEST_FLAGS (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

namespace TNWKSolarTest
{
	double AngleBetween(const FVector& A, const FVector& B)
	{
		return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(A | B, -1.0, 1.0)));
	}

	/**
	 * Elevation and azimuth on every hour at 40 N from another method (the Astronomical Almanac's low-precision sun),
	 * so an error in our own series cannot agree with itself. US-REN-02 names the NOAA calculator; both are good to
	 * a few hundredths of a degree.
	 */
	struct FHour { double Elevation; double Azimuth; };
	const FHour April15[24] = {
		{ -40.74, 359.87 }, { -38.83, 19.02 }, { -33.47, 36.15 }, { -25.56, 50.56 }, { -15.95, 62.63 }, { -5.31, 73.11 },
		{ 5.93, 82.76 }, { 17.41, 92.32 }, { 28.80, 102.62 }, { 39.69, 114.80 }, { 49.39, 130.59 }, { 56.61, 152.22 },
		{ 59.44, 179.87 }, { 56.69, 207.58 }, { 49.51, 229.30 }, { 39.85, 245.16 }, { 28.98, 257.38 }, { 17.61, 267.71 },
		{ 6.15, 277.30 }, { -5.07, 286.96 }, { -15.69, 297.44 }, { -25.27, 309.50 }, { -33.15, 323.87 }, { -38.48, 340.93 } };
	const FHour June21[24] = {
		{ -26.56, 359.70 }, { -25.09, 14.91 }, { -20.77, 29.10 }, { -14.11, 41.72 }, { -5.67, 52.75 }, { 4.03, 62.51 },
		{ 14.60, 71.45 }, { 25.73, 80.08 }, { 37.15, 89.09 }, { 48.59, 99.57 }, { 59.60, 113.81 }, { 69.01, 137.45 },
		{ 73.45, 178.98 }, { 69.33, 221.20 }, { 60.04, 245.45 }, { 49.07, 259.94 }, { 37.63, 270.51 }, { 26.20, 279.56 },
		{ 15.06, 288.19 }, { 4.46, 297.10 }, { -5.28, 306.82 }, { -13.78, 317.79 }, { -20.53, 330.34 }, { -24.96, 344.47 } };
	const FHour November25[24] = {
		{ -70.28, 9.28 }, { -64.98, 44.15 }, { -55.55, 65.47 }, { -44.61, 79.32 }, { -33.19, 89.87 }, { -21.76, 99.09 },
		{ -10.60, 107.98 }, { -0.01, 117.25 }, { 9.69, 127.45 }, { 18.05, 139.08 }, { 24.52, 152.46 }, { 28.45, 167.53 },
		{ 29.34, 183.54 }, { 27.05, 199.26 }, { 21.92, 213.63 }, { 14.53, 226.20 }, { 5.51, 237.13 }, { -4.63, 246.84 },
		{ -15.51, 255.85 }, { -26.83, 264.76 }, { -38.31, 274.37 }, { -49.61, 286.00 }, { -60.11, 302.36 }, { -68.23, 329.12 } };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKSolarSunTest, "TNWK.Render.Solar.Sun", TNWK_SOLAR_TEST_FLAGS)

bool FTNWKSolarSunTest::RunTest(const FString& Parameters)
{
	using namespace TNWKSolarTest;
	struct FDay { FTNWKAtmosphereDate Date; const FHour* Hours; };
	const FDay Days[] = { { FTNWKAtmosphereDate(1903, 4, 15), April15 }, { FTNWKAtmosphereDate(1903, 6, 21), June21 }, { FTNWKAtmosphereDate(1903, 11, 25), November25 } };
	for (const FDay& Day : Days)
	{
		double Worst = 0.0;
		for (int32 Hour = 0; Hour < 24; ++Hour)
		{
			const FTNWKSkyPosition Sun = FTNWKSolarModel::GetSun(Day.Date, Hour * 60.0, 40.0);
			const FTNWKSkyPosition Expected{ Day.Hours[Hour].Elevation, Day.Hours[Hour].Azimuth };
			Worst = FMath::Max(Worst, AngleBetween(Sun.ToDirection(), Expected.ToDirection()));
		}
		TestTrue(*FString::Printf(TEXT("%s: every hour within 0.2 degrees (worst %.3f)"), *Day.Date.ToString(), Worst), Worst <= 0.2);
	}

	const FTNWKSkyPosition Somewhere{ 33.0, 211.0 };
	const FTNWKSkyPosition Back = FTNWKSkyPosition::FromDirection(Somewhere.ToDirection());
	TestEqual(TEXT("A direction turns back into its elevation"), Back.ElevationDeg, 33.0, 1.e-6);
	TestEqual(TEXT("and its azimuth"), Back.AzimuthDeg, 211.0, 1.e-6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKSolarMoonTest, "TNWK.Render.Solar.Moon", TNWK_SOLAR_TEST_FLAGS)

bool FTNWKSolarMoonTest::RunTest(const FString& Parameters)
{
	// Eclipses fix the moon: full in a lunar one, new in a solar one. Greenwich times, which is all the phase needs.
	const auto Elongation = [](int32 Year, int32 Month, int32 Day, double Minutes)
	{
		return FTNWKSolarModel::GetMoon(FTNWKAtmosphereDate(Year, Month, Day), Minutes, 40.0).ElongationDeg;
	};
	TestTrue(TEXT("Full for the eclipse of 12 April 1903"), Elongation(1903, 4, 12, 18.0) > 178.0);
	TestTrue(TEXT("New for the eclipse of 21 September 1903"), Elongation(1903, 9, 21, 280.0) < 2.0);
	TestTrue(TEXT("Full for the eclipse of 17 November 1910"), Elongation(1910, 11, 17, 20.0) > 178.0);
	const FTNWKMoon Memory = FTNWKSolarModel::GetMoon(FTNWKAtmosphereDate(1891, 1, 24), 1380.0, 40.0);
	TestTrue(TEXT("The 1891 override's moon is high and full"), Memory.Position.ElevationDeg > 50.0 && Memory.LitFraction > 0.97);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKSolarLightTest, "TNWK.Render.Solar.Light", TNWK_SOLAR_TEST_FLAGS)

bool FTNWKSolarLightTest::RunTest(const FString& Parameters)
{
	const FTNWKAtmosphereDate Day(1903, 4, 18);
	FTNWKAtmosphereState Before;
	TNWKAtmosphere::EvaluateCelestial(Day, 0.f, 40.f, Before);
	bool bSmooth = true;
	bool bNightLit = true;
	bool bNeverEmber = true;
	bool bCloudsFinite = true;
	for (int32 Step = 1; Step <= 1440; ++Step)
	{
		FTNWKAtmosphereState Now;
		TNWKAtmosphere::EvaluateCelestial(Day, static_cast<float>(Step % 1440), 40.f, Now);
		// One game minute is two real seconds: nothing may jump in it.
		bSmooth &= FMath::Abs(Now.SunIlluminanceLux - Before.SunIlluminanceLux) < 0.05f * TNWKSolarLight::SunTopLux;
		bSmooth &= FMath::Abs(Now.SkySunLux - Before.SkySunLux) < 0.1f * TNWKSolarLight::SunTopLux;
		bNightLit &= Now.SunElevationDeg > -15.f || Now.MoonIlluminanceLux >= 0.05f;
		bNeverEmber &= !TNWKLamps::IsEmber(Now.SunColor);
		const FTNWKCloudLook Clouds = FTNWKCloudLook::Compute(Now);
		bCloudsFinite &= Clouds.Lit.GetMin() >= 0.f && FMath::IsFinite(Clouds.Lit.GetMax()) && !TNWKLamps::IsEmber(Clouds.Lit);
		Before = Now;
	}
	TestTrue(TEXT("Sunlight never jumps"), bSmooth);
	TestTrue(TEXT("No night is unlit"), bNightLit);
	TestTrue(TEXT("Sunlight on the ground is never ember"), bNeverEmber);
	TestTrue(TEXT("Clouds are lit by day and night, and never ember"), bCloudsFinite);

	// The night the owner approved: half past eight, 18 April, no moon up. The key is what it was before the solar model.
	FTNWKAtmosphereState Night;
	TNWKAtmosphere::EvaluateCelestial(Day, 1230.f, 40.f, Night);
	TestEqual(TEXT("The night key keeps its strength"), Night.MoonIlluminanceLux * Night.MoonColor.GetLuminance(),
		0.25f * FMath::Sin(FMath::DegreesToRadians(-Night.SunElevationDeg)), 0.002f);
	TestEqual(TEXT("There is no moon in that sky"), Night.MoonDisc, 0.f);

	// Whatever the moon does, no night of the story gives the ground less light than that key did.
	float Least = 10.f;
	for (int32 Offset = 0; Offset < 300; ++Offset)
	{
		const FTNWKAtmosphereDate Date = FTNWKAtmosphereDate::FromDayNumber(Day.ToDayNumber() + Offset);
		for (int32 Hour = 19; Hour < 29; ++Hour)
		{
			FTNWKAtmosphereState Now;
			TNWKAtmosphere::EvaluateCelestial(Date, static_cast<float>(Hour % 24 * 60), 40.f, Now);
			if (Now.SunElevationDeg < -6.f)
			{
				const float Height = FMath::Sin(FMath::DegreesToRadians(-Now.SunElevationDeg));
				const float Falls = Now.MoonIlluminanceLux * Now.MoonColor.GetLuminance() * FMath::Sin(FMath::DegreesToRadians(Now.MoonElevationDeg));
				Least = FMath::Min(Least, Falls / (0.25f * Height * Height));
			}
		}
	}
	TestTrue(*FString::Printf(TEXT("No night is darker than the approved one (least %.2f of it)"), Least), Least > 0.97f);

	FTNWKAtmosphereState Memory;
	TNWKAtmosphere::EvaluateCelestial(FTNWKAtmosphereDate(1891, 1, 24), 1380.f, 40.f, Memory);
	TestTrue(TEXT("The 1891 night has its moon"), Memory.MoonDisc > 0.9f && Memory.MoonElevationDeg > 50.f);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
