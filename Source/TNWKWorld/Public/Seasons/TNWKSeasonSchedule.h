#pragma once

#include "CoreMinimal.h"
#include "Seasons/TNWKStoryCalendar.h"
#include "TNWKSeasonSchedule.generated.h"

/** The valley's ground and plant colours for one season (linear), for grey-box sets and terrain tints. */
USTRUCT(BlueprintType)
struct TNWKWORLD_API FTNWKSeasonPalette
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TNWK|Season")
    FLinearColor Ground = FLinearColor(0.23f, 0.19f, 0.13f);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TNWK|Season")
    FLinearColor Road = FLinearColor(0.32f, 0.27f, 0.19f);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TNWK|Season")
    FLinearColor Grass = FLinearColor(0.17f, 0.22f, 0.09f);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TNWK|Season")
    FLinearColor Scrub = FLinearColor(0.16f, 0.20f, 0.10f);

    /** Aspen leaves; bare bark in winter. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TNWK|Season")
    FLinearColor Aspen = FLinearColor(0.15f, 0.25f, 0.08f);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TNWK|Season")
    FLinearColor Conifer = FLinearColor(0.06f, 0.10f, 0.05f);

    /** Lying snow the season brings by itself, 0 to 1 (`S_Snowpack`); the Weather Controller's SnowAmount adds to it. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TNWK|Season", meta = (ClampMin = "0", ClampMax = "1"))
    float SnowCover = 0.0f;

    /** Colour with this season's snow, and the weather's SnowAmount, lying on it. */
    FLinearColor UnderSnow(const FLinearColor& Colour, float SnowAmount = 0.0f) const;
};

/** Everything the season decides. Derived from the story date; never saved. */
USTRUCT(BlueprintType)
struct TNWKWORLD_API FTNWKSeasonState
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "TNWK|Season")
    ETNWKWorldSeason Season = ETNWKWorldSeason::Spring;

    /** The profile leans this far (0 to 1) toward LeansTo: late summer into early autumn in Chapter 4. */
    UPROPERTY(BlueprintReadOnly, Category = "TNWK|Season")
    ETNWKWorldSeason LeansTo = ETNWKWorldSeason::Spring;

    UPROPERTY(BlueprintReadOnly, Category = "TNWK|Season")
    float Lean = 0.0f;

    /** `MPC_World.FoliageSeason`: 0 spring, 0.33 summer, 0.66 autumn, 1 winter. */
    UPROPERTY(BlueprintReadOnly, Category = "TNWK|Season")
    float FoliageSeason = 0.0f;

    /** `MPC_World.AspenGold`. */
    UPROPERTY(BlueprintReadOnly, Category = "TNWK|Season")
    float AspenGold = 0.0f;

    /** Multiplier on the profile's aerosol haze (Chapter 3's heat haze). */
    UPROPERTY(BlueprintReadOnly, Category = "TNWK|Season")
    float HazeScale = 1.0f;

    UPROPERTY(BlueprintReadOnly, Category = "TNWK|Season")
    FTNWKSeasonPalette Palette;

    bool IsWinter() const { return Season == ETNWKWorldSeason::Winter; }
    bool LooksLike(const FTNWKSeasonState& Other) const
    {
        return Season == Other.Season && LeansTo == Other.LeansTo && Lean == Other.Lean && HazeScale == Other.HazeScale;
    }
};

/** The §6 table as code: chapter windows come from the calendar, the profile per chapter from the architecture. */
class TNWKWORLD_API FTNWKSeasonSchedule
{
public:
    /**
     * The season at a story date. RunningMission matters only where the table names missions: C5_01 is autumn, C5_02 to
     * C5_05 are winter, E03 is autumn. Pass NAME_None between missions.
     */
    static FTNWKSeasonState Resolve(const FTNWKStoryCalendar& Calendar, const FDateTime& Date, FName RunningMission);

    /** `S_Leaf`, or `S_Bare` with `S_Snowpack`; sorted by name, as the resolver expects. */
    static void GetSeasonLayers(const FTNWKSeasonState& State, TArray<FName, TInlineAllocator<4>>& OutLayers);

    static FTNWKSeasonPalette MakePalette(ETNWKWorldSeason Season);
};
