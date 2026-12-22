// The Names We Keep: an unofficial fan concept. Original work.

#include "Wildlife/TNWKWildlifeTable.h"

const FTNWKWildlifeSeasonRow& FTNWKWildlifeSpecies::Row(ETNWKSeason Season) const
{
    switch (Season)
    {
    case ETNWKSeason::Winter: return Winter;
    case ETNWKSeason::Summer: return Summer;
    case ETNWKSeason::Autumn: return Autumn;
    default: return Spring;
    }
}

float FTNWKWildlifeSpecies::Activity(ETNWKWildlifeDayPart Part) const
{
    switch (Part)
    {
    case ETNWKWildlifeDayPart::Dawn: return Dawn;
    case ETNWKWildlifeDayPart::Dusk: return Dusk;
    case ETNWKWildlifeDayPart::Night: return Night;
    default: return Day;
    }
}

namespace TNWK::Wildlife
{
    TArray<FTNWKWildlifeSpecies> DefaultSpecies()
    {
        using FSeason = FTNWKWildlifeSeasonRow;
        const int32 Open = static_cast<int32>(ETNWKWildlifeHabitat::OpenGrass);
        const int32 Scrub = static_cast<int32>(ETNWKWildlifeHabitat::Scrub);
        const int32 Trees = static_cast<int32>(ETNWKWildlifeHabitat::TreeLine);
        const int32 Creek = static_cast<int32>(ETNWKWildlifeHabitat::Creek);
        const int32 Pool = static_cast<int32>(ETNWKWildlifeHabitat::Pool);
        const int32 High = static_cast<int32>(ETNWKWildlifeHabitat::HighCountry);

        TArray<FTNWKWildlifeSpecies> Rows;
        Rows.Reserve(10);
        const auto Add = [&Rows](const TCHAR* Id, ETNWKWildlifeBody Body, int32 Habitats) -> FTNWKWildlifeSpecies&
        {
            FTNWKWildlifeSpecies& Row = Rows.AddDefaulted_GetRef();
            Row.SpeciesId = FName(Id);
            Row.Body = Body;
            Row.Habitats = Habitats;
            return Row;
        };
        const auto Hours = [](FTNWKWildlifeSpecies& Row, float Dawn, float Day, float Dusk, float Night)
        {
            Row.Dawn = Dawn;
            Row.Day = Day;
            Row.Dusk = Dusk;
            Row.Night = Night;
        };
        const auto Nerves = [](FTNWKWildlifeSpecies& Row, float Alert, float Flee, float Distance)
        {
            Row.AlertRadius = Alert;
            Row.FleeRadius = Flee;
            Row.FleeDistance = Distance;
        };
        const auto Moves = [](FTNWKWildlifeSpecies& Row, float Walk, float Run, float Spread, float Draw, float Size)
        {
            Row.WalkSpeed = Walk;
            Row.RunSpeed = Run;
            Row.Spread = Spread;
            Row.DrawDistance = Draw;
            Row.Size = Size;
        };

        {
            FTNWKWildlifeSpecies& Row = Add(TEXT("mule_deer"), ETNWKWildlifeBody::Deer, Open | Scrub | Trees | Creek);
            Row.Winter = FSeason(0.9f, 4, 7); // They gather on the low ground in snow.
            Row.Spring = FSeason(0.9f, 2, 4);
            Row.Summer = FSeason(0.8f, 1, 3);
            Row.Autumn = FSeason(1.0f, 2, 5);
            Hours(Row, 1.0f, 0.35f, 1.0f, 0.4f);
            Nerves(Row, 7500.0f, 4200.0f, 15000.0f);
            Moves(Row, 115.0f, 1250.0f, 1100.0f, 30000.0f, 100.0f);
            Row.SummerYoung = 0.4f;
            Row.bHuntable = true;
        }
        {
            FTNWKWildlifeSpecies& Row = Add(TEXT("pronghorn"), ETNWKWildlifeBody::Pronghorn, Open);
            Row.Winter = FSeason(0.6f, 7, 12);
            Row.Spring = FSeason(0.5f, 4, 7);
            Row.Summer = FSeason(0.6f, 3, 6);
            Row.Autumn = FSeason(0.6f, 6, 10);
            Hours(Row, 0.8f, 1.0f, 0.7f, 0.1f);
            Nerves(Row, 13000.0f, 8000.0f, 24000.0f); // Long sight, and nothing here can catch them.
            Moves(Row, 125.0f, 1750.0f, 1500.0f, 32000.0f, 88.0f);
            Row.SummerYoung = 0.3f;
            Row.bHuntable = true;
        }
        {
            FTNWKWildlifeSpecies& Row = Add(TEXT("jackrabbit"), ETNWKWildlifeBody::Rabbit, Open | Scrub | Trees);
            Row.Winter = FSeason(0.7f, 1, 1);
            Row.Spring = FSeason(1.2f, 1, 3);
            Row.Summer = FSeason(1.2f, 1, 3);
            Row.Autumn = FSeason(1.0f, 1, 2);
            Hours(Row, 1.0f, 0.55f, 1.0f, 0.8f);
            Nerves(Row, 2300.0f, 1050.0f, 6500.0f);
            Moves(Row, 90.0f, 1350.0f, 500.0f, 9500.0f, 30.0f);
            Row.bHuntable = true;
        }
        {
            FTNWKWildlifeSpecies& Row = Add(TEXT("coyote"), ETNWKWildlifeBody::Coyote, Open | Scrub | Trees);
            Row.Winter = FSeason(0.35f, 1, 3);
            Row.Spring = FSeason(0.22f, 1, 1);
            Row.Summer = FSeason(0.22f, 1, 1);
            Row.Autumn = FSeason(0.28f, 1, 2);
            Hours(Row, 1.0f, 0.4f, 1.0f, 1.0f);
            Nerves(Row, 9000.0f, 3800.0f, 20000.0f);
            Moves(Row, 210.0f, 1300.0f, 500.0f, 22000.0f, 58.0f);
            Row.bPredator = true;
        }
        {
            FTNWKWildlifeSpecies& Row = Add(TEXT("mountain_lion"), ETNWKWildlifeBody::Lion, High);
            Row.Winter = FSeason(0.08f, 1, 1);
            Row.Spring = FSeason(0.06f, 1, 1);
            Row.Summer = FSeason(0.06f, 1, 1);
            Row.Autumn = FSeason(0.08f, 1, 1);
            Hours(Row, 1.0f, 0.2f, 1.0f, 1.0f);
            Nerves(Row, 11000.0f, 4500.0f, 24000.0f);
            Moves(Row, 150.0f, 1400.0f, 100.0f, 26000.0f, 72.0f);
            Row.bPredator = true;
        }
        {
            FTNWKWildlifeSpecies& Row = Add(TEXT("magpie"), ETNWKWildlifeBody::Songbird, Open | Scrub | Trees | Creek);
            Row.Winter = FSeason(1.0f, 2, 5);
            Row.Spring = FSeason(1.1f, 2, 4);
            Row.Summer = FSeason(1.1f, 3, 6);
            Row.Autumn = FSeason(1.0f, 3, 6);
            Hours(Row, 1.0f, 1.0f, 0.7f, 0.0f);
            Nerves(Row, 2600.0f, 1500.0f, 9000.0f);
            Moves(Row, 60.0f, 1000.0f, 420.0f, 13000.0f, 44.0f);
            Row.CruiseHeight = 900.0f;
        }
        {
            FTNWKWildlifeSpecies& Row = Add(TEXT("crow"), ETNWKWildlifeBody::Songbird, Open | Scrub | Trees);
            Row.Winter = FSeason(1.0f, 7, 14);
            Row.Spring = FSeason(0.7f, 3, 6);
            Row.Summer = FSeason(0.6f, 3, 6);
            Row.Autumn = FSeason(1.0f, 8, 16);
            Hours(Row, 1.0f, 0.9f, 1.0f, 0.0f);
            Nerves(Row, 3400.0f, 2100.0f, 12000.0f);
            Moves(Row, 55.0f, 1050.0f, 750.0f, 17000.0f, 46.0f);
            Row.CruiseHeight = 1500.0f;
        }
        {
            FTNWKWildlifeSpecies& Row = Add(TEXT("red_tailed_hawk"), ETNWKWildlifeBody::Raptor, Open | Scrub | Trees | High);
            Row.Winter = FSeason(0.2f, 1, 1);
            Row.Spring = FSeason(0.35f, 1, 2);
            Row.Summer = FSeason(0.35f, 1, 1);
            Row.Autumn = FSeason(0.35f, 1, 1);
            Hours(Row, 0.3f, 1.0f, 0.4f, 0.0f);
            Nerves(Row, 0.0f, 0.0f, 15000.0f);
            Moves(Row, 850.0f, 1300.0f, 1200.0f, 30000.0f, 58.0f);
            Row.CruiseHeight = 5200.0f;
        }
        {
            FTNWKWildlifeSpecies& Row = Add(TEXT("duck"), ETNWKWildlifeBody::Waterfowl, Creek | Pool);
            Row.Spring = FSeason(1.0f, 2, 5);
            Row.Summer = FSeason(1.0f, 3, 7);
            Row.Autumn = FSeason(1.0f, 6, 12);
            Hours(Row, 1.0f, 0.8f, 1.0f, 0.3f);
            Nerves(Row, 4200.0f, 2600.0f, 14000.0f);
            Moves(Row, 45.0f, 1500.0f, 500.0f, 16000.0f, 55.0f);
            Row.CruiseHeight = 1600.0f;
            Row.bLeavesWithSnow = true;
            Row.bHuntable = true;
        }
        {
            FTNWKWildlifeSpecies& Row = Add(TEXT("pool_fish"), ETNWKWildlifeBody::Fish, Pool);
            Row.Winter = FSeason(0.2f, 2, 3);
            Row.Spring = FSeason(1.0f, 3, 6);
            Row.Summer = FSeason(1.0f, 4, 8);
            Row.Autumn = FSeason(0.8f, 3, 6);
            Hours(Row, 1.0f, 1.0f, 1.0f, 0.2f);
            Nerves(Row, 700.0f, 350.0f, 900.0f);
            Moves(Row, 40.0f, 260.0f, 400.0f, 3500.0f, 38.0f);
        }
        return Rows;
    }

    ETNWKWildlifeDayPart DayPartFor(ETNWKSeason Season, float MinuteOfDay)
    {
        float DawnAt = 5.5f * 60.0f;
        float DuskAt = 18.0f * 60.0f;
        switch (Season)
        {
        case ETNWKSeason::Winter:
            DawnAt = 6.5f * 60.0f;
            DuskAt = 15.75f * 60.0f;
            break;
        case ETNWKSeason::Summer:
            DawnAt = 4.5f * 60.0f;
            DuskAt = 18.5f * 60.0f;
            break;
        case ETNWKSeason::Autumn:
            DuskAt = 16.75f * 60.0f;
            break;
        default:
            break;
        }
        if (MinuteOfDay < DawnAt || MinuteOfDay >= DuskAt + 150.0f) { return ETNWKWildlifeDayPart::Night; }
        if (MinuteOfDay < DawnAt + 150.0f) { return ETNWKWildlifeDayPart::Dawn; }
        return MinuteOfDay < DuskAt ? ETNWKWildlifeDayPart::Day : ETNWKWildlifeDayPart::Dusk;
    }

    float Presence(const FTNWKWildlifeSpecies& Species, ETNWKSeason Season, float MinuteOfDay, float SnowCover, float WeatherActivity)
    {
        if (Species.bLeavesWithSnow && SnowCover > 0.15f)
        {
            return 0.0f;
        }
        const float Weather = Species.Body == ETNWKWildlifeBody::Waterfowl ? FMath::Max(WeatherActivity, 0.7f) : WeatherActivity;
        return Species.Row(Season).Weight * Species.Activity(DayPartFor(Season, MinuteOfDay)) * Weather;
    }
}
