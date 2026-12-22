// The early playable's saves: when the game keeps the player's place, and how Continue gives it back.

#include "Opening/TNWKOpeningSave.h"

#include "Atmosphere/TNWKAtmosphereDirector.h"
#include "Cover/TNWKCoverSubsystem.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "FreeRoam/TNWKFreeRoamDirector.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Horse/TNWKHorse.h"
#include "Horse/TNWKHorseRecordCodec.h"
#include "Horse/TNWKHorseRiderComponent.h"
#include "Opening/TNWKOpeningDirector.h"
#include "Opening/TNWKOpeningPlaces.h"
#include "Opening/TNWKOpeningValley.h"
#include "Play/TNWKPlayHudSubsystem.h"
#include "Player/TNWKPlayerCharacter.h"
#include "Save/TNWKSaveSubsystem.h"
#include "Script/TNWKMissionDirector.h"
#include "Subtitles/TNWKSubtitleSubsystem.h"
#include "Weather/TNWKWeatherController.h"
#include "WorldState/StoryJournalState.h"
#include "WorldState/TNWKStorySubsystem.h"

#define LOCTEXT_NAMESPACE "TNWKOpeningSave"

namespace
{
    const TCHAR* const SceneKey = TEXT("roam.scene");
    const TCHAR* const HorseKey = TEXT("horse.amos");
    const TCHAR* const PhaseNames[] = { TEXT("none"), TEXT("evening"), TEXT("day"), TEXT("mission") };

    TArray<TSharedPtr<FJsonValue>> Names(const TArray<FName>& From)
    {
        TArray<TSharedPtr<FJsonValue>> Out;
        for (const FName Each : From) { Out.Add(MakeShared<FJsonValueString>(Each.ToString())); }
        return Out;
    }

    TArray<FName> Names(const FJsonObject& From, const TCHAR* Field)
    {
        TArray<FName> Out;
        TArray<FString> Text;
        From.TryGetStringArrayField(Field, Text);
        for (const FString& Each : Text) { Out.Add(FName(*Each)); }
        return Out;
    }

    TArray<TSharedPtr<FJsonValue>> Numbers(double A, double B, double C)
    {
        return { MakeShared<FJsonValueNumber>(A), MakeShared<FJsonValueNumber>(B), MakeShared<FJsonValueNumber>(C) };
    }

    bool ReadVector(const FJsonObject& From, const TCHAR* Field, FVector& Out)
    {
        const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
        return From.TryGetArrayField(Field, Values) && Values && Values->Num() == 3
            && (*Values)[0]->TryGetNumber(Out.X) && (*Values)[1]->TryGetNumber(Out.Y) && (*Values)[2]->TryGetNumber(Out.Z) && !Out.ContainsNaN();
    }

    template <typename RecordType>
    TOptional<RecordType> ReadRecord(const FStorySavePhysical& Physical)
    {
        const TSharedPtr<FJsonObject> Entity = Physical.Entities.ReadEntity(RecordType::Key());
        RecordType Record;
        return Entity.IsValid() && RecordType::FromJson(*Entity, Record) ? TOptional<RecordType>(Record) : TOptional<RecordType>();
    }

    /** Where to stand: the ground there now, or a floor above it that the save remembers. Unset outside the valley. */
    TOptional<FVector> Footing(const FVector& Saved)
    {
        using FLand = FTNWKValleyShape;
        if (Saved.X <= FLand::MinX || Saved.X >= FLand::MaxX || Saved.Y <= FLand::MinY || Saved.Y >= FLand::MaxY) { return {}; }
        FVector Feet = FLand::Get().On(Saved.X, Saved.Y);
        if (Saved.Z > Feet.Z && Saved.Z < Feet.Z + 400.0) { Feet.Z = Saved.Z; }
        return Feet;
    }
}

// ---------------------------------------------------------------------------------------------------------------
// The save's own text

void FTNWKOpeningPlace::Write(FStorySavePhysical& Physical) const
{
    // A copy of the player's object, because the one here may belong to a save a worker is still writing.
    const TSharedRef<FJsonObject> Who = MakeShared<FJsonObject>();
    Who->Values = Physical.Player->Values;
    for (const TCHAR* Field : { TEXT("position"), TEXT("rotation"), TEXT("mount") }) { Who->RemoveField(Field); }
    if (Player.IsSet())
    {
        Who->SetArrayField(TEXT("position"), Numbers(Player->Feet.X, Player->Feet.Y, Player->Feet.Z));
        Who->SetArrayField(TEXT("rotation"), Numbers(0.0, Player->Yaw, 0.0));
        if (bRiding) { Who->SetStringField(TEXT("mount"), HorseKey); }
    }
    Physical.Player = Who;

    if (Phase == ETNWKOpeningPhase::None)
    {
        Physical.Entities.RemoveEntity(SceneKey);
        return;
    }
    const TSharedRef<FJsonObject> Scene = MakeShared<FJsonObject>();
    Scene->SetNumberField(TEXT("v"), 1);
    Scene->SetStringField(TEXT("phase"), PhaseNames[static_cast<int32>(Phase)]);
    Scene->SetArrayField(TEXT("firesides"), Names(Firesides));
    Scene->SetArrayField(TEXT("notices"), Names(Notices));
    Scene->SetArrayField(TEXT("talks"), Names(Talks));
    Physical.Entities.WriteEntity(SceneKey, Scene);
}

FTNWKOpeningPlace FTNWKOpeningPlace::Read(const FStorySavePhysical& Physical)
{
    FTNWKOpeningPlace Out;
    if (const TSharedPtr<FJsonObject> Scene = Physical.Entities.ReadEntity(SceneKey))
    {
        FString Called;
        Scene->TryGetStringField(TEXT("phase"), Called);
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(PhaseNames); ++Index)
        {
            if (Called == PhaseNames[Index]) { Out.Phase = static_cast<ETNWKOpeningPhase>(Index); }
        }
        Out.Firesides = Names(*Scene, TEXT("firesides"));
        Out.Notices = Names(*Scene, TEXT("notices"));
        Out.Talks = Names(*Scene, TEXT("talks"));
    }
    FStand Stand;
    FVector Turned = FVector::ZeroVector;
    if (ReadVector(*Physical.Player, TEXT("position"), Stand.Feet))
    {
        ReadVector(*Physical.Player, TEXT("rotation"), Turned);
        Stand.Yaw = static_cast<float>(Turned.Y);
        Out.Player = Stand;
        Out.bRiding = Physical.Player->HasTypedField<EJson::String>(TEXT("mount"));
    }
    FTNWKHorseRecord Record;
    FString Error;
    const TSharedPtr<FJsonObject> Entity = Physical.Entities.ReadEntity(HorseKey);
    if (Entity.IsValid() && FTNWKHorseRecordCodec::FromJson(HorseKey, *Entity, Record, Error))
    {
        Out.Horse = FStand{ Record.Whereabouts.Location, Record.Whereabouts.YawDegrees };
    }
    return Out;
}

// ---------------------------------------------------------------------------------------------------------------
// The save system's questions

void FTNWKOpeningSaves::SaveTo(FStorySavePhysical& Physical)
{
    const FTNWKOpeningPlace Now = Director.WhereNow();
    Now.Write(Physical);
    const FName Zone = Director.Story->GetJournalState()->World().State().Zone;
    Physical.SetPlayerZone(Zone.IsNone() ? FName(TEXT("mercy")) : Zone);
    if (Director.Horse && Now.Horse.IsSet())
    {
        FTNWKHorseRecord Record;
        FString Error;
        if (const TSharedPtr<FJsonObject> Before = Physical.Entities.ReadEntity(HorseKey)) { FTNWKHorseRecordCodec::FromJson(HorseKey, *Before, Record, Error); }
        Record.HorseId = HorseKey;
        Record.OwnerId = TEXT("amos");
        Director.Horse->CaptureIntoRecord(Record);
        Record.Whereabouts.Location = Now.Horse->Feet;
        Physical.Entities.WriteEntity(HorseKey, FTNWKHorseRecordCodec::ToJson(Record));
    }
}

void FTNWKOpeningSaves::LoadFrom(const FStorySavePhysical& Physical)
{
    Loaded = FTNWKOpeningPlace::Read(Physical);
    LoadedClock = ReadRecord<FStoryClockRecord>(Physical);
    LoadedWeather = ReadRecord<FStoryWeatherRecord>(Physical);
    LoadedSurface = ReadRecord<FStorySurfaceRecord>(Physical);
    LoadedHorse = Physical.Entities.ReadEntity(HorseKey);
}

FString FTNWKOpeningSaves::GetSaveBlockerName() const
{
    const TCHAR* Why = Director.WhyNotSave();
    return Why ? Why : TEXT("nothing");
}

bool FTNWKOpeningSaves::IsSaveBlocked() const
{
    return Director.WhyNotSave() != nullptr;
}

void FTNWKOpeningSaves::CaptureForSave(FStoryClockRecord& Out) const
{
    const FStoryWorld& World = Director.Story->GetJournalState()->World();
    Out.DayCount = FMath::Max(0, World.Date() - World.Content().Calendar.StartDate);
    Out.Minute = Director.Atmosphere.IsValid() ? FMath::Clamp(FMath::FloorToInt32(Director.Atmosphere->GetClockMinutes()), 0, 1439) : 0;
}

void FTNWKOpeningSaves::CaptureForSave(FStoryWeatherRecord& Out) const
{
    const UTNWKWeatherController* Weather = UTNWKWeatherController::Get(Director.GetWorld());
    const FTNWKWeatherSave Now = Weather ? Weather->GetSaveState() : FTNWKWeatherSave();
    const auto NameOf = [](ETNWKWeather State) { return FName(TNWKAtmosphere::LexWeather(static_cast<ETNWKAtmosphereWeather>(State))); };
    Out.State = NameOf(Now.State);
    Out.TransitionTo = Now.Target == Now.State ? FName() : NameOf(Now.Target);
    Out.TransitionAlpha = Now.Progress; // Settled, how far through the spell: see FTNWKWeatherSave.
    Out.Seed = Now.Seed;
}

void FTNWKOpeningSaves::CaptureForSave(FStorySurfaceRecord& Out) const
{
    const UTNWKWeatherController* Weather = UTNWKWeatherController::Get(Director.GetWorld());
    const FTNWKWeatherSave Now = Weather ? Weather->GetSaveState() : FTNWKWeatherSave();
    Out.Wetness = Now.Wetness;
    Out.SnowAmount = Now.SnowAmount;
}

// ---------------------------------------------------------------------------------------------------------------
// The director's side: when

void ATNWKOpeningDirector::SetupSaves()
{
    UTNWKSaveSubsystem* Saves = UTNWKSaveSubsystem::Get(this);
    if (!Saves) { return; }
    Keeper = MakeShared<FTNWKOpeningSaves>(*this);
    Saves->RegisterContributor(Keeper.Get());
    Saves->RegisterSaveBlocker(Keeper.Get());
    Saves->GetWorldSources().SetClockSource(Keeper.Get());
    Saves->GetWorldSources().SetWeatherSource(Keeper.Get());
    Saves->GetWorldSources().SetSurfaceSource(Keeper.Get());
    Saves->bAutosaveDuringMissions = true; // GoOn picks a mission up from its checkpoint.
    Saves->OnSaveFinished.AddUObject(this, &ATNWKOpeningDirector::HandleSaved);
}

void ATNWKOpeningDirector::EndSaves()
{
    UTNWKSaveSubsystem* Saves = UTNWKSaveSubsystem::Get(this);
    if (Saves && Keeper.IsValid())
    {
        Saves->CancelAutosave();
        Saves->bAutosaveDuringMissions = false;
        Saves->OnSaveFinished.RemoveAll(this);
        Saves->GetWorldSources().SetClockSource(nullptr);
        Saves->GetWorldSources().SetWeatherSource(nullptr);
        Saves->GetWorldSources().SetSurfaceSource(nullptr);
        Saves->UnregisterSaveBlocker(Keeper.Get());
        Saves->UnregisterContributor(Keeper.Get());
    }
    Keeper.Reset();
}

void ATNWKOpeningDirector::KeepPlace(EStoryAutosaveReason Reason)
{
    if (UTNWKSaveSubsystem* Saves = UTNWKSaveSubsystem::Get(this)) { Saves->RequestAutosave(Reason); }
}

void ATNWKOpeningDirector::HandleSaved(const FString& Slot, bool bOk, const FString& Error)
{
    if (!bOk) { Problem(FString::Printf(TEXT("saving %s failed: %s"), *Slot, *Error)); }
    if (!bOk || Slot.StartsWith(TEXT("auto_"))) { Hud->ShowSaved(bOk); }
}

const TCHAR* ATNWKOpeningDirector::WhyNotSave() const
{
    if (PlayPhase == ETNWKOpeningPhase::None) { return TEXT("nothing to come back to"); }
    if (bCarrying || (Roam.IsValid() && !Roam->GetCarrying().IsNone())) { return TEXT("a carry"); }
    if (Subtitles->IsChoiceOpen()) { return TEXT("a choice"); }
    if (IsTalking(LatestTalk)) { return TEXT("a conversation"); }
    if (bScuffling) { return TEXT("a fight"); }
    if (bHoldSaves) { return TEXT("the middle of something"); }
    // The boundary itself, before the stage's first step has run, is a good moment: that is the checkpoint.
    const bool bUnderWay = StepIndex > 0 || bStepBegun;
    if (RunningMission == TEXT("C1_01") && RunningStage == TEXT("stop_coach") && bUnderWay) { return TEXT("the coach stop"); }
    if (RunningMission == TEXT("P02") && RunningStage == TEXT("memory")) { return TEXT("the 1891 memory"); }
    if (PlayPhase == ETNWKOpeningPhase::Day)
    {
        const ATNWKPlayerCharacter* Amos = Player();
        if (!Amos) { return TEXT("no player"); }
        if (Amos->IsMounted() != (Amos->GetHorse() != nullptr)) { return TEXT("getting on or off"); }
        if (!Amos->GetHorse() && Amos->GetCharacterMovement()->IsFalling()) { return TEXT("a fall"); }
    }
    return nullptr;
}

FTNWKOpeningPlace ATNWKOpeningDirector::WhereNow() const
{
    FTNWKOpeningPlace Out;
    Out.Phase = PlayPhase;
    Out.Firesides = FiresidesHeard.Array();
    Out.Notices = NoticesGiven.Array();
    Out.Talks = TalksHeard.Array();
    const ATNWKPlayerCharacter* Amos = Player();
    if (PlayPhase != ETNWKOpeningPhase::Day || !Amos || !Horse) { return Out; }

    const auto Stand = [](const AActor& Body)
    {
        return FTNWKOpeningPlace::FStand{ Body.GetActorLocation() - FVector(0, 0, Body.GetSimpleCollisionHalfHeight()), static_cast<float>(Body.GetActorRotation().Yaw) };
    };
    Out.Horse = Stand(*Horse);
    Out.bRiding = Amos->GetHorse() == Horse;
    Out.Player = Out.bRiding ? Out.Horse.GetValue() : Stand(*Amos);
    FTNWKOpeningPlace::FStand Before;
    if (!Out.bRiding && Roam.IsValid() && Roam->GetStoodPlace(Before.Feet, Before.Yaw)) { Out.Player = Before; } // Sitting: where he will stand up.
    return Out;
}

// ---------------------------------------------------------------------------------------------------------------
// The director's side: Continue

const TCHAR* ATNWKOpeningDirector::SaveSlot() const
{
    return TEXT("auto_1");
}

bool ATNWKOpeningDirector::HasSave() const
{
    const UTNWKSaveSubsystem* Saves = UTNWKSaveSubsystem::Get(this);
    return Saves && Saves->HasAnySave();
}

bool ATNWKOpeningDirector::ContinueGame()
{
    UTNWKSaveSubsystem* Saves = UTNWKSaveSubsystem::Get(this);
    if (!Saves) { return false; }
    if (Hud->IsMenuOpen()) { Hud->CloseMenu(); }
    Missions->Forget();
    RunningMission = NAME_None;
    RunningStage = NAME_None;
    FStorySaveRecovery Recovery;
    const FStorySaveLoadResult Result = Saves->LoadNewest(Recovery);
    if (!Result.bOk)
    {
        UE_LOG(LogTNWKOpening, Warning, TEXT("No save could be loaded: %s"), *Result.Message);
        const bool bNewer = Result.Error == EStorySaveError::Newer;
        Tell(LOCTEXT("NoSaveTitle", "Your saves could not be read"),
            bNewer ? FText::FromString(Result.Message) : LOCTEXT("NoSaveLine", "The files are damaged. They have been left as they are."),
            LOCTEXT("NoSaveBack", "Back to the title"), [this]() { OpenTitle(); });
        return false;
    }
    UE_LOG(LogTNWKOpening, Display, TEXT("Continuing from %s%s"), *Recovery.Loaded.Slot, Recovery.Loaded.bBackup ? TEXT(" (backup)") : TEXT(""));
    if (Recovery.Refused.Num() > 0)
    {
        const bool bNewer = Recovery.Refused[0].Error == EStorySaveError::Newer;
        Tell(LOCTEXT("OlderTitle", "An earlier save"),
            bNewer ? LOCTEXT("OlderNewer", "Your newest save was made by a newer version of the game. This is the one before it.")
                   : LOCTEXT("OlderLine", "Your newest save could not be read. This is the one before it."),
            LOCTEXT("OlderGo", "Go on"), [this]() { GoOn(); });
        return true;
    }
    GoOn();
    return true;
}

void ATNWKOpeningDirector::Tell(const FText& Title, const FText& Line, const FText& Button, TFunction<void()> Then)
{
    FTNWKPlayMenu Page;
    Page.Title = Title;
    Page.Line = Line;
    Page.Buttons.Add(Button);
    Page.BackButton = 0;
    Hud->OpenMenu(Page, FTNWKOnMenuChosen::CreateWeakLambda(this, [Then = MoveTemp(Then)](int32) { Then(); }));
}

void ATNWKOpeningDirector::AskNewGame()
{
    if (!HasSave())
    {
        StartNewGame();
        return;
    }
    FTNWKPlayMenu Page;
    Page.Title = LOCTEXT("NewTitle", "Begin again?");
    Page.Line = LOCTEXT("NewLine", "The game you have saved will be written over as you play.");
    Page.Buttons.Add(LOCTEXT("NewKeep", "Keep my game"));
    Page.Buttons.Add(LOCTEXT("NewGo", "Begin a new game"));
    Page.BackButton = 0;
    Hud->OpenMenu(Page, FTNWKOnMenuChosen::CreateWeakLambda(this, [this](int32 Button)
    {
        if (Button == 1) { StartNewGame(); }
        else { OpenTitle(); }
    }));
}

void ATNWKOpeningDirector::GoOn()
{
    const FTNWKOpeningPlace& Place = Keeper->Loaded;
    FiresidesHeard = TSet<FName>(Place.Firesides);
    NoticesGiven = TSet<FName>(Place.Notices);
    TalksHeard = TSet<FName>(Place.Talks);
    bAtEnd = false;

    const FStoryWorld& World = Story->GetJournalState()->World();
    const FName Active = World.State().Active;
    FName Completed;
    for (const FName Mission : PlayableMissions())
    {
        if (World.Status(Mission) == EStoryMissionStatus::Complete) { Completed = Mission; }
    }
    if (!Active.IsNone())
    {
        const FStoryMission* Told = FindStoryMission(Active);
        if (Told && !Told->Notice.IsEmpty() && !NoticesGiven.Contains(Active))
        {
            // The memory of 1891 is still ahead, and nothing says this player was told.
            ShowContentNotice(Active, [this, Active](bool bGo, FTNWKCoverToken Token)
            {
                if (bGo) { GoOnWithMission(Active); }
                else { OpenTitle(); }
                if (bGo && Token.IsValid()) { CoverApi->EndCoverWhenReady(Token); }
            });
            return;
        }
        GoOnWithMission(Active);
        return;
    }
    if (Completed.IsNone())
    {
        RequestMission(TEXT("P01"));
    }
    else if (Place.Phase == ETNWKOpeningPhase::Day)
    {
        GoOnWithDay(Completed);
    }
    else
    {
        // Saved as the mission ended: its evening, with the talk by the fire if that is still to come.
        const bool bTalkToCome = Place.Phase == ETNWKOpeningPhase::Evening && !FiresidesHeard.Contains(Completed) && (Completed == TEXT("P01") || Completed == TEXT("P02"));
        PlayInterlude(Completed, !bTalkToCome);
    }
    ReleaseTitleCover();
}

void ATNWKOpeningDirector::GoOnWithMission(FName Mission)
{
    PendingMission = Mission;
    if (!Missions->ResumeMission(Mission))
    {
        // A mission this build can't play: a save from a later one.
        Tell(LOCTEXT("LaterTitle", "Further than this"), LOCTEXT("LaterLine", "This save is from a part of the story this version doesn't have."),
            LOCTEXT("LaterBack", "Back to the title"), [this]() { OpenTitle(); });
        return;
    }
    ReleaseTitleCover();
}

/** The same day, the same hour and weather, and Amos and his horse where they were. Behind the title's cover. */
void ATNWKOpeningDirector::GoOnWithDay(FName Completed)
{
    ClearSteps();
    StopRoaming();
    StageDay();
    if (Keeper->LoadedClock.IsSet() && Atmosphere.IsValid())
    {
        Atmosphere->SetClockMinutes(static_cast<float>(Keeper->LoadedClock->Minute));
        DressForHour(Keeper->LoadedClock->Minute / 60);
    }
    if (UTNWKWeatherController* Weather = UTNWKWeatherController::Get(GetWorld()); Weather && Keeper->LoadedWeather.IsSet())
    {
        const FStoryWeatherRecord& Was = Keeper->LoadedWeather.GetValue();
        ETNWKAtmosphereWeather State = ETNWKAtmosphereWeather::FairCumulus;
        ETNWKAtmosphereWeather Target = State;
        if (TNWKAtmosphere::ParseWeather(Was.State.ToString(), State))
        {
            if (Was.TransitionTo.IsNone() || !TNWKAtmosphere::ParseWeather(Was.TransitionTo.ToString(), Target)) { Target = State; }
            FTNWKWeatherSave Saved;
            Saved.State = static_cast<ETNWKWeather>(State);
            Saved.Target = static_cast<ETNWKWeather>(Target);
            Saved.Progress = Was.TransitionAlpha;
            Saved.Seed = Was.Seed;
            Saved.Wetness = Keeper->LoadedSurface.IsSet() ? Keeper->LoadedSurface->Wetness : 0.0;
            Saved.SnowAmount = Keeper->LoadedSurface.IsSet() ? Keeper->LoadedSurface->SnowAmount : 0.0;
            Weather->RestoreSaveState(Saved);
        }
    }

    const FTNWKOpeningPlace& Place = Keeper->Loaded;
    FTNWKHorseRecord Record;
    FString Error;
    if (Keeper->LoadedHorse.IsValid() && FTNWKHorseRecordCodec::FromJson(HorseKey, *Keeper->LoadedHorse, Record, Error)) { Horse->InitialiseFromRecord(Record); }
    const TOptional<FVector> Feet = Place.Player.IsSet() ? Footing(Place.Player->Feet) : TOptional<FVector>();
    const TOptional<FVector> Hooves = Place.Horse.IsSet() ? Footing(Place.Horse->Feet) : TOptional<FVector>();
    if (Place.bRiding && Feet.IsSet())
    {
        SitInSaddle(); // Here in the yard, where there is room beside him; then both go together.
    }
    if (Hooves.IsSet()) { PlaceHorse(Hooves.GetValue(), Place.Horse->Yaw); }
    if (Feet.IsSet()) { PlacePlayer(Feet.GetValue(), Place.Player->Yaw); }
    FaceCamera();

    AddAfterMorning(Completed);
    const FTNWKCoverWorkHandle Streaming = CoverApi->AddPendingWork(TitleCover, TEXT("OpeningStreaming"));
    HoldForStreaming([this, Streaming]() { CoverApi->CompleteWork(Streaming); });
}

void ATNWKOpeningDirector::SitInSaddle()
{
    ATNWKPlayerCharacter* Amos = Player();
    UTNWKHorseRiderComponent* Saddle = Horse ? Horse->GetRiderComponent() : nullptr;
    if (!Amos || !Saddle || Amos->IsMounted()) { return; }
    for (const ETNWKMountSide Side : { ETNWKMountSide::Left, ETNWKMountSide::Right })
    {
        Amos->SetActorLocation(Saddle->GetMountPointTransform(Side).GetLocation() + FVector(0, 0, 92), false, nullptr, ETeleportType::TeleportPhysics);
        if (Saddle->BeginMount(Amos, Side))
        {
            Saddle->CompleteMount();
            return;
        }
    }
    UE_LOG(LogTNWKOpening, Warning, TEXT("Amos could not be put back in the saddle; he stands by the horse."));
}

void ATNWKOpeningDirector::GetOffAtOnce()
{
    ATNWKPlayerCharacter* Amos = Player();
    UTNWKHorseRiderComponent* Saddle = Amos && Amos->GetHorse() ? Amos->GetHorse()->GetRiderComponent() : nullptr;
    if (Saddle) { Saddle->ThrowRider(Saddle->GetMountPointTransform(ETNWKMountSide::Left).GetLocation() + FVector(0, 0, 92), ETNWKMountSide::Left); }
}

#undef LOCTEXT_NAMESPACE
