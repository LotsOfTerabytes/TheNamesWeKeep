#include "Opening/TNWKOpeningDirector.h"

#include "Atmosphere/TNWKAtmosphereDirector.h"
#include "Atmosphere/TNWKLocationVolume.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Components/InputComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Conversation/TNWKConversationDirector.h"
#include "Conversation/TNWKConversationScheduler.h"
#include "Cover/TNWKCoverSubsystem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TextRenderActor.h"
#include "Framework/Application/SlateApplication.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "Behaviour/TNWKHorseBehaviourComponent.h"
#include "Horse/TNWKHorse.h"
#include "Horse/TNWKHorseRiderComponent.h"
#include "Interaction/TNWKInteractableComponent.h"
#include "InputCoreTypes.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Opening/TNWKGreybox.h"
#include "Opening/TNWKOpeningPlaces.h"
#include "Opening/TNWKOpeningSettings.h"
#include "Opening/TNWKOpeningSound.h"
#include "FreeRoam/TNWKFreeRoamDirector.h"
#include "Opening/TNWKOpeningValley.h"
#include "Player/TNWKCameraComfortSettings.h"
#include "Player/TNWKGameplayCameraComponent.h"
#include "Player/TNWKDefaultPlayerInputSource.h"
#include "Play/TNWKPlayHudSubsystem.h"
#include "Player/TNWKFocusTargetComponent.h"
#include "Player/TNWKGameplayCameraComponent.h"
#include "Player/TNWKInteractionFocusComponent.h"
#include "Player/TNWKPlayerCharacter.h"
#include "Player/TNWKPlayerController.h"
#include "Save/TNWKSaveSubsystem.h"
#include "Script/TNWKMissionDirector.h"
#include "Script/TNWKMissionScriptAsset.h"
#include "Script/TNWKMissionTriggers.h"
#include "Script/TNWKStoryMissionRuntime.h"
#include "Script/TNWKStoryStateReader.h"
#include "Subtitles/TNWKSubtitleLayout.h"
#include "Subtitles/TNWKSubtitleSubsystem.h"
#include "Wiring/TNWKMissionCoverAdapter.h"
#include "WorldPartition/WorldPartitionSubsystem.h"
#include "WorldState/StoryJournalState.h"
#include "WorldState/TNWKStorySubsystem.h"

#define LOCTEXT_NAMESPACE "TNWKOpening"

DEFINE_LOG_CATEGORY(LogTNWKOpening);

using FPlaces = FTNWKOpeningPlaces;

namespace
{
    const FName MissionP01(TEXT("P01"));
    const FName MissionP02(TEXT("P02"));
    const FName MissionC101(TEXT("C1_01"));
    const FName Missions3[] = { MissionP01, MissionP02, MissionC101 };

    constexpr double PlayerHalfHeight = 88.0;

    FName StageTrigger(FName Mission, FName Stage)
    {
        return FName(FString::Printf(TEXT("%s.%s"), *Mission.ToString(), *Stage.ToString()));
    }

    /** "p02_1891_harker_0010" in P02 is harker: the ID without its mission, year and number. */
    FName SpeakerOf(FName LineId)
    {
        TArray<FString> Parts;
        LineId.ToString().ParseIntoArray(Parts, TEXT("_"));
        const int32 First = Parts.IsValidIndex(1) && Parts[1].IsNumeric() ? 2 : 1;
        TArray<FString> Name;
        for (int32 Index = First; Index < Parts.Num() - 1; ++Index)
        {
            Name.Add(Parts[Index]);
        }
        return FName(FString::Join(Name, TEXT("_")));
    }
}

ATNWKOpeningDirector::ATNWKOpeningDirector()
{
    PrimaryActorTick.bCanEverTick = true;
    // After the controller has sampled this frame's input and everyone has moved.
    PrimaryActorTick.TickGroup = TG_PostPhysics;
}

const TCHAR* ATNWKOpeningDirector::SaveSlot() const
{
    return AutoOption == INDEX_NONE ? TEXT("auto_1") : AutoOption == 0 ? TEXT("auto_2") : TEXT("auto_3");
}

bool ATNWKOpeningDirector::HasSave() const
{
    const UTNWKSaveSubsystem* Saves = UTNWKSaveSubsystem::Get(this);
    return Saves && Saves->DoesSlotExist(SaveSlot());
}

// ---------------------------------------------------------------------------------------------------------------
// Setup

void ATNWKOpeningDirector::BeginPlay()
{
    Super::BeginPlay();
    UWorld* World = GetWorld();
    UGameInstance* Game = GetGameInstance();
    Story = Game->GetSubsystem<UTNWKStorySubsystem>();
    Missions = Game->GetSubsystem<UTNWKMissionDirector>();
    CoverApi = Game->GetSubsystem<UTNWKCoverSubsystem>();
    Hud = Game->GetSubsystem<UTNWKPlayHudSubsystem>();
    Subtitles = Game->GetSubsystem<UTNWKSubtitleSubsystem>();
    Conversations = World->GetSubsystem<UTNWKConversationDirector>();
    Atmosphere = World->GetSubsystem<UTNWKAtmosphereDirector>();

    if (!BindServices())
    {
        Problem(TEXT("the story, mission, cover or dialogue systems are missing"));
        SetActorTickEnabled(false);
        return;
    }
    RegisterScripts();

    // Dressed by the people's subtitle colours, darkened to cloth, so a voice and a coat match.
    const auto Coat = [](const TCHAR* Speaker, float Shade) { return TNWKSubtitleLayout::SpeakerColour(Speaker) * Shade; };
    AddPerson(TEXT("nell"), LOCTEXT("Nell", "Nell"), Coat(TEXT("nell"), 0.42f), false, true, 0.95f);
    AddPerson(TEXT("bea"), LOCTEXT("Bea", "Bea"), Coat(TEXT("bea"), 0.40f), false, true, 0.97f);
    AddPerson(TEXT("rosa"), LOCTEXT("Rosa", "Rosa"), Coat(TEXT("rosa"), 0.55f), true, true, 0.96f);
    AddPerson(TEXT("tom"), LOCTEXT("Tom", "Tom"), FLinearColor(0.20f, 0.24f, 0.17f), false, false, 1.03f);
    AddPerson(TEXT("silas"), LOCTEXT("Silas", "Silas"), FLinearColor(0.12f, 0.17f, 0.24f), true, false, 1.0f);
    AddPerson(TEXT("june"), LOCTEXT("June", "June"), FLinearColor(0.32f, 0.36f, 0.40f), false, true, 0.95f);
    AddPerson(TEXT("nathan"), LOCTEXT("Nathan", "Nathan"), FLinearColor(0.27f, 0.20f, 0.26f), true, false, 1.04f);
    AddPerson(TEXT("archie"), LOCTEXT("Archie", "Archie"), FLinearColor(0.38f, 0.36f, 0.28f), false, false, 0.65f);
    AddPerson(TEXT("road_man"), LOCTEXT("RoadMan", "Road man"), FLinearColor(0.21f, 0.18f, 0.14f), true, false, 1.02f);
    AddPerson(TEXT("road_man_2"), LOCTEXT("RoadMan2", "Road man"), FLinearColor(0.17f, 0.17f, 0.15f), true, false, 0.98f);
    AddPerson(TEXT("clerk"), LOCTEXT("Clerk", "Clerk"), FLinearColor(0.42f, 0.42f, 0.40f), false, false, 0.99f);
    AddPerson(TEXT("guard"), LOCTEXT("Guard", "Guard"), Coat(TEXT("harker"), 0.30f), true, false, 1.02f);
    AddPerson(TEXT("driver"), LOCTEXT("Driver", "Driver"), FLinearColor(0.24f, 0.20f, 0.15f), true, false, 1.0f);
    AddPerson(TEXT("harker"), LOCTEXT("Harker", "Harker"), Coat(TEXT("harker"), 0.42f), true, false, 1.03f);
    BuildSets();
    SetupRoam();
    SetupLiving();

    if (ATNWKPlayerCharacter* Amos = Player())
    {
        Amos->MountSearchRadius = 0.0f;
        PlayerFigure = NewObject<UTNWKGreyboxFigure>(Amos);
        PlayerFigure->SetupAttachment(Amos->GetRootComponent());
        PlayerFigure->SetRelativeLocation(FVector(0, 0, -PlayerHalfHeight));
        PlayerFigure->RegisterComponent();
        PlayerFigure->BuildPerson(Coat(TEXT("amos"), 0.38f), true, false, 1.0f);
        TInlineComponentArray<UStaticMeshComponent*> Parts(Amos);
        for (UStaticMeshComponent* Part : Parts)
        {
            if (Part->GetName() == TEXT("TEMP_Body")) { Part->SetStaticMesh(nullptr); } // The camera fade shows and hides this one, so empty it.
        }
        Conversations->RegisterParticipant(TEXT("amos"), Amos);
    }
    if (APlayerController* PC = Controller(); PC && PC->InputComponent)
    {
        PC->InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ATNWKOpeningDirector::OpenPause);
        PC->InputComponent->BindKey(EKeys::Gamepad_Special_Right, IE_Pressed, this, &ATNWKOpeningDirector::OpenPause);
        PC->InputComponent->BindKey(EKeys::M, IE_Pressed, this, &ATNWKOpeningDirector::OpenMap);
        PC->InputComponent->BindKey(EKeys::Gamepad_DPad_Right, IE_Pressed, this, &ATNWKOpeningDirector::OpenMap);
        PC->InputComponent->BindKey(EKeys::J, IE_Pressed, this, &ATNWKOpeningDirector::OpenNotebook);
        PC->InputComponent->BindKey(EKeys::Gamepad_Special_Left, IE_Pressed, this, &ATNWKOpeningDirector::OpenNotebook);
        PC->InputComponent->BindKey(EKeys::H, IE_Pressed, this, &ATNWKOpeningDirector::Whistle);
        PC->InputComponent->BindKey(EKeys::Gamepad_DPad_Up, IE_Pressed, this, &ATNWKOpeningDirector::Whistle);
        PC->InputComponent->BindKey(EKeys::Tab, IE_Pressed, this, &ATNWKOpeningDirector::ShowObjectiveAgain);
    }
    Sound = NewObject<UTNWKOpeningSound>(this);
    Sound->RegisterComponent();
    ApplySettings();
    DressLevel();
    CutHandle = FWorldDelegates::OnWorldPostActorTick.AddUObject(this, &ATNWKOpeningDirector::CutAfterCover);
    OpenTitle();
}

void ATNWKOpeningDirector::CaptureSkyAtOnce(bool bAtOnce)
{
    // The sky light normally redraws its sky a slice a frame. After a jump from day to night that leaves the old sky
    // lighting the room for a moment, so the hidden frames redraw it whole.
    if (IConsoleVariable* TimeSlice = IConsoleManager::Get().FindConsoleVariable(TEXT("r.SkyLight.RealTimeReflectionCapture.TimeSlice")))
    {
        TimeSlice->SetWithCurrentPriority(bAtOnce ? 0 : 1);
    }
}

void ATNWKOpeningDirector::CutAfterCover(UWorld* World, ELevelTick, float)
{
    if (World != GetWorld() || !CoverApi.IsValid())
    {
        return;
    }
    if (CoverApi->GetPhase() == ETNWKCoverPhase::Covering)
    {
        Subtitles->ClearCaptions(); // A sound from the last place doesn't follow the player to the next.
    }
    if (CoverApi->IsCovered())
    {
        if (CutFrames == 0) { CaptureSkyAtOnce(true); }
        CutFrames = 4;
    }
    else if (CutFrames > 0)
    {
        // Nothing is drawn under a cover, so the eye is still used to the last place. The first frames of the new one,
        // drawn behind the paper, are a camera cut: exposure starts where it should be. Set after the actors have
        // ticked, because the camera manager clears it when it updates.
        if (--CutFrames == 0) { CaptureSkyAtOnce(false); }
        if (const ATNWKPlayerController* PC = Controller(); PC && PC->PlayerCameraManager)
        {
            PC->PlayerCameraManager->SetGameCameraCutThisFrame();
        }
    }
}

void ATNWKOpeningDirector::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    FWorldDelegates::OnWorldPostActorTick.Remove(CutHandle);
    if (CutFrames > 0) { CaptureSkyAtOnce(false); }
    // The cover, the menu and the pause belong to the game instance and outlive this level: leave none of them up.
    if (CoverApi.IsValid() && Hud.IsValid())
    {
        ClearSteps();
        if (StreamingDone)
        {
            const TFunction<void()> Release = MoveTemp(StreamingDone);
            StreamingDone = nullptr;
            Release();
        }
        ReleaseTitleCover();
        if (Hud->IsMenuOpen()) { Hud->CloseMenu(); }
    }
    if (UTNWKMissionDirector* Director = Missions.Get())
    {
        Director->OnMissionEvent.RemoveAll(this);
        Director->BindServices(FTNWKMissionServices());
    }
    if (UTNWKConversationDirector* Talkers = Conversations.Get())
    {
        Talkers->GetScheduler().OnLineStarted.RemoveAll(this);
        Talkers->GetScheduler().OnLineEnded.RemoveAll(this);
    }
    if (ATNWKPlayerCharacter* Amos = Player())
    {
        Amos->LocomotionIntentHandler.Unbind();
    }
    EndLiving();
    EndRoam();
    CoverAdapter.Reset();
    Super::EndPlay(EndPlayReason);
}

bool ATNWKOpeningDirector::BindServices()
{
    FStoryJournalState* Journal = Story.IsValid() ? Story->GetJournalState() : nullptr;
    if (!Journal || !Missions.IsValid() || !CoverApi.IsValid() || !Hud.IsValid() || !Subtitles.IsValid() || !Conversations.IsValid())
    {
        return false;
    }
    const TWeakObjectPtr<ATNWKOpeningDirector> Weak(this);
    CoverAdapter = MakeShared<FTNWKMissionCoverAdapter>(CoverApi.Get(), [Weak](FName Reason)
    {
        return Weak.IsValid() ? Weak->CardFor(Reason) : FTNWKCoverCard();
    });
    CoverAdapter->Bind();

    FTNWKMissionServices Services;
    Services.Runtime = MakeShared<FTNWKStoryMissionRuntime>(*Journal);
    Services.Reader = MakeShared<FTNWKStoryStateReader>(*Journal, Journal->World().ContentShared());
    Services.Cover = CoverAdapter;
    Missions->BindServices(Services);
    Missions->OnMissionEvent.AddUObject(this, &ATNWKOpeningDirector::HandleMissionEvent);

    Conversations->GetScheduler().OnLineStarted.AddUObject(this, &ATNWKOpeningDirector::HandleLineStarted);
    Conversations->GetScheduler().OnLineEnded.AddUObject(this, &ATNWKOpeningDirector::HandleLineEnded);
    return true;
}

void ATNWKOpeningDirector::RegisterScripts()
{
    // One script per record, straight from the record's stages: each completes on "<mission>.<stage>", which this
    // director fires when that stage's steps are done. Choices are physical acts here, so code commits them.
    const FStoryContent& Content = Story->GetJournalState()->World().Content();
    for (const FName MissionId : Missions3)
    {
        const FStoryMissionDef* Record = Content.FindMission(MissionId);
        if (!Record)
        {
            Problem(FString::Printf(TEXT("no record for %s"), *MissionId.ToString()));
            continue;
        }
        UTNWKMissionScriptAsset* Script = NewObject<UTNWKMissionScriptAsset>(this);
        Script->MissionId = MissionId;
        for (const FStoryStage& Stage : Record->Stages)
        {
            FTNWKStageScript& Out = Script->Stages.AddDefaulted_GetRef();
            Out.StageId = Stage.Id;
            UTNWKTrigger_Named* Done = NewObject<UTNWKTrigger_Named>(Script);
            Done->TriggerName = StageTrigger(MissionId, Stage.Id);
            FTNWKObjectiveScript& Objective = Out.Objectives.AddDefaulted_GetRef();
            Objective.ObjectiveId = Stage.Id;
            Objective.CompleteWhen = Done;
        }
        if (MissionId == MissionC101)
        {
            FTNWKChoiceBinding& Choice = Script->Choices.AddDefaulted_GetRef();
            Choice.Flag = TEXT("c1_01.wage_packets");
            Choice.StageId = TEXT("allocate");
            Choice.bCommittedByCode = true;
        }
        Missions->RegisterScript(Script);
    }
}

void ATNWKOpeningDirector::AddPerson(FName Id, const FText& Name, const FLinearColor& Coat, bool bHat, bool bSkirt, float HeightScale)
{
    ATNWKGreyboxPerson* Someone = GetWorld()->SpawnActor<ATNWKGreyboxPerson>();
    Someone->Setup(Id, Name, Coat, bHat, bSkirt, HeightScale);
    Someone->SetOnHorse(false);
    Someone->SetActorHiddenInGame(true);
    People.Add(Id, Someone);
    Conversations->RegisterParticipant(Id, Someone);
}

ATNWKGreyboxSet* ATNWKOpeningDirector::NewSet(const FVector& Origin, float Yaw)
{
    return GetWorld()->SpawnActor<ATNWKGreyboxSet>(Origin, FRotator(0, Yaw, 0));
}

void ATNWKOpeningDirector::DressLevel()
{
    // The proof map is untinted and labelled for testing. Its cells stream in as the story changes, so look again.
    using namespace TNWKGreybox;
    for (TActorIterator<ATextRenderActor> It(GetWorld()); It; ++It)
    {
        It->SetActorHiddenInGame(true);
    }
    for (TActorIterator<ATNWKHorse> It(GetWorld()); It; ++It)
    {
        if (*It != Horse && !It->IsHidden())
        {
            It->SetActorHiddenInGame(true);
            It->SetActorEnableCollision(false);
            It->SetActorLocation(FVector(0, -400000, 0), false, nullptr, ETeleportType::TeleportPhysics); // Out of mounting range.
        }
    }
    for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
    {
        bool bAlready = false;
        Dressed.Add(*It, &bAlready);
        UStaticMeshComponent* Part = It->GetStaticMeshComponent();
        if (bAlready || !Part)
        {
            continue;
        }
        if (It->FindComponentByClass<UTNWKInteractableComponent>())
        {
            It->SetActorHiddenInGame(true); // The proof map's test table.
            It->SetActorEnableCollision(false);
            continue;
        }
        const FVector Size = It->GetActorScale3D() * 100.0;
        FLinearColor Colour = Wood;
        if (Size.X > 5000.0) { Colour = Earth; }
        else if (Size.X >= 500.0 && Size.Y >= 500.0) { Colour = Cloth * 0.8f; }  // Houses.
        else if (Size.GetMax() >= 280.0 && Size.Z > 60.0) { Colour = PaleWood; } // Walls.
        else if (Size.Z <= 2.0) { Colour = Paper; }                              // Chalk on the floor.
        Part->SetMaterial(0, Material(Colour, SurfaceFor(Colour)));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Title, pause and end

void ATNWKOpeningDirector::HoldForStreaming(TFunction<void()> Release)
{
    if (StreamingDone) { StreamingDone(); }
    StreamingDone = MoveTemp(Release);
    StreamingFor = 0.0f;
}

void ATNWKOpeningDirector::HoldTitleCover()
{
    if (!TitleCover.IsValid())
    {
        FTNWKCoverOptions Options;
        Options.bAwaitingPlayer = true;
        TitleCover = CoverApi->BeginCover(ETNWKCoverReason::Load, FTNWKCoverCard(), Options);
    }
}

void ATNWKOpeningDirector::ReleaseTitleCover()
{
    if (TitleCover.IsValid())
    {
        CoverApi->EndCoverWhenReady(TitleCover);
        TitleCover = FTNWKCoverToken();
    }
}

void ATNWKOpeningDirector::OpenTitle()
{
    ClearSteps();
    Hud->ClearObjective();
    HoldTitleCover();
    StageMercy(false, false);
    SetTime(16, 30);
    PlacePlayer(FVector(-300, -900, 0), 90.0f);

    const bool bCanContinue = HasSave();

    FTNWKPlayMenu Menu;
    Menu.Title = LOCTEXT("Title", "The Names We Keep");
    Menu.Line = LOCTEXT("TitleLine", "Mercy, 1903");
    Menu.Body.Add(LOCTEXT("TitleBody", "You are Amos Rook."));
    if (bCanContinue)
    {
        Menu.Buttons.Add(LOCTEXT("Continue", "Continue"));
    }
    Menu.Buttons.Add(LOCTEXT("NewGame", "New game"));
    Menu.Buttons.Add(LOCTEXT("Settings", "Settings"));
    Menu.Buttons.Add(LOCTEXT("Controls", "Controls"));
    Menu.Buttons.Add(LOCTEXT("Quit", "Quit"));
    Hud->OpenMenu(Menu, FTNWKOnMenuChosen::CreateWeakLambda(this, [this, bCanContinue](int32 Button)
    {
        const int32 Choice = bCanContinue ? Button : Button + 1;
        if (Choice == 0)
        {
            if (!ContinueGame()) { OpenTitle(); }
        }
        else if (Choice == 1)
        {
            StartNewGame();
        }
        else if (Choice == 2)
        {
            OpenSettings([this]() { OpenTitle(); });
        }
        else if (Choice == 3)
        {
            OpenControls([this]() { OpenTitle(); });
        }
        else
        {
            UKismetSystemLibrary::QuitGame(this, Controller(), EQuitPreference::Quit, false);
        }
    }));
}

void ATNWKOpeningDirector::StartNewGame()
{
    if (Hud->IsMenuOpen()) { Hud->CloseMenu(); }
    bAtEnd = false;
    FStoryJournalState* Journal = Story->GetJournalState();
    Journal->Replace(FStoryWorld::NewGame(Journal->World().ContentShared()));
    FiresidesHeard.Reset();
    if (Roam.IsValid()) { Roam->ForgetEverything(); }
    RequestMission(MissionP01);
    ReleaseTitleCover();
}

bool ATNWKOpeningDirector::ContinueGame()
{
    UTNWKSaveSubsystem* Saves = UTNWKSaveSubsystem::Get(this);
    const FStorySaveLoadResult Loaded = Saves ? Saves->LoadFromSlot(SaveSlot()) : FStorySaveLoadResult();
    if (!Saves || !Loaded.bOk)
    {
        UE_LOG(LogTNWKOpening, Warning, TEXT("The save could not be loaded: %s"), *Loaded.Message);
        return false;
    }
    // Saves are made only between missions, so the last finished mission says where the player is.
    FName Completed;
    const FStoryWorld& World = Story->GetJournalState()->World();
    for (const FName Mission : Missions3)
    {
        if (World.Status(Mission) == EStoryMissionStatus::Complete) { Completed = Mission; }
    }
    if (Completed.IsNone())
    {
        RequestMission(MissionP01);
    }
    else
    {
        PlayInterlude(Completed, true);
    }
    ReleaseTitleCover();
    return true;
}

#if !UE_BUILD_SHIPPING
void ATNWKOpeningDirector::DebugStartAfter(FName Completed)
{
    FString Error;
    if (!Story->DebugSetBeat(Completed, EStoryBeatPhase::After, Error))
    {
        Problem(Error);
        return;
    }
    if (Hud->IsMenuOpen()) { Hud->CloseMenu(); }
    PlayInterlude(Completed, true);
    ReleaseTitleCover();
}

void ATNWKOpeningDirector::DebugFreeDay(FName Completed)
{
    FString Error;
    if (!Story->DebugSetBeat(Completed, EStoryBeatPhase::After, Error)) { Problem(Error); return; }
    if (Hud->IsMenuOpen()) { Hud->CloseMenu(); }
    ClearSteps();
    AddFreeDay(Completed);
    ReleaseTitleCover();
}

void ATNWKOpeningDirector::DebugPlace(const FVector2D& At, float Yaw)
{
    PlacePlayer(FTNWKValleyShape::Get().On(At.X, At.Y), Yaw);
    FaceCamera();
}
#endif

void ATNWKOpeningDirector::ShowEnd()
{
    HoldTitleCover();
    const bool bReturned = Story->GetJournalState()->World().Flag(TEXT("c1_01.wage_packets")).ToJsString() == TEXT("returned");
    FTNWKPlayMenu Menu;
    Menu.Title = LOCTEXT("EndTitle", "Forty-one dollars, named");
    Menu.Line = bReturned
        ? LOCTEXT("EndReturned", "The packets went back to the camp clerk. Mercy ate beans.")
        : LOCTEXT("EndKept", "The packets stayed in the jar. Mercy ate meat.");
    Menu.Body.Add(LOCTEXT("EndBody", "Mercy will remember what you did with the wages."));
    Menu.Buttons.Add(LOCTEXT("EndStay", "Stay in the valley"));
    Menu.Buttons.Add(LOCTEXT("EndTitleButton", "Back to the title"));
    Menu.Buttons.Add(LOCTEXT("EndQuit", "Quit"));
    Hud->ClearObjective();
    Hud->OpenMenu(Menu, FTNWKOnMenuChosen::CreateWeakLambda(this, [this](int32 Button)
    {
        if (Button == 0)
        {
            bAtEnd = false;
            ClearSteps();
            AddFreeDay(MissionC101);
            ReleaseTitleCover();
        }
        else if (Button == 1) { OpenTitle(); }
        else { UKismetSystemLibrary::QuitGame(this, Controller(), EQuitPreference::Quit, false); }
    }));
    bAtEnd = true;
}

void ATNWKOpeningDirector::OpenControls(TFunction<void()> Back)
{
    FTNWKPlayMenu Menu;
    Menu.Title = LOCTEXT("Controls", "Controls");
    Menu.bFullScreen = false;
    Menu.BackButton = 0;
    Menu.Body.Add(LOCTEXT("CtlMove", "Walk or ride where you look:  W A S D, or the left stick"));
    Menu.Body.Add(LOCTEXT("CtlLook", "Look:  mouse, or the right stick. The mouse wheel moves the camera closer or further"));
    Menu.Body.Add(LOCTEXT("CtlRun", "Run or gallop:  hold Shift, or push the left stick all the way.  Ctrl walks.  Space jumps"));
    Menu.Body.Add(LOCTEXT("CtlUse", "Use what is in front of you:  E, or Cross. Hold it when the prompt says so"));
    Menu.Body.Add(LOCTEXT("CtlMount", "Mount and get down:  F, or Triangle. The horse pulls up first"));
    Menu.Body.Add(LOCTEXT("CtlWhistle", "Whistle for the horse:  H, or D-pad up"));
    Menu.Body.Add(LOCTEXT("CtlPaper", "Map:  M, or D-pad right.  Notebook:  J, or Share"));
    Menu.Body.Add(LOCTEXT("CtlChoose", "Choose an answer:  arrow keys and E, the mouse, or the D-pad and Cross"));
    Menu.Body.Add(LOCTEXT("CtlObjective", "Show the objective again:  Tab. It is in the notebook too"));
    Menu.Body.Add(LOCTEXT("CtlPause", "Pause:  Escape, or Options"));
    Menu.Buttons.Add(LOCTEXT("CtlBack", "Back"));
    Hud->OpenMenu(Menu, FTNWKOnMenuChosen::CreateWeakLambda(this, [Back = MoveTemp(Back)](int32) { Back(); }));
}

void ATNWKOpeningDirector::OpenSettings(TFunction<void()> Back, int32 Row)
{
    UTNWKOpeningSettings* Settings = UTNWKOpeningSettings::Get();
    const auto Change = [this, Back, Settings](int32 Button, int32 Delta, bool bWrap)
    {
        if (Button == 8)
        {
            Settings->bSmootherMotion = !Settings->bSmootherMotion;
            Settings->SaveConfig();
            ApplySettings();
            OpenSettings(Back, Button);
            return;
        }
        if (Button >= 5 && Button <= 7)
        {
            // The camera's own comfort options (US-GPL-07), kept in their own store.
            FTNWKCameraComfort Comfort = UTNWKCameraComfortSettings::Get()->GetComfort();
            if (Button == 5)
            {
                Comfort.bInvertYMouse = !Comfort.bInvertYMouse;
                Comfort.bInvertYGamepad = Comfort.bInvertYMouse;
            }
            else if (Button == 6)
            {
                const float Next = Comfort.HorizontalFOV + 5.0f * static_cast<float>(Delta);
                Comfort.HorizontalFOV = bWrap && Next > 100.0f ? 70.0f : FMath::Clamp(Next, 70.0f, 100.0f);
            }
            else
            {
                const int32 Next = static_cast<int32>(Comfort.Distance) + Delta;
                Comfort.Distance = static_cast<ETNWKCameraDistance>(bWrap ? (Next + 3) % 3 : FMath::Clamp(Next, 0, 2));
            }
            UTNWKCameraComfortSettings::Get()->SetComfort(Comfort);
            OpenSettings(Back, Button);
            return;
        }
        int32* Value = Button == 0 ? &Settings->MouseSpeed : Button == 1 ? &Settings->Brightness : Button == 2 ? &Settings->Sound : Button == 3 ? &Settings->Voices : Button == 4 ? &Settings->Music : nullptr;
        if (!Value) { return; }
        const int32 Most = Button == 1 ? UTNWKOpeningSettings::MaxBrightness : UTNWKOpeningSettings::MaxMouseSpeed;
        const int32 Least = Button >= 2 ? 0 : 1;
        const int32 Next = *Value + Delta;
        *Value = bWrap && Next > Most ? Least : FMath::Clamp(Next, Least, Most);
        Settings->SaveConfig();
        ApplySettings();
        OpenSettings(Back, Button);
    };
    FTNWKPlayMenu Menu;
    Menu.Title = LOCTEXT("Settings", "Settings");
    Menu.bFullScreen = false;
    Menu.BackButton = 9;
    Menu.FirstSelected = Row;
    Menu.Body.Add(LOCTEXT("SettingsHelp", "Left and right change a setting, or click it to step it up."));
    Menu.Buttons.Add(FText::Format(LOCTEXT("MouseSpeed", "Mouse speed: {0} of {1}"), Settings->MouseSpeed, UTNWKOpeningSettings::MaxMouseSpeed));
    Menu.Buttons.Add(FText::Format(LOCTEXT("Brightness", "Brightness: {0} of {1}"), Settings->Brightness, UTNWKOpeningSettings::MaxBrightness));
    Menu.Buttons.Add(Settings->Sound > 0 ? FText::Format(LOCTEXT("Sound", "Sound: {0} of 10"), Settings->Sound) : LOCTEXT("SoundOff", "Sound: off"));
    Menu.Buttons.Add(Settings->Voices > 0 ? FText::Format(LOCTEXT("Voices", "Voices: {0} of 10"), Settings->Voices) : LOCTEXT("VoicesOff", "Voices: off"));
    Menu.Buttons.Add(Settings->Music > 0 ? FText::Format(LOCTEXT("Music", "Music: {0} of 10"), Settings->Music) : LOCTEXT("MusicOff", "Music: off"));
    const FTNWKCameraComfort& Comfort = UTNWKCameraComfortSettings::Get()->GetComfort();
    Menu.Buttons.Add(Comfort.bInvertYMouse ? LOCTEXT("InvertOn", "Look up and down: reversed") : LOCTEXT("InvertOff", "Look up and down: normal"));
    Menu.Buttons.Add(FText::Format(LOCTEXT("Fov", "Field of view: {0} degrees"), FMath::RoundToInt(Comfort.HorizontalFOV)));
    Menu.Buttons.Add(Comfort.Distance == ETNWKCameraDistance::Near ? LOCTEXT("CamNear", "Camera: close") : Comfort.Distance == ETNWKCameraDistance::Far ? LOCTEXT("CamFar", "Camera: far") : LOCTEXT("CamStandard", "Camera: standard"));
    Menu.Buttons.Add(Settings->bSmootherMotion ? LOCTEXT("PictureSmooth", "Picture: smoother motion") : LOCTEXT("PictureSharp", "Picture: sharper detail"));
    Menu.Buttons.Add(LOCTEXT("CtlBack", "Back"));
    Menu.OnAdjust = [Change](int32 Button, int32 Delta) { Change(Button, Delta, false); };
    Hud->OpenMenu(Menu, FTNWKOnMenuChosen::CreateWeakLambda(this, [Back, Change](int32 Button)
    {
        if (Button == 9) { Back(); }
        else { Change(Button, 1, true); }
    }));
}

void ATNWKOpeningDirector::ApplySettings()
{
    const UTNWKOpeningSettings* Settings = UTNWKOpeningSettings::Get();
    if (ATNWKPlayerController* PC = Controller())
    {
        TArray<UObject*> Owned;
        GetObjectsWithOuter(PC, Owned, EGetObjectsFlags::None);
        for (UObject* Each : Owned)
        {
            if (UTNWKDefaultPlayerInputSource* Source = Cast<UTNWKDefaultPlayerInputSource>(Each)) { Source->MouseDegreesPerCount = Settings->MouseDegreesPerCount(); }
        }
    }
    if (IConsoleVariable* Method = IConsoleManager::Get().FindConsoleVariable(TEXT("r.AntiAliasingMethod")))
    {
        // 2 is temporal AA upsampling, 4 is TSR. Only touched once the player has asked for a change.
        if (Settings->bSmootherMotion || bMotionChanged) { Method->SetWithCurrentPriority(Settings->bSmootherMotion ? 2 : 4); }
        bMotionChanged = Settings->bSmootherMotion;
    }
    if (UTNWKAtmosphereDirector* Sky = Atmosphere.Get()) { Sky->SetPlayerBrightness(Settings->BrightnessStops()); }
    if (IConsoleVariable* Voices = IConsoleManager::Get().FindConsoleVariable(TEXT("tnwk.Dialogue.VoiceVolume"))) { Voices->SetWithCurrentPriority(Settings->VoiceVolume()); }
}

void ATNWKOpeningDirector::KeepMouse(float DeltaSeconds)
{
    // The engine drops mouse movement until the window has captured the mouse, and a cover or a menu can lose that.
    // Take it back whenever Amos has control, so looking round never waits for a click.
    CaptureIn -= DeltaSeconds;
    if (CaptureIn > 0.0f || !bHasControl || Hud->IsMenuOpen() || IsReading() || Subtitles->IsChoiceOpen() || !FSlateApplication::IsInitialized() || !FSlateApplication::Get().IsActive())
    {
        return;
    }
    CaptureIn = 0.2f;
    const UGameViewportClient* Client = GetWorld()->GetGameViewport();
    if (Client && Client->Viewport && Client->Viewport->HasFocus() && !Client->Viewport->HasMouseCapture())
    {
        Hud->SetPointer(false);
    }
}

void ATNWKOpeningDirector::FaceCamera()
{
    if (ATNWKPlayerController* PC = Controller())
    {
        PC->ReleaseControlToScene();
        bHasControl = false; // UpdateControl gives it back this frame, from behind Amos.
        bCameraStale = true;
    }
}

void ATNWKOpeningDirector::LookToSpeaker(float DeltaSeconds)
{
    SinceLook = Input().HasLookInput() ? 0.0f : SinceLook + DeltaSeconds;
    const ATNWKGreyboxPerson* Speaker = Person(HeardFrom);
    const APlayerController* PC = Controller();
    if (!bPlayerSeated || !bHasControl || SinceLook < 5.0f || !Speaker || !Speaker->GetFigure()->IsSpeaking() || !PC || !PC->PlayerCameraManager
        || !UTNWKCameraComfortSettings::Get()->GetComfort().bAutoRecentre)
    {
        return;
    }
    const FVector To = Speaker->GetActorLocation() - PC->PlayerCameraManager->GetCameraLocation();
    const float Off = FMath::FindDeltaAngleDegrees(static_cast<float>(PC->PlayerCameraManager->GetCameraRotation().Yaw), static_cast<float>(To.Rotation().Yaw));
    if (FMath::Abs(Off) > 24.0f)
    {
        FTNWKPlayerInputFrame Turn;
        Turn.bInvertAlreadyApplied = true;
        Turn.LookMouseDegrees.X = FMath::Clamp(Off * 0.9f, -32.0f, 32.0f) * DeltaSeconds;
        Player()->GetGameplayCamera()->AddLookInput(Turn);
    }
}

void ATNWKOpeningDirector::UpdateSound(float DeltaSeconds)
{
    if (!Sound || !Wagon || !Coach) { return; }
    const bool bPaper = CoverApi->IsCovered();
    const ATNWKGreyboxWagon* Rolling = Coach->GetSpeed() > Wagon->GetSpeed() ? Coach : Wagon;
    Sound->SetBeds(0.0f /* Wind and crickets come from the soundscape (TickLiving). */, FMath::Clamp(Rolling->GetSpeed() / 520.0f, 0.0f, 1.0f), Rolling->GetActorLocation(), UTNWKOpeningSettings::Get()->Volume());
    const bool bNight = Fire && Fire->IsLit() && !bPaper;
    Sound->SetNight(bNight ? 0.55f : 0.0f, FPlaces::Fire, 0.0f);
    BellIn -= DeltaSeconds;
    if (Coach->GetSpeed() > 60.0f && BellIn <= 0.0f)
    {
        BellIn = FMath::FRandRange(0.16f, 0.42f);
        Sound->PlayAt(ETNWKSynthSound::Bell, Coach->GetLeadLocation() + FVector(0, 0, 140), 0.30f);
    }
}

void ATNWKOpeningDirector::CheckSpeakerSeen(float DeltaSeconds)
{
#if !UE_BUILD_SHIPPING
    // A voice with nobody attached is a staging bug: say so in the log, with where everyone was.
    if (LookFor <= 0.0f || (LookFor -= DeltaSeconds) > 0.0f) { return; }
    const ATNWKGreyboxPerson* Speaker = Person(HeardFrom);
    const APlayerController* PC = Controller();
    if (!Speaker || !PC || CoverApi->GetPhase() != ETNWKCoverPhase::Clear) { return; }
    FVector Eye;
    FRotator Look;
    PC->GetPlayerViewPoint(Eye, Look);
    FCollisionQueryParams Params(SCENE_QUERY_STAT(TNWKSpeaker), false, Player());
    const FVector Head = Speaker->GetNameLocation() - FVector(0, 0, 40);
    const bool bWall = GetWorld()->LineTraceTestByChannel(Eye, Head, ECC_Visibility, Params);
    const double Off = FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(Look.Vector(), (Head - Eye).GetSafeNormal())));
    if (Speaker->IsHidden() || bWall || Off > 48.0)
    {
        UE_LOG(LogTNWKOpening, Display, TEXT("Unseen speaker: %s says %s in %s.%s at %s: %s, %.0f degrees off, camera %s"), *HeardFrom.ToString(), *HeardLine.ToString(),
            *RunningMission.ToString(), *RunningStage.ToString(), *Speaker->GetActorLocation().ToCompactString(),
            Speaker->IsHidden() ? TEXT("hidden") : bWall ? TEXT("behind something") : TEXT("out of frame"), Off, *Eye.ToCompactString());
    }
#endif
}

void ATNWKOpeningDirector::OpenPause()
{
    if (Hud->IsMenuOpen() || IsReading() || Subtitles->IsChoiceOpen() || CoverApi->GetPhase() != ETNWKCoverPhase::Clear)
    {
        return;
    }
    FTNWKPlayMenu Menu;
    Menu.Title = LOCTEXT("Paused", "Paused");
    Menu.Line = Hud->GetObjective();
    Menu.bFullScreen = false;
    Menu.BackButton = 0;
    Menu.Buttons.Add(LOCTEXT("Resume", "Go on"));
    Menu.Buttons.Add(LOCTEXT("Settings", "Settings"));
    Menu.Buttons.Add(LOCTEXT("Controls", "Controls"));
    Menu.Buttons.Add(LOCTEXT("PauseQuit", "Quit"));
    Menu.Footnote = LOCTEXT("PauseNote", "Your place is kept after each finished mission.");
    UGameplayStatics::SetGamePaused(this, true);
    Hud->OpenMenu(Menu, FTNWKOnMenuChosen::CreateWeakLambda(this, [this](int32 Button)
    {
        UGameplayStatics::SetGamePaused(this, false);
        if (Button == 1) { OpenSettings([this]() { OpenPause(); }); UGameplayStatics::SetGamePaused(this, true); return; }
        if (Button == 2) { OpenControls([this]() { OpenPause(); }); UGameplayStatics::SetGamePaused(this, true); return; }
        if (Button == 3) { UKismetSystemLibrary::QuitGame(this, Controller(), EQuitPreference::Quit, false); }
    }));
}

void ATNWKOpeningDirector::ShowObjectiveAgain()
{
    Hud->ShowObjectiveAgain();
}

// ---------------------------------------------------------------------------------------------------------------
// Mission flow

FTNWKCoverCard ATNWKOpeningDirector::CardFor(FName Reason) const
{
    FTNWKCoverCard Card;
    if (Reason == TEXT("MissionRestart"))
    {
        Card.Kind = ETNWKCoverCardKind::Restart;
        Card.Line = LOCTEXT("CoachGone", "The coach got through. Back to the pass, before it came.");
    }
    else if (Reason == TEXT("MissionStart") && PendingMission == MissionP01)
    {
        Card.Kind = ETNWKCoverCardKind::Chapter;
        Card.NumberLine = LOCTEXT("P01Number", "Prologue");
        Card.Title = LOCTEXT("P01Title", "A Table for Seven");
        Card.Line = LOCTEXT("P01Date", "Mercy, April 1903");
    }
    else if (Reason == TEXT("MissionStart") && PendingMission == MissionP02)
    {
        Card.Kind = ETNWKCoverCardKind::Dated;
        Card.Title = LOCTEXT("P02Title", "Return Address");
        Card.Line = LOCTEXT("P02Date", "The road to Riggs Station, April 1903");
    }
    else if (Reason == TEXT("MissionStart") && PendingMission == MissionC101)
    {
        Card.Kind = ETNWKCoverCardKind::Chapter;
        Card.NumberLine = LOCTEXT("C1Number", "Chapter One");
        Card.Title = LOCTEXT("C1Title", "Buying a Tomorrow");
        Card.Line = LOCTEXT("C1Date", "Other Men's Wages. A dry pass, May 1903");
    }
    return Card;
}

void ATNWKOpeningDirector::RequestMission(FName Mission)
{
    ClearSteps();
    StopRoaming();
    PendingMission = Mission;
    if (Missions->RequestStart(Mission) == ETNWKStartRequestResult::Refused)
    {
        Problem(FString::Printf(TEXT("%s was refused"), *Mission.ToString()));
    }
}

void ATNWKOpeningDirector::HandleMissionEvent(const FTNWKMissionEvent& Event)
{
    switch (Event.Type)
    {
    case ETNWKMissionEventType::StartRefused:
        Problem(FString::Printf(TEXT("%s cannot start: %s"), *Event.MissionId.ToString(), *FString::Join(Event.Reasons, TEXT("; "))));
        break;
    case ETNWKMissionEventType::Restarted:
        ++Restarts;
        break;
    case ETNWKMissionEventType::StageReached:
        StageReached(Event.MissionId, Event.StageId);
        break;
    case ETNWKMissionEventType::MissionCompleted:
    {
        RunningMission = NAME_None;
        RunningStage = NAME_None;
        FString Error;
        if (UTNWKSaveSubsystem* Saves = UTNWKSaveSubsystem::Get(this); !Saves || !Saves->SaveToSlot(SaveSlot(), Error))
        {
            Problem(FString::Printf(TEXT("the save after %s failed: %s"), *Event.MissionId.ToString(), *Error));
        }
        PlayInterlude(Event.MissionId, false);
        break;
    }
    default:
        break;
    }
}

void ATNWKOpeningDirector::StageReached(FName Mission, FName Stage)
{
    RunningMission = Mission;
    RunningStage = Stage;
    StagesReached.Add(StageTrigger(Mission, Stage).ToString());
    UE_LOG(LogTNWKOpening, Display, TEXT("Stage %s"), *StagesReached.Last());

    ClearSteps();
    Hud->ClearObjective();
    AfterSteps = [this, Mission, Stage]() { Missions->FireNamedTrigger(StageTrigger(Mission, Stage)); };
    if (Mission == MissionP01) { BuildP01(Stage); }
    else if (Mission == MissionP02) { BuildP02(Stage); }
    else { BuildC1_01(Stage); }
    if (CoverApi->IsCovered())
    {
        const FName Work(TEXT("OpeningStageStreaming"));
        CoverAdapter->AddPendingWork(Work);
        HoldForStreaming([this, Work]() { CoverAdapter->CompleteWork(Work); });
    }
}

void ATNWKOpeningDirector::PlayInterlude(FName Completed, bool bFromSave)
{
    ClearSteps();
    StopRoaming();
    if (Completed == MissionC101)
    {
        // The end of the story so far; coming back to a finished save goes straight to the open valley.
        if (bFromSave) { StageMercy(true, true); PlacePlayer(FVector(0, 690, 0), -90.0f); AddFreeDay(Completed); }
        else { Add(Cover(FTNWKCoverCard(), [this]() { ShowEnd(); })); }
        return;
    }
    if (bFromSave)
    {
        // Behind the title's cover, which is still up.
        StageMercy(true, true);
        SetTime(Completed == MissionP01 ? 20 : 22, 30);
        SeatSupper(false);
        SeatFireside(Completed);
        PlacePlayer(FVector(-20, 720, 0), -70.0f);
        FiresidesHeard.Add(Completed); // A save is made before the talk; coming back to it goes straight on.
    }
    else if (!FiresidesHeard.Contains(Completed))
    {
        FiresidesHeard.Add(Completed);
        const bool bFirst = Completed == MissionP01;
        FTNWKCoverCard Card;
        Card.Kind = ETNWKCoverCardKind::Dated;
        Card.Title = bFirst ? LOCTEXT("FireTitle", "By the Fire") : LOCTEXT("LateTitle", "The Fire Burns Low");
        Card.Line = bFirst ? LOCTEXT("FireLine", "The yard at Mercy, that night") : LOCTEXT("LateLine", "The yard at Mercy, near midnight");
        Add(Cover(Card, [this, Completed, bFirst]()
        {
            StageMercy(true, true);
            SetTime(bFirst ? 20 : 22, 30);
            SeatSupper(false);
            SeatFireside(Completed);
            PlacePlayer(FVector(-20, 720, 0), -52.0f);
        }));
        Add(Use(bFirst ? LOCTEXT("JoinRosa", "Join Rosa and Tom at the fire") : LOCTEXT("JoinBea", "Join Bea and Nathan at the fire"), FPlaces::FireSeat + FVector(0, 0, 60), LOCTEXT("SitFire", "Sit down"), 0.0f, 260.0f));
        Add(Do([this]()
        {
            SeatPlayer(FPlaces::FireSeat, 89.0f, 42.0f); // Turned a little, so the fire and both faces show past Amos.
            FaceCamera();
        }));
        Add(Say(bFirst
            ? TArray<FName>({ TEXT("p01_rosa_0020"), TEXT("p01_amos_0170"), TEXT("p01_rosa_0030"), TEXT("p01_amos_0180"), TEXT("p01_rosa_0040"), TEXT("p01_amos_0190"), TEXT("p01_rosa_0050"),
                TEXT("p01_tom_0030"), TEXT("p01_amos_0200"), TEXT("p01_tom_0040"), TEXT("p01_rosa_0060"), TEXT("p01_tom_0050"), TEXT("p01_rosa_0070"), TEXT("p01_amos_0210"),
                TEXT("p01_rosa_0080"), TEXT("p01_amos_0220"), TEXT("p01_rosa_0090") })
            : TArray<FName>({ TEXT("p02_bea_0030"), TEXT("p02_amos_0100"), TEXT("p02_bea_0040"), TEXT("p02_nathan_0010"), TEXT("p02_amos_0110"), TEXT("p02_nathan_0020"), TEXT("p02_bea_0050"),
                TEXT("p02_amos_0120"), TEXT("p02_bea_0060"), TEXT("p02_amos_0130"), TEXT("p02_bea_0070"), TEXT("p02_amos_0140"), TEXT("p02_bea_0080"), TEXT("p02_amos_0150"), TEXT("p02_bea_0090") })));
        Add(Do([this]() { StandPlayer(FPlaces::FireSeat + FVector(-75, -45, 0), 72.0f); }));
    }
    if (Completed == MissionP01)
    {
        Add(Until(FText(), [this](float)
        {
            if (bPlayerSeated) { StandPlayer(FVector(-60, 1190, 0), 0.0f); }
            return true;
        }));
        Add(Use(LOCTEXT("TurnInFirst", "Turn in for the night"), FPlaces::Bedroll + FVector(0, 0, 20), LOCTEXT("SleepFirst", "Lie down")));
        AddFreeDay(Completed);
        AddNotice();
    }
    else
    {
        Add(Until(FText(), [this](float)
        {
            if (bPlayerSeated) { StandPlayer(FVector(-60, 1190, 0), 0.0f); }
            return true;
        }));
        Add(Use(LOCTEXT("TurnIn", "Turn in for the night"), FPlaces::Bedroll + FVector(0, 0, 20), LOCTEXT("Sleep", "Lie down")));
        AddFreeDay(Completed);
        Add(Do([this]() { RequestMission(MissionC101); }));
    }
}

/** P02 holds the 1891 memory: say so first, and let the player keep the day instead. */
void ATNWKOpeningDirector::AddNotice()
{
    const TSharedRef<TOptional<bool>> Answer = MakeShared<TOptional<bool>>();
    FTNWKOpeningStep Notice;
    Notice.bUnderCover = true;
    Notice.Begin = [this, Answer]()
    {
        FTNWKNoticeRequest Request;
        Request.Kind = ETNWKNoticeKind::ContentAndPhotosensitivity;
        Request.MissionId = MissionP02;
        Request.Title = LOCTEXT("NoticeTitle", "Before you ride");
        Request.Body = LOCTEXT("NoticeBody", "This mission contains a short memory of a fire in 1891, in which people are shut inside a building. It is shown at night, without flashing light, and the people inside are heard, not seen.");
        CoverApi->ShowNotice(Request, FTNWKOnNoticeAnswered::CreateWeakLambda(this, [this, Answer](ETNWKNoticeAnswer Given, FTNWKCoverToken Token)
        {
            const bool bGo = Given == ETNWKNoticeAnswer::Continue;
            if (bGo)
            {
                RequestMission(MissionP02);
                if (Token.IsValid()) { CoverApi->EndCoverWhenReady(Token); }
            }
            else
            {
                // The same day goes on, wherever Amos was standing.
                ClearSteps();
                AddSetOut(MissionP01);
                AddNotice();
            }
        }));
    };
    Notice.Tick = [](float) { return false; }; // The answer replaces these steps.
    Add(MoveTemp(Notice));
}

void ATNWKOpeningDirector::Problem(const FString& What)
{
    UE_LOG(LogTNWKOpening, Error, TEXT("Opening: %s"), *What);
    Problems.Add(What);
}

void ATNWKOpeningDirector::SetAutoPlay(int32 Option, bool bInFailCoach)
{
    AutoOption = Option;
    bFailCoach = bInFailCoach;
    // Nobody is there to press Continue on the notice.
    CoverApi->SetContentNoticesEnabled(Option == INDEX_NONE);
}

FString ATNWKOpeningDirector::Describe() const
{
    return FString::Printf(TEXT("%s.%s step %d of %d, player at %s, objective \"%s\""), *RunningMission.ToString(), *RunningStage.ToString(),
        StepIndex + 1, Steps.Num(), *PlayerLocation().ToCompactString(), Hud.IsValid() ? *Hud->GetObjective().ToString() : TEXT(""));
}

// ---------------------------------------------------------------------------------------------------------------
// Running steps

void ATNWKOpeningDirector::ClearSteps()
{
    for (UTNWKFocusTargetComponent* Target : LiveTargets)
    {
        if (Target) { Target->DestroyComponent(); }
    }
    LiveTargets.Reset();
    HideMarkers();
    if (Hud.IsValid()) { Hud->ClearPrompt(); }
    if (ATNWKPlayerCharacter* Amos = Player()) { Amos->LocomotionIntentHandler.Unbind(); }
    bCarrying = false;
    Escort = nullptr;
    AfterSteps = nullptr;
    if (StepCover.IsValid())
    {
        // A step dropped halfway through its cover still lets go of it.
        if (CoverApi.IsValid()) { CoverApi->EndCoverWhenReady(StepCover); }
        StepCover = FTNWKCoverToken();
    }
    Steps.Reset();
    StepIndex = 0;
    bStepBegun = false;
    ++StepsSerial;
}

void ATNWKOpeningDirector::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Goal = FTNWKOpeningGoal();
    if ((DressIn -= DeltaSeconds) <= 0.0f)
    {
        DressIn = 1.0f;
        DressLevel();
    }
    if (Input().Device != ETNWKInputDevice::Unknown)
    {
        Hud->SetUsingGamepad(Input().Device == ETNWKInputDevice::DualShock4);
    }
    if (StreamingDone)
    {
        // The player may just have been moved 600 m: give streaming a moment to notice, then wait for it.
        StreamingFor += DeltaSeconds;
        UWorldPartitionSubsystem* Partition = GetWorld()->GetSubsystem<UWorldPartitionSubsystem>();
        if (StreamingFor > 0.5f && (!Partition || Partition->IsAllStreamingCompleted() || StreamingFor > 12.0f))
        {
            const TFunction<void()> Release = MoveTemp(StreamingDone);
            StreamingDone = nullptr;
            DressLevel();
            Release();
        }
    }
    UpdateControl();
    KeepMouse(DeltaSeconds);
    CheckSpeakerSeen(DeltaSeconds);
    LookToSpeaker(DeltaSeconds);
    UpdateSound(DeltaSeconds);
    if (Escort) { Escort(DeltaSeconds); }
    TickSteps(DeltaSeconds);
    TickRoam(DeltaSeconds);
    TickLiving(DeltaSeconds);

    if (PlayerFigure)
    {
        const bool bRiding = Horse && Player() && Player()->GetHorse() == Horse;
        PlayerFigure->SetPose(bPlayerSeated ? ETNWKGreyPose::Sit : bRiding ? ETNWKGreyPose::Ride : bCarrying ? ETNWKGreyPose::Carry : ETNWKGreyPose::Stand);
        const ATNWKGreyboxPerson* Talker = Person(HeardFrom);
        const bool bWatch = Talker && Talker->GetFigure()->IsSpeaking() && FVector::Dist2D(Talker->GetActorLocation(), PlayerLocation()) < 1200.0;
        PlayerFigure->SetLookAt(bWatch ? TOptional<FVector>(Talker->GetNameLocation() - FVector(0, 0, 32)) : TOptional<FVector>());
        // Against a wall the camera comes inside Amos's hat: drop the figure rather than fill the screen with it.
        if (const APlayerController* PC = Controller(); PC && PC->PlayerCameraManager)
        {
            const double Near = FVector::DistSquared(PC->PlayerCameraManager->GetCameraLocation(), Player()->GetActorLocation() + FVector(0, 0, 60));
            for (const TPair<FName, TObjectPtr<ATNWKGreyboxPerson>>& Each : People)
            {
                // The same for anyone the lens would end up inside.
                const bool bClear = FVector::DistSquared(PC->PlayerCameraManager->GetCameraLocation(), Each.Value->GetNameLocation() - FVector(0, 0, Each.Value->IsSeated() ? 60 : 40)) > FMath::Square(75.0);
                if (Each.Value->GetFigure()->IsVisible() != bClear) { Each.Value->GetFigure()->SetVisibility(bClear, true); }
            }
            PlayerFigure->SetVisibility(Near > FMath::Square(bPlayerSeated ? 260.0 : 140.0), true);
        }
    }
}

void ATNWKOpeningDirector::TickSteps(float DeltaSeconds)
{
    // Several instant steps may finish in one frame; anything that waits ends the loop.
    for (int32 Guard = 0; Guard < 32; ++Guard)
    {
        if (!Steps.IsValidIndex(StepIndex))
        {
            if (AfterSteps)
            {
                const TFunction<void()> Done = MoveTemp(AfterSteps);
                AfterSteps = nullptr;
                Done();
            }
            return;
        }
        const ETNWKCoverPhase Phase = CoverApi->GetPhase();
        const bool bCovered = Phase == ETNWKCoverPhase::Covering || Phase == ETNWKCoverPhase::Covered;
        if (bCovered && !Steps[StepIndex].bUnderCover && !(bStepBegun))
        {
            return;
        }
        const int32 Serial = StepsSerial;
        if (!bStepBegun)
        {
            bStepBegun = true;
            if (!Steps[StepIndex].Objective.IsEmpty())
            {
                Hud->SetObjective(Steps[StepIndex].Objective);
            }
            if (Steps[StepIndex].Begin)
            {
                const TFunction<void()> Begin = Steps[StepIndex].Begin; // A step may replace the list it lives in.
                Begin();
                if (Serial != StepsSerial) { return; }
            }
        }
        const TFunction<bool(float)> Tick = Steps[StepIndex].Tick;
        const bool bDone = !Tick || Tick(DeltaSeconds);
        if (Serial != StepsSerial || !bDone)
        {
            return;
        }
        ++StepIndex;
        bStepBegun = false;
        DeltaSeconds = 0.0f;
    }
}

void ATNWKOpeningDirector::UpdateControl()
{
    ATNWKPlayerController* PC = Controller();
    if (!PC || !Player())
    {
        return;
    }
    const ETNWKCoverPhase Phase = CoverApi->GetPhase();
    const bool bWant = !Hud->IsMenuOpen() && (Phase == ETNWKCoverPhase::Clear || Phase == ETNWKCoverPhase::Revealing);
    if (bWant == bHasControl)
    {
        return;
    }
    bHasControl = bWant;
    if (!bWant)
    {
        PC->ReleaseControlToScene();
        return;
    }
    FTNWKCameraView View;
    if (bCameraStale || !PC->PlayerCameraManager)
    {
        const FRotator Facing(-8.0, Player()->GetCameraFacingYaw(), 0.0);
        View.Location = Player()->GetCameraPivotLocation() + FVector(0, 0, 70) - Facing.Vector() * 320.0;
        View.Rotation = Facing;
    }
    else
    {
        View.Location = PC->PlayerCameraManager->GetCameraLocation();
        View.Rotation = PC->PlayerCameraManager->GetCameraRotation();
        View.FieldOfView = PC->PlayerCameraManager->GetFOVAngle();
    }
    bCameraStale = false;
    PC->ResumeControlFromScene(View, 0.0f);
}

// ---------------------------------------------------------------------------------------------------------------
// Steps

FTNWKOpeningStep ATNWKOpeningDirector::Do(TFunction<void()> Work)
{
    FTNWKOpeningStep Step;
    Step.Begin = MoveTemp(Work);
    return Step;
}

FTNWKOpeningStep ATNWKOpeningDirector::Wait(float Seconds)
{
    FTNWKOpeningStep Step;
    const TSharedRef<float> Left = MakeShared<float>(Seconds);
    Step.Tick = [Left](float DeltaSeconds) { return (*Left -= DeltaSeconds) <= 0.0f; };
    return Step;
}

FTNWKOpeningStep ATNWKOpeningDirector::Until(const FText& Objective, TFunction<bool(float)> Done)
{
    FTNWKOpeningStep Step;
    Step.Objective = Objective;
    Step.Tick = MoveTemp(Done);
    return Step;
}

FTNWKOpeningStep ATNWKOpeningDirector::Say(TArray<FName> Lines)
{
    FTNWKOpeningStep Step;
    const TSharedRef<FTNWKConversationHandle> Handle = MakeShared<FTNWKConversationHandle>();
    Step.Begin = [this, Handle, Lines = MoveTemp(Lines)]() { *Handle = Talk(Lines); };
    Step.Tick = [this, Handle](float) { return !IsTalking(*Handle); };
    return Step;
}

FTNWKOpeningStep ATNWKOpeningDirector::GoTo(const FText& Objective, const FVector& Location, float Radius)
{
    FTNWKOpeningStep Step;
    Step.Objective = Objective;
    Step.Begin = [this, Location]() { ShowMarker(0, Location + FVector(0, 0, 190)); };
    Step.Tick = [this, Location, Radius](float)
    {
        SetGoal(Location, FMath::Min(Radius * 0.6f, 70.0f));
        if (FVector::Dist2D(PlayerLocation(), Location) > Radius)
        {
            return false;
        }
        HideMarkers();
        return true;
    };
    return Step;
}

FTNWKOpeningStep ATNWKOpeningDirector::Use(const FText& Objective, const FVector& Location, const FText& Verb, float HoldSeconds, float Range)
{
    FTNWKOpeningTarget Target;
    Target.Location = Location;
    Target.Verb = Verb;
    Target.HoldSeconds = HoldSeconds;
    Target.Range = Range;
    return UseOneOf(Objective, { Target }, nullptr);
}

FTNWKOpeningStep ATNWKOpeningDirector::UseOneOf(const FText& Objective, TArray<FTNWKOpeningTarget> Targets, TFunction<void(int32)> OnUsed)
{
    FTNWKOpeningStep Step;
    Step.Objective = Objective;
    const TSharedRef<TArray<FTNWKOpeningTarget>> Shared = MakeShared<TArray<FTNWKOpeningTarget>>(MoveTemp(Targets));
    const TSharedRef<float> Held = MakeShared<float>(0.0f);
    Step.Begin = [this, Shared]()
    {
        for (int32 Index = 0; Index < Shared->Num(); ++Index)
        {
            const FTNWKOpeningTarget& Target = (*Shared)[Index];
            UTNWKFocusTargetComponent* Focus = NewObject<UTNWKFocusTargetComponent>(this);
            Focus->InteractableId = FName(TEXT("opening_target"), Index + 1);
            Focus->Range = Target.Range;
            Focus->ConeHalfAngleDeg = 180.0f;
            Focus->SetWorldLocation(Target.Location);
            Focus->RegisterComponent();
            LiveTargets.Add(Focus);
            ShowMarker(Index, Target.Location + FVector(0, 0, 60));
        }
    };
    Step.Tick = [this, Shared, Held, OnUsed = MoveTemp(OnUsed)](float DeltaSeconds)
    {
        const UTNWKFocusTargetComponent* Focused = Player() ? Player()->GetFocus()->GetFocusedTarget() : nullptr;
        const int32 Index = LiveTargets.IndexOfByPredicate([Focused](const TObjectPtr<UTNWKFocusTargetComponent>& Each) { return Focused && Each == Focused; });

        const int32 Wanted = Shared->IsValidIndex(AutoOption) ? AutoOption : 0;
        SetGoal((*Shared)[Wanted].Location, (*Shared)[Wanted].Range * (Shared->Num() > 1 ? 0.25f : 0.45f));
        if (Index == INDEX_NONE)
        {
            *Held = 0.0f;
            Hud->ClearPrompt();
            return false;
        }
        const FTNWKOpeningTarget& Target = (*Shared)[Index];
        const bool bHold = Target.HoldSeconds > 0.0f;
        Goal.bHoldPrimary = Index == Wanted && bHold;
        Goal.bTapPrimary = Index == Wanted && !bHold;

        bool bUsed = false;
        if (bHold)
        {
            // Let go and it starts again: a held verb, never a tapped one.
            *Held = Input().bPrimaryDown ? *Held + DeltaSeconds : 0.0f;
            bUsed = *Held >= Target.HoldSeconds;
        }
        else
        {
            bUsed = Input().bPrimaryPressed;
        }
        FTNWKPlayPrompt Prompt;
        Prompt.Verb = Target.Verb;
        Prompt.bHold = bHold;
        Prompt.Progress = bHold ? *Held / Target.HoldSeconds : 0.0f;
        Hud->SetPrompt(Prompt);
        if (!bUsed)
        {
            return false;
        }
        Hud->ClearPrompt();
        HideMarkers();
        for (UTNWKFocusTargetComponent* Live : LiveTargets)
        {
            if (Live) { Live->DestroyComponent(); }
        }
        LiveTargets.Reset();
        Sound->PlayAt(ETNWKSynthSound::Knock, Target.Location, 0.22f);
        if (OnUsed) { OnUsed(Index); }
        return true;
    };
    return Step;
}

FTNWKOpeningStep ATNWKOpeningDirector::Slide(AActor* What, const FTransform& To, float Seconds)
{
    FTNWKOpeningStep Step;
    const TWeakObjectPtr<AActor> Weak(What);
    const TSharedRef<FTransform> From = MakeShared<FTransform>();
    const TSharedRef<float> Alpha = MakeShared<float>(0.0f);
    Step.Begin = [this, Weak, From, Seconds]()
    {
        if (!Weak.IsValid()) { return; }
        *From = Weak->GetActorTransform();
        if (Seconds > 0.25f && (Weak == Table || Weak == Door || Weak == Log || Weak == Bar || Weak == Strongbox))
        {
            Sound->PlayAt(Seconds < 0.5f ? ETNWKSynthSound::Knock : ETNWKSynthSound::Scrape, Weak->GetActorLocation(), 0.45f);
        }
    };
    Step.Tick = [Weak, From, Alpha, To, Seconds](float DeltaSeconds)
    {
        *Alpha = FMath::Min(1.0f, *Alpha + DeltaSeconds / FMath::Max(Seconds, 0.01f));
        if (Weak.IsValid())
        {
            FTransform Now;
            Now.Blend(*From, To, FMath::SmoothStep(0.0f, 1.0f, *Alpha));
            Weak->SetActorTransform(Now);
        }
        return *Alpha >= 1.0f || !Weak.IsValid();
    };
    return Step;
}

FTNWKOpeningStep ATNWKOpeningDirector::Cover(const FTNWKCoverCard& Card, TFunction<void()> Work)
{
    FTNWKOpeningStep Step;
    Step.bUnderCover = true;
    const TSharedRef<FTNWKCoverToken> Token = MakeShared<FTNWKCoverToken>();
    const TSharedRef<bool> bWorked = MakeShared<bool>(false);
    Step.Begin = [this, Token, Card]()
    {
        const ETNWKCoverReason Reason = Card.Kind == ETNWKCoverCardKind::Dated ? ETNWKCoverReason::DatedCard : ETNWKCoverReason::MissionStartFade;
        Sound->PlayFlat(ETNWKSynthSound::Paper, 0.30f);
        *Token = CoverApi->BeginCover(Reason, Card, FTNWKCoverOptions());
        StepCover = *Token;
    };
    Step.Tick = [this, Token, bWorked, Work = MoveTemp(Work)](float)
    {
        if (!*bWorked)
        {
            if (!CoverApi->IsCovered())
            {
                return false;
            }
            *bWorked = true;
            // Released first: the work may replace these steps.
            const FTNWKCoverToken Mine = *Token;
            UTNWKCoverSubsystem* Api = CoverApi.Get();
            const FTNWKCoverWorkHandle Streaming = Api->AddPendingWork(Mine, TEXT("OpeningStreaming"));
            HoldForStreaming([Api, Streaming]() { Api->CompleteWork(Streaming); });
            StepCover = FTNWKCoverToken(); // Ended just below, whatever the work does to these steps.
            Work();
            Api->EndCoverWhenReady(Mine);
            return false;
        }
        return CoverApi->GetPhase() == ETNWKCoverPhase::Clear || CoverApi->GetPhase() == ETNWKCoverPhase::Revealing;
    };
    return Step;
}

FTNWKOpeningStep ATNWKOpeningDirector::MountUp(const FText& Objective)
{
    return Until(Objective, [this](float)
    {
        ATNWKPlayerCharacter* Amos = Player();
        Amos->MountSearchRadius = 300.0f; // Horses can be mounted only while a mission wants one.
        if (Amos->GetHorse())
        {
            Hud->ClearPrompt();
            HideMarkers();
            return true;
        }
        ShowMarker(0, Horse->GetActorLocation() + FVector(0, 0, 150));
        const FVector Side = Horse->GetActorLocation() - Horse->GetActorRightVector() * 150.0;
        const bool bNear = FVector::Dist(Horse->GetActorLocation(), Amos->GetActorLocation()) < Amos->MountSearchRadius;
        Goal.MoveTo = Side;
        Goal.bTapMount = bNear && !Amos->IsMounted();
        if (bNear && !Amos->IsMounted())
        {
            FTNWKPlayPrompt Prompt;
            Prompt.Verb = LOCTEXT("Mount", "Mount up");
            Prompt.Button = ETNWKPromptButton::Mount;
            Hud->SetPrompt(Prompt);
        }
        else
        {
            Hud->ClearPrompt();
        }
        return false;
    });
}

FTNWKOpeningStep ATNWKOpeningDirector::GetDown(const FText& Objective)
{
    return Until(Objective, [this](float)
    {
        ATNWKPlayerCharacter* Amos = Player();
        if (!Amos->IsMounted())
        {
            Hud->ClearPrompt();
            Amos->MountSearchRadius = 0.0f;
            return true;
        }
        FTNWKPlayPrompt Prompt;
        Prompt.Verb = LOCTEXT("Dismount", "Get down");
        Prompt.Button = ETNWKPromptButton::Mount;
        Hud->SetPrompt(Prompt);
        Goal.bTapMount = Amos->GetHorse() && Horse->GetVelocity().Size2D() < 15.0;
        return false;
    });
}

FTNWKOpeningStep ATNWKOpeningDirector::Choose(TArray<FText> Options, TFunction<void(int32)> OnChosen)
{
    FTNWKOpeningStep Step;
    const TSharedRef<int32> Chosen = MakeShared<int32>(INDEX_NONE);
    const TSharedRef<float> Waited = MakeShared<float>(0.0f);
    Step.Begin = [this, Chosen, Options = MoveTemp(Options)]()
    {
        FTNWKChoiceRequest Request;
        Request.ConversationKey = -1;
        Request.ChoiceId = FName(RunningStage);
        Request.MissionId = RunningMission;
        for (int32 Index = 0; Index < Options.Num(); ++Index)
        {
            FTNWKChoiceOptionUI& Option = Request.Options.AddDefaulted_GetRef();
            Option.OptionIndex = Index;
            Option.Text = Options[Index];
        }
        Hud->SetPointer(true);
        Subtitles->OfferChoice(Request, FTNWKOnChoiceConfirmed::CreateLambda([Chosen](int64, int32 Option) { *Chosen = Option; }));
    };
    Step.Tick = [this, Chosen, Waited, OnChosen = MoveTemp(OnChosen)](float DeltaSeconds)
    {
        *Waited += DeltaSeconds;
        if (AutoOption != INDEX_NONE && *Waited > 1.0f && Subtitles->IsChoiceOpen() && *Chosen == INDEX_NONE)
        {
            Subtitles->ConfirmChoiceRow(AutoOption);
        }
        if (*Chosen == INDEX_NONE)
        {
            return false;
        }
        Subtitles->CloseChoice(-1);
        Hud->SetPointer(false);
        OnChosen(*Chosen);
        return true;
    };
    return Step;
}

// ---------------------------------------------------------------------------------------------------------------
// Dialogue

FTNWKConversationHandle ATNWKOpeningDirector::Talk(const TArray<FName>& Lines)
{
    const TSharedRef<FTNWKConversationDefinition> Definition = MakeShared<FTNWKConversationDefinition>();
    Definition->ConversationId = FName(Lines[0].ToString() + TEXT("_opening"));
    Definition->MissionId = RunningMission;
    Definition->Priority = ETNWKPriorityClass::Story;
    Definition->LineGapSeconds = 0.35f;
    for (const FName Line : Lines)
    {
        Definition->Participants.AddUnique(SpeakerOf(Line));
        Definition->Beats.AddDefaulted_GetRef().Lines.Add(Line);
    }
    const FTNWKConversationHandle Handle = Conversations->StartConversationFromDefinition(Definition, FTNWKConversationStartParams());
    if (!Handle.IsValid())
    {
        Problem(FString::Printf(TEXT("the conversation at %s did not start"), *Lines[0].ToString()));
    }
    return Handle;
}

bool ATNWKOpeningDirector::IsTalking(const FTNWKConversationHandle& Handle) const
{
    FTNWKConversationProgress Progress;
    return Handle.IsValid() && Conversations->GetProgress(Handle, Progress) && Progress.State != ETNWKConversationState::Inactive;
}

void ATNWKOpeningDirector::HandleLineStarted(const FTNWKLineEvent& Event)
{
    const AActor* Speaker = Person(Event.Speaker);
    if (!Speaker) { Speaker = Player(); }
    for (const TPair<FName, TObjectPtr<ATNWKGreyboxPerson>>& Each : People)
    {
        Each.Value->GetFigure()->SetSpeaking(Each.Key == Event.Speaker);
        if (FVector::Dist2D(Each.Value->GetActorLocation(), Speaker->GetActorLocation()) < 1200.0)
        {
            // Listeners turn to whoever speaks; the speaker turns to Amos.
            Each.Value->LookAt(Each.Value == Speaker ? static_cast<const AActor*>(Player()) : Speaker);
        }
    }
    if (PlayerFigure) { PlayerFigure->SetSpeaking(Event.Speaker == TEXT("amos")); }
    HeardFrom = Event.Speaker;
    HeardLine = Event.LineId;
    LookFor = 0.9f;
}

void ATNWKOpeningDirector::HandleLineEnded(const FTNWKLineEvent& Event)
{
    if (ATNWKGreyboxPerson* Speaker = Person(Event.Speaker)) { Speaker->GetFigure()->SetSpeaking(false); }
    if (PlayerFigure && Event.Speaker == TEXT("amos")) { PlayerFigure->SetSpeaking(false); }
}

void ATNWKOpeningDirector::Caption(const FText& Text, float Seconds)
{
    Subtitles->ShowCaption(FName(RunningStage), Text, Seconds);
}

// ---------------------------------------------------------------------------------------------------------------
// Helpers

ATNWKGreyboxPerson* ATNWKOpeningDirector::Person(FName Id) const
{
    const TObjectPtr<ATNWKGreyboxPerson>* Found = People.Find(Id);
    return Found ? Found->Get() : nullptr;
}

ATNWKPlayerController* ATNWKOpeningDirector::Controller() const
{
    return GetWorld() ? Cast<ATNWKPlayerController>(GetWorld()->GetFirstPlayerController()) : nullptr;
}

ATNWKPlayerCharacter* ATNWKOpeningDirector::Player() const
{
    const ATNWKPlayerController* PC = Controller();
    return PC ? PC->GetPlayerCharacter() : nullptr;
}

const FTNWKPlayerInputFrame& ATNWKOpeningDirector::Input() const
{
    static const FTNWKPlayerInputFrame None;
    const ATNWKPlayerController* PC = Controller();
    return PC ? PC->GetLastInputFrame() : None;
}

FVector ATNWKOpeningDirector::PlayerLocation() const
{
    const ATNWKPlayerCharacter* Amos = Player();
    if (!Amos) { return FVector::ZeroVector; }
    return Amos->GetHorse() ? Amos->GetHorse()->GetActorLocation() : Amos->GetActorLocation();
}

void ATNWKOpeningDirector::PlacePlayer(const FVector& Location, float Yaw)
{
    ATNWKPlayerCharacter* Amos = Player();
    if (!Amos) { return; }
    bCameraStale = true;
    if (Amos->GetHorse())
    {
        PlaceHorse(Location, Yaw); // Still in the saddle: move both.
        return;
    }
    bPlayerSeated = false;
    Amos->GetCharacterMovement()->StopMovementImmediately();
    Amos->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    Amos->SetActorLocationAndRotation(Location + FVector(0, 0, PlayerHalfHeight + 4.0), FRotator(0, Yaw, 0), false, nullptr, ETeleportType::TeleportPhysics);
}

void ATNWKOpeningDirector::SeatPlayer(const FVector& Location, float Yaw, float SeatHeight)
{
    ATNWKPlayerCharacter* Amos = Player();
    if (!Amos) { return; }
    bPlayerSeated = true;
    Amos->GetCharacterMovement()->StopMovementImmediately();
    Amos->GetCharacterMovement()->DisableMovement();
    Amos->SetActorLocationAndRotation(Location + FVector(0, 0, SeatHeight - 80.0 + PlayerHalfHeight), FRotator(0, Yaw, 0), false, nullptr, ETeleportType::TeleportPhysics);
}

void ATNWKOpeningDirector::StandPlayer(const FVector& Location, float Yaw)
{
    const bool bWasStale = bCameraStale;
    PlacePlayer(Location, Yaw);
    bCameraStale = bWasStale; // In view: the camera follows, it does not cut.
}

void ATNWKOpeningDirector::PlaceHorse(const FVector& Location, float Yaw)
{
    if (UTNWKHorseBehaviourComponent* Mind = Horse->GetBehaviour()) { Mind->Stay(); }
    Horse->ClearIntents();
    Horse->GetCharacterMovement()->StopMovementImmediately();
    Horse->SetActorLocationAndRotation(Location + FVector(0, 0, 99.0), FRotator(0, Yaw, 0), false, nullptr, ETeleportType::TeleportPhysics);
}

void ATNWKOpeningDirector::SetTime(int32 Hour, int32 Minute)
{
    if (UTNWKAtmosphereDirector* Sky = Atmosphere.Get())
    {
        FTNWKMissionLockSpec Spec;
        Spec.MissionId = RunningMission.IsNone() ? PendingMission : RunningMission;
        Spec.ClockMode = ETNWKAtmosphereClockMode::Fixed;
        Spec.ClockStartMinutes = Hour * 60 + Minute;
        Spec.ClockEndMinutes = Spec.ClockStartMinutes;
        Spec.bLockWeather = true;
        Spec.Weather = ETNWKAtmosphereWeather::FairCumulus;
        Spec.Notes = TEXT("TEMP early playable");
        Sky->ApplyMissionLockSpec(Spec);
    }
    DressForHour(Hour);
}

void ATNWKOpeningDirector::DressForHour(int32 Hour)
{
    DressedHour = Hour;
    if (Lamp) { Lamp->SetActorHiddenInGame(Hour >= 6 && Hour < 18); }
    if (LampGlow) { LampGlow->SetIntensity(Hour >= 20 || Hour < 5 ? 260.0f : 420.0f); } // Lit against what is left of the daylight.
    const bool bNight = Hour >= 18 || Hour < 5;
    if (Fire && Fire->IsLit() != bNight) { Fire->SetLit(bNight); }
    if (NightLamps) { NightLamps->SetActorHiddenInGame(!bNight); }
    // Until the sky is dark the slatted room is lit from outside, so the valley's exposure is right there too.
    if (LampRoom) { LampRoom->LocationType = Hour >= 19 || Hour < 5 ? ETNWKAtmosphereLocation::MercyInterior : ETNWKAtmosphereLocation::Valley; }
}

void ATNWKOpeningDirector::ShowMarker(int32 Index, const FVector& Location)
{
    Markers.SetNum(FMath::Max(Markers.Num(), Index + 1));
    Markers[Index] = Location;
}

void ATNWKOpeningDirector::HideMarkers()
{
    Markers.Reset();
}

void ATNWKOpeningDirector::DrawLabels(AHUD& Canvas, float ScreenHeight) const
{
    const ETNWKCoverPhase Phase = CoverApi.IsValid() ? CoverApi->GetPhase() : ETNWKCoverPhase::Covered;
    if (Phase != ETNWKCoverPhase::Clear || Hud->IsMenuOpen())
    {
        return;
    }
    const float Scale = ScreenHeight / 1080.0f;
    FVector Eye;
    FRotator Look;
    Canvas.PlayerOwner->GetPlayerViewPoint(Eye, Look);
    const FLinearColor Ink = TNWKSubtitleLayout::SpeakerColour(NAME_None);
    const FLinearColor Shade(0.0f, 0.0f, 0.0f, 0.85f);
    TArray<FBox2f> Taken;
    UFont* Font = GEngine->GetMediumFont();
    for (const TPair<FName, TObjectPtr<ATNWKGreyboxPerson>>& Each : People)
    {
        const FVector At = Each.Value->GetNameLocation();
        const double Away = FVector::Dist(At, Eye);
        const FVector Screen = Each.Value->IsHidden() || Away > 1500.0 ? FVector::ZeroVector : Canvas.Project(At);
        FCollisionQueryParams Params(SCENE_QUERY_STAT(TNWKName), false, Player());
        if (Screen.Z <= 0.0 || GetWorld()->LineTraceTestByChannel(Eye, At, ECC_Visibility, Params))
        {
            continue;
        }
        const FString Name = Each.Value->GetDisplayName().ToString();
        float Wide = 0.0f;
        float High = 0.0f;
        const float Size = 1.9f * Scale;
        Canvas.GetTextSize(Name, Wide, High, Font, Size);
        const float X = static_cast<float>(Screen.X) - Wide * 0.5f;
        float Y = static_cast<float>(Screen.Y) - High;
        // Two people close together: the second name goes above the first.
        for (int32 Guard = 0; Guard < 6; ++Guard)
        {
            const FBox2f Mine(FVector2f(X - 4.0f, Y), FVector2f(X + Wide + 4.0f, Y + High * 0.9f));
            if (!Taken.ContainsByPredicate([&Mine](const FBox2f& Other) { return Other.Intersect(Mine); }))
            {
                Taken.Add(Mine);
                break;
            }
            Y -= High;
        }
        // Outlined, so a name reads against a pale wall as well as in shade.
        for (const FVector2f& Off : { FVector2f(-2, 0), FVector2f(2, 0), FVector2f(0, -2), FVector2f(0, 2), FVector2f(-1.5f, -1.5f), FVector2f(1.5f, 1.5f), FVector2f(-1.5f, 1.5f), FVector2f(1.5f, -1.5f) })
        {
            Canvas.DrawText(Name, Shade, X + Off.X * Scale, Y + Off.Y * Scale, Font, Size);
        }
        Canvas.DrawText(Name, TNWKSubtitleLayout::SpeakerColour(Each.Key), X, Y, Font, Size);
    }
    for (const FVector& Mark : Markers)
    {
        const FVector Screen = Canvas.Project(Mark);
        if (Screen.Z <= 0.0) { continue; }
        const float X = static_cast<float>(Screen.X);
        const float Y = static_cast<float>(Screen.Y);
        // An open chevron pointing at the place, dark under light so it shows on sky and shadow.
        for (const TPair<FLinearColor, float>& Pass : { TPair<FLinearColor, float>(Shade, 6.0f), TPair<FLinearColor, float>(Ink, 3.0f) })
        {
            Canvas.DrawLine(X - 11 * Scale, Y - 13 * Scale, X, Y, Pass.Key, Pass.Value * Scale);
            Canvas.DrawLine(X, Y, X + 11 * Scale, Y - 13 * Scale, Pass.Key, Pass.Value * Scale);
        }
    }
}

void ATNWKOpeningDirector::SetGoal(const FVector& Target, float StopWithin)
{
    const FVector Next = RouteTo(PlayerLocation(), Target);
    Goal.MoveTo = Next;
    Goal.StopWithin = Next.Equals(Target) ? StopWithin : 8.0f; // A waypoint is walked right up to.
}

FVector ATNWKOpeningDirector::RouteTo(const FVector& From, const FVector& Target) const
{
    const auto Inside = [](const FVector& Point, double WallY) { return FMath::Abs(Point.X) < 405.0 && Point.Y > WallY && Point.Y < 1510.0; };
    const bool bTargetIn = Inside(Target, 900.0);
    // Clear of the frame on the far side before turning, whichever way this is going.
    const bool bFromIn = Inside(From, bTargetIn ? 985.0 : 800.0);
    if (bFromIn == bTargetIn)
    {
        return Target;
    }
    const double Near = bFromIn ? 1000.0 : 780.0;
    const double Far = bFromIn ? 740.0 : 1040.0;
    // Already between the jambs: keep going out, rather than back in to line up again.
    if (!bTargetIn && FMath::Abs(From.X) < 43.0 && From.Y > 800.0 && From.Y < 940.0)
    {
        return FVector(0, Far, 0);
    }
    const bool bAtDoor = FMath::Abs(From.X) < 14.0 && FMath::Abs(From.Y - FPlaces::Doorway.Y) < 160.0;
    return FVector(0, bAtDoor ? Far : Near, 0);
}

#undef LOCTEXT_NAMESPACE
