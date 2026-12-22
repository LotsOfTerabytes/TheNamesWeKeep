#include "Seasons/TNWKSeasonSchedule.h"

namespace TNWKSeasonScheduleRows
{
    const FName ChapterP(TEXT("P"));
    const FName Chapter1(TEXT("C1"));
    const FName Chapter2(TEXT("C2"));
    const FName Chapter3(TEXT("C3"));
    const FName Chapter4(TEXT("C4"));
    const FName Chapter5(TEXT("C5"));
    const FName Epilogue(TEXT("E"));

    /** §6: C5_01 is October 1903, C5_02 to C5_05 are November 1903 (first snow). */
    const FDateTime FirstSnow(1903, 11, 1);
    /** §6: late summer 1910, autumn for E03, whose window runs into October. */
    const FDateTime Autumn1910(1910, 10, 1);

    FTNWKSeasonState Make(ETNWKWorldSeason Season)
    {
        FTNWKSeasonState State;
        State.Season = Season;
        State.LeansTo = Season;
        State.Palette = FTNWKSeasonSchedule::MakePalette(Season);
        switch (Season)
        {
        case ETNWKWorldSeason::Summer: State.FoliageSeason = 0.33f; break;
        case ETNWKWorldSeason::Autumn: State.FoliageSeason = 0.66f; State.AspenGold = 1.0f; break;
        case ETNWKWorldSeason::Winter: State.FoliageSeason = 1.0f; break;
        case ETNWKWorldSeason::LateSummer1910: State.FoliageSeason = 0.45f; State.AspenGold = 0.25f; break;
        default: break;
        }
        return State;
    }

    FTNWKSeasonState Lean(ETNWKWorldSeason From, ETNWKWorldSeason To, float Amount)
    {
        FTNWKSeasonState State = Make(From);
        const FTNWKSeasonState Other = Make(To);
        State.LeansTo = To;
        State.Lean = Amount;
        State.FoliageSeason = FMath::Lerp(State.FoliageSeason, Other.FoliageSeason, Amount);
        State.AspenGold = FMath::Lerp(State.AspenGold, Other.AspenGold, Amount);
        FTNWKSeasonPalette& Colours = State.Palette;
        Colours.Ground = FMath::Lerp(Colours.Ground, Other.Palette.Ground, Amount);
        Colours.Road = FMath::Lerp(Colours.Road, Other.Palette.Road, Amount);
        Colours.Grass = FMath::Lerp(Colours.Grass, Other.Palette.Grass, Amount);
        Colours.Scrub = FMath::Lerp(Colours.Scrub, Other.Palette.Scrub, Amount);
        Colours.Aspen = FMath::Lerp(Colours.Aspen, Other.Palette.Aspen, Amount);
        Colours.Conifer = FMath::Lerp(Colours.Conifer, Other.Palette.Conifer, Amount);
        return State;
    }
}

FLinearColor FTNWKSeasonPalette::UnderSnow(const FLinearColor& Colour, float SnowAmount) const
{
    const float Cover = 1.0f - (1.0f - FMath::Clamp(SnowCover, 0.0f, 1.0f)) * (1.0f - FMath::Clamp(SnowAmount, 0.0f, 1.0f));
    return FMath::Lerp(Colour, FLinearColor(0.70f, 0.74f, 0.80f), Cover);
}

FTNWKSeasonPalette FTNWKSeasonSchedule::MakePalette(ETNWKWorldSeason Season)
{
    // Starting values for art review, made for this project. No colour here is in the ember range: that is the fire's.
    FTNWKSeasonPalette Colours;
    switch (Season)
    {
    case ETNWKWorldSeason::Summer:
        Colours.Ground = FLinearColor(0.27f, 0.22f, 0.14f);
        Colours.Road = FLinearColor(0.36f, 0.30f, 0.21f);
        Colours.Grass = FLinearColor(0.27f, 0.24f, 0.11f);
        Colours.Scrub = FLinearColor(0.18f, 0.19f, 0.10f);
        Colours.Aspen = FLinearColor(0.13f, 0.20f, 0.07f);
        break;
    case ETNWKWorldSeason::Autumn:
        Colours.Ground = FLinearColor(0.24f, 0.20f, 0.13f);
        Colours.Road = FLinearColor(0.31f, 0.26f, 0.18f);
        Colours.Grass = FLinearColor(0.30f, 0.25f, 0.12f);
        Colours.Scrub = FLinearColor(0.21f, 0.18f, 0.10f);
        Colours.Aspen = FLinearColor(0.52f, 0.40f, 0.08f);
        break;
    case ETNWKWorldSeason::Winter:
        Colours.Ground = FLinearColor(0.20f, 0.18f, 0.15f);
        Colours.Road = FLinearColor(0.26f, 0.24f, 0.21f);
        Colours.Grass = FLinearColor(0.24f, 0.22f, 0.16f);
        Colours.Scrub = FLinearColor(0.14f, 0.13f, 0.10f);
        Colours.Aspen = FLinearColor(0.42f, 0.42f, 0.38f);
        Colours.SnowCover = 0.45f;
        break;
    case ETNWKWorldSeason::LateSummer1910:
        Colours.Ground = FLinearColor(0.27f, 0.22f, 0.14f);
        Colours.Road = FLinearColor(0.35f, 0.29f, 0.20f);
        Colours.Grass = FLinearColor(0.31f, 0.27f, 0.13f);
        Colours.Scrub = FLinearColor(0.18f, 0.18f, 0.09f);
        Colours.Aspen = FLinearColor(0.23f, 0.25f, 0.08f);
        break;
    default:
        break; // Spring is the struct's own defaults.
    }
    return Colours;
}

FTNWKSeasonState FTNWKSeasonSchedule::Resolve(const FTNWKStoryCalendar& Calendar, const FDateTime& Date, FName RunningMission)
{
    using namespace TNWKSeasonScheduleRows;
    static const FName C5_01(TEXT("C5_01"));
    static const FName SnowMissions[] = { FName(TEXT("C5_02")), FName(TEXT("C5_03")), FName(TEXT("C5_04")), FName(TEXT("C5_05")) };
    static const FName E03(TEXT("E03"));

    const FTNWKStoryChapter* Chapter = Calendar.FindChapter(Date);
    const FName Id = Chapter ? Chapter->Id : NAME_None;

    if (Id == ChapterP || Id == Chapter1)
    {
        return Make(ETNWKWorldSeason::Spring);
    }
    if (Id == Chapter2)
    {
        return Make(ETNWKWorldSeason::Summer);
    }
    if (Id == Chapter3)
    {
        FTNWKSeasonState State = Make(ETNWKWorldSeason::Summer);
        State.HazeScale = 1.5f;
        return State;
    }
    if (Id == Chapter4)
    {
        return Lean(ETNWKWorldSeason::Summer, ETNWKWorldSeason::Autumn, 0.35f);
    }
    if (Id == Chapter5)
    {
        const bool bSnow = MakeArrayView(SnowMissions).Contains(RunningMission) || (RunningMission != C5_01 && Date >= FirstSnow);
        return Make(bSnow ? ETNWKWorldSeason::Winter : ETNWKWorldSeason::Autumn);
    }
    if (Id == Epilogue)
    {
        return Make(RunningMission == E03 || Date >= Autumn1910 ? ETNWKWorldSeason::Autumn : ETNWKWorldSeason::LateSummer1910);
    }
    // Chapter 6 (contained maps: windows and street views) and any date the calendar has no chapter for.
    return Make(Calendar.GetMonthSeason(Date.GetMonth()));
}

void FTNWKSeasonSchedule::GetSeasonLayers(const FTNWKSeasonState& State, TArray<FName, TInlineAllocator<4>>& OutLayers)
{
    static const FName Leaf(TEXT("S_Leaf"));
    static const FName Bare(TEXT("S_Bare"));
    static const FName Snowpack(TEXT("S_Snowpack"));
    if (State.IsWinter())
    {
        OutLayers.Add(Bare);
        OutLayers.Add(Snowpack);
    }
    else
    {
        OutLayers.Add(Leaf);
    }
}
