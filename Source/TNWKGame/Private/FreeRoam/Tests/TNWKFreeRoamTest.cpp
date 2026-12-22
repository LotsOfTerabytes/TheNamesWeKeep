// TNWK.FreeRoam.*: offers, the calendar's ceiling, activities, edges, directions and coming back, with no world behind them.

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && !UE_BUILD_SHIPPING

#include "Engine/GameInstance.h"
#include "FreeRoam/TNWKFreeRoamDirector.h"
#include "FreeRoam/TNWKFreeRoamKit.h"
#include "Misc/AutomationTest.h"
#include "Save/StorySaveTypes.h"
#include "UObject/Package.h"
#include "WorldState/StoryContent.h"
#include "WorldState/StoryContentLoader.h"
#include "WorldState/StoryJournalState.h"

namespace TNWKFreeRoamTests
{
    constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

    struct FRoamHarness
    {
        TSharedPtr<FStoryJournalState> Story;
        UTNWKFreeRoamDirector* Roam = nullptr;
        TArray<ETNWKRoamEventKind> Events;
        FTNWKRoamFrame Frame;

        explicit FRoamHarness(FAutomationTestBase& Test, bool bWithStory = true)
        {
            Roam = NewObject<UTNWKFreeRoamDirector>(NewObject<UGameInstance>(GetTransientPackage()));
            Roam->OnRoamEvent.AddLambda([this](const FTNWKRoamEvent& Event) { Events.Add(Event.Kind); });
            Frame.DeltaSeconds = 0.1f;
            Frame.ClockMinutes = 720.0f;
            if (!bWithStory) { return; }
            const TSharedRef<FStoryContent> Content = MakeShared<FStoryContent>();
            TArray<FString> Errors;
            if (!FStoryContentLoader::LoadFromDirectory(FStoryContentLoader::DefaultDataDir(), *Content, Errors))
            {
                for (const FString& Error : Errors) { Test.AddError(Error); }
                return;
            }
            Story = MakeShared<FStoryJournalState>(Content);
            Roam->BindStory(Story.Get());
        }

        ~FRoamHarness() { Roam->BindStory(nullptr); }

        void Run(int32 Frames) { for (int32 Index = 0; Index < Frames; ++Index) { Roam->Step(Frame); } }

        /** Lets go, presses once, lets go. */
        void Press()
        {
            Run(2);
            Frame.bPrimaryPressed = true;
            Frame.bPrimaryDown = true;
            Run(1);
            Frame.bPrimaryPressed = false;
            Frame.bPrimaryDown = false;
            Run(1);
        }

        int32 Count(ETNWKRoamEventKind Kind) const
        {
            int32 Total = 0;
            for (const ETNWKRoamEventKind Each : Events) { Total += Each == Kind ? 1 : 0; }
            return Total;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKFreeRoamOffersTest, "TNWK.FreeRoam.OffersMatchAvailable", TNWKFreeRoamTests::Flags)

bool FTNWKFreeRoamOffersTest::RunTest(const FString& Parameters)
{
    TNWKFreeRoamTests::FRoamHarness Harness(*this);
    if (!Harness.Story.IsValid()) { return false; }
    Harness.Roam->MakeStartsFromRecords();
    const TMap<FName, FStoryCoreValue> NoChoices;
    int32 Offered = 0;
    for (const FStoryBeat& Beat : FStoryJournalState::AllBeats(Harness.Story->World().Content()))
    {
        FString Error;
        if (Beat.Phase == EStoryBeatPhase::NewGame) { continue; }
        if (!Harness.Story->DebugSetBeat(Beat.Mission, Beat.Phase, TEXT("generous"), NoChoices, Error))
        {
            AddError(FString::Printf(TEXT("%s: %s"), *Beat.ToString(), *Error));
            continue;
        }
        const TArray<FName>& Offers = Harness.Roam->GetOffers();
        TestTrue(FString::Printf(TEXT("%s: offers are the available missions"), *Beat.ToString()), Offers == Harness.Story->AvailableMissions());
        for (const FName Mission : Offers)
        {
            const UTNWKMissionStartAsset* Start = Harness.Roam->FindStart(Mission);
            TestTrue(FString::Printf(TEXT("%s has a pencil note"), *Mission.ToString()), Start && !Start->PencilNote.IsEmpty());
            ++Offered;
        }
        const bool bClosed = Offers.Num() > 0 && Harness.Story->FreeRoam() == EStoryFreeRoam::Closed && Beat.Phase == EStoryBeatPhase::After;
        if (bClosed) { TestFalse(FString::Printf(TEXT("%s: a closed stretch goes on to the next mission"), *Beat.ToString()), Harness.Roam->GetNextWhenClosed().IsNone()); }
    }
    TestTrue(TEXT("Something was offered"), Offered > 36);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKFreeRoamCeilingTest, "TNWK.FreeRoam.Ceiling", TNWKFreeRoamTests::Flags)

bool FTNWKFreeRoamCeilingTest::RunTest(const FString& Parameters)
{
    TNWKFreeRoamTests::FRoamHarness Harness(*this);
    if (!Harness.Story.IsValid()) { return false; }
    FString Error;
    if (!TestTrue(TEXT("Reach the days after C1_01"), Harness.Story->DebugSetBeat(TEXT("C1_01"), EStoryBeatPhase::After, TEXT("generous"), {}, Error))) { return false; }
    for (int32 Sleep = 0; Sleep < 100; ++Sleep) { Harness.Roam->Rest(ETNWKRestUntil::Morning); }
    for (int32 Night = 0; Night < 100; ++Night)
    {
        Harness.Frame.ClockMinutes = 1439.0f;
        Harness.Run(1);
        Harness.Frame.ClockMinutes = 1.0f;
        Harness.Run(1);
    }
    TestEqual(TEXT("The date holds"), FStoryDay::Format(Harness.Story->StoryDate()), FString(TEXT("1903-05-25")));
    for (const TCHAR* Mission : { TEXT("C1_02"), TEXT("C1_03"), TEXT("C1_04") })
    {
        TestTrue(FString::Printf(TEXT("%s is still offered"), Mission), Harness.Roam->GetOffers().Contains(FName(Mission)));
    }

    // A clock moved behind a cover is not a midnight.
    if (!TestTrue(TEXT("Go back"), Harness.Story->DebugSetBeat(TEXT("C1_01"), EStoryBeatPhase::After, TEXT("generous"), {}, Error))) { return false; }
    const int32 Before = Harness.Story->StoryDate();
    Harness.Frame.ClockMinutes = 1439.0f;
    Harness.Run(1);
    Harness.Frame.bFree = false;
    Harness.Run(1);
    Harness.Frame.bFree = true;
    Harness.Frame.ClockMinutes = 1.0f;
    Harness.Run(1);
    TestEqual(TEXT("A covered jump passes no day"), Harness.Story->StoryDate(), Before);

    TestEqual(TEXT("Evening from noon is today"), UTNWKFreeRoamDirector::PlanRest(720.0f, ETNWKRestUntil::Evening).Days, 0);
    TestEqual(TEXT("Morning from noon is tomorrow"), UTNWKFreeRoamDirector::PlanRest(720.0f, ETNWKRestUntil::Morning).Days, 1);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKFreeRoamActivitiesTest, "TNWK.FreeRoam.Activities", TNWKFreeRoamTests::Flags)

bool FTNWKFreeRoamActivitiesTest::RunTest(const FString& Parameters)
{
    using namespace TNWKFreeRoamTests;
    FRoamHarness Harness(*this, false);
    UTNWKFreeRoamDirector& Roam = *Harness.Roam;
    FTNWKRoamFrame& Frame = Harness.Frame;

    int32 Finished = 0;
    UTNWKFreeRoamActivity* Wash = TNWKFreeRoamKit::WashFace(&Roam, FVector(100, 0, 0));
    Wash->OnEnd = [&Finished](bool bCompleted) { Finished += bCompleted ? 1 : 0; };
    Roam.AddActivity(Wash);
    Harness.Run(1);
    TestTrue(TEXT("Something in reach is prompted"), Roam.GetPrompt().IsSet());

    // The press that ended a mission's step is still down when its prompt clears.
    Frame.bOtherPrompt = true;
    Harness.Run(1);
    TestFalse(TEXT("A mission's prompt always wins"), Roam.GetPrompt().IsSet());
    Frame.bOtherPrompt = false;
    Frame.bPrimaryPressed = true;
    Frame.bPrimaryDown = true;
    Harness.Run(1);
    TestTrue(TEXT("That press starts nothing here"), Roam.GetActiveActivity().IsNone());
    Frame.bPrimaryPressed = false;
    Frame.bPrimaryDown = false;

    Harness.Press();
    TestTrue(TEXT("A press begins it"), Roam.GetActiveActivity() == FName(TEXT("wash_face")));
    Harness.Run(40);
    TestEqual(TEXT("It ends by itself, once"), Finished, 1);
    TestFalse(TEXT("And rests before it is offered again"), Roam.GetPrompt().IsSet());
    Roam.RemoveActivity(TEXT("wash_face"));

    // Work: strokes while held, a pause when let go, never a press per stroke.
    Roam.AddActivity(TNWKFreeRoamKit::SplitWood(&Roam, FVector(100, 0, 0)));
    Harness.Run(2);
    Harness.Events.Reset();
    Frame.bPrimaryPressed = true;
    Frame.bPrimaryDown = true;
    Harness.Run(1);
    Frame.bPrimaryPressed = false;
    Harness.Run(32);
    const int32 Halfway = Harness.Count(ETNWKRoamEventKind::ActivityStroke);
    TestEqual(TEXT("Held for 3.2 seconds: two strokes"), Halfway, 2);
    Frame.bPrimaryDown = false;
    Harness.Run(50);
    TestEqual(TEXT("Letting go pauses"), Harness.Count(ETNWKRoamEventKind::ActivityStroke), Halfway);
    TestTrue(TEXT("The place at the block is kept"), Roam.GetActiveActivity() == FName(TEXT("split_wood")));
    Frame.bPrimaryDown = true;
    Harness.Run(80);
    Frame.bPrimaryDown = false;
    TestEqual(TEXT("Six strokes in all"), Harness.Count(ETNWKRoamEventKind::ActivityStroke), 6);
    TestEqual(TEXT("Then it is done"), Harness.Count(ETNWKRoamEventKind::ActivityEnded), 1);
    Roam.RemoveActivity(TEXT("split_wood"));

    // Dwell: as long as you like, and walking off is enough to leave.
    Roam.AddActivity(TNWKFreeRoamKit::LookOverValley(&Roam, FVector(100, 0, 0), 0.0f));
    Harness.Press();
    Harness.Run(600);
    TestTrue(TEXT("Still looking a minute later"), Roam.GetActiveActivity() == FName(TEXT("look_valley")));
    TestTrue(TEXT("The view names places"), Roam.GetMemory(TEXT("hollow_pass")) == ETNWKPlaceMemory::Heard);
    Frame.bMoving = true;
    Harness.Run(1);
    Frame.bMoving = false;
    TestTrue(TEXT("Walking off ends it"), Roam.GetActiveActivity().IsNone());
    Roam.RemoveActivity(TEXT("look_valley"));

    // Carry: water from the tower to the trough.
    Roam.AddActivity(TNWKFreeRoamKit::FillBucket(&Roam, FVector(100, 0, 0)));
    Roam.AddActivity(TNWKFreeRoamKit::FillTrough(&Roam, FVector(5000, 0, 0)));
    Harness.Run(2);
    Frame.bPrimaryDown = true;
    Harness.Run(15);
    Frame.bPrimaryDown = false;
    TestTrue(TEXT("The bucket is full"), Roam.GetCarrying() == FName(TEXT("water")));
    Frame.Player = FVector(4900, 0, 0);
    Harness.Run(2);
    Frame.bPrimaryDown = true;
    Harness.Run(15);
    Frame.bPrimaryDown = false;
    TestTrue(TEXT("The trough took it"), Roam.GetCarrying().IsNone());

    // A cover ends whatever is under way.
    Frame.Player = FVector::ZeroVector;
    Roam.RemoveActivity(TEXT("fill_bucket"));
    Roam.RemoveActivity(TEXT("fill_trough"));
    Roam.AddActivity(TNWKFreeRoamKit::Sit(&Roam, TEXT("sit"), FText::FromString(TEXT("Sit")), FVector(60, 0, 0), 0.0f));
    Harness.Press();
    TestTrue(TEXT("Seated"), Roam.GetActiveActivity() == FName(TEXT("sit")));
    Frame.bFree = false;
    Harness.Run(1);
    TestTrue(TEXT("A scene takes the seat back"), Roam.GetActiveActivity().IsNone());

    TestTrue(TEXT("Hours wrap midnight"), UTNWKFreeRoamActivity::IsInHours(60.0f, 18.0f, 5.0f) && !UTNWKFreeRoamActivity::IsInHours(720.0f, 18.0f, 5.0f));
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKFreeRoamMercyTest, "TNWK.FreeRoam.Mercy", TNWKFreeRoamTests::Flags)

bool FTNWKFreeRoamMercyTest::RunTest(const FString& Parameters)
{
    TNWKFreeRoamTests::FRoamHarness Harness(*this);
    if (!Harness.Story.IsValid()) { return false; }
    UTNWKFreeRoamDirector& Roam = *Harness.Roam;
    FString Error;
    if (!TestTrue(TEXT("After P01"), Harness.Story->DebugSetBeat(TEXT("P01"), EStoryBeatPhase::After, TEXT("generous"), {}, Error))) { return false; }

    TNWKFreeRoamKit::FMercySpots Spots;
    const int32 Made = TNWKFreeRoamKit::RegisterMercy(Roam, Spots);
    TestTrue(FString::Printf(TEXT("At least a dozen things to do (%d)"), Made), Made >= 12);

    // The notice is on the wall only once P02 has brought it.
    const auto IsPrompted = [&Harness, &Roam](const FVector& At)
    {
        Harness.Frame.Player = At;
        Harness.Frame.CameraForward = FVector::ForwardVector;
        Harness.Run(2);
        return Roam.GetPrompt().IsSet() ? Roam.GetPrompt()->Verb.ToString() : FString();
    };
    TestTrue(TEXT("No notice after P01"), IsPrompted(Spots.NoticeWall).IsEmpty());
    if (!TestTrue(TEXT("After P02"), Harness.Story->DebugSetBeat(TEXT("P02"), EStoryBeatPhase::After, TEXT("generous"), {}, Error))) { return false; }
    TestTrue(TEXT("The notice after P02"), IsPrompted(Spots.NoticeWall) == Roam.FindActivity(TEXT("read_eviction_notice"))->Verb.ToString());

    // A mission is taken by walking up and asking; a hail is said once and nobody nags.
    if (!TestTrue(TEXT("After P01 again"), Harness.Story->DebugSetBeat(TEXT("P01"), EStoryBeatPhase::After, TEXT("generous"), {}, Error))) { return false; }
    FName Started;
    FTNWKFreeRoamHooks Hooks;
    Hooks.StartMission = [&Started](FName Mission) { Started = Mission; };
    Roam.BeginSession(Hooks);
    Roam.MakeStartsFromRecords();
    UTNWKMissionStartAsset* Ride = Roam.FindStart(TEXT("P02"));
    if (!TestNotNull(TEXT("P02 has a start"), Ride)) { return false; }
    Ride->PlaceAt(FVector(1000, 0, 0));
    Ride->OffererId = TEXT("rosa");
    Ride->HailLine = FText::FromString(TEXT("Hail"));
    Harness.Events.Reset();
    Harness.Frame.Player = FVector::ZeroVector;
    Harness.Run(1200);
    TestEqual(TEXT("Two minutes in earshot: one hail"), Harness.Count(ETNWKRoamEventKind::Hail), 1);
    TestTrue(TEXT("Nothing starts by itself"), Started.IsNone());
    Harness.Frame.Player = FVector(900, 0, 0);
    Harness.Press();
    TestTrue(TEXT("Asking starts it"), Started == FName(TEXT("P02")));

    // The edge of the settlement: said once, then brought back, and never a wall between.
    TNWKFreeRoamKit::RegisterMercy(Roam, Spots);
    Harness.Events.Reset();
    Harness.Frame.Player = Spots.Centre;
    Harness.Run(5);
    Harness.Frame.Player = Spots.Centre + FVector(Spots.Inner + 100.0, 0, 0);
    Harness.Run(50);
    TestEqual(TEXT("One turn-back"), Harness.Count(ETNWKRoamEventKind::TurnBack), 1);
    TestEqual(TEXT("Not yet brought back"), Harness.Count(ETNWKRoamEventKind::BringBack), 0);
    Harness.Frame.Player = Spots.Centre + FVector(Spots.Outer + 100.0, 0, 0);
    Harness.Run(50);
    TestEqual(TEXT("Brought back once"), Harness.Count(ETNWKRoamEventKind::BringBack), 1);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKFreeRoamWayTest, "TNWK.FreeRoam.FindingTheWay", TNWKFreeRoamTests::Flags)

bool FTNWKFreeRoamWayTest::RunTest(const FString& Parameters)
{
    const FTNWKRoadGraph Roads = FTNWKRoadGraph::MakeMercyValley();
    const int32 Mercy = Roads.FindNode(TEXT("mercy"));
    struct FRide
    {
        const TCHAR* To;
        float Minutes;
    };
    const FRide Rides[] = { { TEXT("riggs_station"), 8.0f }, { TEXT("sixmile_cut"), 5.0f }, { TEXT("black_creek_archive"), 3.0f }, { TEXT("lark_siding"), 5.0f }, { TEXT("hollow_pass"), 4.0f }, { TEXT("strawberry"), 10.0f } };
    for (const FRide& Ride : Rides)
    {
        const FTNWKRoute Route = Roads.FindRoute(Mercy, Roads.FindNode(FName(Ride.To)));
        TestTrue(FString::Printf(TEXT("%s is %.0f minutes (%.2f)"), Ride.To, Ride.Minutes, Route.CanterMinutes), FMath::IsNearlyEqual(Route.CanterMinutes, Ride.Minutes, 0.05f));
    }
    const FString Way = Roads.Describe(Roads.FindRoute(Mercy, Roads.FindNode(TEXT("riggs_station")))).ToString();
    TestTrue(FString::Printf(TEXT("Names two landmarks: %s"), *Way), Way.Contains(TEXT("water tower")) && Way.Contains(TEXT("dry pass")) && Way.Contains(TEXT("east")));
    TestFalse(TEXT("Nowhere has no route"), Roads.FindRoute(Mercy, INDEX_NONE).IsValid());
    TestTrue(TEXT("Left and right"), FTNWKRoadGraph::TurnWord(FVector2D(1, 0), FVector2D(0, 1)).ToString() == TEXT("right") && FTNWKRoadGraph::TurnWord(FVector2D(1, 0), FVector2D(0, -1)).ToString() == TEXT("left"));

    // A companion speaks once at each junction, riding the whole way past them.
    const FTNWKRoute Route = Roads.FindRoute(Mercy, Roads.FindNode(TEXT("riggs_station")));
    FTNWKRouteGuide Guide;
    Guide.Begin(Route);
    int32 Said = 0;
    for (int32 Leg = 0; Leg + 1 < Route.Nodes.Num(); ++Leg)
    {
        const FVector2D From = Roads.GetNodes()[Route.Nodes[Leg]].Location;
        const FVector2D To = Roads.GetNodes()[Route.Nodes[Leg + 1]].Location;
        for (int32 Part = 0; Part <= 200; ++Part)
        {
            FText Line;
            Said += Guide.Update(Roads, FMath::Lerp(From, To, Part / 200.0), Line) ? 1 : 0;
        }
    }
    TestEqual(TEXT("Once per junction"), Said, Route.Nodes.Num() - 1);

    const FString Behind = UTNWKFreeRoamDirector::DescribeWhere(FVector::ZeroVector, FVector::ForwardVector, FVector(-3000, 0, 0)).ToString();
    TestTrue(TEXT("Behind you"), Behind.StartsWith(TEXT("Behind")));
    const FString Right = UTNWKFreeRoamDirector::DescribeWhere(FVector::ZeroVector, FVector::ForwardVector, FVector(0, 3000, 0)).ToString();
    TestTrue(TEXT("To your right"), Right.Contains(TEXT("right")));
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKFreeRoamBackTest, "TNWK.FreeRoam.ComingBack", TNWKFreeRoamTests::Flags)

bool FTNWKFreeRoamBackTest::RunTest(const FString& Parameters)
{
    TNWKFreeRoamTests::FRoamHarness Harness(*this, false);
    UTNWKFreeRoamDirector& Roam = *Harness.Roam;
    FTNWKRoamPlace Home;
    Home.Id = TEXT("mercy");
    Home.Name = FText::FromString(TEXT("Mercy"));
    Home.Radius = 1000.0f;
    Home.bSafe = true;
    Roam.AddPlace(Home);
    Harness.Run(1);
    TestTrue(TEXT("Home is found and safe"), Roam.GetMemory(TEXT("mercy")) == ETNWKPlaceMemory::Found && Roam.HasSafePoint());
    TestEqual(TEXT("Found once"), Harness.Count(ETNWKRoamEventKind::PlaceFound), 1);

    // Five quiet minutes make another; a fight does not.
    Harness.Frame.Player = FVector(20000, 0, 0);
    Harness.Frame.bCalm = false;
    Harness.Run(3100);
    TestTrue(TEXT("Not in a fight"), Roam.GetSafeLocation().IsNearlyZero());
    Harness.Frame.bCalm = true;
    Harness.Run(3010);
    TestTrue(TEXT("Five calm minutes"), Roam.GetSafeLocation().Equals(Harness.Frame.Player));

    FStorySavePhysical Physical;
    Roam.HearOf(TEXT("hollow_pass"));
    Roam.SaveTo(Physical);
    Roam.ForgetEverything();
    TestTrue(TEXT("Forgotten"), Roam.GetMemory(TEXT("mercy")) == ETNWKPlaceMemory::Unknown && !Roam.HasSafePoint());
    Roam.LoadFrom(Physical);
    TestTrue(TEXT("Remembered"), Roam.GetMemory(TEXT("mercy")) == ETNWKPlaceMemory::Found && Roam.GetMemory(TEXT("hollow_pass")) == ETNWKPlaceMemory::Heard
        && Roam.GetSafeLocation().Equals(FVector(20000, 0, 0), 0.1));

    TestFalse(TEXT("First restart"), Roam.NoteRestart(TEXT("C1_01"), TEXT("stop_coach")));
    TestFalse(TEXT("Second"), Roam.NoteRestart(TEXT("C1_01"), TEXT("stop_coach")));
    TestTrue(TEXT("Third offers help"), Roam.NoteRestart(TEXT("C1_01"), TEXT("stop_coach")));
    TestFalse(TEXT("Once only"), Roam.NoteRestart(TEXT("C1_01"), TEXT("stop_coach")));
    TestFalse(TEXT("Another checkpoint starts again"), Roam.NoteRestart(TEXT("C2_04"), TEXT("find_clerk")));

    TestTrue(TEXT("Restart lines are plain"), UTNWKFreeRoamDirector::IsKindWording(UTNWKFreeRoamDirector::RestartLine(FText()).ToString())
        && UTNWKFreeRoamDirector::IsKindWording(TEXT("The coach got through. Back to the pass, before it came.")));
    for (const TCHAR* Scolding : { TEXT("Mission Failed"), TEXT("GAME OVER"), TEXT("You were too slow") })
    {
        TestFalse(Scolding, UTNWKFreeRoamDirector::IsKindWording(Scolding));
    }
    return !HasAnyErrors();
}

#endif
