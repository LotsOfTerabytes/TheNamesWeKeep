#pragma once

#include "CoreMinimal.h"
#include "Atmosphere/TNWKAtmosphereTypes.h"
#include "TNWKGrade.generated.h"

struct FPostProcessSettings;
struct FTNWKColourScriptTile;

/**
 * One grade, as the numbers the engine bakes into its single 32^3 colour lookup on the GPU. There is no field for
 * blur, sepia, vignette or grain. Tints are linear and are used at their own luminance of 1, so a tint can colour
 * shadows or highlights but never brighten or darken the picture: exposure is the only thing that does that.
 */
USTRUCT(BlueprintType)
struct TNWKRENDER_API FTNWKGradeValues
{
	GENERATED_BODY()

	/** White balance in kelvin: above 6500 warms the picture, below cools it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grade", meta = (ClampMin = "4000", ClampMax = "9000"))
	float WhiteTemp = 6500.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grade", meta = (ClampMin = "0.5", ClampMax = "1.3"))
	float Saturation = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grade", meta = (ClampMin = "0.85", ClampMax = "1.15"))
	float Contrast = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grade")
	FLinearColor ShadowTint = FLinearColor(1.f, 1.f, 1.f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grade")
	FLinearColor HighlightTint = FLinearColor(1.f, 1.f, 1.f, 1.f);

	static FTNWKGradeValues Make(float InWhiteTemp, float InSaturation, float InContrast, const FLinearColor& Shadow, const FLinearColor& Highlight);
	static FTNWKGradeValues Lerp(const FTNWKGradeValues& A, const FTNWKGradeValues& B, float Alpha);

	/** This grade on top of Under: temperatures and tints add, saturation and contrast multiply. */
	FTNWKGradeValues Over(const FTNWKGradeValues& Under) const;

	bool Equals(const FTNWKGradeValues& Other, float Tolerance = 1.e-4f) const;

	/** The grade on one linear colour, as the engine applies it before the film curve (white balance left out). For tests and reports. */
	FLinearColor Apply(const FLinearColor& Linear) const;
};

/** What the grade depends on. No preset: every preset gets the same one. */
struct TNWKRENDER_API FTNWKGradeInputs
{
	float SunElevationDeg = 45.f;
	bool bMorning = false;
	float SeasonWeights[TNWKSeasonProfileCount] = {};
	float SeasonStrength = 1.f;
	ETNWKAtmosphereWeather Weather = ETNWKAtmosphereWeather::Clear;
	float WeatherStrength = 1.f;
	/** 1 in a lamplit room. */
	float Lamplit = 0.f;
	/** The running mission's tile, or null. */
	const FTNWKColourScriptTile* Tile = nullptr;
	/** How far the mission's tile may pull the grade, 0 to 1; 0 turns it off. */
	float TileStrength = 1.f;
	/** The approved look override's grade and weight. */
	FTNWKGradeValues Override;
	float OverrideWeight = 0.f;
};

/** The authored grades. Written from the colour script and the light notes beside it, not matched to anyone's picture. */
namespace TNWKGrades
{
	/** Dawn, day, golden hour, blue hour and night, blended by the height of the sun. */
	TNWKRENDER_API FTNWKGradeValues GetTimeOfDay(float SunElevationDeg, bool bMorning);
	TNWKRENDER_API FTNWKGradeValues GetLamplit();
	TNWKRENDER_API FTNWKGradeValues GetSeason(ETNWKSeasonProfileId Season);
	TNWKRENDER_API FTNWKGradeValues GetWeather(ETNWKAtmosphereWeather Weather);

	/**
	 * A small pull toward the mission's tile: its ground colour into the shadows, its key into the highlights. Neutral
	 * for C4_04 and C5_04, whose look must come from weather and the clock alone, and never takes ember from a fire tile.
	 */
	TNWKRENDER_API FTNWKGradeValues GetMission(const FTNWKColourScriptTile& Tile);
}

/**
 * Blends base, season, weather and place into one grade (US-REN-04). Weights move steadily, never in steps, except
 * across a cut. Game thread, no allocation.
 */
class TNWKRENDER_API FTNWKGradeBlender
{
public:
	/** Seconds for a weather or season to replace another; the default is the 30 game minutes a front takes. */
	float BlendSeconds = 60.f;
	/** Seconds for the grade to follow the player through a door, with the eye's own adaptation. */
	float PlaceSeconds = 1.f;

	/** bCut jumps to the new weights: behind a cover, after a clock jump, or on the first frame. */
	void Update(const FTNWKGradeInputs& Inputs, float DeltaSeconds, bool bCut);

	const FTNWKGradeValues& Get() const { return Result; }
	float GetWeatherWeight(ETNWKAtmosphereWeather Weather) const { return WeatherWeights[static_cast<int32>(Weather)]; }

	/** Writes the grade and the fixed film response into the director's post-process settings. */
	static void Write(const FTNWKGradeValues& Grade, FPostProcessSettings& Settings);

	/** Film settings that never change: no vignette, grain, fringe, lens flare or motion blur, and shadows a little open. */
	static void WriteFilm(FPostProcessSettings& Settings);

private:
	float SeasonWeights[TNWKSeasonProfileCount] = {};
	float WeatherWeights[TNWKAtmosphereWeatherCount] = {};
	float Lamplit = 0.f;
	FTNWKGradeValues Mission;
	FTNWKGradeValues Result;
};
