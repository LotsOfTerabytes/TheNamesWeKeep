#include "Lamps/TNWKLampPreset.h"

#include "Atmosphere/TNWKAtmosphereState.h"

namespace TNWKLampTables
{
	FTNWKLampValues Lamp(float Candela, const FLinearColor& Colour, float Radius, float SourceRadius, float Waver, float GlassGlow, ETNWKLampHours Hours)
	{
		FTNWKLampValues Values;
		Values.Candela = Candela;
		Values.Colour = Colour;
		Values.Radius = Radius;
		Values.SourceRadius = SourceRadius;
		Values.Waver = Waver;
		Values.GlassGlow = GlassGlow;
		Values.Hours = Hours;
		return Values;
	}
}

const FTNWKLampValues& TNWKLamps::GetValues(ETNWKLampKind Kind)
{
	using TNWKLampTables::Lamp;
	static const FTNWKLampValues Table[static_cast<int32>(ETNWKLampKind::Count)] = {
		/* KeroseneTable  */ Lamp(12.f, FLinearColor(1.f, 0.90f, 0.75f), 1400.f, 12.f, 0.02f, 1.f, ETNWKLampHours::Evenings),
		/* BarnLantern    */ Lamp(4.f, FLinearColor(1.f, 0.86f, 0.66f), 1300.f, 10.f, 0.03f, 1.f, ETNWKLampHours::DuskToDawn),
		/* Candle         */ Lamp(1.f, FLinearColor(1.f, 0.80f, 0.55f), 600.f, 3.f, 0.06f, 0.8f, ETNWKLampHours::Evenings),
		/* CountySeatBulb */ Lamp(16.f, FLinearColor(1.f, 0.90f, 0.74f), 1500.f, 4.f, 0.f, 1.f, ETNWKLampHours::Evenings),
		/* WindowGlow     */ Lamp(0.f, FLinearColor(1.f, 0.80f, 0.50f), 100.f, 10.f, 0.f, 0.3f, ETNWKLampHours::Evenings),
		/* SpeakerFill    */ Lamp(0.5f, FLinearColor(1.f, 0.93f, 0.84f), 350.f, 25.f, 0.f, 0.f, ETNWKLampHours::Always),
		/* StoveGlow      */ FTNWKLampValues(),
		/* FireSource     */ FTNWKLampValues() };
	return Table[FMath::Clamp(static_cast<int32>(Kind), 0, static_cast<int32>(ETNWKLampKind::Count) - 1)];
}

bool TNWKLamps::IsFire(ETNWKLampKind Kind)
{
	return Kind == ETNWKLampKind::StoveGlow || Kind == ETNWKLampKind::FireSource;
}

float TNWKLamps::GetEyeMatch(bool bIndoors, float SunElevationDeg)
{
	return bIndoors ? FMath::Lerp(1.7f, 2.8f, FMath::SmoothStep(-12.f, 0.f, SunElevationDeg))
		: FMath::Lerp(0.26f, 1.f, FMath::SmoothStep(-8.f, 0.f, SunElevationDeg));
}

bool TNWKLamps::IsBurning(ETNWKLampHours Hours, float ClockMinutes, float SunElevationDeg, float CloudCover, float Seed)
{
	if (Hours == ETNWKLampHours::Always)
	{
		return true;
	}
	const float Habit = FMath::Clamp(Seed, 0.f, 1.f) * 2.f - 1.f;
	const bool bMorning = ClockMinutes < 720.f;
	// Lit while there is still light to find the matches by; put out once it is light enough to see.
	const float Dusk = (bMorning ? -2.f : 4.f) + 1.5f * Habit + 3.f * FMath::Clamp(CloudCover, 0.f, 1.f);
	if (SunElevationDeg > Dusk)
	{
		return false;
	}
	if (Hours == ETNWKLampHours::DuskToDawn)
	{
		return true;
	}
	// Bed at about half past eleven, up at about five. Minutes run past midnight so the span is one piece.
	const float Night = bMorning ? ClockMinutes + 1440.f : ClockMinutes;
	return Night < 23.5f * 60.f + 45.f * Habit || Night > 29.f * 60.f + 20.f * Habit;
}

float TNWKLamps::GetFlame(float Waver, double Seconds, float Seed)
{
	const double Phase = Seed * 100.0;
	const double Wave = 0.6 * FMath::Sin((Seconds * 0.7 + Phase) * UE_DOUBLE_TWO_PI) + 0.4 * FMath::Sin((Seconds * 1.3 + Phase * 1.7) * UE_DOUBLE_TWO_PI);
	return 1.f + Waver * static_cast<float>(Wave);
}

bool TNWKLamps::IsEmber(const FLinearColor& LightColour)
{
	const float Luminance = LightColour.GetLuminance();
	if (Luminance <= UE_SMALL_NUMBER)
	{
		return false;
	}
	const FVector3f Lab = TNWKOKLab::FromLinear(LightColour * (0.303f / Luminance));
	const float Chroma = FMath::Sqrt(Lab.Y * Lab.Y + Lab.Z * Lab.Z);
	const float Hue = FMath::RadiansToDegrees(FMath::Atan2(Lab.Z, Lab.Y));
	return Chroma >= 0.14f && Hue >= 35.f && Hue <= 60.f;
}
