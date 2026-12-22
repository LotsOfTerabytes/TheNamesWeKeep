#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Seasons/TNWKSeasonSchedule.h"
#include "Seasons/TNWKStoryCalendar.h"
#include "Weather/TNWKClimate.h"
#include "Weather/TNWKWeatherSimulation.h"

// Headless: the simulation is a value type, so no world, no rendering.
#define TNWK_WEATHER_TEST_FLAGS (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

namespace TNWKWeatherTests
{
    FTNWKWeatherContext MakeContext(ETNWKWorldSeason Season, double ClockMinutes = 720.0)
    {
        FTNWKWeatherContext Context;
        Context.Season = Season;
        Context.ClockMinutes = ClockMinutes;
        return Context;
    }

    void Run(FTNWKWeatherSimulation& Simulation, FTNWKWeatherContext& Context, double Minutes)
    {
        Simulation.Advance(Minutes, Context);
        Context.ClockMinutes = FMath::Fmod(Context.ClockMinutes + Minutes, 1440.0);
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKWeatherClimateTest, "TNWK.World.Weather.Climate", TNWK_WEATHER_TEST_FLAGS)
bool FTNWKWeatherClimateTest::RunTest(const FString& Parameters)
{
    const FTNWKStoryCalendar& Calendar = FTNWKStoryCalendar::Get();
    if (!TestTrue(TEXT("calendar.json loads"), Calendar.IsLoaded()))
    {
        return false;
    }
    for (const FTNWKStoryChapter& Chapter : Calendar.GetChapters())
    {
        const FString Name = Chapter.Id.ToString();
        for (const FName& Tag : Chapter.Weather)
        {
            TestTrue(FString::Printf(TEXT("%s: tag %s maps to a state"), *Name, *Tag.ToString()), TNWKClimate::GetStatesForTag(Tag) != 0);
        }

        FTNWKWeatherContext Context = TNWKWeatherTests::MakeContext(FTNWKSeasonSchedule::Resolve(Calendar, Chapter.Earliest, NAME_None).Season);
        Context.Allowed = TNWKClimate::GetAllowedStates(&Chapter);
        const FTNWKClimateTable& Table = TNWKClimate::GetTable(Context.Season, Context.Region);
        FTNWKWeatherSimulation Simulation;
        Simulation.Start(1903, Context);

        // 1,000 days in five-minute steps; failures are counted, so one mistake is one line.
        int32 NotAllowed = 0;
        int32 BadSpells = 0;
        int32 BadChanges = 0;
        for (int32 Step = 0; Step < 288000; ++Step)
        {
            TNWKWeatherTests::Run(Simulation, Context, 5.0);
            const int32 State = static_cast<int32>(Simulation.GetState());
            const int32 Target = static_cast<int32>(Simulation.GetTarget());
            NotAllowed += (Context.Allowed & TNWKClimate::Bit(Simulation.GetState())) == 0 || Table.Weights[State] <= 0.0f ? 1 : 0;
            NotAllowed += (Context.Allowed & TNWKClimate::Bit(Simulation.GetTarget())) == 0 || Table.Weights[Target] <= 0.0f ? 1 : 0;
            if (Simulation.IsChanging())
            {
                const bool bStorm = Simulation.GetTarget() == ETNWKWeather::Thunderstorm;
                const double Shortest = bStorm ? FTNWKWeatherSimulation::MinStormBuildMinutes : FTNWKWeatherSimulation::MinChangeMinutes;
                const double Length = Simulation.GetChangeLength();
                BadChanges += Length < Shortest - 0.001 || Length > FTNWKWeatherSimulation::MaxChangeMinutes + 0.001 ? 1 : 0;
            }
            else
            {
                const double Length = Simulation.GetSpellLength();
                BadSpells += Length < Table.MinMinutes[State] - 0.001 || Length > Table.MaxMinutes[State] + 0.001 ? 1 : 0;
            }
        }
        TestEqual(FString::Printf(TEXT("%s: only allowed states occur"), *Name), NotAllowed, 0);
        TestEqual(FString::Printf(TEXT("%s: spells last as long as the table says"), *Name), BadSpells, 0);
        TestEqual(FString::Printf(TEXT("%s: changes take 20 to 40 minutes, storms at least 30"), *Name), BadChanges, 0);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKWeatherApproachTest, "TNWK.World.Weather.Approach", TNWK_WEATHER_TEST_FLAGS)
bool FTNWKWeatherApproachTest::RunTest(const FString& Parameters)
{
    FTNWKWeatherContext Context = TNWKWeatherTests::MakeContext(ETNWKWorldSeason::Spring);
    FTNWKWeatherSimulation Simulation;
    Simulation.SetNow(ETNWKWeather::Clear);
    Simulation.SetHeld(true);
    const FTNWKWeatherNow Before = Simulation.GetNow(Context);
    Simulation.Approach(ETNWKWeather::Rain, 10.0, 20.0);

    TNWKWeatherTests::Run(Simulation, Context, 9.0);
    TestFalse(TEXT("Nothing turns before its time"), Simulation.IsChanging());

    // 25% through: clouds have begun, wind and rain have not.
    TNWKWeatherTests::Run(Simulation, Context, 6.0);
    FTNWKWeatherNow Now = Simulation.GetNow(Context);
    TestTrue(TEXT("Clouds come first"), Now.CloudCover > Before.CloudCover + 0.05f);
    TestEqual(TEXT("The wind hasn't risen yet"), Now.WindStrength, Before.WindStrength);
    TestEqual(TEXT("No rain yet"), Now.RainRate, 0.0f);

    // 55%: the wind is up, still dry.
    TNWKWeatherTests::Run(Simulation, Context, 6.0);
    Now = Simulation.GetNow(Context);
    TestTrue(TEXT("Then the wind"), Now.WindStrength > Before.WindStrength + 0.02f);
    TestEqual(TEXT("Still dry"), Now.RainRate, 0.0f);

    TNWKWeatherTests::Run(Simulation, Context, 10.0);
    Now = Simulation.GetNow(Context);
    TestTrue(TEXT("Then the rain"), Now.State == ETNWKWeather::Rain && Now.IsRaining());

    TNWKWeatherTests::Run(Simulation, Context, 5000.0);
    TestTrue(TEXT("A held weather stays"), Simulation.GetState() == ETNWKWeather::Rain);
    Simulation.SetHeld(false);
    bool bChanged = false;
    for (int32 Step = 0; Step < 200 && !bChanged; ++Step)
    {
        TNWKWeatherTests::Run(Simulation, Context, 5.0);
        bChanged = Simulation.IsChanging();
    }
    TestTrue(TEXT("Let go, the weather changes by itself"), bChanged);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKWeatherSurfaceTest, "TNWK.World.Weather.Surface", TNWK_WEATHER_TEST_FLAGS)
bool FTNWKWeatherSurfaceTest::RunTest(const FString& Parameters)
{
    FTNWKWeatherContext Context = TNWKWeatherTests::MakeContext(ETNWKWorldSeason::Autumn);
    FTNWKWeatherSimulation Simulation;
    Simulation.SetHeld(true);
    Simulation.SetNow(ETNWKWeather::Rain);
    TNWKWeatherTests::Run(Simulation, Context, 30.0);
    TestTrue(TEXT("Half an hour of rain soaks the ground to 0.8"), Simulation.GetWetness() >= 0.8f);

    // Soaked, then sun at midday: down to 0.1 in 120 minutes, give or take 15.
    Context = TNWKWeatherTests::MakeContext(ETNWKWorldSeason::Autumn, 720.0);
    Simulation.SetNow(ETNWKWeather::Clear);
    Simulation.SetSurface(1.0f, 0.0f);
    double Minutes = 0.0;
    while (Simulation.GetWetness() > 0.1f && Minutes < 600.0)
    {
        TNWKWeatherTests::Run(Simulation, Context, 1.0);
        Minutes += 1.0;
    }
    TestTrue(FString::Printf(TEXT("Sun dries it in about two hours (%.0f minutes)"), Minutes), FMath::Abs(Minutes - 120.0) <= 15.0);

    Context = TNWKWeatherTests::MakeContext(ETNWKWorldSeason::Winter);
    Simulation.SetSurface(0.0f, 0.0f);
    Simulation.SetNow(ETNWKWeather::HeavySnow);
    TNWKWeatherTests::Run(Simulation, Context, 120.0);
    const float AfterTwoHours = Simulation.GetSnowAmount();
    TestTrue(TEXT("Snow builds up"), AfterTwoHours > 0.3f && AfterTwoHours < 0.7f);
    TestEqual(TEXT("Snow doesn't wet the ground"), Simulation.GetWetness(), 0.0f);

    Context = TNWKWeatherTests::MakeContext(ETNWKWorldSeason::Spring);
    Simulation.SetNow(ETNWKWeather::Clear);
    TNWKWeatherTests::Run(Simulation, Context, 60.0);
    TestTrue(TEXT("Warm air melts it"), Simulation.GetSnowAmount() < AfterTwoHours);
    TestTrue(TEXT("Melting wets the ground"), Simulation.GetWetness() > 0.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKWeatherSaveLoadTest, "TNWK.World.Weather.SaveLoad", TNWK_WEATHER_TEST_FLAGS)
bool FTNWKWeatherSaveLoadTest::RunTest(const FString& Parameters)
{
    FTNWKWeatherContext Context = TNWKWeatherTests::MakeContext(ETNWKWorldSeason::Autumn);
    FTNWKWeatherSimulation Original;
    Original.Start(77, Context);
    for (int32 Save = 0; Save < 20; ++Save)
    {
        TNWKWeatherTests::Run(Original, Context, 613.0);
        FTNWKWeatherSimulation Loaded;
        Loaded.Restore(Original.Save());

        const FTNWKWeatherNow A = Original.GetNow(Context);
        const FTNWKWeatherNow B = Loaded.GetNow(Context);
        TestTrue(TEXT("Same weather after loading"), A.State == B.State && A.Target == B.Target);
        TestEqual(TEXT("Same place in the change"), A.Transition, B.Transition, 0.001f);
        TestEqual(TEXT("Same cloud"), A.CloudCover, B.CloudCover, 0.001f);
        TestEqual(TEXT("Same wetness"), A.Wetness, B.Wetness, 0.001f);
        TestEqual(TEXT("Same snow"), A.SnowAmount, B.SnowAmount, 0.001f);

        // The seed holds the future too.
        FTNWKWeatherSimulation Ahead = Original;
        FTNWKWeatherContext AheadContext = Context;
        FTNWKWeatherContext LoadedContext = Context;
        TNWKWeatherTests::Run(Ahead, AheadContext, 2903.0);
        TNWKWeatherTests::Run(Loaded, LoadedContext, 2903.0);
        TestEqual(TEXT("The same forecast follows"), Loaded.Save().Seed, Ahead.Save().Seed);
    }
    return true;
}

#endif
