#pragma once

#include "CoreMinimal.h"
#include "LookCam/TNWKColourScript.h"

/** What a finished 8-bit sRGB frame looks like: the average OKLab colour of each band. */
struct TNWKRENDER_API FTNWKLookMeasure
{
	FVector3f Lab[TNWKLookBandCount] = { FVector3f::ZeroVector, FVector3f::ZeroVector, FVector3f::ZeroVector };
	/** The brightest pixel's linear luminance, to tell a night from a frame that never rendered. */
	float Brightest = 0.f;

	bool IsBlack() const { return Brightest < 0.002f; }
};

enum class ETNWKLookState : uint8
{
	NoContentYet,
	Pass,
	/** Sent to art review; the build stays green. */
	Miss,
	/** The capture is black, unreadable, or missing though its map is built. This turns the nightly red. */
	Failed
};

/** One mission's line in the nightly report. */
struct TNWKRENDER_API FTNWKLookResult
{
	const FTNWKColourScriptTile* Tile = nullptr;
	ETNWKLookState State = ETNWKLookState::NoContentYet;
	FTNWKLookMeasure Laptop;
	float ToTarget[TNWKLookBandCount] = {};
	bool bHasHigh = false;
	float HighToLaptop[TNWKLookBandCount] = {};
	/** Captures as the report links them, relative to it. */
	FString LaptopImage;
	FString HighImage;
	/** Each night's worst band, oldest first. */
	TArray<float> Trend;
};

/** Look-cam conformance (US-REN-05): the colour script as a test. All of it works on pictures alone. */
namespace TNWKLookCam
{
	inline constexpr float TargetTolerance = 0.10f;
	inline constexpr float PresetTolerance = 0.05f;

	TNWKRENDER_API const TCHAR* GetBandName(ETNWKLookBand Band);

	/** Rows [First, Last) of a band: the top fifth, a tenth of the height centred on 58%, the bottom two fifths. */
	TNWKRENDER_API void GetRows(ETNWKLookBand Band, int32 Height, int32& OutFirst, int32& OutLast);

	/** False if the picture is not Width x Height or too small to have three bands. */
	TNWKRENDER_API bool Measure(TConstArrayView64<FColor> Pixels, int32 Width, int32 Height, FTNWKLookMeasure& Out);

	/** Fills in distances and state from a laptop capture and, if there is one, the same night's High capture. */
	TNWKRENDER_API void Compare(const FTNWKLookMeasure& Laptop, const FTNWKLookMeasure* High, FTNWKLookResult& InOut);

	/**
	 * Contrast between two regions as (lighter + 0.05) / (darker + 0.05), for the 3:1 rule on hinges, stirrups and
	 * bars (US-GPL-04). Returns 0 if a region lies outside the picture.
	 */
	TNWKRENDER_API float MeasureContrast(TConstArrayView64<FColor> Pixels, int32 Width, int32 Height, const FIntRect& A, const FIntRect& B);

	/** The report: every tile beside its capture, in the bible's order. */
	TNWKRENDER_API FString BuildReport(TConstArrayView<FTNWKLookResult> Results, const FString& Date, TConstArrayView<FString> PageDifferences);
}
