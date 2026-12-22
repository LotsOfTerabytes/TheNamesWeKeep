// The Names We Keep: unofficial fan concept. Automation `TNWK.Dialogue.Talk` (US-AUD-04). Headless.
#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Barks/TNWKBarkScheduler.h"
#include "Barks/TNWKConversationFocus.h"
#include "Barks/TNWKRidingTalk.h"
#include "Barks/TNWKTalkDirector.h"
#include "Conversation/Tests/TNWKConversationTestRig.h"
#include "Misc/AutomationTest.h"

#define TNWK_TALK_TEST_FLAGS (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace TNWKTalkTests
{
    constexpr float TalkStep = 0.1f;

    FTNWKBarkLine BarkLine(const TCHAR* Speaker, FName Event, const TCHAR* LineId, bool bOnce = false)
    {
        FTNWKBarkLine Out;
        Out.Speaker = FName(Speaker);
        Out.Event = Event;
        Out.LineId = FName(LineId);
        Out.bOnce = bOnce;
        return Out;
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Criterion 6: a 30-minute session with every event at least 20 times, and no line again within 10 minutes.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKBarkSessionTest, "TNWK.Dialogue.Talk.BarkSession", TNWK_TALK_TEST_FLAGS)

bool FTNWKBarkSessionTest::RunTest(const FString& Parameters)
{
    using namespace TNWKTalkTests;
    {
        FTNWKBarkScheduler Barks;
        const FName Events[] = { TNWKBarkEvents::Greet(), TNWKBarkEvents::Bumped(), TNWKBarkEvents::WontFit() };
        const TCHAR* const People[] = { TEXT("test_a"), TEXT("test_b") };
        TArray<FTNWKBarkLine> Set;
        for (const TCHAR* Person : People)
        {
            for (int32 Event = 0; Event < static_cast<int32>(UE_ARRAY_COUNT(Events)); ++Event)
            {
                for (int32 Line = 0; Line < 3; ++Line) { Set.Add(BarkLine(Person, Events[Event], *FString::Printf(TEXT("%s_bark_%d_%d"), Person, Event, Line))); }
            }
        }
        Barks.SetLines(Set);
        TMap<FName, double> Last;
        int32 Played = 0;
        double Shortest = 1.0e9;
        const auto Allowed = [](const FTNWKBarkLine&) { return true; };
        const auto Play = [&](const FTNWKBarkLine& Line)
        {
            if (const double* Before = Last.Find(Line.LineId)) { Shortest = FMath::Min(Shortest, Barks.GetTime() - *Before); }
            Last.Add(Line.LineId, Barks.GetTime());
            ++Played;
            return true;
        };
        for (int32 Tick = 0; Tick < 18000; ++Tick)
        {
            // Each person and event about every 40 s: 45 times in the session.
            if (Tick % 66 == 0) { const int32 Which = Tick / 66; Barks.Request(FName(People[Which % 2]), Events[(Which / 2) % 3]); }
            Barks.Tick(TalkStep, Allowed, Play);
        }
        AddInfo(FString::Printf(TEXT("%d barks in 30 minutes; the soonest repeat after %.0f s"), Played, Shortest));
        TestTrue(TEXT("People do remark on things"), Played >= 18);
        TestTrue(TEXT("No line again within 10 minutes"), Shortest >= 600.0);
    }
    {
        // Stale remarks are dropped, never queued; and nothing is remembered as said that wasn't.
        FTNWKBarkScheduler Barks;
        Barks.SetLines({ BarkLine(TEXT("test_a"), TNWKBarkEvents::Bumped(), TEXT("test_a_ow")) });
        int32 Said = 0;
        bool bCan = false;
        const auto Allowed = [](const FTNWKBarkLine&) { return true; };
        const auto Play = [&](const FTNWKBarkLine&) { Said += bCan ? 1 : 0; return bCan; };
        Barks.Request(TEXT("test_a"), TNWKBarkEvents::Bumped());
        for (int32 Tick = 0; Tick < 12; ++Tick) { Barks.Tick(TalkStep, Allowed, Play); }
        bCan = true;
        for (int32 Tick = 0; Tick < 50; ++Tick) { Barks.Tick(TalkStep, Allowed, Play); }
        TestEqual(TEXT("A remark a second late is not made"), Said, 0);
        Barks.Request(TEXT("test_a"), TNWKBarkEvents::Bumped());
        Barks.Tick(TalkStep, Allowed, Play);
        TestEqual(TEXT("The next one is"), Said, 1);

        // Memory survives a save.
        FTNWKTalkMemory Memory;
        Barks.WriteMemory(Memory);
        FTNWKBarkScheduler Loaded;
        Loaded.SetLines({ BarkLine(TEXT("test_a"), TNWKBarkEvents::Bumped(), TEXT("test_a_ow")) });
        Loaded.ReadMemory(Memory);
        Loaded.Request(TEXT("test_a"), TNWKBarkEvents::Bumped());
        Loaded.Tick(TalkStep, Allowed, Play);
        TestEqual(TEXT("After loading they still remember saying it"), Said, 1);
        for (int32 Tick = 0; Tick < 6100; ++Tick) { Loaded.Tick(TalkStep, Allowed, Play); }
        Loaded.Request(TEXT("test_a"), TNWKBarkEvents::Bumped());
        Loaded.Tick(TalkStep, Allowed, Play);
        TestEqual(TEXT("Ten minutes later they may say it again"), Said, 2);
    }
    {
        // Greetings: on arrival, not from standing beside them, not each time the player steps back and forth.
        FTNWKBarkScheduler Barks;
        Barks.SetLines({ BarkLine(TEXT("test_a"), TNWKBarkEvents::Greet(), TEXT("test_a_hello_1")), BarkLine(TEXT("test_a"), TNWKBarkEvents::Greet(), TEXT("test_a_hello_2")),
            BarkLine(TEXT("test_a"), TNWKBarkEvents::Remark(), TEXT("test_a_remark"), true) });
        TArray<FName> Heard;
        const auto Allowed = [](const FTNWKBarkLine&) { return true; };
        const auto Play = [&](const FTNWKBarkLine& Line) { Heard.Add(Line.LineId); return true; };
        const auto Stand = [&](float Distance, float Seconds)
        {
            for (int32 Tick = 0; Tick < FMath::RoundToInt32(Seconds / TalkStep); ++Tick) { Barks.SetDistance(TEXT("test_a"), Distance, TalkStep); Barks.Tick(TalkStep, Allowed, Play); }
        };
        Stand(200.f, 5.f);
        TestEqual(TEXT("Nobody greets the person already beside them"), Heard.Num(), 0);
        Stand(2000.f, 1.f);
        Stand(300.f, 2.f);
        TestEqual(TEXT("Walking up earns a greeting"), Heard.Num(), 1);
        Stand(2000.f, 30.f);
        Stand(300.f, 2.f);
        TestEqual(TEXT("Coming straight back does not"), Heard.Num(), 1);
        Stand(300.f, 60.f);
        TestTrue(TEXT("Standing about earns a remark"), Heard.Num() == 2 && Heard.Last() == FName(TEXT("test_a_remark")));
        Stand(2000.f, 240.f);
        Stand(300.f, 2.f);
        TestTrue(TEXT("Later there is another greeting, and not the same one"), Heard.Num() == 3 && Heard[2] != Heard[0]);
    }
    for (const FTNWKBarkLine& Line : FTNWKBarkScheduler::BuiltInLines())
    {
        TestTrue(FString::Printf(TEXT("%s belongs to %s"), *Line.LineId.ToString(), *Line.Speaker.ToString()), Line.LineId.ToString().Contains(FString::Printf(TEXT("_%s_"), *Line.Speaker.ToString())));
        TestFalse(TEXT("A line from a scene waits until the scene has been played"), Line.After.IsNone());
    }
    TestTrue(TEXT("A free hand may point"), UTNWKTalkDirector::CanGesture(TEXT("point_left"), false, true));
    TestFalse(TEXT("A hand on a handle may not"), UTNWKTalkDirector::CanGesture(TEXT("point_right"), false, true));
    TestFalse(TEXT("Nor one of two"), UTNWKTalkDirector::CanGesture(TEXT("shrug_both"), true, false));
    TestTrue(TEXT("A nod needs no hands"), UTNWKTalkDirector::CanGesture(TEXT("nod"), true, true));
    return true;
}

// ---------------------------------------------------------------------------------------------------------------
// Criterion 3: riders part for 30 s and take the talk up again with a bridge line, at each gait; and nobody talks at a
// gallop.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKRidingTalkTest, "TNWK.Dialogue.Talk.Riding", TNWK_TALK_TEST_FLAGS)

bool FTNWKRidingTalkTest::RunTest(const FString& Parameters)
{
    using namespace TNWKTalkTests;
    using namespace TNWKConversationTests;
    const FName Lines[] = { TEXT("test_ride_a_1"), TEXT("test_ride_b_1"), TEXT("test_ride_a_2"), TEXT("test_ride_b_2"), TEXT("test_ride_a_3") };
    FTNWKRideTalk Talk;
    Talk.TalkId = TEXT("test_ride");
    Talk.RiderA = RiderA();
    Talk.RiderB = RiderB();
    for (const FName Line : Lines) { Talk.Lines.Add(Line); }

    for (const float Speed : { 1.7f, 3.5f, 6.0f })
    {
        FRig Rig;
        for (int32 Index = 0; Index < static_cast<int32>(UE_ARRAY_COUNT(Lines)); ++Index) { Rig.AddLine(MakeLine(*Lines[Index].ToString(), Index % 2 == 0 ? RiderA() : RiderB(), 3.f)); }
        for (const FName Rider : { RiderA(), RiderB() })
        {
            for (int32 Index = 1; Index <= 3; ++Index) { Rig.AddLine(MakeLine(*FString::Printf(TEXT("test_ride_%s_bridge_%02d"), *Rider.ToString().ToLower(), Index), Rider, 1.f)); }
        }
        const TSharedRef<FTNWKConversationDefinition> Definition = FTNWKRidingTalk::MakeDefinition(Talk, [&Rig](FName Line) { return Rig.Lines.FindLine(Line) != nullptr; });
        TestEqual(TEXT("Each rider has their own bridge lines"), Definition->BridgePools.Num(), 2);
        FTNWKConversationStartParams Params;
        Params.Listener = RiderA();
        Rig.Locator.Positions.Add(RiderA(), FVector::ZeroVector);
        Rig.Locator.Positions.Add(RiderB(), FVector(400, 0, 0));

        FTNWKRidingTalk Riding;
        FTNWKRideState Ride;
        Ride.RiderA = RiderA();
        Ride.RiderB = RiderB();
        Ride.SpeedA = Speed;
        Ride.SpeedB = Speed;
        FTNWKConversationHandle Handle;
        int32 Holds = 0;
        const auto Step = [&](float Seconds)
        {
            for (int32 Tick = 0; Tick < FMath::RoundToInt32(Seconds / TalkStep); ++Tick)
            {
                Ride.DistanceCm = static_cast<float>(FVector::Dist(Rig.Locator.Positions[RiderA()], Rig.Locator.Positions[RiderB()]));
                switch (Riding.Tick(TalkStep, Ride, Rig.Director.IsLive(Handle)))
                {
                case FTNWKRidingTalk::EAsk::Begin: if (!Handle.IsValid()) { Handle = Rig.Director.Start(Definition, Params); } break;
                case FTNWKRidingTalk::EAsk::Hold: ++Holds; Rig.Director.Interrupt(Handle, ETNWKInterruptSource::InteractionNeedsAttention); break;
                case FTNWKRidingTalk::EAsk::GoOn: Rig.Director.Resume(Handle, ETNWKInterruptSource::InteractionNeedsAttention); break;
                default: break;
                }
                Rig.Run(TalkStep);
            }
        };
        Step(2.f);
        TestFalse(TEXT("They don't start the moment they meet"), Handle.IsValid());
        Step(3.5f);
        TestTrue(TEXT("Side by side for a few seconds, they talk"), Handle.IsValid());
        Step(2.f);

        // One drops back 15 m for 30 s, then closes up.
        Rig.Locator.Positions[RiderB()] = FVector(1500, 0, 0);
        Step(30.f);
        FTNWKConversationProgress Progress;
        Rig.Director.GetProgress(Handle, Progress);
        TestTrue(TEXT("The talk waits"), Progress.State == ETNWKConversationState::Interrupted);
        TestEqual(TEXT("Interrupted once"), Rig.Interrupts.Num(), 1);
        const double Closed = Rig.Director.GetTime();
        Rig.Locator.Positions[RiderB()] = FVector(990, 0, 0);
        Step(1.5f);
        if (TestEqual(TEXT("It resumes within 1.5 s of closing to 10 m"), Rig.Resumes.Num(), 1))
        {
            TestTrue(TEXT("In time"), Rig.Resumes[0].Time - Closed <= 1.5);
            TestFalse(TEXT("With a bridge line"), Rig.Resumes[0].Event.BridgeLineId.IsNone());
        }

        // A gallop stops the talk; a canter again lets it go on.
        Step(2.5f);
        Ride.SpeedA = 13.f;
        Ride.SpeedB = 13.f;
        Step(4.f);
        TestEqual(TEXT("Held once at a gallop"), Holds, 1);
        Ride.SpeedA = Speed;
        Ride.SpeedB = Speed;
        Step(40.f);
        TestFalse(TEXT("Then it runs to its end"), Rig.Director.IsLive(Handle));
        for (const FName Line : Lines)
        {
            int32 Times = 0;
            for (const FTimedLine& Ended : Rig.Ended) { Times += Ended.Event.LineId == Line && Ended.Event.EndReason == ETNWKLineEndReason::Completed ? 1 : 0; }
            TestEqual(FString::Printf(TEXT("%s is heard through exactly once"), *Line.ToString()), Times, 1);
        }
    }

    // Which talk: the right people, in the right mission, once.
    const TArray<FTNWKRideTalk> Talks = FTNWKRidingTalk::BuiltInTalks();
    FTNWKRideState Pair;
    Pair.RiderA = TEXT("amos");
    Pair.RiderB = TEXT("rosa");
    const auto Yes = [](FName) { return true; };
    const auto No = [](FName) { return false; };
    TestNotNull(TEXT("Rosa and Amos have the freight to talk about in P02"), FTNWKRidingTalk::Choose(Talks, Pair, TEXT("P02"), TArray<FName>(), No, Yes));
    TestTrue(TEXT("Not in another mission"), FTNWKRidingTalk::Choose(Talks, Pair, TEXT("C1_01"), TArray<FName>(), No, Yes) == nullptr);
    const TArray<FName> Heard = { FName(TEXT("ride_p02_freight")) };
    TestTrue(TEXT("Not twice"), FTNWKRidingTalk::Choose(Talks, Pair, TEXT("P02"), Heard, No, Yes) == nullptr);
    TestTrue(TEXT("Not without the lines"), FTNWKRidingTalk::Choose(Talks, Pair, TEXT("P02"), TArray<FName>(), No, No) == nullptr);
    return true;
}

// ---------------------------------------------------------------------------------------------------------------
// Criteria 1 and 7: focus moves within half a second, neither conversation loses its place, and a story line takes Tom.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKTalkFocusTest, "TNWK.Dialogue.Talk.Focus", TNWK_TALK_TEST_FLAGS)

bool FTNWKTalkFocusTest::RunTest(const FString& Parameters)
{
    using namespace TNWKTalkTests;
    using namespace TNWKConversationTests;
    FTNWKConversationFocus Focus;
    TArray<FTNWKConversationFocus::FTalk> Talks;
    Talks.SetNum(4);
    const FVector Places[] = { FVector(250, 0, 0), FVector(0, 250, 0), FVector(-250, 0, 0), FVector(0, -250, 0) };
    for (int32 Index = 0; Index < 4; ++Index)
    {
        Talks[Index].Handle.Index = Index;
        Talks[Index].Handle.Serial = 1;
        Talks[Index].Location = Places[Index];
    }
    Focus.Update(TalkStep, FVector::ZeroVector, FVector(1, 0, 0), FVector::ZeroVector, Talks);
    TestEqual(TEXT("The one the player faces is in focus"), Focus.GetFocus().Index, 0);
    TestTrue(TEXT("The one behind is background"), Focus.GetChannel(Talks[2].Handle) == ETNWKSubtitleChannel::Background);
    float Took = 0.f;
    while (Focus.GetFocus().Index != 1 && Took < 2.f)
    {
        Focus.Update(TalkStep, FVector::ZeroVector, FVector(0, 1, 0), FVector::ZeroVector, Talks);
        Took += TalkStep;
    }
    TestTrue(FString::Printf(TEXT("Turning to another group moves the focus in %.1f s"), Took), Took <= 0.5f);
    int32 Moves = 0;
    for (int32 Tick = 0; Tick < 100; ++Tick)
    {
        // Looking between two groups, wavering a little.
        const float Angle = FMath::DegreesToRadians(45.f + (Tick % 2 == 0 ? 4.f : -4.f));
        Moves += Focus.Update(TalkStep, FVector::ZeroVector, FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0), FVector::ZeroVector, Talks) ? 1 : 0;
    }
    TestTrue(TEXT("Glancing between two doesn't flicker"), Moves <= 1);
    Focus.Update(TalkStep, FVector::ZeroVector, FVector(1, 0, 0), FVector::ZeroVector, TConstArrayView<FTNWKConversationFocus::FTalk>());
    TestFalse(TEXT("With nobody talking there is no focus"), Focus.GetFocus().IsValid());

    // Tom chatting in the yard; a story conversation needs him.
    FRig Rig;
    const TSharedRef<FTNWKConversationDefinition> Yard = MakeSimple(Rig, TEXT("conv_test_yard"), ETNWKPriorityClass::Ambient, { Tom(), Bertha() },
        { { TEXT("test_yard_tom_1"), Tom() }, { TEXT("test_yard_bertha_1"), Bertha() }, { TEXT("test_yard_tom_2"), Tom() } }, 3.f);
    FTNWKBridgePool& Pool = Yard->BridgePools.AddDefaulted_GetRef();
    Pool.Speaker = Tom();
    Pool.Lines.Add(TEXT("test_yard_tom_bridge_01"));
    Rig.AddLine(MakeLine(TEXT("test_yard_tom_bridge_01"), Tom(), 1.f));
    const TSharedRef<FTNWKConversationDefinition> Story = MakeSimple(Rig, TEXT("conv_test_claims_tom"), ETNWKPriorityClass::Story, { Tom(), Nell() },
        { { TEXT("test_story_nell_1"), Nell() }, { TEXT("test_story_tom_1"), Tom() } });
    const FTNWKConversationHandle YardTalk = Rig.Director.Start(Yard, FTNWKConversationStartParams());
    TestTrue(TEXT("Tom is chatting"), Rig.RunUntilPlaying(TEXT("test_yard_tom_1"), 0.4f, 5.f));
    const FTNWKConversationHandle StoryTalk = Rig.Director.Start(Story, FTNWKConversationStartParams());
    Rig.Run(20.f);
    TestFalse(TEXT("The story conversation ran"), Rig.Director.IsLive(StoryTalk));
    if (TestEqual(TEXT("Tom goes back to his chat"), Rig.Resumes.Num(), 1))
    {
        TestEqual(TEXT("With his own bridge line"), Rig.Resumes[0].Event.BridgeLineId, FName(TEXT("test_yard_tom_bridge_01")));
    }
    TestFalse(TEXT("And finishes it"), Rig.Director.IsLive(YardTalk));
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
