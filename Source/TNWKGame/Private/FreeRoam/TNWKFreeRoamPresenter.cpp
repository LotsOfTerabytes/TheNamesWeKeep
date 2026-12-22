// UTNWKFreeRoamDirector's engine side: reading the player, and showing prompts, lines, pages and covers.

#include "FreeRoam/TNWKFreeRoamDirector.h"

#include "Atmosphere/TNWKAtmosphereDirector.h"
#include "Camera/PlayerCameraManager.h"
#include "Cover/TNWKCoverSubsystem.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "FreeRoam/TNWKFreeRoamSave.h"
#include "Horse/TNWKHorse.h"
#include "Player/TNWKPlayerCharacter.h"
#include "Player/TNWKPlayerController.h"
#include "Save/TNWKSaveSubsystem.h"
#include "Script/TNWKMissionTypes.h"
#include "Subtitles/TNWKSubtitleSubsystem.h"
#include "Subtitles/TNWKSubtitleTypes.h"

#define LOCTEXT_NAMESPACE "TNWKFreeRoam"

namespace TNWKRoamPresenter
{
    /** Its own conversation key: a new line of ours replaces only ours. */
    constexpr int64 LineKey = -808;

    const TCHAR* const SaveKey = TEXT("roam.known");

    TArray<TSharedPtr<FJsonValue>> ToValues(const TArray<FString>& Strings)
    {
        TArray<TSharedPtr<FJsonValue>> Out;
        Out.Reserve(Strings.Num());
        for (const FString& Each : Strings) { Out.Add(MakeShared<FJsonValueString>(Each)); }
        return Out;
    }

    TArray<FString> ToStrings(const FJsonObject& Object, const TCHAR* Field)
    {
        TArray<FString> Out;
        const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
        if (Object.TryGetArrayField(Field, Values) && Values)
        {
            for (const TSharedPtr<FJsonValue>& Each : *Values)
            {
                FString Text;
                if (Each.IsValid() && Each->TryGetString(Text)) { Out.Add(Text); }
            }
        }
        return Out;
    }
}

void UTNWKFreeRoamDirector::TickForPlayer(const ATNWKPlayerController& PlayerController, float DeltaSeconds, bool bMissionRunning, bool bCalm)
{
    PollCover();
    const UGameInstance* Game = GetGameInstance();
    const ATNWKPlayerCharacter* Character = PlayerController.GetPlayerCharacter();
    UTNWKPlayHudSubsystem* Hud = Game ? Game->GetSubsystem<UTNWKPlayHudSubsystem>() : nullptr;
    if (!Character || !Hud || Hud->IsMenuOpen())
    {
        return; // Paused or reading: a seat is kept.
    }
    const UTNWKCoverSubsystem* Cover = Game->GetSubsystem<UTNWKCoverSubsystem>();
    const UTNWKSubtitleSubsystem* Subtitles = Game->GetSubsystem<UTNWKSubtitleSubsystem>();
    const ETNWKCoverPhase Phase = Cover ? Cover->GetPhase() : ETNWKCoverPhase::Clear;
    const FTNWKPlayerInputFrame& Input = PlayerController.GetLastInputFrame();

    FTNWKRoamFrame Frame;
    Frame.DeltaSeconds = DeltaSeconds;
    const ATNWKHorse* Riding = Character->GetHorse();
    const AActor* Body = Riding ? static_cast<const AActor*>(Riding) : Character;
    Frame.Player = Body->GetActorLocation() - FVector(0.0, 0.0, Body->GetSimpleCollisionHalfHeight());
    Frame.PlayerYaw = static_cast<float>(Body->GetActorRotation().Yaw);
    FVector Eye = FVector::ZeroVector;
    FRotator Look = FRotator::ZeroRotator;
    PlayerController.GetPlayerViewPoint(Eye, Look);
    Frame.CameraForward = Look.Vector();
    if (Riding) { Frame.Horse = Frame.Player; }
    else if (const AActor* Own = Horse.Get()) { Frame.Horse = Own->GetActorLocation(); }
    if (const UTNWKAtmosphereDirector* Sky = UTNWKAtmosphereDirector::Get(&PlayerController)) { Frame.ClockMinutes = Sky->GetClockMinutes(); }
    Frame.bFree = PlayerController.HasGameplayControl() && (Phase == ETNWKCoverPhase::Clear || Phase == ETNWKCoverPhase::Revealing);
    Frame.bMissionRunning = bMissionRunning;
    Frame.bMounted = Character->IsMounted();
    Frame.bMoving = !Input.Move.IsNearlyZero();
    Frame.bCalm = bCalm;
    Frame.bPrimaryPressed = Input.bPrimaryPressed;
    Frame.bPrimaryDown = Input.bPrimaryDown;
    Frame.bBackPressed = Input.bBackPressed;
    // The HUD holds one prompt. If it is not the one put there last frame, a mission owns it.
    const TOptional<FTNWKPlayPrompt>& Up = Hud->GetPrompt();
    Frame.bOtherPrompt = (Up.IsSet() && !(bMyPrompt && Up->Verb.EqualTo(MyVerb))) || (Subtitles && Subtitles->IsChoiceOpen());

    Step(Frame);

    if (Prompt.IsSet() && !Frame.bOtherPrompt)
    {
        Hud->SetPrompt(Prompt.GetValue());
        MyVerb = Prompt->Verb;
        bMyPrompt = true;
    }
    else
    {
        if (bMyPrompt && !Frame.bOtherPrompt) { Hud->ClearPrompt(); }
        bMyPrompt = false;
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Showing

void UTNWKFreeRoamDirector::Present(const FTNWKRoamEvent& Event)
{
    switch (Event.Kind)
    {
    case ETNWKRoamEventKind::PlaceFound:
        ShowLine(NAME_None, Event.Text, 3.0f);
        break;
    case ETNWKRoamEventKind::Line:
    case ETNWKRoamEventKind::Hail:
    case ETNWKRoamEventKind::TurnBack:
        ShowLine(Event.Id, Event.Text, 0.0f);
        break;
    case ETNWKRoamEventKind::PageWanted:
        if (Event.Activity) { ShowPage(*Event.Activity); }
        break;
    case ETNWKRoamEventKind::RestWanted:
        AskRest();
        break;
    case ETNWKRoamEventKind::BringBack:
        if (Hooks.PlacePlayer)
        {
            const FVector Where = Event.Location;
            const float Facing = Event.Yaw;
            RunCovered(ETNWKCoverReason::MissionStartFade, FTNWKCoverCard(), [this, Where, Facing]()
            {
                if (Hooks.PlacePlayer) { Hooks.PlacePlayer(Where, Facing); }
            });
        }
        break;
    case ETNWKRoamEventKind::SafePoint:
        if (Hooks.PlacePlayer) // A level in play, not a test's bare director.
        {
            FString Error;
            UTNWKSaveSubsystem* Saves = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTNWKSaveSubsystem>() : nullptr;
            // On a worker: this happens in the middle of play. A refusal (something is in the way) keeps the one before.
            if (Saves && Saves->RefreshLastSafe(Error)) { bSafeSaved = true; }
            else if (Saves) { UE_LOG(LogTNWKFreeRoam, Log, TEXT("The last safe place was not saved: %s"), *Error); }
        }
        break;
    default:
        break;
    }
}

void UTNWKFreeRoamDirector::ShowLine(FName Speaker, const FText& Text, float Seconds) const
{
    UTNWKSubtitleSubsystem* Subtitles = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTNWKSubtitleSubsystem>() : nullptr;
    if (!Subtitles || Text.IsEmpty())
    {
        return;
    }
    FTNWKSubtitleLine Line;
    Line.ConversationKey = TNWKRoamPresenter::LineKey;
    Line.LineId = TEXT("free_roam");
    Line.Speaker = Speaker;
    Line.Text = Text;
    Line.DurationSeconds = Seconds;
    Subtitles->HandleLineStarted(Line);
}

void UTNWKFreeRoamDirector::ShowPage(const UTNWKFreeRoamActivity& Activity)
{
    UTNWKPlayHudSubsystem* Hud = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTNWKPlayHudSubsystem>() : nullptr;
    if (!Hud || Hud->IsMenuOpen())
    {
        return;
    }
    FTNWKPlayMenu Page;
    Page.Title = Activity.PageTitle;
    Page.Body = Activity.PageBody;
    Page.Buttons.Add(LOCTEXT("PageDone", "Put it back"));
    Page.bFullScreen = false;
    Page.BackButton = 0;
    Hud->OpenMenu(Page, FTNWKOnMenuChosen());
}

bool UTNWKFreeRoamDirector::OpenNotebook(const FVector& PlayerLocation)
{
    UTNWKPlayHudSubsystem* Hud = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTNWKPlayHudSubsystem>() : nullptr;
    if (!Hud || Hud->IsMenuOpen())
    {
        return false;
    }
    FTNWKPlayMenu Page;
    Page.Title = LOCTEXT("Notebook", "Notebook");
    GetNotebookLines(PlayerLocation, Page.Body);
    if (Page.Body.Num() == 0) { Page.Body.Add(LOCTEXT("NotebookEmpty", "Nothing written yet.")); }
    Page.Buttons.Add(LOCTEXT("NotebookClose", "Close it"));
    Page.bFullScreen = false;
    Page.BackButton = 0;
    Hud->OpenMenu(Page, FTNWKOnMenuChosen());
    return true;
}

void UTNWKFreeRoamDirector::AskRest()
{
    UTNWKPlayHudSubsystem* Hud = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTNWKPlayHudSubsystem>() : nullptr;
    if (!Hud || Hud->IsMenuOpen())
    {
        return;
    }
    FTNWKPlayMenu Page;
    Page.Title = LOCTEXT("RestTitle", "Rest until");
    Page.Buttons.Add(LOCTEXT("RestMorning", "Morning"));
    Page.Buttons.Add(LOCTEXT("RestNoon", "Noon"));
    Page.Buttons.Add(LOCTEXT("RestEvening", "Evening"));
    Page.Buttons.Add(LOCTEXT("RestNight", "Night"));
    Page.Buttons.Add(LOCTEXT("RestNo", "Stay up"));
    Page.bFullScreen = false;
    Page.BackButton = 4;
    Hud->OpenMenu(Page, FTNWKOnMenuChosen::CreateWeakLambda(this, [this](int32 Button)
    {
        if (Button >= 0 && Button < 4) { Rest(static_cast<ETNWKRestUntil>(Button)); }
    }));
}

// ---------------------------------------------------------------------------------------------------------------
// Behind covers

void UTNWKFreeRoamDirector::RunCovered(ETNWKCoverReason Reason, const FTNWKCoverCard& Card, TFunction<void()> Work)
{
    UTNWKCoverSubsystem* Cover = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTNWKCoverSubsystem>() : nullptr;
    if (!Cover)
    {
        Work();
        return;
    }
    if (CoverWork)
    {
        return; // One at a time: the second would only undo the first.
    }
    CoverWork = MoveTemp(Work);
    CoverToken = Cover->BeginCover(Reason, Card, FTNWKCoverOptions());
}

void UTNWKFreeRoamDirector::PollCover()
{
    if (!CoverToken.IsValid())
    {
        return;
    }
    UTNWKCoverSubsystem* Cover = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTNWKCoverSubsystem>() : nullptr;
    if (Cover && CoverWork && !Cover->IsCovered())
    {
        return;
    }
    const TFunction<void()> Work = MoveTemp(CoverWork);
    CoverWork = nullptr;
    const FTNWKCoverToken Mine = CoverToken;
    CoverToken = FTNWKCoverToken();
    if (Work) { Work(); }
    if (Cover) { Cover->EndCoverWhenReady(Mine); }
}

void UTNWKFreeRoamDirector::Rest(ETNWKRestUntil Until)
{
    const UWorld* World = GetWorld();
    UTNWKAtmosphereDirector* Sky = World ? World->GetSubsystem<UTNWKAtmosphereDirector>() : nullptr;
    const FTNWKRestPlan Plan = PlanRest(Sky ? Sky->GetClockMinutes() : 720.0f, Until);
    FTNWKCoverCard Card;
    Card.Kind = ETNWKCoverCardKind::Sleep;
    Card.Title = Plan.Title;
    const TWeakObjectPtr<UTNWKAtmosphereDirector> WeakSky(Sky);
    RunCovered(ETNWKCoverReason::Sleep, Card, [this, Plan, WeakSky]()
    {
        PassDays(Plan.Days);
        if (Hooks.SetClock) { Hooks.SetClock(Plan.ToMinutes); }
        else if (UTNWKAtmosphereDirector* Live = WeakSky.Get()) { Live->SetClockMinutes(Plan.ToMinutes); }
        LastClock = -1.0f; // That midnight is already counted.
    });
}

void UTNWKFreeRoamDirector::ReturnToSafe()
{
    if (!bHasSafe)
    {
        UE_LOG(LogTNWKFreeRoam, Warning, TEXT("There is no safe place to go back to yet."));
        return;
    }
    StopActivity();
    const FTNWKRoamPlace* Near = Places.FindByPredicate([this](const FTNWKRoamPlace& Each) { return FVector::DistSquared2D(Each.Location, SafeLocation) <= FMath::Square(static_cast<double>(Each.Radius)); });
    FTNWKCoverCard Card;
    Card.Kind = ETNWKCoverCardKind::Restart;
    Card.Line = RestartLine(Near ? Near->Name : FText::GetEmpty());
    RunCovered(ETNWKCoverReason::CheckpointRestart, Card, [this]()
    {
        // Only a save this session made: an older one could belong to another game.
        UTNWKSaveSubsystem* Saves = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTNWKSaveSubsystem>() : nullptr;
        if (bSafeSaved && Saves)
        {
            const FStorySaveLoadResult Loaded = Saves->LoadFromSlot(UTNWKSaveSubsystem::LastSafeSlot());
            if (!Loaded.bOk) { UE_LOG(LogTNWKFreeRoam, Warning, TEXT("The last safe save could not be loaded: %s"), *Loaded.Message); }
        }
        if (Hooks.PlacePlayer) { Hooks.PlacePlayer(SafeLocation, SafeYaw); }
    });
}

void UTNWKFreeRoamDirector::HandleMissionEvent(const FTNWKMissionEvent& Event)
{
    switch (Event.Type)
    {
    case ETNWKMissionEventType::Restarted:
        if (NoteRestart(Event.MissionId, Event.StageId) && Hooks.OfferHelp) { Hooks.OfferHelp(Event.MissionId, Event.StageId); }
        break;
    case ETNWKMissionEventType::MissionStarted:
        StopActivity();
        break;
    case ETNWKMissionEventType::MissionCompleted:
    case ETNWKMissionEventType::MissionAbandoned:
        SetMissionArea(FTNWKRoamBounds());
        RestartCount = 0;
        break;
    default:
        break;
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Saving

void UTNWKFreeRoamDirector::SaveTo(FStorySavePhysical& Physical) const
{
    TArray<FString> Found;
    TArray<FString> Heard;
    TArray<FString> Done;
    for (const TPair<FName, ETNWKPlaceMemory>& Known : Memory)
    {
        if (Known.Value == ETNWKPlaceMemory::Unknown) { continue; }
        (Known.Value == ETNWKPlaceMemory::Found ? Found : Heard).Add(Known.Key.ToString());
    }
    for (const TPair<FName, int32>& Each : TimesDone) { Done.Add(FString::Printf(TEXT("%s:%d"), *Each.Key.ToString(), Each.Value)); }

    const TSharedRef<FJsonObject> Entity = MakeShared<FJsonObject>();
    Entity->SetNumberField(TEXT("v"), 1);
    Entity->SetArrayField(TEXT("found"), TNWKRoamPresenter::ToValues(Found));
    Entity->SetArrayField(TEXT("heard"), TNWKRoamPresenter::ToValues(Heard));
    Entity->SetArrayField(TEXT("done"), TNWKRoamPresenter::ToValues(Done));
    if (bHasSafe)
    {
        Entity->SetNumberField(TEXT("safeX"), SafeLocation.X);
        Entity->SetNumberField(TEXT("safeY"), SafeLocation.Y);
        Entity->SetNumberField(TEXT("safeZ"), SafeLocation.Z);
        Entity->SetNumberField(TEXT("safeYaw"), SafeYaw);
    }
    Physical.Entities.WriteEntity(TNWKRoamPresenter::SaveKey, Entity);
}

void UTNWKFreeRoamDirector::LoadFrom(const FStorySavePhysical& Physical)
{
    Memory.Reset();
    TimesDone.Reset();
    bHasSafe = false;
    bStoryStale = true;
    const TSharedPtr<FJsonObject> Entity = Physical.Entities.ReadEntity(TNWKRoamPresenter::SaveKey);
    if (!Entity.IsValid())
    {
        return; // A save from before free roam: nothing is known yet.
    }
    for (const FString& Each : TNWKRoamPresenter::ToStrings(*Entity, TEXT("heard"))) { Memory.Add(FName(*Each), ETNWKPlaceMemory::Heard); }
    for (const FString& Each : TNWKRoamPresenter::ToStrings(*Entity, TEXT("found"))) { Memory.Add(FName(*Each), ETNWKPlaceMemory::Found); }
    for (const FString& Each : TNWKRoamPresenter::ToStrings(*Entity, TEXT("done")))
    {
        FString Id;
        FString Count;
        if (Each.Split(TEXT(":"), &Id, &Count, ESearchCase::CaseSensitive, ESearchDir::FromEnd)) { TimesDone.Add(FName(*Id), FCString::Atoi(*Count)); }
    }
    double X = 0.0;
    double Y = 0.0;
    double Z = 0.0;
    double Facing = 0.0;
    if (Entity->TryGetNumberField(TEXT("safeX"), X) && Entity->TryGetNumberField(TEXT("safeY"), Y) && Entity->TryGetNumberField(TEXT("safeZ"), Z) && Entity->TryGetNumberField(TEXT("safeYaw"), Facing))
    {
        bHasSafe = true;
        SafeLocation = FVector(X, Y, Z);
        SafeYaw = static_cast<float>(Facing);
    }
}

#undef LOCTEXT_NAMESPACE
