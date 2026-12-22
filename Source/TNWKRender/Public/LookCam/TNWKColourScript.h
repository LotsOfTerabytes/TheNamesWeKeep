#pragma once

#include "CoreMinimal.h"
#include "Atmosphere/TNWKAtmosphereTypes.h"

/** The three bands of a colour-script tile, top to bottom. */
enum class ETNWKLookBand : uint8
{
	Sky,
	Key,
	Ground,
	Count
};

inline constexpr int32 TNWKLookBandCount = static_cast<int32>(ETNWKLookBand::Count);

/** One mission's tile in `docs/VISUAL_REQUIREMENTS.html`, with the clock and weather its look cam is shot at. */
struct TNWKRENDER_API FTNWKColourScriptTile
{
	const TCHAR* MissionId;
	/** sRGB 0xRRGGBB: sky, key, ground. */
	uint32 Hex[TNWKLookBandCount];
	/**
	 * Where section 4's lock table has the mission, a moment inside its range; otherwise read from the tile's own
	 * notes, as a starting value for art direction.
	 */
	int32 ClockMinutes;
	ETNWKAtmosphereWeather Weather;
	/** The tile's key is real fire (P02's memory, C5_04). */
	bool bFire;

	FLinearColor GetLinear(ETNWKLookBand Band) const;
	FVector3f GetLab(ETNWKLookBand Band) const;
};

namespace TNWKColourScript
{
	/** All 36 tiles in the bible's order, P01 to E04. */
	TNWKRENDER_API TConstArrayView<FTNWKColourScriptTile> GetTiles();
	TNWKRENDER_API const FTNWKColourScriptTile* Find(FName MissionId);

	/**
	 * Reads the page's script data and lists every way this table differs from it (US-REN-05 criterion 5). The page
	 * is only read. Returns false if the page has no script data or anything differs.
	 */
	TNWKRENDER_API bool MatchesPage(const FString& Html, TArray<FString>& OutDifferences);
}
