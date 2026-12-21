// The Names We Keep: an unofficial fan concept. Original work.
// US-AI-01 automation tests: schedule resolution by hour, season and story; determinism; yielding to a
// mission; fallback when the player uses a slot; significance tiers; story changes out of sight; the
// supper refusal; and no allocation per tick. No world needed: the director runs on fakes.

#include "CoreMinimal.h"
#include "DailyLife/Tests/TNWKDailyLifeTestSupport.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DailyLife/TNWKDailyLifeDirector.h"
#include "DailyLife/TNWKScheduleResolver.h"
#include "Math/RandomStream.h"
#include "Misc/AutomationTest.h"

#define TNWK_DAILYLIFE_TEST_FLAGS (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

using namespace TNWK::DailyLife;
using namespace TNWK::DailyLife::Tests;

namespace
{


    struct FResolved
    {
        FName Activity;
        int32 BlockIndex = INDEX_NONE;
        int32 InstanceDay = 0;
        int32 Start = 0;
        int32 End = 0;
    };

    FResolved ResolveAt(const FTNWKResidentScheduleData& Data, TConstArrayView<uint64> Words, int32 Year, int32 Month, int32 Day, int32 Minute)
    {
        FTNWKStoryDate Date;
        Date.Year = Year;
        Date.Month = Month;
        Date.Day = Day;

        FTNWKScheduleQuery Query;
        Query.DayNumber = DayNumberFor(Date);
        Query.Season = SeasonForMonth(Month);
        Query.Minute = Minute;
        Query.ResidentSeed = StableNameHash(Data.ResidentId);

        FTNWKResolvedBlock Block;
        const bool bFound = ResolveBlock(Data, Query, Words, Block);
        FResolved Out;
        Out.BlockIndex = Block.BlockIndex;
        Out.InstanceDay = Block.InstanceDay;
        Out.Start = Block.StartMinute;
        Out.End = Block.EndMinute;
        Out.Activity = bFound ? Data.Blocks[Block.BlockIndex].Activity : Data.DefaultActivity;
        return Out;
    }

    TArray<uint64> AllOpen(const FTNWKResidentScheduleData& Data)
    {
        TArray<uint64> Words;
        Words.Init(~uint64(0), GateWordCount(Data));
        return Words;
    }

    TArray<uint64> GatesFor(const FTNWKResidentScheduleData& Data, const ITNWKDailyLifeStoryView& Story)
    {
        TArray<uint64> Words;
        Words.SetNumZeroed(GateWordCount(Data));
        ComputeGateWords(Data, Story, Words);
        return Words;
    }

    FTNWKDailyLifeViewer MakeViewer(const FVector& Location, const FVector& Forward)
    {
        FTNWKDailyLifeViewer Viewer;
        Viewer.ViewLocation = Location;
        Viewer.ViewForward = Forward.GetSafeNormal();
        Viewer.ViewConeCos = FMath::Cos(FMath::DegreesToRadians(55.0f));
        Viewer.PlayerLocation = Location;
        Viewer.bValid = true;
        return Viewer;
    }

    /** A director wired to fakes. */
    struct FRig
    {
        TSharedPtr<FFakeClock> Clock = MakeShared<FFakeClock>();
        TSharedPtr<FFakeStory> Story = MakeShared<FFakeStory>();
        TSharedPtr<FFakeObjects> Objects = MakeShared<FFakeObjects>();
        TArray<FTNWKStoryReactionRule> Rules;
        FTNWKDailyLifeDirector Director;

        explicit FRig(bool bWithObjects = true)
        {
            ReferenceObjects(*Objects);
            ReferenceRules(Rules);
            Director.SetClock(Clock);
            Director.SetStoryView(Story);
            if (bWithObjects)
            {
                Director.SetObjectProvider(Objects);
            }
            Director.SetReactionRules(Rules);
        }

        void Run(float Seconds, float Step = 0.1f)
        {
            for (float Elapsed = 0.0f; Elapsed < Seconds - KINDA_SMALL_NUMBER; Elapsed += Step)
            {
                Director.Tick(Step);
            }
        }
    };
}

// ---- Schedule resolution -------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKDailyLifeResolveHourSeasonTest, "TNWK.AI.Schedule.HourAndSeason", TNWK_DAILYLIFE_TEST_FLAGS)

bool FTNWKDailyLifeResolveHourSeasonTest::RunTest(const FString& Parameters)
{
    TestTrue(TEXT("December is winter"), SeasonForMonth(12) == ETNWKSeason::Winter);
    TestTrue(TEXT("March is spring"), SeasonForMonth(3) == ETNWKSeason::Spring);
    TestTrue(TEXT("June is summer"), SeasonForMonth(6) == ETNWKSeason::Summer);
    TestTrue(TEXT("September is autumn"), SeasonForMonth(9) == ETNWKSeason::Autumn);

    const FTNWKResidentScheduleData Data = June();
    const TArray<uint64> Words = AllOpen(Data);

    TestEqual(TEXT("Summer 07:00: June is at the tubs"), ResolveAt(Data, Words, 1903, 7, 1, Hours(7)).Activity, FName(TEXT("work.tubs")));
    TestEqual(TEXT("Winter 07:00: the tubs have not started"), ResolveAt(Data, Words, 1903, 12, 10, Hours(7)).Activity, FName(TEXT("idle")));
    const FResolved Winter = ResolveAt(Data, Words, 1903, 12, 10, Hours(9));
    TestEqual(TEXT("Winter 09:00: the tubs"), Winter.Activity, FName(TEXT("work.tubs")));
    TestEqual(TEXT("Winter uses the cold-season block"), Winter.BlockIndex, 1);
    TestEqual(TEXT("Summer 11:30: the tubs are done"), ResolveAt(Data, Words, 1903, 7, 1, Hours(11, 30)).Activity, FName(TEXT("idle")));
    TestEqual(TEXT("18:30: supper"), ResolveAt(Data, Words, 1903, 7, 1, Hours(18, 30)).Activity, FName(TEXT("meal.supper")));

    const int32 DayNumber = DayNumberFor(MakeDate(1903, 7, 1));
    const FResolved Night = ResolveAt(Data, Words, 1903, 7, 1, Hours(2));
    TestEqual(TEXT("02:00: asleep"), Night.Activity, FName(TEXT("sleep")));
    TestEqual(TEXT("02:00 belongs to the block that began the evening before"), Night.InstanceDay, DayNumber - 1);
    const FResolved Evening = ResolveAt(Data, Words, 1903, 7, 1, Hours(22));
    TestEqual(TEXT("22:00: asleep, tonight's block"), Evening.InstanceDay, DayNumber);
    TestEqual(TEXT("Day numbers count from 1903-01-01"), DayNumberFor(MakeDate(1903, 1, 2)), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKDailyLifeVariationTest, "TNWK.AI.Schedule.VariationWithinTwentyPercent", TNWK_DAILYLIFE_TEST_FLAGS)

bool FTNWKDailyLifeVariationTest::RunTest(const FString& Parameters)
{
    const FTNWKResidentScheduleData Data = June(0.2f);
    const uint32 Seed = StableNameHash(Data.ResidentId);
    int32 Moved = 0;
    for (int32 DayNumber = 100; DayNumber < 100 + 730; ++DayNumber)
    {
        for (int32 Index = 0; Index < Data.Blocks.Num(); ++Index)
        {
            const FTNWKScheduleBlock& Block = Data.Blocks[Index];
            const int32 Nominal = (Block.EndMinute - Block.StartMinute + TNWKMinutesPerDay) % TNWKMinutesPerDay;
            int32 Start = 0;
            int32 End = 0;
            EffectiveWindow(Block, Index, DayNumber, Seed, Data.VariationFraction, Start, End);
            const float Limit = 0.2f * Nominal + 1.0f;
            if (FMath::Abs((End - Start) - Nominal) > Limit || FMath::Abs(Start - Block.StartMinute) > 0.5f * Limit)
            {
                AddError(FString::Printf(TEXT("Block %d on day %d varies beyond 20%%: %d-%d against %d-%d."),
                    Index, DayNumber, Start, End, Block.StartMinute, Block.StartMinute + Nominal));
                return false;
            }
            Moved += Start != Block.StartMinute ? 1 : 0;
        }
    }
    TestTrue(TEXT("The date seed actually varies routines"), Moved > 100);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKDailyLifeStoryGateTest, "TNWK.AI.Schedule.StoryGates", TNWK_DAILYLIFE_TEST_FLAGS)

bool FTNWKDailyLifeStoryGateTest::RunTest(const FString& Parameters)
{
    FFakeStory Story;
    Story.SetBeat(TEXT("C1_03+"));
    const FTNWKResidentScheduleData NellData = Nell();
    TestEqual(TEXT("Before C1_04 Nell keeps the accounts in the afternoon"),
        ResolveAt(NellData, GatesFor(NellData, Story), 1903, 5, 20, Hours(14)).Activity, FName(TEXT("work.accounts")));
    Story.SetBeat(TEXT("C1_04"));
    TestEqual(TEXT("From C1_04 Nell is at the press"),
        ResolveAt(NellData, GatesFor(NellData, Story), 1903, 5, 20, Hours(14)).Activity, FName(TEXT("work.press")));
    TestEqual(TEXT("Mornings stay on the accounts"),
        ResolveAt(NellData, GatesFor(NellData, Story), 1903, 5, 20, Hours(9)).Activity, FName(TEXT("work.accounts")));

    const FTNWKResidentScheduleData BeaData = Bea();
    TestTrue(TEXT("Bea is on the roster before her death"), EvaluateGate(BeaData.Presence, Story));
    Story.AddFact(TEXT("bea.died"));
    TestFalse(TEXT("Bea leaves the roster at bea.died"), EvaluateGate(BeaData.Presence, Story));

    const FTNWKResidentScheduleData JuneData = June();
    Story.SetBeat(TEXT("C1_01+"));
    TestTrue(TEXT("The Prices live in Mercy before C1_02"), EvaluateGate(JuneData.Presence, Story));
    Story.SetBeat(TEXT("C1_02"));
    TestFalse(TEXT("The Prices are gone from C1_02 ([P01, C1_02))"), EvaluateGate(JuneData.Presence, Story));

    FTNWKStoryGate Unknown;
    Unknown.FromBeat = FName(TEXT("C9_99"));
    TestFalse(TEXT("An unknown beat closes the gate"), EvaluateGate(Unknown, Story));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKDailyLifeDeterminismTest, "TNWK.AI.Schedule.Determinism", TNWK_DAILYLIFE_TEST_FLAGS)

bool FTNWKDailyLifeDeterminismTest::RunTest(const FString& Parameters)
{
    // 1,000 random beat, date and minute samples resolve identically from independently built inputs,
    // as after a save and load (US-AI-01 test plan).
    const TCHAR* const Beats[] = { TEXT("P01"), TEXT("C1_04"), TEXT("C2_03"), TEXT("C3_02"), TEXT("C4_04"), TEXT("C4_04+"), TEXT("C5_02"), TEXT("E01") };
    TArray<FTNWKResidentScheduleData> Residents = { June(0.15f), Tom(0.15f), Nell(0.15f), Bea(0.15f), Rosa(0.15f) };

    FRandomStream Random(1903);
    for (int32 Sample = 0; Sample < 1000; ++Sample)
    {
        const FTNWKResidentScheduleData& Data = Residents[Random.RandRange(0, Residents.Num() - 1)];
        const TCHAR* Beat = Beats[Random.RandRange(0, static_cast<int32>(UE_ARRAY_COUNT(Beats)) - 1)];
        const int32 Month = Random.RandRange(1, 12);
        const int32 Day = Random.RandRange(1, 28);
        const int32 Minute = Random.RandRange(0, TNWKMinutesPerDay - 1);

        FFakeStory First;
        First.SetBeat(Beat);
        FFakeStory Second;
        Second.SetBeat(Beat);
        const FTNWKResidentScheduleData Copy = Data;

        const FResolved A = ResolveAt(Data, GatesFor(Data, First), 1903, Month, Day, Minute);
        const FResolved B = ResolveAt(Copy, GatesFor(Copy, Second), 1903, Month, Day, Minute);
        if (A.BlockIndex != B.BlockIndex || A.InstanceDay != B.InstanceDay || A.Start != B.Start || A.End != B.End || A.Activity != B.Activity)
        {
            AddError(FString::Printf(TEXT("Sample %d (%s, %s, 1903-%02d-%02d %d) resolved differently."),
                Sample, *Data.ResidentId.ToString(), Beat, Month, Day, Minute));
            return false;
        }
    }
    return true;
}

// ---- Director ------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKDailyLifeYieldToMissionTest, "TNWK.AI.DailyLife.YieldToMission", TNWK_DAILYLIFE_TEST_FLAGS)

bool FTNWKDailyLifeYieldToMissionTest::RunTest(const FString& Parameters)
{
    FRig Rig;
    Rig.Clock->Set(1903, 5, 10, Hours(9));
    Rig.Story->SetBeat(TEXT("C1_01"));

    FFakeAgent JuneAgent(June());
    FTNWKResidentScheduleData OtherData = June();
    OtherData.ResidentId = FName(TEXT("test.launderer"));
    OtherData.Presence = FTNWKStoryGate();
    FFakeAgent Other(OtherData);

    TestTrue(TEXT("June registers"), Rig.Director.RegisterAgent(&JuneAgent));
    Rig.Run(0.2f);
    const FTNWKActivityOrder* Order = Rig.Director.FindCurrentOrder(FName(TEXT("june")));
    if (!TestNotNull(TEXT("June has an order"), Order))
    {
        return false;
    }
    TestEqual(TEXT("June is at the tubs"), Order->Activity, FName(TEXT("work.tubs")));
    TestTrue(TEXT("June holds the tub slot"), Order->Slot.IsValid());

    TestTrue(TEXT("A second launderer registers"), Rig.Director.RegisterAgent(&Other));
    Rig.Run(1.2f);
    TestTrue(TEXT("The tub is taken: the second launderer takes the fallback"), Other.Last.Source == ETNWKOrderSource::Fallback);

    const int32 Token = Rig.Director.PushYield(FName(TEXT("june")), ETNWKYieldReason::Mission);
    TestTrue(TEXT("Yield token issued"), Token != 0);
    TestTrue(TEXT("June is told to yield"), JuneAgent.bYielded);
    TestNull(TEXT("A mission frees June's order and slot"), Rig.Director.FindCurrentOrder(FName(TEXT("june"))));

    const int32 OrdersBefore = JuneAgent.Orders;
    Rig.Run(2.5f);
    TestEqual(TEXT("A yielded resident gets no orders"), JuneAgent.Orders, OrdersBefore);
    TestTrue(TEXT("The freed tub goes to the other launderer"), Other.Last.Source == ETNWKOrderSource::Schedule);
    TestTrue(TEXT("The other launderer now holds the slot"), Other.Last.Slot.IsValid());

    TestTrue(TEXT("Yield popped"), Rig.Director.PopYield(Token));
    TestFalse(TEXT("June is released"), JuneAgent.bYielded);
    Rig.Run(0.2f);
    TestTrue(TEXT("June resumes with a new order"), JuneAgent.Orders > OrdersBefore);
    TestTrue(TEXT("June resumes on the fallback because the tub is in use"), JuneAgent.Last.Source == ETNWKOrderSource::Fallback);

    const int32 Conversation = Rig.Director.PushYield(FName(TEXT("test.launderer")), ETNWKYieldReason::Conversation);
    TestNotNull(TEXT("A conversation keeps the resident's order and slot"), Rig.Director.FindCurrentOrder(FName(TEXT("test.launderer"))));
    Rig.Director.PopYield(Conversation);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKDailyLifeExternalUseTest, "TNWK.AI.DailyLife.FallbackWhenPlayerUsesSlot", TNWK_DAILYLIFE_TEST_FLAGS)

bool FTNWKDailyLifeExternalUseTest::RunTest(const FString& Parameters)
{
    FRig Rig;
    Rig.Clock->Set(1903, 5, 10, Hours(9));
    Rig.Story->SetBeat(TEXT("C1_01"));
    FFakeAgent JuneAgent(June());
    Rig.Director.RegisterAgent(&JuneAgent);
    Rig.Run(0.2f);
    TestTrue(TEXT("June starts on the tub"), JuneAgent.Last.Source == ETNWKOrderSource::Schedule);

    // The player starts using the tub June's block needs (criterion 2: fallback within 2 s).
    Rig.Objects->External.Add(JuneAgent.Last.Slot);
    float Waited = 0.0f;
    while (JuneAgent.Last.Source != ETNWKOrderSource::Fallback && Waited < 2.0f)
    {
        Rig.Director.Tick(0.1f);
        Waited += 0.1f;
    }
    TestEqual(TEXT("June takes her fallback"), JuneAgent.Last.Activity, FName(TEXT("work.mending")));
    TestTrue(TEXT("Within 2 s"), Waited <= 2.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKDailyLifeSignificanceTest, "TNWK.AI.DailyLife.SignificanceTiers", TNWK_DAILYLIFE_TEST_FLAGS)

bool FTNWKDailyLifeSignificanceTest::RunTest(const FString& Parameters)
{
    FRig Rig(false);
    Rig.Clock->Set(1903, 6, 20, Hours(10));
    Rig.Story->SetBeat(TEXT("C2_02"));
    Rig.Director.SetViewer(MakeViewer(FVector::ZeroVector, FVector::ForwardVector));

    FTNWKResidentScheduleData NearData = Rosa();
    FTNWKResidentScheduleData FrontData = Rosa();
    FrontData.ResidentId = FName(TEXT("test.front"));
    FTNWKResidentScheduleData BehindData = Rosa();
    BehindData.ResidentId = FName(TEXT("test.behind"));
    FTNWKResidentScheduleData FarData = Rosa();
    FarData.ResidentId = FName(TEXT("test.far"));

    FFakeAgent Near(NearData, FVector(1000.0, 0.0, 0.0));     // 10 m: every frame
    FFakeAgent Front(FrontData, FVector(5000.0, 0.0, 0.0));   // 50 m, on screen: 4 Hz
    FFakeAgent Behind(BehindData, FVector(-5000.0, 0.0, 0.0)); // 50 m, off screen: 1 Hz
    FFakeAgent Far(FarData, FVector(-20000.0, 0.0, 0.0));      // 200 m, off screen: frozen
    Rig.Director.RegisterAgent(&Near);
    Rig.Director.RegisterAgent(&Front);
    Rig.Director.RegisterAgent(&Behind);
    Rig.Director.RegisterAgent(&Far);

    for (int32 Frame = 0; Frame < 60; ++Frame)
    {
        Rig.Director.Tick(1.0f / 30.0f);
    }

    TestTrue(TEXT("Near tier"), Rig.Director.GetTier(FName(TEXT("rosa"))) == ETNWKSignificanceTier::Full);
    TestTrue(TEXT("Front tier"), Rig.Director.GetTier(FName(TEXT("test.front"))) == ETNWKSignificanceTier::ReducedOnScreen);
    TestTrue(TEXT("Behind tier"), Rig.Director.GetTier(FName(TEXT("test.behind"))) == ETNWKSignificanceTier::ReducedOffScreen);
    TestTrue(TEXT("Far tier"), Rig.Director.GetTier(FName(TEXT("test.far"))) == ETNWKSignificanceTier::Frozen);

    TestEqual(TEXT("Within 15 m: every frame for 2 s"), Near.Updates, 60);
    TestTrue(FString::Printf(TEXT("On screen beyond 15 m: about 4 Hz (%d updates in 2 s)"), Front.Updates), Front.Updates >= 8 && Front.Updates <= 10);
    TestTrue(FString::Printf(TEXT("Off screen: about 1 Hz (%d updates in 2 s)"), Behind.Updates), Behind.Updates >= 2 && Behind.Updates <= 3);
    TestEqual(TEXT("Off screen beyond 120 m: no update"), Far.Updates, 0);

    // The far resident comes within 120 m while unseen: it stands where its schedule puts it.
    Rig.Director.SetObjectProvider(Rig.Objects);
    Far.Location = FVector(-9000.0, 0.0, 0.0);
    Rig.Director.Tick(1.0f / 30.0f);
    TestEqual(TEXT("Thawed resident placed once, unseen"), Far.Placements, 1);
    TestTrue(TEXT("Placed at its block's slot or place, not where it froze"), !Far.Location.Equals(FVector(-9000.0, 0.0, 0.0)));
    TestEqual(TEXT("A seen resident is never placed"), Front.Placements, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKDailyLifeOutOfSightTest, "TNWK.AI.DailyLife.StoryChangesOutOfSight", TNWK_DAILYLIFE_TEST_FLAGS)

bool FTNWKDailyLifeOutOfSightTest::RunTest(const FString& Parameters)
{
    FRig Rig(false);
    Rig.Clock->Set(1903, 9, 2, Hours(10));
    Rig.Story->SetBeat(TEXT("C4_03"));
    Rig.Director.SetViewer(MakeViewer(FVector::ZeroVector, FVector::ForwardVector));

    FFakeAgent BeaAgent(Bea(), FVector(5000.0, 0.0, 0.0));
    Rig.Director.RegisterAgent(&BeaAgent);
    Rig.Run(1.0f);
    TestTrue(TEXT("Bea is present"), BeaAgent.bPresent);

    Rig.Story->AddFact(TEXT("bea.died"));
    Rig.Run(3.0f);
    TestEqual(TEXT("In view, the roster change waits (D-WS-04)"), BeaAgent.PresenceChanges, 0);
    TestTrue(TEXT("Still on the roster while seen"), Rig.Director.IsOnRoster(FName(TEXT("bea"))));

    Rig.Director.SetViewer(MakeViewer(FVector::ZeroVector, -FVector::ForwardVector));
    Rig.Run(1.2f);
    TestFalse(TEXT("Out of view, she leaves the roster"), BeaAgent.bPresent);
    TestFalse(TEXT("The roster agrees"), Rig.Director.IsOnRoster(FName(TEXT("bea"))));

    // Cover applies a change even in view. Tom needs his stove: without objects he falls back to the prep bench.
    Rig.Director.SetObjectProvider(Rig.Objects);
    FFakeAgent TomAgent(Tom(), FVector(5000.0, 100.0, 0.0));
    Rig.Director.SetViewer(MakeViewer(FVector::ZeroVector, FVector::ForwardVector));
    Rig.Director.RegisterAgent(&TomAgent);
    Rig.Clock->Minute = Hours(17);
    Rig.Run(1.0f);
    Rig.Story->SetBeat(TEXT("C4_04"));
    Rig.Run(2.0f);
    TestEqual(TEXT("Seen: Tom's routine has not changed yet"), TomAgent.Last.Activity, FName(TEXT("cook.supper")));
    Rig.Director.SetCoverActive(true);
    Rig.Run(0.5f);
    Rig.Director.SetCoverActive(false);
    TestEqual(TEXT("Under cover, C4_04: Tom cannot begin his usual supper routine"), TomAgent.Last.Activity, FName(TEXT("stand.at_stove")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKDailyLifeRefusalTest, "TNWK.AI.DailyLife.SupperRefusal", TNWK_DAILYLIFE_TEST_FLAGS)

bool FTNWKDailyLifeRefusalTest::RunTest(const FString& Parameters)
{
    // ack.supper.refusal: exactly one resident eats standing apart at the next supper, and loading the same
    // save twice (here: two directors, residents registered in opposite orders) picks the same person.
    const FTNWKStoryDate AckDate = MakeDate(1903, 6, 20);
    const int32 AckDay = DayNumberFor(AckDate);

    TArray<FTNWKResidentScheduleData> Data = { Tom(), Nell(), Rosa(), Bea() };
    FName Picked[2];
    for (int32 Run = 0; Run < 2; ++Run)
    {
        FRig Rig;
        Rig.Story->SetBeat(TEXT("C2_02"));
        Rig.Story->AddAck(TEXT("ack.supper.refusal"), 7, AckDay, Hours(10));
        Rig.Clock->Set(1903, 6, 20, Hours(18, 30));

        TArray<TUniquePtr<FFakeAgent>> Agents;
        for (int32 Index = 0; Index < Data.Num(); ++Index)
        {
            const int32 Source = Run == 0 ? Index : Data.Num() - 1 - Index;
            Agents.Add(MakeUnique<FFakeAgent>(Data[Source]));
            Rig.Director.RegisterAgent(Agents.Last().Get());
        }
        Rig.Run(1.2f);

        int32 Apart = 0;
        for (const TUniquePtr<FFakeAgent>& Agent : Agents)
        {
            if (Agent->Last.Activity == FName(TEXT("meal.eat_standing_apart")))
            {
                ++Apart;
                Picked[Run] = Agent->Data.ResidentId;
                TestEqual(TEXT("Eats apart from the table"), Agent->Last.Place, FName(TEXT("mercy.yard.apart")));
            }
        }
        TestEqual(TEXT("Exactly one resident refuses the table"), Apart, 1);

        // The next day's supper is ordinary again.
        Rig.Clock->Set(1903, 6, 21, Hours(18, 30));
        Rig.Run(1.2f);
        int32 ApartNextDay = 0;
        for (const TUniquePtr<FFakeAgent>& Agent : Agents)
        {
            ApartNextDay += Agent->Last.Activity == FName(TEXT("meal.eat_standing_apart")) ? 1 : 0;
        }
        TestEqual(TEXT("Only the next supper"), ApartNextDay, 0);
    }
    TestEqual(TEXT("The same resident on both loads"), Picked[0], Picked[1]);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKDailyLifeNoAllocationTest, "TNWK.AI.DailyLife.NoAllocationPerTick", TNWK_DAILYLIFE_TEST_FLAGS)

bool FTNWKDailyLifeNoAllocationTest::RunTest(const FString& Parameters)
{
    FRig Rig;
    Rig.Story->SetBeat(TEXT("C2_02"));
    Rig.Clock->Set(1903, 6, 20, Hours(5));

    // Twenty residents (criterion 7's count), more than the table seats, so slots contend at supper.
    TArray<FTNWKResidentScheduleData> Base = { Tom(0.15f), Nell(0.15f), Rosa(0.15f), Bea(0.15f) };
    TArray<TUniquePtr<FFakeAgent>> Agents;
    for (int32 Index = 0; Index < 20; ++Index)
    {
        FTNWKResidentScheduleData Data = Base[Index % Base.Num()];
        if (Index >= Base.Num())
        {
            Data.ResidentId = FName(*FString::Printf(TEXT("test.resident.%d"), Index));
        }
        const double Angle = Index * 0.7;
        Agents.Add(MakeUnique<FFakeAgent>(Data, FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0) * (500.0 + 700.0 * Index)));
        Rig.Director.RegisterAgent(Agents.Last().Get());
    }

    // Three game minutes a frame: a full day of block changes, meals and midnight per 480 frames.
    auto Advance = [&Rig](int32 Frame)
    {
        float Minute = Rig.Clock->Minute + 3.0f;
        if (Minute >= TNWKMinutesPerDay)
        {
            Minute -= TNWKMinutesPerDay;
            Rig.Clock->Date.Day += 1;
        }
        Rig.Clock->Minute = Minute;
        const double Yaw = Frame * 0.05;
        Rig.Director.SetViewer(MakeViewer(FVector::ZeroVector, FVector(FMath::Cos(Yaw), FMath::Sin(Yaw), 0.0)));
        Rig.Director.Tick(1.0f / 30.0f);
    };

    for (int32 Frame = 0; Frame < 600; ++Frame)
    {
        Advance(Frame);
    }

    const SIZE_T BytesBefore = Rig.Director.GetAllocatedBytes();
    const int32 LogBefore = Rig.Director.GetRoutineLogCount();
    FAllocationWindow Window;
    Window.Begin();
    for (int32 Frame = 600; Frame < 1200; ++Frame)
    {
        Advance(Frame);
    }
    const int32 Allocations = Window.End();
    const SIZE_T BytesAfter = Rig.Director.GetAllocatedBytes();

    TestTrue(TEXT("Orders changed during the window (the test exercised block changes)"),
        Rig.Director.GetRoutineLogCount() > LogBefore || LogBefore == FTNWKDailyLifeDirector::RoutineLogCapacity);
    TestEqual(TEXT("Director heap size unchanged across 600 ticks"), static_cast<int64>(BytesAfter), static_cast<int64>(BytesBefore));
    if (Window.Live())
    {
        TestEqual(TEXT("No game-thread allocation across 600 ticks"), Allocations, 0);
    }
    else
    {
        AddWarning(TEXT("The allocation counter is not on FMemory's path in this build; only the heap-size check ran."));
    }
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
