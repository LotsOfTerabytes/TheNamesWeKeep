#include "Grading/TNWKGrade.h"

#include "Atmosphere/TNWKAtmosphereState.h"
#include "Engine/Scene.h"
#include "LookCam/TNWKColourScript.h"

namespace TNWKGradeMaths
{
	const FLinearColor White(1.f, 1.f, 1.f, 1.f);

	/** The film response opens the shadows without lifting black, so a face under a hat brim still reads. */
	constexpr float FilmShadowGamma = 1.18f;

	FLinearColor Balance(const FLinearColor& Tint)
	{
		const float Luminance = Tint.GetLuminance();
		FLinearColor Result = Luminance > UE_KINDA_SMALL_NUMBER ? Tint * (1.f / Luminance) : White;
		Result.A = 1.f;
		return Result;
	}

	FLinearColor Tint(float R, float G, float B) { return Balance(FLinearColor(R, G, B, 1.f)); }

	float Step(float Value, float Target, float MaxChange)
	{
		return Value + FMath::Clamp(Target - Value, -MaxChange, MaxChange);
	}

	/** Adds Weight of Part to Sum: the running total of a weighted mix. */
	void Mix(FTNWKGradeValues& Sum, const FTNWKGradeValues& Part, float Weight)
	{
		Sum.WhiteTemp += Part.WhiteTemp * Weight;
		Sum.Saturation += Part.Saturation * Weight;
		Sum.Contrast += Part.Contrast * Weight;
		Sum.ShadowTint += Part.ShadowTint * Weight;
		Sum.HighlightTint += Part.HighlightTint * Weight;
	}

	FTNWKGradeValues Zero()
	{
		FTNWKGradeValues Sum;
		Sum.WhiteTemp = Sum.Saturation = Sum.Contrast = 0.f;
		Sum.ShadowTint = Sum.HighlightTint = FLinearColor(0.f, 0.f, 0.f, 0.f);
		return Sum;
	}

	FTNWKGradeValues Finish(const FTNWKGradeValues& Sum, float TotalWeight)
	{
		if (TotalWeight <= UE_KINDA_SMALL_NUMBER)
		{
			return FTNWKGradeValues();
		}
		const float Scale = 1.f / TotalWeight;
		return FTNWKGradeValues::Make(Sum.WhiteTemp * Scale, Sum.Saturation * Scale, Sum.Contrast * Scale, Sum.ShadowTint, Sum.HighlightTint);
	}

	/** White pulled a little toward a tile colour, with no channel moved more than a tenth. */
	FLinearColor PullToward(const FLinearColor& Colour, float Amount)
	{
		const FLinearColor Balanced = Balance(Colour);
		const auto Channel = [Amount](float Value) { return FMath::Clamp(1.f + (Value - 1.f) * Amount, 0.9f, 1.1f); };
		return Tint(Channel(Balanced.R), Channel(Balanced.G), Channel(Balanced.B));
	}

	FVector4 ToVector(const FLinearColor& Colour)
	{
		return FVector4(Colour.R, Colour.G, Colour.B, 1.f);
	}
}

FTNWKGradeValues FTNWKGradeValues::Make(float InWhiteTemp, float InSaturation, float InContrast, const FLinearColor& Shadow, const FLinearColor& Highlight)
{
	FTNWKGradeValues Grade;
	Grade.WhiteTemp = InWhiteTemp;
	Grade.Saturation = InSaturation;
	Grade.Contrast = InContrast;
	Grade.ShadowTint = TNWKGradeMaths::Balance(Shadow);
	Grade.HighlightTint = TNWKGradeMaths::Balance(Highlight);
	return Grade;
}

FTNWKGradeValues FTNWKGradeValues::Lerp(const FTNWKGradeValues& A, const FTNWKGradeValues& B, float Alpha)
{
	const float Mix = FMath::Clamp(Alpha, 0.f, 1.f);
	return Make(FMath::Lerp(A.WhiteTemp, B.WhiteTemp, Mix), FMath::Lerp(A.Saturation, B.Saturation, Mix), FMath::Lerp(A.Contrast, B.Contrast, Mix),
		FMath::Lerp(A.ShadowTint, B.ShadowTint, Mix), FMath::Lerp(A.HighlightTint, B.HighlightTint, Mix));
}

FTNWKGradeValues FTNWKGradeValues::Over(const FTNWKGradeValues& Under) const
{
	return Make(Under.WhiteTemp + WhiteTemp - 6500.f, Under.Saturation * Saturation, Under.Contrast * Contrast,
		Under.ShadowTint * ShadowTint, Under.HighlightTint * HighlightTint);
}

bool FTNWKGradeValues::Equals(const FTNWKGradeValues& Other, float Tolerance) const
{
	return FMath::Abs(WhiteTemp - Other.WhiteTemp) <= Tolerance * 1000.f && FMath::Abs(Saturation - Other.Saturation) <= Tolerance
		&& FMath::Abs(Contrast - Other.Contrast) <= Tolerance && ShadowTint.Equals(Other.ShadowTint, Tolerance)
		&& HighlightTint.Equals(Other.HighlightTint, Tolerance);
}

FLinearColor FTNWKGradeValues::Apply(const FLinearColor& Linear) const
{
	// Shadows, midtones and highlights overlap as in the engine's CombineLUTs: shadows to 0.09, highlights from 0.5.
	const float Luminance = Linear.GetLuminance();
	const float Shadow = 1.f - FMath::SmoothStep(0.f, 0.09f, Luminance);
	const float Highlight = FMath::SmoothStep(0.5f, 1.f, Luminance);
	const auto Channel = [&](float Value, float ShadowGain, float HighlightGain)
	{
		const float Saturated = FMath::Max(0.f, Luminance + (Value - Luminance) * Saturation);
		const float Contrasted = FMath::Pow(Saturated / 0.18f, Contrast) * 0.18f;
		return Contrasted * (1.f + (ShadowGain - 1.f) * Shadow + (HighlightGain - 1.f) * Highlight);
	};
	return FLinearColor(Channel(Linear.R, ShadowTint.R, HighlightTint.R), Channel(Linear.G, ShadowTint.G, HighlightTint.G),
		Channel(Linear.B, ShadowTint.B, HighlightTint.B), Linear.A);
}

FTNWKGradeValues TNWKGrades::GetTimeOfDay(float SunElevationDeg, bool bMorning)
{
	using TNWKGradeMaths::Tint;
	struct FGradeStop { float Elevation; FTNWKGradeValues Grade; };
	static const FGradeStop Evening[] = {
		// Night keeps its colour thin and its shadows blue; its brightness belongs to exposure.
		{ -12.f, FTNWKGradeValues::Make(6100.f, 0.88f, 1.f, Tint(0.92f, 0.99f, 1.14f), Tint(1.f, 1.f, 1.f)) },
		{ -5.f, FTNWKGradeValues::Make(6000.f, 0.96f, 1.f, Tint(0.93f, 0.99f, 1.12f), Tint(1.01f, 1.f, 0.99f)) },
		{ 4.f, FTNWKGradeValues::Make(6900.f, 1.04f, 1.f, Tint(0.97f, 1.f, 1.05f), Tint(1.05f, 1.f, 0.93f)) },
		{ 18.f, FTNWKGradeValues::Make(6500.f, 1.04f, 1.03f, Tint(0.99f, 1.f, 1.02f), Tint(1.01f, 1.f, 0.98f)) } };
	static const FGradeStop Morning[] = {
		{ -12.f, Evening[0].Grade },
		{ -5.f, FTNWKGradeValues::Make(5900.f, 0.92f, 1.f, Tint(0.92f, 0.99f, 1.13f), Tint(1.f, 1.f, 1.01f)) },
		{ 4.f, FTNWKGradeValues::Make(6500.f, 0.98f, 1.f, Tint(0.95f, 1.f, 1.07f), Tint(1.04f, 0.99f, 0.97f)) },
		{ 18.f, Evening[3].Grade } };
	const FGradeStop* Keys = bMorning ? Morning : Evening;
	constexpr int32 KeyCount = 4;
	if (SunElevationDeg <= Keys[0].Elevation)
	{
		return Keys[0].Grade;
	}
	for (int32 Index = 1; Index < KeyCount; ++Index)
	{
		if (SunElevationDeg <= Keys[Index].Elevation)
		{
			const float Alpha = (SunElevationDeg - Keys[Index - 1].Elevation) / (Keys[Index].Elevation - Keys[Index - 1].Elevation);
			return FTNWKGradeValues::Lerp(Keys[Index - 1].Grade, Keys[Index].Grade, Alpha);
		}
	}
	return Keys[KeyCount - 1].Grade;
}

FTNWKGradeValues TNWKGrades::GetLamplit()
{
	using TNWKGradeMaths::Tint;
	// People stop seeing how orange a lamp is once they sit in its light: the balance goes partway to meet it.
	static const FTNWKGradeValues Grade = FTNWKGradeValues::Make(6000.f, 0.97f, 1.f, Tint(0.98f, 1.f, 1.03f), Tint(1.02f, 1.f, 0.97f));
	return Grade;
}

FTNWKGradeValues TNWKGrades::GetSeason(ETNWKSeasonProfileId Season)
{
	using TNWKGradeMaths::Tint;
	static const FTNWKGradeValues Grades[TNWKSeasonProfileCount] = {
		/* Spring         */ FTNWKGradeValues::Make(6450.f, 1.02f, 1.f, Tint(0.99f, 1.01f, 1.f), Tint(1.f, 1.f, 1.f)),
		/* Summer         */ FTNWKGradeValues::Make(6650.f, 1.f, 1.01f, Tint(1.f, 1.f, 1.f), Tint(1.02f, 1.f, 0.97f)),
		/* Autumn         */ FTNWKGradeValues::Make(6600.f, 1.04f, 1.01f, Tint(1.f, 0.99f, 1.02f), Tint(1.02f, 1.f, 0.97f)),
		/* Winter         */ FTNWKGradeValues::Make(6250.f, 0.92f, 1.f, Tint(0.97f, 1.f, 1.05f), Tint(1.f, 1.f, 1.01f)),
		/* LateSummer1910 */ FTNWKGradeValues::Make(6600.f, 1.06f, 1.01f, Tint(1.f, 1.f, 1.f), Tint(1.02f, 1.f, 0.98f)) };
	return Grades[FMath::Clamp(static_cast<int32>(Season), 0, TNWKSeasonProfileCount - 1)];
}

FTNWKGradeValues TNWKGrades::GetWeather(ETNWKAtmosphereWeather Weather)
{
	using TNWKGradeMaths::Tint;
	const FLinearColor Plain = TNWKGradeMaths::White;
	static const FTNWKGradeValues Grades[TNWKAtmosphereWeatherCount] = {
		/* Clear        */ FTNWKGradeValues(),
		/* HazyDust     */ FTNWKGradeValues::Make(6700.f, 0.94f, 0.98f, Tint(1.03f, 1.f, 0.95f), Tint(1.02f, 1.f, 0.96f)),
		/* FairCumulus  */ FTNWKGradeValues::Make(6500.f, 1.01f, 1.f, Plain, Plain),
		/* Overcast     */ FTNWKGradeValues::Make(6400.f, 0.88f, 0.98f, Tint(0.99f, 1.f, 1.02f), Plain),
		/* Mist         */ FTNWKGradeValues::Make(6300.f, 0.86f, 0.96f, Tint(0.98f, 1.f, 1.03f), Plain),
		/* Drizzle      */ FTNWKGradeValues::Make(6350.f, 0.85f, 0.98f, Tint(0.98f, 1.f, 1.03f), Plain),
		/* Rain         */ FTNWKGradeValues::Make(6350.f, 0.78f, 0.98f, Tint(0.98f, 1.f, 1.03f), Plain),
		/* Thunderstorm */ FTNWKGradeValues::Make(6300.f, 0.80f, 1.f, Tint(0.97f, 1.f, 1.04f), Plain),
		/* LightSnow    */ FTNWKGradeValues::Make(6300.f, 0.90f, 0.99f, Tint(0.97f, 1.f, 1.05f), Plain),
		/* HeavySnow    */ FTNWKGradeValues::Make(6250.f, 0.82f, 0.97f, Tint(0.97f, 1.f, 1.05f), Plain) };
	return Grades[FMath::Clamp(static_cast<int32>(Weather), 0, TNWKAtmosphereWeatherCount - 1)];
}

FTNWKGradeValues TNWKGrades::GetMission(const FTNWKColourScriptTile& Tile)
{
	const FString Mission(Tile.MissionId);
	if (Mission.Equals(TEXT("C4_04"), ESearchCase::IgnoreCase) || Mission.Equals(TEXT("C5_04"), ESearchCase::IgnoreCase))
	{
		return FTNWKGradeValues();
	}
	return FTNWKGradeValues::Make(6500.f, 1.f, 1.f,
		TNWKGradeMaths::PullToward(Tile.GetLinear(ETNWKLookBand::Ground), 0.05f),
		Tile.bFire ? TNWKGradeMaths::White : TNWKGradeMaths::PullToward(Tile.GetLinear(ETNWKLookBand::Key), 0.08f));
}

void FTNWKGradeBlender::Update(const FTNWKGradeInputs& Inputs, float DeltaSeconds, bool bCut)
{
	const float Change = bCut || BlendSeconds <= 0.f ? 1.f : FMath::Max(DeltaSeconds, 0.f) / BlendSeconds;
	const float PlaceChange = bCut || PlaceSeconds <= 0.f ? 1.f : FMath::Max(DeltaSeconds, 0.f) / PlaceSeconds;

	FTNWKGradeValues SeasonSum = TNWKGradeMaths::Zero();
	float SeasonTotal = 0.f;
	for (int32 Index = 0; Index < TNWKSeasonProfileCount; ++Index)
	{
		SeasonWeights[Index] = TNWKGradeMaths::Step(SeasonWeights[Index], Inputs.SeasonWeights[Index], Change);
		TNWKGradeMaths::Mix(SeasonSum, TNWKGrades::GetSeason(static_cast<ETNWKSeasonProfileId>(Index)), SeasonWeights[Index]);
		SeasonTotal += SeasonWeights[Index];
	}
	FTNWKGradeValues WeatherSum = TNWKGradeMaths::Zero();
	float WeatherTotal = 0.f;
	for (int32 Index = 0; Index < TNWKAtmosphereWeatherCount; ++Index)
	{
		const float Target = Index == static_cast<int32>(Inputs.Weather) ? 1.f : 0.f;
		WeatherWeights[Index] = TNWKGradeMaths::Step(WeatherWeights[Index], Target, Change);
		TNWKGradeMaths::Mix(WeatherSum, TNWKGrades::GetWeather(static_cast<ETNWKAtmosphereWeather>(Index)), WeatherWeights[Index]);
		WeatherTotal += WeatherWeights[Index];
	}
	Lamplit = TNWKGradeMaths::Step(Lamplit, FMath::Clamp(Inputs.Lamplit, 0.f, 1.f), PlaceChange);

	const FTNWKGradeValues Neutral;
	const FTNWKGradeValues MissionTarget = Inputs.Tile ? FTNWKGradeValues::Lerp(Neutral, TNWKGrades::GetMission(*Inputs.Tile), Inputs.TileStrength) : Neutral;
	Mission = bCut ? MissionTarget : FTNWKGradeValues::Lerp(Mission, MissionTarget, FMath::Min(PlaceChange * 0.25f, 1.f));

	const FTNWKGradeValues Base = FTNWKGradeValues::Lerp(TNWKGrades::GetTimeOfDay(Inputs.SunElevationDeg, Inputs.bMorning), TNWKGrades::GetLamplit(), Lamplit);
	const FTNWKGradeValues Season = FTNWKGradeValues::Lerp(Neutral, TNWKGradeMaths::Finish(SeasonSum, SeasonTotal), Inputs.SeasonStrength);
	// Weather stays outside: a lamplit room is not greyed by the rain on its roof.
	const FTNWKGradeValues Weather = FTNWKGradeValues::Lerp(Neutral, TNWKGradeMaths::Finish(WeatherSum, WeatherTotal), Inputs.WeatherStrength * (1.f - 0.7f * Lamplit));

	Result = Mission.Over(Weather.Over(Season.Over(Base)));
	if (Inputs.OverrideWeight > 0.f)
	{
		Result = FTNWKGradeValues::Lerp(Result, Inputs.Override, Inputs.OverrideWeight);
	}
}

void FTNWKGradeBlender::Write(const FTNWKGradeValues& Grade, FPostProcessSettings& Settings)
{
	Settings.bOverride_WhiteTemp = true;
	Settings.WhiteTemp = Grade.WhiteTemp;
	Settings.bOverride_ColorSaturation = true;
	Settings.ColorSaturation = FVector4(1.f, 1.f, 1.f, Grade.Saturation);
	Settings.bOverride_ColorContrast = true;
	Settings.ColorContrast = FVector4(1.f, 1.f, 1.f, Grade.Contrast);
	Settings.bOverride_ColorGainShadows = true;
	Settings.ColorGainShadows = TNWKGradeMaths::ToVector(Grade.ShadowTint);
	Settings.bOverride_ColorGainHighlights = true;
	Settings.ColorGainHighlights = TNWKGradeMaths::ToVector(Grade.HighlightTint);
}

void FTNWKGradeBlender::WriteFilm(FPostProcessSettings& Settings)
{
	Settings.bOverride_VignetteIntensity = true;
	Settings.VignetteIntensity = 0.f;
	Settings.bOverride_FilmGrainIntensity = true;
	Settings.FilmGrainIntensity = 0.f;
	Settings.bOverride_SceneFringeIntensity = true;
	Settings.SceneFringeIntensity = 0.f;
	Settings.bOverride_LensFlareIntensity = true;
	Settings.LensFlareIntensity = 0.f;
	Settings.bOverride_MotionBlurAmount = true;
	Settings.MotionBlurAmount = 0.f;
	Settings.bOverride_ColorGammaShadows = true;
	Settings.ColorGammaShadows = FVector4(1.f, 1.f, 1.f, TNWKGradeMaths::FilmShadowGamma);
}
