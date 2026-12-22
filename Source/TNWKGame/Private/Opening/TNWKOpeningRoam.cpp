// The Names We Keep: unofficial fan concept. The days between missions in the early playable: Mercy awake, a horse to
// ride, small things to do, and the valley open once the story opens it (missions.json, freeRoamAfter). The free-roam
// director (US-GPL-08) decides what can be done; this file only says where things stand. TEMP staging, new text for the writers.

#include "Opening/TNWKOpeningDirector.h"

#include "Atmosphere/TNWKAtmosphereDirector.h"
#include "Camera/PlayerCameraManager.h"
#include "Cover/TNWKCoverSubsystem.h"
#include "FreeRoam/TNWKFreeRoamActivity.h"
#include "FreeRoam/TNWKFreeRoamDirector.h"
#include "FreeRoam/TNWKFreeRoamKit.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Horse/TNWKHorse.h"
#include "Opening/TNWKGreybox.h"
#include "Opening/TNWKOpeningPlaces.h"
#include "Opening/TNWKOpeningSound.h"
#include "Opening/TNWKOpeningValley.h"
#include "Play/TNWKPlayHudSubsystem.h"
#include "Player/TNWKFocusTargetComponent.h"
#include "Player/TNWKPlayerCharacter.h"
#include "Player/TNWKPlayerController.h"
#include "Weather/TNWKWeatherController.h"
#include "WorldState/TNWKStorySubsystem.h"

#define LOCTEXT_NAMESPACE "TNWKOpeningRoam"

using FPlaces = FTNWKOpeningPlaces;

namespace
{
    /** What someone does with a day: a few places, in turn, and how long at each. */
    struct FRound
    {
        const TCHAR* Who;
        TArray<FVector> Stops;
        float Stay;
        float Speed;
    };

    const TArray<FRound>& Rounds()
    {
        static const TArray<FRound> All = {
            { TEXT("rosa"), { FPlaces::MercyWagon + FVector(190, 120, 0), FPlaces::MercyWagon + FVector(190, -160, 0) }, 26.0f, 95.0f },
            { TEXT("tom"), { FVector(690, 1080, 0), FVector(690, 1360, 0), FVector(560, 760, 0) }, 22.0f, 105.0f },
            { TEXT("nell"), { FVector(-330, 780, 0), FVector(-900, 420, 0), FVector(-330, 620, 0) }, 34.0f, 110.0f },
            { TEXT("bea"), { FVector(330, 780, 0), FVector(1500, -1250, 0), FVector(900, -300, 0) }, 30.0f, 112.0f },
            { TEXT("silas"), { FVector(-2150, -2250, 0), FVector(-2150, -1450, 0) }, 40.0f, 100.0f },
            { TEXT("june"), { FVector(2150, -1500, 0), FVector(2150, -1950, 0), FVector(2450, -2150, 0) }, 24.0f, 95.0f },
            { TEXT("nathan"), { FVector(-1750, 620, 0), FVector(-1900, 1500, 0) }, 38.0f, 98.0f },
            { TEXT("archie"), { FVector(200, 300, 0), FVector(-700, 200, 0), FVector(-1500, 500, 0), FVector(300, -900, 0) }, 7.0f, 210.0f } };
        return All;
    }
}

void ATNWKOpeningDirector::SetupRoam()
{
    Roam = UTNWKFreeRoamDirector::Get(this);
    if (!Roam.IsValid()) { return; }
    FTNWKFreeRoamHooks Hooks;
    Hooks.StartMission = [this](FName Mission) { RequestMission(Mission); };
    Hooks.PlacePlayer = [this](const FVector& Feet, float Yaw) { PlacePlayer(FTNWKValleyShape::Get().On(Feet.X, Feet.Y), Yaw); };
    Hooks.SeatPlayer = [this](const FVector& Seat, float Yaw) { SeatPlayer(Seat, Yaw, 42.0f); };
    Hooks.StandPlayer = [this](const FVector& Feet, float Yaw) { StandPlayer(Feet, Yaw); };
    Hooks.SetClock = [this](float Minutes)
    {
        if (Atmosphere.IsValid()) { Atmosphere->SetClockMinutes(Minutes); }
        DressForHour(FMath::FloorToInt32(Minutes / 60.0f));
        KeepPlace(EStoryAutosaveReason::Sleep); // Only sleeping moves the clock this way, and behind its cover.
    };
    Roam->BeginSession(Hooks);

    const FTNWKValleyShape& Land = FTNWKValleyShape::Get();
    TNWKFreeRoamKit::FMercySpots Spots;
    Spots.Trough = FVector(-1900, 390, 0);
    Spots.WaterTower = FVector(2720, 2720, 0);
    Spots.OldSpur = FVector(-2700, 1150, 0);
    Spots.Signpost = FVector(4700, -1700, 0);
    Spots.SundayPool = Land.On(FTNWKValleyShape::Pool().X - 430, FTNWKValleyShape::Pool().Y + 2320);
    Spots.Horse = Horse;
    TNWKFreeRoamKit::RegisterMercy(*Roam, Spots);

    // The rest of the valley. Everything here is quiet: somewhere to sit, something to look at, a sign to read.
    const auto Seat = [this, &Land](FName Id, const FText& Verb, double X, double Y, float Yaw) { Roam->AddActivity(TNWKFreeRoamKit::Sit(Roam.Get(), Id, Verb, Land.On(X, Y), Yaw)); };
    const auto Look = [this, &Land](FName Id, const FText& Verb, const FText& Line, double X, double Y, float Yaw, TArray<FName> Tells)
    {
        UTNWKFreeRoamActivity* Activity = TNWKFreeRoamKit::Make(Roam.Get(), Id, ETNWKRoamActivityKind::Dwell, Verb, Land.On(X, Y));
        Activity->FacingYaw = Yaw;
        Activity->Range = 330.0f;
        Activity->StopVerb = LOCTEXT("LookEnough", "Turn back");
        Activity->Lines.Add(Line);
        Activity->TellsOfPlaces = MoveTemp(Tells);
        Roam->AddActivity(Activity);
    };
    Seat(TEXT("sit_pool"), LOCTEXT("SitPool", "Sit by the water"), FTNWKValleyShape::Pool().X, FTNWKValleyShape::Pool().Y + 2690, -90.0f);
    Look(TEXT("look_claim"), LOCTEXT("LookClaim", "Look over the field"), LOCTEXT("ClaimLine", "Straight rows. Somebody means to stay."), 32300, 36900, 45.0f, {});
    Look(TEXT("look_archive"), LOCTEXT("LookArchive", "Look at the brick building"), LOCTEXT("ArchiveLine", "Brick keeps. That's why they put the paper in it."), -23100, 72700, 90.0f, { TEXT("black_creek_ruins") });
    Look(TEXT("look_ruins"), LOCTEXT("LookRuins", "Stand a while"), LOCTEXT("RuinsLine", "Chimneys. That's all a street comes to."), -65000, 70250, 100.0f, {});
    Look(TEXT("look_pass"), LOCTEXT("LookPass", "Look back down the valley"), LOCTEXT("PassLine", "You can cover Mercy with your thumb from here."), 72600, -25200, 155.0f, { TEXT("sunday_pool"), TEXT("lindqvist_claim") });
    if (UTNWKFreeRoamActivity* Shack = TNWKFreeRoamKit::LieDown(Roam.Get(), Land.On(66250, -23150)))
    {
        Shack->ActivityId = TEXT("rest_shack");
        Roam->AddActivity(Shack);
    }
    for (const FTNWKValleyPlace& Place : FTNWKValleyShape::Places())
    {
        if (Place.Id == FName(TEXT("mercy"))) { continue; }
        FTNWKRoamPlace Known;
        Known.Id = Place.Id;
        Known.Name = Place.Name;
        Known.Location = Land.On(Place.At.X, Place.At.Y);
        Known.Radius = static_cast<float>(Place.Radius);
        Roam->AddPlace(Known);
    }
    FTNWKRoamBounds Valley;
    Valley.Centre = FVector(6000, 18000, 0);
    Valley.Inner = 86000.0f;
    Valley.Outer = 99000.0f;
    Valley.TurnBack = LOCTEXT("ValleyTurnBack", "Far enough. Mercy's behind me.");
    Roam->SetBounds(EStoryFreeRoam::Open, Valley);
    RoamHandle = Roam->OnRoamEvent.AddUObject(this, &ATNWKOpeningDirector::HandleRoamEvent);
}

void ATNWKOpeningDirector::EndRoam()
{
    if (!Roam.IsValid()) { return; }
    Roam->OnRoamEvent.Remove(RoamHandle);
    Roam->EndSession();
    Roam.Reset();
}

void ATNWKOpeningDirector::HandleRoamEvent(const FTNWKRoamEvent& Event)
{
    if (Event.Kind == ETNWKRoamEventKind::SafePoint || Event.Kind == ETNWKRoamEventKind::PlaceFound || Event.Kind == ETNWKRoamEventKind::ActivityEnded)
    {
        KeepPlace(EStoryAutosaveReason::SafePoint); // The quiet moments: a while with nothing wrong, somewhere new, something finished.
    }
    if (!Sound) { return; }
    const FVector At = Event.Activity ? Event.Activity->WhereNow() : PlayerLocation();
    if (Event.Kind == ETNWKRoamEventKind::ActivityStroke || Event.Kind == ETNWKRoamEventKind::ActivityBegan || Event.Kind == ETNWKRoamEventKind::CarrySetDown)
    {
        Sound->PlayAt(ETNWKSynthSound::Knock, At, Event.SoundCue == FName(TEXT("axe")) ? 0.42f : 0.16f);
    }
}

/** Mercy by daylight, everyone about their work, and Amos with nowhere he has to be. */
void ATNWKOpeningDirector::StageDay()
{
    if (bPlayerSeated) { bPlayerSeated = false; }
    StageMercy(true, true);
    for (const FRound& Round : Rounds())
    {
        ATNWKGreyboxPerson* Someone = Person(Round.Who);
        if (!Someone) { continue; }
        Someone->SetActorHiddenInGame(false);
        const FVector Next = Round.Stops[1 % Round.Stops.Num()];
        Someone->Place(Round.Stops[0], static_cast<float>((Next - Round.Stops[0]).Rotation().Yaw));
    }
    DayStops.Init(0, Rounds().Num());
    DayWaits.Reset();
    for (int32 Index = 0; Index < Rounds().Num(); ++Index) { DayWaits.Add(Rounds()[Index].Stay * (0.35f + 0.13f * Index)); }
    SetTime(8, 10);
    if (Atmosphere.IsValid())
    {
        // The clock runs from here: 48 real minutes to a day.
        FTNWKMissionLockSpec Spec;
        Spec.MissionId = TEXT("free_day");
        Spec.ClockMode = ETNWKAtmosphereClockMode::Free;
        Spec.bLockWeather = false;
        Atmosphere->ApplyMissionLockSpec(Spec);
        Atmosphere->SetClockMinutes(8 * 60 + 10);
    }
    if (UTNWKWeatherController* Weather = UTNWKWeatherController::Get(GetWorld()))
    {
        // A fair morning, and after that whatever the valley's own weather brings.
        Weather->SetNow(ETNWKWeather::FairCumulus);
        Weather->ReleaseToForecast();
    }
    PlacePlayer(FVector(0, 690, 0), -90.0f);
    bRoaming = true;
    PlayPhase = ETNWKOpeningPhase::Day;
}

void ATNWKOpeningDirector::StopRoaming()
{
    if (!bRoaming) { return; }
    bRoaming = false;
    ClearChatPrompt();
    EndChat();
    for (const TPair<FName, TObjectPtr<UTNWKFocusTargetComponent>>& Ear : Ears) { if (Ear.Value) { Ear.Value->SetFocusEnabled(false); } }
    if (Roam.IsValid()) { Roam->StopActivity(); }
    if (ATNWKPlayerCharacter* Amos = Player()) { Amos->MountSearchRadius = 0.0f; }
}

void ATNWKOpeningDirector::TickRoam(float DeltaSeconds)
{
    ATNWKPlayerController* PC = Controller();
    ATNWKPlayerCharacter* Amos = Player();
    if (!bRoaming || !PC || !Amos || !Roam.IsValid() || !Horse) { return; }

    // The mount prompt is the quietest of all: anything else that can be done here is shown instead.
    const FText MountVerb = LOCTEXT("MountUp", "Mount up");
    if (const TOptional<FTNWKPlayPrompt>& Up = Hud->GetPrompt(); Up.IsSet() && Up->Verb.EqualTo(MountVerb)) { Hud->ClearPrompt(); }
    ClearChatPrompt();
    TickChat(DeltaSeconds); // Before the things to do: with somebody in front of you, the button is for them.
    if (ChatWith.IsNone()) { Roam->TickForPlayer(*PC, DeltaSeconds, !RunningMission.IsNone()); } // One thing at a time: nothing else is offered while they talk.
    if (!bRoaming) { return; } // Taking up an offer ends the day.

    const bool bBusy = !Roam->GetActiveActivity().IsNone();
    Amos->MountSearchRadius = bBusy || CoverApi->IsCovered() ? 0.0f : 300.0f;
    if (!bBusy && bHasControl && !Hud->GetPrompt().IsSet() && !Amos->IsMounted() && !Amos->GetHorse() && FVector::Dist(Horse->GetActorLocation(), Amos->GetActorLocation()) < 300.0)
    {
        FTNWKPlayPrompt Prompt;
        Prompt.Verb = MountVerb;
        Prompt.Button = ETNWKPromptButton::Mount;
        Hud->SetPrompt(Prompt);
    }

    // People go about their day: only along clear ground, and never while someone is speaking to them.
    for (int32 Index = 0; Index < Rounds().Num() && DayWaits.IsValidIndex(Index); ++Index)
    {
        const FRound& Round = Rounds()[Index];
        if (ChatWith == Round.Who) { DayWaits[Index] = FMath::Max(DayWaits[Index], 3.0f); }
        if ((DayWaits[Index] -= DeltaSeconds) > 0.0f) { continue; }
        DayWaits[Index] = Round.Stay * FMath::FRandRange(0.8f, 1.35f);
        DayStops[Index] = (DayStops[Index] + 1) % Round.Stops.Num();
        if (ATNWKGreyboxPerson* Someone = Person(Round.Who)) { Someone->WalkTo(Round.Stops[DayStops[Index]], Round.Speed); }
    }

    // Lamps and the fire follow the hour, but are lit and put out only when nobody is watching.
    const int32 Hour = Atmosphere.IsValid() ? FMath::FloorToInt32(Atmosphere->GetClockMinutes() / 60.0f) : DressedHour;
    if (Hour != DressedHour && PC->PlayerCameraManager)
    {
        const FVector To = FPlaces::Fire - PC->PlayerCameraManager->GetCameraLocation();
        const bool bLooking = FVector::DotProduct(To.GetSafeNormal(), PC->PlayerCameraManager->GetCameraRotation().Vector()) > 0.35;
        if (CoverApi->IsCovered() || !bLooking || To.Size() > 20000.0) { DressForHour(Hour); }
    }

    // A whistle carries only so far: a horse left well behind, out of sight, is brought up near the road.
    if (!Amos->GetHorse() && FVector::Dist2D(Horse->GetActorLocation(), Amos->GetActorLocation()) > 14000.0 && PC->PlayerCameraManager)
    {
        const FVector Behind = Amos->GetActorLocation() - PC->PlayerCameraManager->GetCameraRotation().Vector().GetSafeNormal2D() * 2600.0;
        PlaceHorse(FTNWKValleyShape::Get().On(Behind.X, Behind.Y), static_cast<float>(PC->PlayerCameraManager->GetCameraRotation().Yaw));
    }
}

/** The day after Completed: the story's next step is there to be taken up, and nothing hurries it. */
void ATNWKOpeningDirector::AddFreeDay(FName Completed)
{
    const bool bFirst = Completed == FName(TEXT("P01"));
    const bool bLast = Completed == FName(TEXT("C1_01"));
    FTNWKCoverCard Card;
    Card.Kind = ETNWKCoverCardKind::Dated;
    Card.Title = bFirst ? LOCTEXT("DayOneTitle", "Morning") : bLast ? LOCTEXT("DayThreeTitle", "The Day After") : LOCTEXT("DayTwoTitle", "A Clear Day");
    Card.Line = LOCTEXT("DayLine", "Mercy");
    Add(Cover(Card, [this]()
    {
        StageDay();
        KeepPlace(EStoryAutosaveReason::Sleep);
    }));
    AddAfterMorning(Completed);
}

void ATNWKOpeningDirector::AddAfterMorning(FName Completed)
{
    ChatHeldBy = Completed == FName(TEXT("P02")) ? FName(TEXT("bea")) : NAME_None;
    if (Completed == FName(TEXT("C1_01")))
    {
        Add(Until(LOCTEXT("DayLast", "Nothing has to be done today. The valley is open."), [](float) { return false; }));
        return;
    }
    AddSetOut(Completed);
    if (Completed == FName(TEXT("P01")))
    {
        AddNotice();
        return;
    }
    const auto SetOut = [this]() { RequestMission(TEXT("C1_01")); };
    if (AutoOption != INDEX_NONE)
    {
        Add(Do(SetOut)); // An automated run has nothing to say to Bea.
        return;
    }
    Add(Choose({ LOCTEXT("BeaReady", "I'm ready to ride to the pass."), LOCTEXT("BeaChat", "Not yet. Just passing the time.") }, [this, Completed, SetOut](int32 Option)
    {
        if (Option == 0)
        {
            Add(Do(SetOut));
            return;
        }
        FTNWKOpeningStep Chat;
        Chat.Begin = [this]() { StartChat(TEXT("bea")); };
        Chat.Tick = [this](float) { return ChatWith != FName(TEXT("bea")); };
        Add(MoveTemp(Chat));
        AddAfterMorning(Completed);
    }));
}

void ATNWKOpeningDirector::AddSetOut(FName Completed)
{
    const bool bFirst = Completed == FName(TEXT("P01"));
    if (bFirst)
    {
        Add(UseOn(LOCTEXT("DayOne", "The day is yours. When you are ready to ride for the mail, go to Rosa's wagon"), Wagon, FVector(0, 0, 100), LOCTEXT("RideOut", "Set out with Rosa"), 320.0f, 95.0));
    }
    else
    {
        // Over Bea herself, wherever her morning has taken her.
        Add(UseOn(LOCTEXT("DayTwo", "The valley is open. When you are ready to ride to the pass, find Bea by the reading room"), Person(TEXT("bea")), FVector(0, 0, 100), LOCTEXT("TalkBea", "Talk to Bea"), 320.0f, 125.0));
    }
}

#undef LOCTEXT_NAMESPACE
