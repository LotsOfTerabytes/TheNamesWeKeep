#include "FreeRoam/TNWKFreeRoamDirector.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "FreeRoam/TNWKFreeRoamSave.h"
#include "GameFramework/Actor.h"
#include "Prompts/TNWKPromptTypes.h"
#include "Save/TNWKSaveSubsystem.h"
#include "Script/TNWKMissionDirector.h"
#include "Subsystems/SubsystemCollection.h"
#include "WorldState/StoryContent.h"
#include "WorldState/StoryJournalState.h"
#include "WorldState/TNWKStorySubsystem.h"

#define LOCTEXT_NAMESPACE "TNWKFreeRoam"

DEFINE_LOG_CATEGORY(LogTNWKFreeRoam);

namespace TNWKRoamPrivate
{
    constexpr float MinutesInDay = 1440.0f;
    constexpr double MaxHeightApart = 250.0;

    /** The road node nearest each zone of world.json; None where it is home, or has no road of its own. */
    FName NodeForZone(FName Zone)
    {
        static const TMap<FName, FName> Nodes = {
            { TEXT("mail_stop"), TEXT("riggs_station") },
            { TEXT("workers_row"), TEXT("riggs_station") },
            { TEXT("county_seat"), TEXT("riggs_station") }, // The train goes from there.
            { TEXT("rail_corridor"), TEXT("sixmile_cut") },
            { TEXT("lark_siding"), TEXT("lark_siding") },
            { TEXT("black_creek"), TEXT("black_creek_archive") },
            { TEXT("lindqvist_claim"), TEXT("lindqvist_claim") },
            { TEXT("high_country"), TEXT("hollow_pass") }
        };
        return Nodes.FindRef(Zone);
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Life

void UTNWKFreeRoamDirector::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Roads = FTNWKRoadGraph::MakeMercyValley();
    if (const UTNWKStorySubsystem* Story = Collection.InitializeDependency<UTNWKStorySubsystem>())
    {
        BindStory(Story->GetJournalState());
    }
    if (UTNWKMissionDirector* Missions = Collection.InitializeDependency<UTNWKMissionDirector>())
    {
        MissionHandle = Missions->OnMissionEvent.AddUObject(this, &UTNWKFreeRoamDirector::HandleMissionEvent);
    }
    if (UTNWKSaveSubsystem* Saves = Collection.InitializeDependency<UTNWKSaveSubsystem>())
    {
        SaveSlice = MakeShared<FTNWKFreeRoamSave>(*this);
        Saves->RegisterContributor(SaveSlice.Get());
    }
}

void UTNWKFreeRoamDirector::Deinitialize()
{
    EndSession();
    // As the game closes the story may go first, and its journal with it: then there is nothing left to let go of.
    const UTNWKStorySubsystem* Story = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTNWKStorySubsystem>() : nullptr;
    if (!Story || Story->GetJournalState() != Journal) { Journal = nullptr; }
    BindStory(nullptr);
    if (const UGameInstance* Game = GetGameInstance())
    {
        if (UTNWKMissionDirector* Missions = Game->GetSubsystem<UTNWKMissionDirector>())
        {
            Missions->OnMissionEvent.Remove(MissionHandle);
        }
        if (UTNWKSaveSubsystem* Saves = Game->GetSubsystem<UTNWKSaveSubsystem>(); Saves && SaveSlice.IsValid())
        {
            Saves->UnregisterContributor(SaveSlice.Get());
        }
    }
    SaveSlice.Reset();
    Super::Deinitialize();
}

UTNWKFreeRoamDirector* UTNWKFreeRoamDirector::Get(const UObject* WorldContext)
{
    const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
    const UGameInstance* Game = World ? World->GetGameInstance() : nullptr;
    return Game ? Game->GetSubsystem<UTNWKFreeRoamDirector>() : nullptr;
}

void UTNWKFreeRoamDirector::BindStory(FStoryJournalState* InJournal)
{
    if (Journal)
    {
        Journal->OnBeatChanged().Remove(BeatHandle);
        BeatHandle.Reset();
    }
    Journal = InJournal;
    if (Journal)
    {
        BeatHandle = Journal->OnBeatChanged().AddUObject(this, &UTNWKFreeRoamDirector::HandleBeat);
    }
    Offers.Reset();
    bStoryStale = true;
}

void UTNWKFreeRoamDirector::HandleBeat(const FStoryBeat&)
{
    bStoryStale = true;
}

void UTNWKFreeRoamDirector::BeginSession(const FTNWKFreeRoamHooks& InHooks)
{
    EndSession();
    Hooks = InHooks;
}

void UTNWKFreeRoamDirector::EndSession()
{
    ActiveIndex = INDEX_NONE;
    Activities.Reset();
    InSpan.Reset();
    Starts.Reset();
    Places.Reset();
    for (FTNWKRoamBounds& Bounds : ScopeBounds) { Bounds = FTNWKRoamBounds(); }
    MissionArea = FTNWKRoamBounds();
    Horse.Reset();
    Hooks = FTNWKFreeRoamHooks();
    Shown = FTarget();
    Prompt.Reset();
    bMyPrompt = false;
    Carrying = NAME_None;
    InsidePlace = NAME_None;
    LastClock = -1.0f;
    bHasInside = false;
    bSaidTurnBack = false;
    bBroughtBack = false;
    CalmSeconds = 0.0f;
    ReadyAt.Reset();
    Hails.Reset();
    CoverWork = nullptr;
    PollCover(); // Lets go of a cover still held.
    bStoryStale = true;
}

void UTNWKFreeRoamDirector::ForgetEverything()
{
    Memory.Reset();
    TimesDone.Reset();
    bHasSafe = false;
    bSafeSaved = false;
    LastSafeAt = -1.0e9;
    RestartMission = NAME_None;
    RestartStage = NAME_None;
    RestartCount = 0;
}

// ---------------------------------------------------------------------------------------------------------------
// Setting up

int32 UTNWKFreeRoamDirector::FindActivityIndex(FName ActivityId) const
{
    return Activities.IndexOfByPredicate([ActivityId](const TObjectPtr<UTNWKFreeRoamActivity>& Each) { return Each && Each->ActivityId == ActivityId; });
}

void UTNWKFreeRoamDirector::AddActivity(UTNWKFreeRoamActivity* Activity)
{
    if (!Activity || Activity->ActivityId.IsNone() || (Activity->Verb.IsEmpty()))
    {
        UE_LOG(LogTNWKFreeRoam, Warning, TEXT("An activity needs an ID and a verb: %s was not added."), *GetNameSafe(Activity));
        return;
    }
    RemoveActivity(Activity->ActivityId);
    Activities.Add(Activity);
    bStoryStale = true;
}

void UTNWKFreeRoamDirector::RemoveActivity(FName ActivityId)
{
    const int32 Index = FindActivityIndex(ActivityId);
    if (Index == INDEX_NONE)
    {
        return;
    }
    StopActivity(); // Indices are about to move.
    Activities.RemoveAt(Index);
    bStoryStale = true;
}

UTNWKFreeRoamActivity* UTNWKFreeRoamDirector::FindActivity(FName ActivityId) const
{
    const int32 Index = FindActivityIndex(ActivityId);
    return Activities.IsValidIndex(Index) ? Activities[Index].Get() : nullptr;
}

void UTNWKFreeRoamDirector::AddPlace(const FTNWKRoamPlace& Place)
{
    if (FTNWKRoamPlace* Already = Places.FindByPredicate([&Place](const FTNWKRoamPlace& Each) { return Each.Id == Place.Id; }))
    {
        *Already = Place;
        return;
    }
    Places.Add(Place);
}

void UTNWKFreeRoamDirector::AddStart(UTNWKMissionStartAsset* Start)
{
    if (!Start || Start->MissionId.IsNone())
    {
        return;
    }
    Starts.RemoveAll([Start](const TObjectPtr<UTNWKMissionStartAsset>& Each) { return Each && Each->MissionId == Start->MissionId; });
    Starts.Add(Start);
    Shown = FTarget();
}

UTNWKMissionStartAsset* UTNWKFreeRoamDirector::FindStart(FName MissionId) const
{
    const TObjectPtr<UTNWKMissionStartAsset>* Found = Starts.FindByPredicate([MissionId](const TObjectPtr<UTNWKMissionStartAsset>& Each) { return Each && Each->MissionId == MissionId; });
    return Found ? Found->Get() : nullptr;
}

void UTNWKFreeRoamDirector::MakeStartsFromRecords()
{
    if (!Journal)
    {
        return;
    }
    for (const FStoryMissionDef& Record : Journal->World().Content().Missions)
    {
        if (FindStart(Record.Id))
        {
            continue;
        }
        UTNWKMissionStartAsset* Start = NewObject<UTNWKMissionStartAsset>(this);
        Start->MissionId = Record.Id;
        Start->Verb = FText::FromString(Record.Title);
        Start->PencilNote = FText::Format(LOCTEXT("PencilNote", "{0}. {1}."), FText::FromString(Record.Title), FText::FromString(Record.Place));
        Start->RoadNode = TNWKRoamPrivate::NodeForZone(Record.Zone);
        Starts.Add(Start);
    }
}

void UTNWKFreeRoamDirector::SetBounds(EStoryFreeRoam Scope, const FTNWKRoamBounds& Bounds)
{
    ScopeBounds[static_cast<int32>(Scope)] = Bounds;
}

void UTNWKFreeRoamDirector::SetMissionArea(const FTNWKRoamBounds& Bounds)
{
    MissionArea = Bounds;
    bHasInside = false;
    bSaidTurnBack = false;
    bBroughtBack = false;
}

// ---------------------------------------------------------------------------------------------------------------
// Story

bool UTNWKFreeRoamDirector::ComputeInSpan(const UTNWKFreeRoamActivity& Activity) const
{
    if (Activity.FromPosition.IsNone() && Activity.UntilPosition.IsNone())
    {
        return true;
    }
    if (!Journal)
    {
        return false;
    }
    const int32 Now = Journal->CurrentBeat().Ordinal;
    if (!Activity.FromPosition.IsNone())
    {
        const int32 From = Journal->BeatPositionOrdinal(Activity.FromPosition);
        if (From == INDEX_NONE || Now < From) { return false; }
    }
    if (!Activity.UntilPosition.IsNone())
    {
        const int32 Until = Journal->BeatPositionOrdinal(Activity.UntilPosition);
        if (Until == INDEX_NONE || Now >= Until) { return false; }
    }
    return true;
}

void UTNWKFreeRoamDirector::RefreshStory()
{
    const uint64 Revision = Journal ? Journal->World().Revision() : 0;
    if (!bStoryStale && Revision == SeenRevision)
    {
        return;
    }
    bStoryStale = false;
    SeenRevision = Revision;
    Offers = Journal ? Journal->AvailableMissions() : TArray<FName>();
    InSpan.SetNum(Activities.Num());
    for (int32 Index = 0; Index < Activities.Num(); ++Index)
    {
        InSpan[Index] = Activities[Index] && ComputeInSpan(*Activities[Index]);
    }
}

const TArray<FName>& UTNWKFreeRoamDirector::GetOffers()
{
    RefreshStory();
    return Offers;
}

FName UTNWKFreeRoamDirector::GetNextWhenClosed() const
{
    if (!Journal || Journal->FreeRoam() != EStoryFreeRoam::Closed)
    {
        return NAME_None;
    }
    for (const FName Mission : Journal->AvailableMissions())
    {
        const FStoryMissionDef* Record = Journal->World().Content().FindMission(Mission);
        if (Record && Record->bRequired) { return Mission; }
    }
    return NAME_None;
}

int32 UTNWKFreeRoamDirector::PassDays(int32 Days)
{
    if (!Journal || Days <= 0)
    {
        return 0;
    }
    const int32 Before = Journal->StoryDate();
    Journal->Mutate([Days](FStoryWorld& World) { World.AdvanceDays(Days); });
    return Journal->StoryDate() - Before;
}

// ---------------------------------------------------------------------------------------------------------------
// Events

void UTNWKFreeRoamDirector::Raise(FTNWKRoamEvent& Event)
{
    Present(Event);
    OnRoamEvent.Broadcast(Event);
}

void UTNWKFreeRoamDirector::RaiseSimple(ETNWKRoamEventKind Kind, FName Id, const FText& Text)
{
    FTNWKRoamEvent Event;
    Event.Kind = Kind;
    Event.Id = Id;
    Event.Text = Text;
    Raise(Event);
}

void UTNWKFreeRoamDirector::RaiseFor(ETNWKRoamEventKind Kind, const UTNWKFreeRoamActivity& Activity, int32 Count, bool bCompleted)
{
    FTNWKRoamEvent Event;
    Event.Kind = Kind;
    Event.Id = Activity.ActivityId;
    Event.SoundCue = Activity.SoundCue;
    Event.Location = Activity.WhereNow();
    Event.Yaw = Activity.FacingYaw;
    Event.Count = Count;
    Event.bCompleted = bCompleted;
    Event.Activity = &Activity;
    Raise(Event);
}

// ---------------------------------------------------------------------------------------------------------------
// Each frame

void UTNWKFreeRoamDirector::Step(const FTNWKRoamFrame& Frame)
{
    RoamSeconds += Frame.DeltaSeconds;
    Prompt.Reset();
    if (!Frame.bFree)
    {
        // A cover or a scene: whatever was under way is over, and the clock may be moved while nobody is looking.
        StopActivity();
        LastClock = -1.0f;
        return;
    }
    RefreshStory();
    StepClock(Frame);
    StepBounds(Frame);
    StepSafety(Frame);
    if ((ScanIn -= Frame.DeltaSeconds) <= 0.0f)
    {
        ScanIn = 0.25f;
        StepPlaces(Frame);
        StepHails(Frame);
    }
    if (bToggleHolds)
    {
        if (Frame.bPrimaryPressed) { bWorking = !bWorking; }
    }
    else
    {
        bWorking = Frame.bPrimaryDown;
    }
    if (Activities.IsValidIndex(ActiveIndex))
    {
        StepActive(Frame);
    }
    else
    {
        StepChoice(Frame);
    }
}

void UTNWKFreeRoamDirector::StepClock(const FTNWKRoamFrame& Frame)
{
    if (Frame.bMissionRunning || Frame.ClockMinutes < 0.0f)
    {
        LastClock = -1.0f; // Mission time is authored.
        return;
    }
    if (LastClock > TNWKRoamPrivate::MinutesInDay - 60.0f && Frame.ClockMinutes < 60.0f)
    {
        PassDays(1);
    }
    LastClock = Frame.ClockMinutes;
}

void UTNWKFreeRoamDirector::StepPlaces(const FTNWKRoamFrame& Frame)
{
    const FTNWKRoamPlace* Here = nullptr;
    for (const FTNWKRoamPlace& Place : Places)
    {
        if (FVector::DistSquared2D(Place.Location, Frame.Player) <= FMath::Square(static_cast<double>(Place.Radius)) && (!Here || Place.Radius < Here->Radius))
        {
            Here = &Place; // The smallest: the yard inside the town.
        }
    }
    const FName HereId = Here ? Here->Id : FName();
    if (HereId == InsidePlace)
    {
        return;
    }
    InsidePlace = HereId;
    if (!Here)
    {
        return;
    }
    const FText Name = Here->Name;
    const FVector Location = Here->Location;
    const bool bSafePlace = Here->bSafe;
    ETNWKPlaceMemory& Known = Memory.FindOrAdd(HereId, ETNWKPlaceMemory::Unknown);
    if (Known != ETNWKPlaceMemory::Found)
    {
        Known = ETNWKPlaceMemory::Found;
        FTNWKRoamEvent Event;
        Event.Kind = ETNWKRoamEventKind::PlaceFound;
        Event.Id = HereId;
        Event.Text = Name;
        Event.Location = Location;
        Raise(Event);
    }
    if (bSafePlace && !Frame.bMissionRunning && Frame.bCalm && RoamSeconds - LastSafeAt >= SafePointGapSeconds)
    {
        MarkSafe(Frame.Player, Frame.PlayerYaw);
    }
}

void UTNWKFreeRoamDirector::StepBounds(const FTNWKRoamFrame& Frame)
{
    const FTNWKRoamBounds* Bounds = nullptr;
    if (Frame.bMissionRunning)
    {
        Bounds = &MissionArea;
    }
    else if (Journal)
    {
        Bounds = &ScopeBounds[static_cast<int32>(Journal->FreeRoam())];
    }
    if (!Bounds || !Bounds->IsSet())
    {
        return;
    }
    const double Away = FVector::Dist2D(Frame.Player, Bounds->Centre);
    if (Away <= Bounds->Inner)
    {
        bHasInside = true;
        LastInside = Frame.Player;
        bBroughtBack = false;
        if (Away < Bounds->Inner * 0.95) { bSaidTurnBack = false; } // Walking along the edge says it once.
        return;
    }
    if (!bSaidTurnBack)
    {
        bSaidTurnBack = true;
        const FName Who = !Bounds->Speaker.IsNone() ? Bounds->Speaker : Journal ? Journal->Protagonist() : FName(TEXT("amos"));
        RaiseSimple(ETNWKRoamEventKind::TurnBack, Who, Bounds->TurnBack);
        return;
    }
    if (Bounds->Outer > 0.0f && Away > Bounds->Outer && bHasInside && !bBroughtBack)
    {
        bBroughtBack = true;
        const FVector Home = (Bounds->Centre - LastInside).GetSafeNormal2D();
        FTNWKRoamEvent Event;
        Event.Kind = ETNWKRoamEventKind::BringBack;
        Event.Location = LastInside + Home * FMath::Min(400.0, static_cast<double>(Bounds->Inner) * 0.5);
        Event.Yaw = static_cast<float>(Home.Rotation().Yaw);
        Raise(Event);
    }
}

void UTNWKFreeRoamDirector::StepSafety(const FTNWKRoamFrame& Frame)
{
    if (Frame.bMissionRunning || !Frame.bCalm || !Carrying.IsNone() || bSaidTurnBack)
    {
        CalmSeconds = 0.0f;
        return;
    }
    CalmSeconds += Frame.DeltaSeconds;
    if (CalmSeconds >= SafePointSeconds)
    {
        MarkSafe(Frame.Player, Frame.PlayerYaw);
    }
}

void UTNWKFreeRoamDirector::StepHails(const FTNWKRoamFrame& Frame)
{
    if (Frame.bMissionRunning || Frame.bOtherPrompt || ActiveIndex != INDEX_NONE)
    {
        return;
    }
    for (const FName Mission : Offers)
    {
        const UTNWKMissionStartAsset* Start = FindStart(Mission);
        if (!Start || !Start->bPlaced || Start->HailLine.IsEmpty() || !UTNWKFreeRoamActivity::IsInHours(Frame.ClockMinutes, Start->HourFrom, Start->HourTo))
        {
            continue;
        }
        FHail& Hail = Hails.FindOrAdd(Mission);
        if (Hail.Times >= MaxHails || RoamSeconds < Hail.NextAt
            || FVector::DistSquared2D(Start->WhereNow(), Frame.Player) > FMath::Square(static_cast<double>(Start->HailRange)))
        {
            continue;
        }
        ++Hail.Times;
        Hail.NextAt = RoamSeconds + HailGapSeconds;
        RaiseSimple(ETNWKRoamEventKind::Hail, Start->OffererId, Start->HailLine);
        return; // One voice at a time.
    }
}

float UTNWKFreeRoamDirector::ScoreAt(const FTNWKRoamFrame& Frame, const FVector& Where, float Range) const
{
    const FVector To = Where - Frame.Player;
    const double Away = To.Size2D();
    if (Away > Range || FMath::Abs(To.Z) > TNWKRoamPrivate::MaxHeightApart)
    {
        return -1.0f;
    }
    const double Facing = Away < 40.0 ? 1.0 : FVector::DotProduct(Frame.CameraForward.GetSafeNormal2D(), To.GetSafeNormal2D());
    if (Facing < -0.2 && Away > 100.0)
    {
        return -1.0f; // Behind the camera and not at the player's feet.
    }
    return static_cast<float>(1.0 - Away / Range + 0.6 * Facing + 0.2);
}

bool UTNWKFreeRoamDirector::CanDo(const UTNWKFreeRoamActivity& Activity, const FTNWKRoamFrame& Frame) const
{
    if (Frame.bMounted && !Activity.bFromTheSaddle) { return false; }
    if (Activity.Kind == ETNWKRoamActivityKind::SetDown ? Carrying != Activity.CarryId : !Carrying.IsNone()) { return false; }
    if (Activity.Kind == ETNWKRoamActivityKind::Rest && (Frame.bMissionRunning || !Frame.bCalm)) { return false; }
    if (!Activity.IsOfferedAt(Frame.ClockMinutes)) { return false; }
    if (const double* Ready = ReadyAt.Find(Activity.ActivityId); Ready && RoamSeconds < *Ready) { return false; }
    if (Activity.bNeedsHorse && !Frame.bMounted && (!Frame.Horse.IsSet() || FVector::Dist2D(Frame.Horse.GetValue(), Activity.WhereNow()) > 700.0)) { return false; }
    return !Activity.IsWanted || Activity.IsWanted();
}

UTNWKFreeRoamDirector::FTarget UTNWKFreeRoamDirector::Choose(const FTNWKRoamFrame& Frame) const
{
    FTarget Best;
    float BestScore = 0.0f;
    const auto Offer = [this, &Best, &BestScore](ETarget TargetKind, int32 Index, float Score)
    {
        const FTarget Each{ TargetKind, Index };
        if (Score > 0.0f && Each == Shown) { Score += 0.25f; } // No flicker between neighbours.
        if (Score > BestScore)
        {
            BestScore = Score;
            Best = Each;
        }
    };
    for (int32 Index = 0; Index < Activities.Num(); ++Index)
    {
        const UTNWKFreeRoamActivity* Activity = Activities[Index];
        if (!Activity || !InSpan.IsValidIndex(Index) || !InSpan[Index]) { continue; }
        const float Score = ScoreAt(Frame, Activity->WhereNow(), Activity->Range);
        if (Score > 0.0f && CanDo(*Activity, Frame)) { Offer(ETarget::Activity, Index, Score); }
    }
    if (!Frame.bMissionRunning && Carrying.IsNone())
    {
        for (int32 Index = 0; Index < Starts.Num(); ++Index)
        {
            const UTNWKMissionStartAsset* Start = Starts[Index];
            if (!Start || !Start->bPlaced || !Offers.Contains(Start->MissionId)) { continue; }
            const float Score = ScoreAt(Frame, Start->WhereNow(), Start->Range);
            if (Score > 0.0f && UTNWKFreeRoamActivity::IsInHours(Frame.ClockMinutes, Start->HourFrom, Start->HourTo)) { Offer(ETarget::Start, Index, Score); }
        }
    }
    return Best;
}

void UTNWKFreeRoamDirector::SetPrompt(const FText& Verb, ETNWKPromptButton Button, bool bHold, float Progress)
{
    FTNWKPlayPrompt Next;
    Next.Verb = Verb;
    Next.Button = Button;
    Next.bHold = bHold;
    Next.Progress = Progress;
    Prompt = Next;
}

void UTNWKFreeRoamDirector::StepChoice(const FTNWKRoamFrame& Frame)
{
    const FTarget Target = Frame.bOtherPrompt ? FTarget() : Choose(Frame);
    if (Target != Shown)
    {
        Shown = Target;
        bArmed = false;
        Held = 0.0f;
        bWorking = false;
    }
    if (Target.Kind == ETarget::None)
    {
        if (!Carrying.IsNone() && !Frame.bOtherPrompt)
        {
            SetPrompt(LOCTEXT("SetDown", "Set it down"), ETNWKPromptButton::Back, false, 0.0f);
            if (Frame.bBackPressed)
            {
                const FName What = Carrying;
                Carrying = NAME_None;
                Prompt.Reset();
                RaiseSimple(ETNWKRoamEventKind::CarrySetDown, What, FText::GetEmpty());
            }
        }
        return;
    }

    // A press counts only if the button was seen up while this prompt was showing, so the press that finished a
    // mission's step can never also begin something here.
    if (!Frame.bPrimaryDown) { bArmed = true; }

    if (Target.Kind == ETarget::Start)
    {
        const UTNWKMissionStartAsset* Start = Starts[Target.Index];
        SetPrompt(Start->Verb, ETNWKPromptButton::Primary, false, 0.0f);
        if (bArmed && Frame.bPrimaryPressed) { TakeOffer(Start->MissionId); }
        return;
    }

    const UTNWKFreeRoamActivity& Activity = *Activities[Target.Index];
    const bool bWork = Activity.Kind == ETNWKRoamActivityKind::Work;
    const bool bHold = bWork || Activity.HoldSeconds > 0.0f;
    const float HoldSeconds = FTNWKHoldPolicy::EffectiveSeconds(Activity.HoldSeconds, PlayerHoldSeconds);
    bool bGo = false;
    if (bWork)
    {
        bGo = bArmed && bWorking;
    }
    else if (bHold)
    {
        Held = bArmed && bWorking ? Held + Frame.DeltaSeconds : 0.0f;
        bGo = Held >= HoldSeconds;
    }
    else
    {
        bGo = bArmed && Frame.bPrimaryPressed;
    }
    SetPrompt(Activity.Verb, ETNWKPromptButton::Primary, bHold, bHold && !bWork ? Held / HoldSeconds : 0.0f);
    if (bGo) { Begin(Target.Index, Frame); }
}

void UTNWKFreeRoamDirector::Begin(int32 Index, const FTNWKRoamFrame& Frame)
{
    UTNWKFreeRoamActivity* Activity = Activities[Index];
    ActiveIndex = Index;
    ActiveSeconds = 0.0f;
    Strokes = 0;
    bMayWalkOff = !Frame.bMoving;
    StoodAt = Frame.Player;
    StoodYaw = Frame.PlayerYaw;
    for (const FName Place : Activity->TellsOfPlaces) { HearOf(Place); }

    if (Activity->OnBegin) { Activity->OnBegin(); }
    if (ActiveIndex != Index || !Activities.IsValidIndex(Index) || Activities[Index] != Activity)
    {
        return; // The callback started something else.
    }
    RaiseFor(ETNWKRoamEventKind::ActivityBegan, *Activity, 0, false);
    switch (Activity->Kind)
    {
    case ETNWKRoamActivityKind::Read:
        RaiseFor(ETNWKRoamEventKind::PageWanted, *Activity, 0, false);
        End(true);
        break;
    case ETNWKRoamActivityKind::Rest:
        End(true);
        RaiseFor(ETNWKRoamEventKind::RestWanted, *Activity, 0, false);
        break;
    case ETNWKRoamActivityKind::PickUp:
        Carrying = Activity->CarryId;
        End(true);
        break;
    case ETNWKRoamActivityKind::SetDown:
        Carrying = NAME_None;
        End(true);
        break;
    case ETNWKRoamActivityKind::Dwell:
        if (Activity->bSeated && Hooks.SeatPlayer) { Hooks.SeatPlayer(Activity->WhereNow(), Activity->FacingYaw); }
        SayNextLine(*Activity);
        break;
    default:
        break;
    }
}

void UTNWKFreeRoamDirector::StepActive(const FTNWKRoamFrame& Frame)
{
    const UTNWKFreeRoamActivity* Activity = Activities[ActiveIndex];
    if (!Activity)
    {
        ActiveIndex = INDEX_NONE;
        return;
    }
    if (!Frame.bMoving) { bMayWalkOff = true; }
    const bool bWalkedOff = Frame.bMoving && bMayWalkOff;

    if (Activity->Kind == ETNWKRoamActivityKind::Dwell)
    {
        ActiveSeconds += Frame.DeltaSeconds;
        // Any of the ways a person would expect to get up works. The button that sat down has to be let go first.
        if (Frame.bBackPressed || bWalkedOff || (Frame.bPrimaryPressed && ActiveSeconds > 0.4f))
        {
            End(true);
            return;
        }
        if (!Frame.bOtherPrompt)
        {
            SetPrompt(Activity->StopVerb.IsEmpty() ? LOCTEXT("GetUp", "Get up") : Activity->StopVerb, ETNWKPromptButton::Back, false, 0.0f);
        }
        return;
    }

    if (FVector::Dist2D(Activity->WhereNow(), Frame.Player) > Activity->Range * 1.4)
    {
        End(false);
        return;
    }
    if (Activity->Kind == ETNWKRoamActivityKind::Work)
    {
        if (Frame.bBackPressed || Frame.bOtherPrompt || (bWalkedOff && !bWorking))
        {
            End(Strokes > 0);
            return;
        }
        if (bWorking)
        {
            ActiveSeconds += Frame.DeltaSeconds;
        }
        if (ActiveSeconds >= Activity->StrokeSeconds)
        {
            ActiveSeconds = 0.0f;
            ++Strokes;
            const int32 Working = ActiveIndex;
            if (Activity->OnStroke) { Activity->OnStroke(Strokes); }
            if (ActiveIndex != Working || !Activities.IsValidIndex(Working) || Activities[Working] != Activity) { return; }
            RaiseFor(ETNWKRoamEventKind::ActivityStroke, *Activity, Strokes, false);
            if (Strokes >= Activity->StrokeCount)
            {
                End(true);
                return;
            }
        }
        SetPrompt(Activity->Verb, ETNWKPromptButton::Primary, true, ActiveSeconds / FMath::Max(Activity->StrokeSeconds, 0.1f));
        return;
    }

    ActiveSeconds += Frame.DeltaSeconds;
    if (ActiveSeconds >= Activity->MomentSeconds) { End(true); }
}

void UTNWKFreeRoamDirector::SayNextLine(const UTNWKFreeRoamActivity& Activity)
{
    const int32 Done = TimesDone.FindRef(Activity.ActivityId);
    const FName Who = Journal ? Journal->Protagonist() : FName(TEXT("amos"));
    if (Activity.Lines.IsValidIndex(Done) && Activity.Speaker == Who)
    {
        RaiseSimple(ETNWKRoamEventKind::Line, Activity.Speaker, Activity.Lines[Done]);
    }
}

void UTNWKFreeRoamDirector::End(bool bCompleted)
{
    if (!Activities.IsValidIndex(ActiveIndex))
    {
        ActiveIndex = INDEX_NONE;
        return;
    }
    const UTNWKFreeRoamActivity* Activity = Activities[ActiveIndex];
    ActiveIndex = INDEX_NONE;
    Shown = FTarget();
    bArmed = false;
    bWorking = false;
    Held = 0.0f;
    Prompt.Reset();
    if (!Activity) { return; }

    if (Activity->Kind == ETNWKRoamActivityKind::Dwell)
    {
        if (Activity->bSeated && Hooks.StandPlayer) { Hooks.StandPlayer(StoodAt, StoodYaw); }
    }
    else if (bCompleted)
    {
        SayNextLine(*Activity);
    }
    if (bCompleted) { ++TimesDone.FindOrAdd(Activity->ActivityId, 0); }
    ReadyAt.Add(Activity->ActivityId, RoamSeconds + Activity->CooldownSeconds);
    RaiseFor(ETNWKRoamEventKind::ActivityEnded, *Activity, Strokes, bCompleted);
    if (Activity->OnEnd) { Activity->OnEnd(bCompleted); } // Last: it may start anything.
}

void UTNWKFreeRoamDirector::StopActivity()
{
    End(false);
    Shown = FTarget();
    bArmed = false;
    if (!Carrying.IsNone())
    {
        const FName What = Carrying;
        Carrying = NAME_None;
        RaiseSimple(ETNWKRoamEventKind::CarrySetDown, What, FText::GetEmpty());
    }
}

FName UTNWKFreeRoamDirector::GetActiveActivity() const
{
    return Activities.IsValidIndex(ActiveIndex) && Activities[ActiveIndex] ? Activities[ActiveIndex]->ActivityId : FName();
}

bool UTNWKFreeRoamDirector::GetStoodPlace(FVector& OutFeet, float& OutYaw) const
{
    if (GetActiveActivity().IsNone()) { return false; }
    OutFeet = StoodAt;
    OutYaw = StoodYaw;
    return true;
}

void UTNWKFreeRoamDirector::TakeOffer(FName MissionId)
{
    Prompt.Reset();
    StopActivity();
    bStoryStale = true;
    RaiseSimple(ETNWKRoamEventKind::OfferTaken, MissionId, FText::GetEmpty());
    if (Hooks.StartMission)
    {
        const TFunction<void(FName)> StartMission = Hooks.StartMission; // The call may end this session.
        StartMission(MissionId);
    }
    else if (UTNWKMissionDirector* Missions = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTNWKMissionDirector>() : nullptr)
    {
        Missions->RequestStart(MissionId);
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Finding the way

ETNWKPlaceMemory UTNWKFreeRoamDirector::GetMemory(FName Place) const
{
    const ETNWKPlaceMemory* Known = Memory.Find(Place);
    return Known ? *Known : ETNWKPlaceMemory::Unknown;
}

void UTNWKFreeRoamDirector::HearOf(FName Place)
{
    ETNWKPlaceMemory& Known = Memory.FindOrAdd(Place, ETNWKPlaceMemory::Unknown);
    if (Known == ETNWKPlaceMemory::Unknown) { Known = ETNWKPlaceMemory::Heard; }
}

FText UTNWKFreeRoamDirector::DirectionsTo(FName RoadNode, const FVector& From) const
{
    const int32 To = Roads.FindNode(RoadNode);
    if (To == INDEX_NONE) { return FText::GetEmpty(); }
    return Roads.Describe(Roads.FindRoute(Roads.NearestNode(FVector2D(From)), To));
}

FText UTNWKFreeRoamDirector::DescribeWhere(const FVector& From, const FVector& CameraForward, const FVector& To)
{
    const FVector Way = To - From;
    const double Metres = Way.Size2D() / 100.0;
    if (Metres < 6.0) { return LOCTEXT("RightHere", "Right here."); }

    const double Turn = FMath::FindDeltaAngleDegrees(CameraForward.Rotation().Yaw, Way.Rotation().Yaw);
    const FText Side = FMath::Abs(Turn) < 35.0 ? LOCTEXT("Ahead", "Ahead of you")
        : FMath::Abs(Turn) > 135.0 ? LOCTEXT("Behind", "Behind you")
        : Turn > 0.0 ? LOCTEXT("ToRight", "To your right") : LOCTEXT("ToLeft", "To your left");
    if (Metres < 80.0) { return FText::Format(LOCTEXT("NearBy", "{0}, a short walk."), Side); }
    if (Metres < 400.0) { return FText::Format(LOCTEXT("FewMinutes", "{0}, a few minutes on foot."), Side); }
    return FText::Format(LOCTEXT("ARide", "{0}, a ride away."), Side);
}

void UTNWKFreeRoamDirector::GetNotebookLines(const FVector& PlayerLocation, TArray<FText>& Out)
{
    Out.Reset();
    for (const FName Mission : GetOffers())
    {
        const UTNWKMissionStartAsset* Start = FindStart(Mission);
        if (!Start) { continue; }
        const FText Way = Start->RoadNode.IsNone() ? FText::GetEmpty() : DirectionsTo(Start->RoadNode, PlayerLocation);
        Out.Add(Way.IsEmpty() ? Start->PencilNote : FText::Format(LOCTEXT("NoteAndWay", "{0} {1}"), Start->PencilNote, Way));
    }
    TArray<FText> Seen;
    TArray<FText> Told;
    for (const TPair<FName, ETNWKPlaceMemory>& Known : Memory)
    {
        const FTNWKRoamPlace* Place = Places.FindByPredicate([&Known](const FTNWKRoamPlace& Each) { return Each.Id == Known.Key; });
        const int32 Node = Roads.FindNode(Known.Key);
        const FText Name = Place ? Place->Name : Node != INDEX_NONE ? Roads.GetNodes()[Node].Name : FText::GetEmpty();
        if (Name.IsEmpty()) { continue; }
        (Known.Value == ETNWKPlaceMemory::Found ? Seen : Told).Add(Name);
    }
    if (Seen.Num() > 0) { Out.Add(FText::Format(LOCTEXT("PlacesSeen", "Been to: {0}."), FText::Join(LOCTEXT("Comma", ", "), Seen))); }
    if (Told.Num() > 0) { Out.Add(FText::Format(LOCTEXT("PlacesHeard", "Heard of: {0}."), FText::Join(LOCTEXT("Comma", ", "), Told))); }
}

// ---------------------------------------------------------------------------------------------------------------
// Time, and coming back

FTNWKRestPlan UTNWKFreeRoamDirector::PlanRest(float NowMinutes, ETNWKRestUntil Until)
{
    FTNWKRestPlan Plan;
    switch (Until)
    {
    case ETNWKRestUntil::Morning:
        Plan.ToMinutes = 6.5f * 60.0f;
        Plan.Title = LOCTEXT("RestMorning", "Morning");
        break;
    case ETNWKRestUntil::Noon:
        Plan.ToMinutes = 12.0f * 60.0f;
        Plan.Title = LOCTEXT("RestNoon", "Noon");
        break;
    case ETNWKRestUntil::Evening:
        Plan.ToMinutes = 18.0f * 60.0f;
        Plan.Title = LOCTEXT("RestEvening", "Evening");
        break;
    default:
        Plan.ToMinutes = 21.5f * 60.0f;
        Plan.Title = LOCTEXT("RestNight", "Night");
        break;
    }
    Plan.Days = Plan.ToMinutes <= NowMinutes ? 1 : 0;
    return Plan;
}

void UTNWKFreeRoamDirector::MarkSafe(const FVector& Location, float Yaw)
{
    bHasSafe = true;
    SafeLocation = Location;
    SafeYaw = Yaw;
    LastSafeAt = RoamSeconds;
    CalmSeconds = 0.0f;
    FTNWKRoamEvent Event;
    Event.Kind = ETNWKRoamEventKind::SafePoint;
    Event.Location = Location;
    Event.Yaw = Yaw;
    Raise(Event);
}

bool UTNWKFreeRoamDirector::NoteRestart(FName Mission, FName Stage)
{
    if (Mission != RestartMission || Stage != RestartStage)
    {
        RestartMission = Mission;
        RestartStage = Stage;
        RestartCount = 0;
    }
    return ++RestartCount == RestartsBeforeHelp; // Once: an offer, not a comment on how it is going.
}

FText UTNWKFreeRoamDirector::RestartLine(const FText& Where)
{
    return Where.IsEmpty() ? LOCTEXT("RestartPlain", "Back a little way.") : FText::Format(LOCTEXT("RestartAt", "Back to {0}."), Where);
}

bool UTNWKFreeRoamDirector::IsKindWording(const FString& Text)
{
    static const TCHAR* const Unkind[] = {
        TEXT("fail"), TEXT("game over"), TEXT("you died"), TEXT("you are dead"), TEXT("wasted"), TEXT("try harder"), TEXT("too slow"),
        TEXT("wrong"), TEXT("lost"), TEXT("score"), TEXT("honour"), TEXT("honor"), TEXT("reputation"), TEXT("penalty"), TEXT("punish")
    };
    for (const TCHAR* Word : Unkind)
    {
        if (Text.Contains(Word, ESearchCase::IgnoreCase)) { return false; }
    }
    return true;
}

#undef LOCTEXT_NAMESPACE
