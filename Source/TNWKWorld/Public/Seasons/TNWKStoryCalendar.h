#pragma once

#include "CoreMinimal.h"
#include "Misc/DateTime.h"
#include "TNWKStoryCalendar.generated.h"

/**
 * The valley's season profiles (US-WLD-05, WORLD_STREAMING_ARCHITECTURE.md §6), in the order the Atmosphere Director
 * keeps its own. "World" in the name because ai-behaviour has a four-value season for schedules.
 */
UENUM(BlueprintType)
enum class ETNWKWorldSeason : uint8
{
    Spring,
    Summer,
    Autumn,
    Winter,
    LateSummer1910,
    Count UMETA(Hidden)
};

TNWKWORLD_API const TCHAR* LexToString(ETNWKWorldSeason Season);

/** One chapter of `world-state/data/calendar.json`: its date window and the weather it allows. */
struct TNWKWORLD_API FTNWKStoryChapter
{
    FName Id;
    FDateTime Earliest = FDateTime(0);
    FDateTime Latest = FDateTime(0);
    /** The calendar's own tags (`clear`, `heat_haze`, `storm` ...); TNWKClimate maps them to states. */
    TArray<FName> Weather;
};

/**
 * The parts of `world-state/data/calendar.json` the world reads: month seasons, chapter windows and allowed weather.
 * Read-only. The file is staged by TNWKStory; without it the month table keeps its defaults and there are no chapters.
 */
class TNWKWORLD_API FTNWKStoryCalendar
{
public:
    FTNWKStoryCalendar();

    /** The project's calendar, read once on first use. */
    static const FTNWKStoryCalendar& Get();

    /** Replaces everything from JSON text. On failure nothing changes. */
    bool LoadFromString(const FString& JsonText, FString& OutError);

    bool IsLoaded() const { return !Chapters.IsEmpty(); }
    const FDateTime& GetStartDate() const { return StartDate; }
    TConstArrayView<FTNWKStoryChapter> GetChapters() const { return Chapters; }
    const FTNWKStoryChapter* FindChapterById(FName Id) const;

    /** The chapter whose window holds Date, or the last one to have begun before it. Null without a calendar. */
    const FTNWKStoryChapter* FindChapter(const FDateTime& Date) const;

    /** Month 1 to 12, from the calendar's `seasons`. */
    ETNWKWorldSeason GetMonthSeason(int32 Month) const;

    /** YYYY-MM-DD. */
    static bool ParseDate(const FString& Text, FDateTime& OutDate);

private:
    FDateTime StartDate;
    ETNWKWorldSeason MonthSeasons[12];
    TArray<FTNWKStoryChapter> Chapters;
};
