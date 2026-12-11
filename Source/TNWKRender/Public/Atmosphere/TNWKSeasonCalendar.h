#pragma once

#include "CoreMinimal.h"
#include "Atmosphere/TNWKAtmosphereTypes.h"
#include "TNWKSeasonCalendar.generated.h"

/** A half-open date range [From, To) that takes a set season regardless of month. */
USTRUCT(BlueprintType)
struct TNWKRENDER_API FTNWKSeasonDateOverride
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Season")
	FTNWKAtmosphereDate From;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Season")
	FTNWKAtmosphereDate To;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Season")
	ETNWKSeasonProfileId Season = ETNWKSeasonProfileId::Spring;

	/** Where the range comes from, for reviewers. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Season")
	FString Source;
};

/**
 * The director's fallback season picker until US-WLD-05's Season Controller lands (US-REN-01 technical
 * approach): months from `world-state/data/calendar.json` `seasons`, plus date overrides from
 * WORLD_STREAMING_ARCHITECTURE.md §6. Weights are a box filter of ±BlendHalfWindowDays over the
 * calendar, so mid-season dates take one profile at weight 1 and boundary dates mix two. The story
 * date only changes under cover, so any change still shows as a cut (D-WS-04).
 */
USTRUCT(BlueprintType)
struct TNWKRENDER_API FTNWKSeasonCalendar
{
	GENERATED_BODY()

	FTNWKSeasonCalendar();

	/** Twelve entries, January first. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Season", EditFixedSize)
	TArray<ETNWKSeasonProfileId> MonthSeasons;

	/** Checked in order before the month table; the first match wins. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Season")
	TArray<FTNWKSeasonDateOverride> DateOverrides;

	/** 0 gives a pure cut at season boundaries. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Season", meta = (ClampMin = "0", ClampMax = "45"))
	int32 BlendHalfWindowDays = 7;

	ETNWKSeasonProfileId ResolveSeason(const FTNWKAtmosphereDate& Date) const;

	/** Fills OutWeights (TNWKSeasonProfileCount entries, summing to 1). Returns false for an invalid date. */
	bool ComputeWeights(const FTNWKAtmosphereDate& Date, float* OutWeights) const;
};
