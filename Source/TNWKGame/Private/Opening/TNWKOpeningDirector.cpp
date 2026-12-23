#include "Opening/TNWKOpeningDirector.h"

#include "Atmosphere/TNWKAtmosphereDirector.h"
#include "Atmosphere/TNWKLocationVolume.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/BoxComponent.h"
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
#include "Opening/TNWKArt.h"
#include "Opening/TNWKGreybox.h"
#include "Opening/TNWKOpeningBlaze.h"
#include "Opening/TNWKOpeningFight.h"
#include "Opening/TNWKOpeningPlaces.h"
#include "Opening/TNWKOpeningSound.h"
#include "FreeRoam/TNWKFreeRoamDirector.h"
#include "Opening/TNWKOpeningValley.h"
#include "Player/TNWKCameraComfortSettings.h"
#include "Player/TNWKGameplayCameraComponent.h"
#include "FrontEnd/TNWKFrontEndSubsystem.h"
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
#include "TNWKInputSubsystem.h"
#include "Wiring/TNWKInputBindingList.h"
#include "Wiring/TNWKMissionCoverAdapter.h"
#include "Wiring/TNWKPlayerOptions.h"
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
    FrontEnd = Game->GetSubsystem<UTNWKFrontEndSubsystem>();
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
    AddPerson(TEXT("tom"), LOCTEXT("Tom", "Tom"), FLinearColor(0.20f, 0.24f, 0.17f), false, false, 0.95f);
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
    if (TNWKArt::Figure(TEXT("Foreman"))) { AddPerson(TEXT("foreman"), LOCTEXT("Harker", "Harker"), Coat(TEXT("harker"), 0.42f), true, false, 1.03f); } // Harker in 1891.
    AddPerson(TEXT("pike"), LOCTEXT("Pike", "Harriet Pike"), FLinearColor(0.16f, 0.17f, 0.20f), false, true, 0.97f);
    AddPerson(TEXT("dane"), LOCTEXT("Dane", "Sheriff Dane"), FLinearColor(0.24f, 0.21f, 0.17f), true, false, 1.02f);
    for (const TCHAR* Escort_ : { TEXT("suit"), TEXT("suit_2"), TEXT("suit_3"), TEXT("suit_4") }) { AddPerson(Escort_, LOCTEXT("Suit", "Meridian man"), FLinearColor(0.10f, 0.11f, 0.13f), true, false, 1.0f, TEXT("Suit")); }
    BuildSets();
    BuildChapterSets();
    if (!IsDraft(TEXT("E04"))) // The drafts' places and people aren't there at all while their missions are held back.
    {
        BuildSetsC2();
        BuildSetsC3();
        BuildSetsC4();
        BuildSetsC5();
        BuildSetsC6();
        BuildSetsE();
    }
    SetupRoam();
    SetupSmallTalk();
    SetupLiving();
    SetupSaves();

    if (ATNWKPlayerCharacter* Amos = Player())
    {
        Amos->MountSearchRadius = 0.0f;
        PlayerFigure = NewObject<UTNWKGreyboxFigure>(Amos);
        PlayerFigure->SetupAttachment(Amos->GetRootComponent());
        PlayerFigure->SetRelativeLocation(FVector(0, 0, -PlayerHalfHeight));
        PlayerFigure->RegisterComponent();
        PlayerFigure->BuildPerson(Coat(TEXT("amos"), 0.38f), true, false, 1.0f, TEXT("Amos"));
        LeadFigures.Add(TEXT("amos"), PlayerFigure);
        UTNWKGreyboxFigure* AsNell = NewObject<UTNWKGreyboxFigure>(Amos); // The player in Nell's missions and in 1910.
        AsNell->SetupAttachment(Amos->GetRootComponent());
        AsNell->SetRelativeLocation(FVector(0, 0, -PlayerHalfHeight));
        AsNell->RegisterComponent();
        AsNell->BuildPerson(Coat(TEXT("nell"), 0.42f), false, true, 0.95f, TEXT("Nell"));
        AsNell->SetVisibility(false, true);
        LeadFigures.Add(TEXT("nell"), AsNell);
        Girl = NewObject<UTNWKGreyboxFigure>(Amos);
        Girl->SetupAttachment(Amos->GetRootComponent());
        Girl->SetRelativeLocationAndRotation(FVector(30, 44, -28), FRotator(38, 90, 0));
        Girl->RegisterComponent();
        const bool bDrawn = TNWKArt::Figure(TEXT("Girl")) != nullptr; // Until she is, the grown Nell made small.
        Girl->BuildPerson(FLinearColor(0.30f, 0.30f, 0.28f), false, true, bDrawn ? 0.77f : 0.66f, bDrawn ? TEXT("Girl") : TEXT("Nell"));
        Girl->SetPose(ETNWKGreyPose::Sit);
        Girl->SetVisibility(false, true);
        TInlineComponentArray<UStaticMeshComponent*> Parts(Amos);
        for (UStaticMeshComponent* Part : Parts)
        {
            if (Part->GetName() == TEXT("TEMP_Body")) { Part->SetStaticMesh(nullptr); } // The camera fade shows and hides this one, so empty it.
        }
        Conversations->RegisterParticipant(TEXT("amos"), Amos);
    }
    Sound = NewObject<UTNWKOpeningSound>(this);
    Sound->RegisterComponent();
    Fight = World->SpawnActor<ATNWKOpeningFight>();
    Fight->Setup(*this);
    FrontEnd->OnSettingsChanged.AddUObject(this, &ATNWKOpeningDirector::ApplySettings);
    ApplySettings(FrontEnd->GetSettings());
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
    EndSaves(); // First: the sky and the weather it answers for are still there.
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
    if (UTNWKFrontEndSubsystem* Screens = FrontEnd.Get())
    {
        Screens->OnSettingsChanged.RemoveAll(this);
        Screens->Dismiss();
    }
    if (IConsoleVariable* Method = IConsoleManager::Get().FindConsoleVariable(TEXT("r.AntiAliasingMethod")); Method && bMotionChanged)
    {
        Method->SetWithCurrentPriority(4); // The benchmark and gate maps measure the engine's own.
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
    if (!Journal || !Missions.IsValid() || !CoverApi.IsValid() || !Hud.IsValid() || !FrontEnd.IsValid() || !Subtitles.IsValid() || !Conversations.IsValid())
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
    for (const FStoryMission& Told : StoryMissions())
    {
        const FName MissionId = Told.Id;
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
        for (const TPair<FName, FName>& Made : Told.Choices)
        {
            FTNWKChoiceBinding& Choice = Script->Choices.AddDefaulted_GetRef();
            Choice.Flag = Made.Key;
            Choice.StageId = Made.Value;
            Choice.bCommittedByCode = true;
        }
        if (MissionId == FName(TEXT("C5_04"))) { Script->ContinuesInto = TEXT("C5_05"); }
        Missions->RegisterScript(Script);
    }
}

void ATNWKOpeningDirector::AddPerson(FName Id, const FText& Name, const FLinearColor& Coat, bool bHat, bool bSkirt, float HeightScale, const FString& Art)
{
    ATNWKGreyboxPerson* Someone = GetWorld()->SpawnActor<ATNWKGreyboxPerson>();
    Someone->Setup(Id, Name, Coat, bHat, bSkirt, HeightScale, Art);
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
        const FVector At = It->GetActorLocation();
        // Finished buildings stand over the map's grey ones, which stay unseen for the walls they are.
        const bool bRoom = Size.X <= 5000.0 && FMath::Abs(At.X) < 460.0 && FMath::Abs(At.Y - 1200.0) < 380.0;
        const bool bHouse = Size.X >= 500.0 && Size.X <= 5000.0 && Size.Y >= 500.0;
        if (bRoom && TNWKArt::Mesh(TEXT("SM_ReadingRoom")))
        {
            Part->SetVisibility(false);
            if (!bRoomDressed)
            {
                bRoomDressed = true;
                ATNWKGreyboxSet* Room = NewSet(FVector(0, 1200, 0));
                for (const TCHAR* Piece : { TEXT("SM_ReadingRoom"), TEXT("SM_ReadingRoomFloor"), TEXT("SM_ReadingRoomRoof") }) { Room->Cover(0, Piece); }
                Room->Cover(0, TEXT("SM_ChalkPress"), FVector(0, 100, 0));
                for (const double Window : { -150.0, 150.0 }) { Room->Cover(0, TEXT("SM_WindowBoards"), FVector(413, Window, 150), FRotator(0, 90, 0)); }
            }
            continue;
        }
        if (bHouse && TNWKArt::Mesh(TEXT("SM_CompanyHouse")))
        {
            Part->SetVisibility(false);
            NewSet(FVector(At.X, At.Y, 0))->Cover(0, TEXT("SM_CompanyHouse"));
            continue;
        }
        FLinearColor Colour = Wood;
        if (Size.X > 5000.0) { Colour = Earth; }
        else if (Size.X >= 500.0 && Size.Y >= 500.0) { Colour = Cloth * 0.8f; }  // Houses.
        else if (Size.GetMax() >= 280.0 && Size.Z > 60.0) { Colour = PaleWood; } // Walls.
        else if (Size.Z <= 2.0) { Colour = Paper; }                              // Chalk on the floor.
        UMaterialInterface* Painted = Size.X > 5000.0 ? TNWKArt::ValleyGround() : nullptr; // Mercy's yard is part of the valley.
        Part->SetMaterial(0, Painted ? Painted : Material(Colour, SurfaceFor(Colour)));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Title, pause and end

void ATNWKOpeningDirector::HoldForStreaming(TFunction<void()> Release)
{
    const TFunction<void()> Last = MoveTemp(StreamingDone);
    StreamingDone = nullptr;
    if (Last) { Last(); }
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
    StopRoaming();
    PlayPhase = ETNWKOpeningPhase::None;
    GetOffAtOnce();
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
            ContinueGame();
        }
        else if (Choice == 1)
        {
            AskNewGame();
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
    Missions->Forget();
    FStoryJournalState* Journal = Story->GetJournalState();
    Journal->Replace(FStoryWorld::NewGame(Journal->World().ContentShared()));
    FiresidesHeard.Reset();
    TalksHeard.Reset();
    NoticesGiven.Reset();
    if (Roam.IsValid()) { Roam->ForgetEverything(); }
    if (UTNWKSaveSubsystem* Saves = UTNWKSaveSubsystem::Get(this)) { Saves->BeginNewGame(); }
    RequestMission(MissionP01);
    ReleaseTitleCover();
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

void ATNWKOpeningDirector::DebugStartMission(FName Mission)
{
    const int32 Index = PlayableMissions().Find(Mission);
    if (Index == INDEX_NONE) { return; }
    if (Index == 0) { StartNewGame(); return; }
    Missions->Forget();
    FString Error;
    if (!Story->DebugSetBeat(PlayableMissions()[Index - 1], EStoryBeatPhase::After, Error)) { Problem(Error); return; }
    if (Hud->IsMenuOpen()) { Hud->CloseMenu(); }
    RequestMission(Mission);
    ReleaseTitleCover();
}

void ATNWKOpeningDirector::DebugMemory()
{
    if (Hud->IsMenuOpen()) { Hud->CloseMenu(); }
    StopRoaming();
    ClearSteps();
    bMemoryOver = false;
    RunningMission = MissionP02;
    RunningStage = TEXT("memory");
    PlayPhase = ETNWKOpeningPhase::Mission;
    BuildP02(RunningStage);
    AfterSteps = [this]() { bMemoryOver = true; };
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
    Menu.Title = LOCTEXT("EndTitle", "Seventy-five days");
    Menu.Line = bReturned
        ? LOCTEXT("EndReturned", "The packets went back to the camp clerk. Mercy ate beans.")
        : LOCTEXT("EndKept", "The packets stayed in the jar. Mercy ate meat.");
    const FStoryWorld& World = Story->GetJournalState()->World();
    Menu.Body.Add(World.Flag(TEXT("c1_02.farewell")).ToJsString() == TEXT("honoured") ? LOCTEXT("EndNathan", "Nathan has a wage that comes on Fridays, and your wagon.") : LOCTEXT("EndNathanAsked", "Nathan has a wage that comes on Fridays. You asked him not to take it."));
    Menu.Body.Add(World.Flag(TEXT("c1_04.press_promise")).ToJsString() == TEXT("kept") ? LOCTEXT("EndPress", "Nell has a press, and you were there on the day you said.") : LOCTEXT("EndPressLate", "Nell has a press. She started it without you."));
    Menu.Body.Add(LOCTEXT("EndBody", "Nobody knows yet what Harker offered you."));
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
            AddFreeDay(IsEpilogue() ? FName(TEXT("E04")) : FName(TEXT("C1_05")));
            ReleaseTitleCover();
        }
        else if (Button == 1) { OpenTitle(); }
        else { UKismetSystemLibrary::QuitGame(this, Controller(), EQuitPreference::Quit, false); }
    }));
    bAtEnd = true;
}

void ATNWKOpeningDirector::OpenControls(TFunction<void()> Back)
{
    using EAction = ETNWKInputAction;
    FTNWKPlayMenu Menu;
    Menu.Title = LOCTEXT("Controls", "Controls");
    Menu.bFullScreen = false;
    if (const UTNWKInputSubsystem* Layer = UTNWKInputSubsystem::Get(Controller()))
    {
        // The keys as they are now, drawn for the device in hand.
        const FTNWKInputBindingSet& Keys = Layer->GetBindings();
        const bool bSwapped = Layer->GetTuning().bSwapSticks;
        const FKey MoveStick = bSwapped ? EKeys::Gamepad_Right2D : EKeys::Gamepad_Left2D;
        const FKey LookStick = bSwapped ? EKeys::Gamepad_Left2D : EKeys::Gamepad_Right2D;
        const auto Key = [&Keys](EAction Action) { return FTNWKInputBindingList::KeyOf(Keys, Action, false); };
        const auto Button = [&Keys](EAction Action) { return FTNWKInputBindingList::KeyOf(Keys, Action, true); };
        const auto Line = [&Menu](TArray<FKey> Keyboard, TArray<FKey> Pad, const FText& Meaning)
        {
            const auto Unset = [](const FKey& Each) { return !Each.IsValid(); };
            FTNWKPlayMenuKeys& Row = Menu.Keys.AddDefaulted_GetRef();
            Row.Keyboard = MoveTemp(Keyboard);
            Row.Pad = MoveTemp(Pad);
            Row.Keyboard.RemoveAll(Unset);
            Row.Pad.RemoveAll(Unset);
            Row.Meaning = Meaning;
        };
        const auto Both = [&Line, &Key, &Button](EAction Action, const FText& Meaning) { Line({ Key(Action) }, { Button(Action) }, Meaning); };
        Line({ Key(EAction::MoveForward), Key(EAction::MoveLeft), Key(EAction::MoveBack), Key(EAction::MoveRight) }, { MoveStick }, LOCTEXT("CtlMove", "Walk or ride"));
        Line({ EKeys::Mouse2D }, { LookStick }, LOCTEXT("CtlLook", "Look round"));
        Line({ EKeys::MouseWheelAxis }, {}, LOCTEXT("CtlZoom", "Camera closer or further"));
        Line({ Key(EAction::Run) }, {}, FrontEnd->GetSettings().bToggleRun ? LOCTEXT("CtlRunOnce", "Run or gallop, or stop") : LOCTEXT("CtlRun", "Hold to run or gallop"));
        Line({}, { Button(EAction::Run) }, LOCTEXT("CtlRunPad", "Run or gallop"));
        Both(EAction::WalkToggle, LOCTEXT("CtlWalk", "Walk slowly"));
        Both(EAction::Jump, LOCTEXT("CtlJump", "Jump"));
        Both(EAction::Primary, LOCTEXT("CtlUse", "Use what is in front of you"));
        Both(EAction::Back, LOCTEXT("CtlSetDown", "Set down, or get up"));
        Both(EAction::Mount, LOCTEXT("CtlMount", "Mount, or get down"));
        Both(EAction::Aim, LOCTEXT("CtlAim", "Aim the revolver, or raise your guard"));
        Both(EAction::Fire, LOCTEXT("CtlFire", "Fire, when aiming"));
        Line({ Key(EAction::Fire), Key(EAction::Hands) }, { Button(EAction::Hands) }, LOCTEXT("CtlHands", "Shove, or hold to take hold"));
        Both(EAction::Warn, LOCTEXT("CtlWarn", "Warn someone to stop"));
        Both(EAction::Adjust, LOCTEXT("CtlReload", "Reload, or take his gun"));
        Line({ Key(EAction::Draw) }, { Button(EAction::Back) }, LOCTEXT("CtlDraw", "Put the revolver away"));
        Both(EAction::Whistle, LOCTEXT("CtlWhistle", "Whistle for the horse"));
        Both(EAction::Map, LOCTEXT("CtlMap", "Map"));
        Both(EAction::Journal, LOCTEXT("CtlNotebook", "Notebook"));
        Line({ EKeys::Up, EKeys::Down, Key(EAction::Primary) }, { EKeys::Gamepad_DPad_Up, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_FaceButton_Bottom }, LOCTEXT("CtlChoose", "Choose an answer"));
        Both(EAction::Objective, LOCTEXT("CtlObjective", "Show the objective again"));
        TArray<FKey> PauseKeys = { Key(EAction::Pause) };
        TArray<FKey> PauseButtons = { Button(EAction::Pause) };
        PauseKeys.AddUnique(EKeys::Escape); // These two always work.
        PauseButtons.AddUnique(EKeys::Gamepad_Special_Right);
        Line(PauseKeys, PauseButtons, LOCTEXT("CtlPause", "Pause"));
    }
    Menu.Buttons.Add(LOCTEXT("CtlChange", "Change the keys"));
    Menu.Buttons.Add(LOCTEXT("CtlBack", "Back"));
    Menu.BackButton = Menu.FirstSelected = 1;
    Hud->OpenMenu(Menu, FTNWKOnMenuChosen::CreateWeakLambda(this, [this, Back = MoveTemp(Back)](int32 Choice)
    {
        if (Choice == 0) { OpenSettings([this, Back]() { OpenControls(Back); }, ETNWKSettingsPage::Buttons); }
        else { Back(); }
    }));
}

void ATNWKOpeningDirector::OpenSettings(TFunction<void()> Back)
{
    OpenSettings(MoveTemp(Back), ETNWKSettingsPage::Controls);
}

void ATNWKOpeningDirector::OpenSettings(TFunction<void()> Back, ETNWKSettingsPage Page)
{
    FrontEnd->OpenSettings(Page, FSimpleDelegate::CreateWeakLambda(this, [Back = MoveTemp(Back)]() { Back(); }));
}

void ATNWKOpeningDirector::ApplySettings(const FTNWKPlayerSettings& Settings)
{
    if (IConsoleVariable* Method = IConsoleManager::Get().FindConsoleVariable(TEXT("r.AntiAliasingMethod")))
    {
        // 2 is temporal AA upsampling, the default here; 4 is TSR, the engine's own, so a player who keeps it off needs nothing set.
        if (Settings.bSmootherMotion || bMotionChanged) { Method->SetWithCurrentPriority(Settings.bSmootherMotion ? 2 : 4); }
        bMotionChanged = Settings.bSmootherMotion;
    }
    if (UTNWKAtmosphereDirector* Sky = Atmosphere.Get()) { Sky->SetPlayerBrightness(TNWKPlayerOptions::BrightnessStops(Settings)); }
    if (IConsoleVariable* Voices = IConsoleManager::Get().FindConsoleVariable(TEXT("tnwk.Dialogue.VoiceVolume"))) { Voices->SetWithCurrentPriority(TNWKPlayerOptions::VoiceVolume(Settings)); }
    if (Roam.IsValid())
    {
        Roam->bToggleHolds = Settings.bToggleHolds;
        Roam->PlayerHoldSeconds = Settings.HoldSeconds;
    }
}

void ATNWKOpeningDirector::KeepMouse(float DeltaSeconds)
{
    // The engine drops mouse movement until the window has captured the mouse, and a cover or a menu can lose that.
    // Take it back whenever Amos has control, so looking round never waits for a click.
    CaptureIn -= DeltaSeconds;
    if (CaptureIn > 0.0f || !bHasControl || Hud->IsMenuOpen() || FrontEnd->IsOpen() || IsReading() || Subtitles->IsChoiceOpen() || !FSlateApplication::IsInitialized() || !FSlateApplication::Get().IsActive())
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
    Sound->SetBeds(0.0f /* Wind and crickets come from the soundscape (TickLiving). */, FMath::Clamp(Rolling->GetSpeed() / 520.0f, 0.0f, 1.0f), Rolling->GetActorLocation(), TNWKPlayerOptions::WorldVolume(FrontEnd->GetSettings()));
    const bool bNight = Fire && Fire->IsLit() && !bPaper;
    const bool bBlaze = Blaze && Blaze->GetLevel() > 0.0f && PlayerLocation().X < -200000.0 && !bPaper;
    if (bBlaze) { Sound->SetNight(0.3f + 0.7f * Blaze->GetLevel(), FPlaces::Bunkhouse + FVector(0, 200, 150), 0.0f); }
    else { Sound->SetNight(bNight ? 0.55f : 0.0f, FPlaces::Fire, 0.0f); }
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
    if (!Speaker || HeardFrom == Lead || !PC || CoverApi->GetPhase() != ETNWKCoverPhase::Clear) { return; }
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
    if (Hud->IsMenuOpen() || FrontEnd->IsOpen() || IsReading() || Subtitles->IsChoiceOpen() || CoverApi->GetPhase() != ETNWKCoverPhase::Clear)
    {
        // Coming back from a page with nowhere to go back to: play goes on rather than standing still with no menu.
        if (!Hud->IsMenuOpen() && !FrontEnd->IsOpen() && !IsReading()) { UGameplayStatics::SetGamePaused(this, false); }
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
    Menu.Footnote = PlayPhase == ETNWKOpeningPhase::Mission
        ? LOCTEXT("PauseNoteMission", "Your place is kept as you play. This mission will go on from its last stopping point.")
        : LOCTEXT("PauseNote", "Your place is kept as you play.");
    if (PlayPhase == ETNWKOpeningPhase::Day) { KeepPlace(EStoryAutosaveReason::SafePoint); } // Stopping is as quiet as a day gets.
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

void ATNWKOpeningDirector::HandleButtons()
{
    const FTNWKPlayerInputFrame Now = Input(); // A copy: opening a page ends this frame's input.
    if (Now.bPausePressed) { OpenPause(); }
    else if (Now.bMapPressed) { OpenMap(); }
    else if (Now.bNotebookPressed) { OpenNotebook(); }
    if (Now.bWhistlePressed) { Whistle(); }
    if (Now.bObjectivePressed) { ShowObjectiveAgain(); }
}

bool ATNWKOpeningDirector::IsWorking(bool& bWorking) const
{
    if (!FrontEnd->GetSettings().bToggleHolds) { bWorking = Input().bPrimaryDown; }
    else if (Input().bPrimaryPressed) { bWorking = !bWorking; }
    return bWorking;
}

float ATNWKOpeningDirector::HoldTime(float Seconds) const
{
    return TNWKPlayerOptions::HoldTime(Seconds, FrontEnd->GetSettings());
}

// ---------------------------------------------------------------------------------------------------------------
// Mission flow

FTNWKCoverCard ATNWKOpeningDirector::CardFor(FName Reason) const
{
    FTNWKCoverCard Card;
    if (Reason == TEXT("MissionRestart"))
    {
        Card.Kind = ETNWKCoverCardKind::Restart;
        Card.Line = RunningMission == MissionC101 ? LOCTEXT("CoachGone", "The coach got through. Back to the pass, before it came.") : LOCTEXT("AgainLine", "Back to where it was going well.");
        if (Fight) { Card.Line = Fight->RestartLine(Card.Line); }
    }
    else if (const FStoryMission* Told = Reason == TEXT("MissionStart") ? FindStoryMission(PendingMission) : nullptr)
    {
        Card.Kind = Told->Number.IsEmpty() ? ETNWKCoverCardKind::Dated : ETNWKCoverCardKind::Chapter;
        Card.NumberLine = Told->Number;
        Card.Title = Told->Chapter.IsEmpty() ? Told->Title : Told->Chapter;
        Card.Line = Told->Chapter.IsEmpty() ? Told->When : FText::Format(LOCTEXT("ChapterFirst", "{0}. {1}"), Told->Title, Told->When);
    }
    return Card;
}

void ATNWKOpeningDirector::RequestMission(FName Mission)
{
    ClearSteps();
    StopRoaming();
    PendingMission = Mission;
    PlayPhase = ETNWKOpeningPhase::None; // Until its first stage: the day is over and the mission has not begun.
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
    case ETNWKMissionEventType::StartNeedsConfirmation:
        // C5_04: no free days from here to the end of the chapter. The notice said so before the day was left.
        Missions->ConfirmPendingStart();
        break;
    case ETNWKMissionEventType::Restarted:
        ++Restarts;
        bStageAgain = true;
        break;
    case ETNWKMissionEventType::Resumed:
        bStageAgain = true;
        StageMercy(true, true); // Everyone out of sight; the stage about to be entered shows who it needs.
        break;
    case ETNWKMissionEventType::StageReached:
        StageReached(Event.MissionId, Event.StageId);
        break;
    case ETNWKMissionEventType::MissionCompleted:
    {
        RunningMission = NAME_None;
        RunningStage = NAME_None;
        ClearSteps();
        PlayPhase = ETNWKOpeningPhase::Evening;
        KeepPlace(EStoryAutosaveReason::MissionComplete);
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
    const FStoryMissionDef* Def = Story->GetJournalState()->World().Content().FindMission(Mission);
    SetLead(Def && Def->Playable == FName(TEXT("nell")) ? FName(TEXT("nell")) : FName(TEXT("amos")));
    const FStoryMission* Told = FindStoryMission(Mission);
    if (Told && Told->Build) { (this->*Told->Build)(Stage); }
    else { Problem(FString::Printf(TEXT("nothing plays %s"), *Mission.ToString())); }

    // The place to come back to: the mission's start, then each stage its record marks as a checkpoint.
    PlayPhase = ETNWKOpeningPhase::Mission;
    const FStoryMissionDef* Record = Story->GetJournalState()->World().Content().FindMission(Mission);
    const int32 Index = Record ? Record->Stages.IndexOfByPredicate([Stage](const FStoryStage& Each) { return Each.Id == Stage; }) : INDEX_NONE;
    if (Index != INDEX_NONE && !bStageAgain && (Index == 0 || Record->Stages[Index].bCheckpoint))
    {
        const bool bChapter = Index == 0 && CardFor(TEXT("MissionStart")).Kind == ETNWKCoverCardKind::Chapter;
        KeepPlace(bChapter ? EStoryAutosaveReason::ChapterCard : Index == 0 ? EStoryAutosaveReason::MissionStart : EStoryAutosaveReason::Checkpoint);
    }
    bStageAgain = false;

    if (CoverApi->IsCovered())
    {
        const FName Work(TEXT("OpeningStageStreaming"));
        HoldForStreaming(nullptr); // Lets go of the last one first: they share a name.
        CoverAdapter->AddPendingWork(Work);
        HoldForStreaming([this, Work]() { CoverAdapter->CompleteWork(Work); });
    }
}

void ATNWKOpeningDirector::PlayInterlude(FName Completed, bool bFromSave)
{
    ClearSteps();
    StopRoaming();
    PlayPhase = ETNWKOpeningPhase::Evening;
    if (Completed != MissionP01 && Completed != MissionP02)
    {
        // Chapter One goes from one day to the next. Its last mission ends the story so far, once; a finished save goes straight on.
        if (bFromSave) { StageMercy(true, true); PlacePlayer(FVector(0, 690, 0), -90.0f); }
        const FStoryMissionDef* Def = Story->GetJournalState()->World().Content().FindMission(Completed);
        const TArray<FName> Open = OpenMissions();
        if (Open.IsEmpty() && !bFromSave) { Add(Cover(FTNWKCoverCard(), [this]() { ShowEnd(); })); }
        else if (Def && Def->FreeRoamAfter == EStoryFreeRoam::Closed && !Open.IsEmpty())
        {
            // No day between: the next one follows. The mission director starts a continuous sequence's next part itself.
            if (!Def->bContinuous || Completed == FName(TEXT("C5_05"))) { Add(Do([this, Open]() { RequestMission(Open[0]); })); }
        }
        else { AddFreeDay(Completed); }
        return;
    }
    if (bFromSave)
    {
        // Behind the title's cover, which is still up.
        StageMercy(true, true);
        SetTime(Completed == MissionP01 ? 21 : 22, 30);
        SeatSupper(false);
        SeatFireside(Completed);
        PlacePlayer(FVector(-20, 720, 0), -70.0f);
        FiresidesHeard.Add(Completed); // Heard already, or a save too old to say: it goes straight on.
    }
    else if (!FiresidesHeard.Contains(Completed))
    {
        const bool bFirst = Completed == MissionP01;
        FTNWKCoverCard Card;
        Card.Kind = ETNWKCoverCardKind::Dated;
        Card.Title = bFirst ? LOCTEXT("FireTitle", "By the Fire") : LOCTEXT("LateTitle", "The Fire Burns Low");
        Card.Line = bFirst ? LOCTEXT("FireLine", "The yard at Mercy, that night") : LOCTEXT("LateLine", "The yard at Mercy, near midnight");
        Add(Cover(Card, [this, Completed, bFirst]()
        {
            StageMercy(true, true);
            SetTime(bFirst ? 21 : 22, 30);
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
        Add(Do([this, Completed]()
        {
            FiresidesHeard.Add(Completed);
            StandPlayer(FPlaces::FireSeat + FVector(-75, -45, 0), 72.0f);
            KeepPlace(EStoryAutosaveReason::SafePoint); // The talk isn't to be sat through twice.
        }));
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
    }
}

/** P02 holds the 1891 memory: say so first, and let the player keep the day instead. */
void ATNWKOpeningDirector::ShowContentNotice(FName Mission, TFunction<void(bool, FTNWKCoverToken)> Answered)
{
    FTNWKNoticeRequest Request;
    Request.Kind = ETNWKNoticeKind::ContentAndPhotosensitivity;
    Request.MissionId = Mission;
    Request.Title = LOCTEXT("NoticeTitle", "Before you ride");
    if (const FStoryMission* Told = FindStoryMission(Mission)) { Request.Body = Told->Notice; }
    CoverApi->ShowNotice(Request, FTNWKOnNoticeAnswered::CreateWeakLambda(this, [this, Mission, Answered = MoveTemp(Answered)](ETNWKNoticeAnswer Given, FTNWKCoverToken Token)
    {
        const bool bGo = Given == ETNWKNoticeAnswer::Continue;
        if (bGo && Token.IsValid()) { NoticesGiven.Add(Mission); } // Shown and answered, not skipped by the player's setting.
        Answered(bGo, Token);
    }));
}

void ATNWKOpeningDirector::AddNotice(FName Mission, FName Completed)
{
    FTNWKOpeningStep Notice;
    Notice.bUnderCover = true;
    Notice.Begin = [this, Mission, Completed]()
    {
        ShowContentNotice(Mission, [this, Mission, Completed](bool bGo, FTNWKCoverToken Token)
        {
            if (bGo)
            {
                RequestMission(Mission);
                if (Token.IsValid()) { CoverApi->EndCoverWhenReady(Token); }
            }
            else
            {
                // The same day goes on, wherever Amos was standing.
                ClearSteps();
                AddAfterMorning(Completed);
            }
        });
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
    bScuffling = false;
    bGunAllowed = false;
    bHoldSaves = false;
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
    HandleButtons();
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
    if (Fight) { Fight->Follow(DeltaSeconds); }

    if (TableBlock && Table && Player())
    {
        // Solid where it stands. While it is being carried, or with somebody still inside its edge, it lets them be.
        const FVector Near = Table->GetActorTransform().InverseTransformPosition(PlayerLocation());
        const bool bInside = FMath::Abs(Near.X) < 86.0 + 33.0 && FMath::Abs(Near.Y) < 36.0 + 33.0;
        const bool bStands = !bCarrying && !Table->IsHidden() && !bInside;
        if (bStands != (TableBlock->GetCollisionEnabled() != ECollisionEnabled::NoCollision) && (bStands || bCarrying || Table->IsHidden()))
        {
            TableBlock->SetCollisionEnabled(bStands ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
        }
    }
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
    const bool bWant = !Hud->IsMenuOpen() && !FrontEnd->IsOpen() && (Phase == ETNWKCoverPhase::Clear || Phase == ETNWKCoverPhase::Revealing);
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

FTNWKOpeningStep ATNWKOpeningDirector::UseOn(const FText& Objective, const AActor* On, const FVector& Where, const FText& Verb, float Range, double ArrowAbove)
{
    FTNWKOpeningTarget Target;
    Target.On = On;
    Target.Location = Where;
    Target.Verb = Verb;
    Target.Range = Range;
    Target.ArrowAbove = ArrowAbove;
    return UseOneOf(Objective, { Target }, nullptr);
}

FTNWKOpeningStep ATNWKOpeningDirector::UseOneOf(const FText& Objective, TArray<FTNWKOpeningTarget> Targets, TFunction<void(int32)> OnUsed)
{
    FTNWKOpeningStep Step;
    Step.Objective = Objective;
    const TSharedRef<TArray<FTNWKOpeningTarget>> Shared = MakeShared<TArray<FTNWKOpeningTarget>>(MoveTemp(Targets));
    const TSharedRef<float> Held = MakeShared<float>(0.0f);
    const TSharedRef<bool> bWorking = MakeShared<bool>(false);
    Step.Begin = [this, Shared]()
    {
        for (int32 Index = 0; Index < Shared->Num(); ++Index)
        {
            const FTNWKOpeningTarget& Target = (*Shared)[Index];
            UTNWKFocusTargetComponent* Focus = NewObject<UTNWKFocusTargetComponent>(this);
            Focus->InteractableId = FName(TEXT("opening_target"), Index + 1);
            Focus->Range = Target.Range;
            Focus->ConeHalfAngleDeg = 180.0f;
            Focus->SetWorldLocation(Target.Place());
            Focus->RegisterComponent();
            LiveTargets.Add(Focus);
            ShowMarker(Index, Target.Place() + FVector(0, 0, Target.ArrowAbove));
        }
    };
    Step.Tick = [this, Shared, Held, bWorking, OnUsed = MoveTemp(OnUsed)](float DeltaSeconds)
    {
        for (int32 Each = 0; Each < Shared->Num() && Each < LiveTargets.Num(); ++Each)
        {
            const FTNWKOpeningTarget& Moving = (*Shared)[Each];
            if (!Moving.On.IsValid() || !LiveTargets[Each]) { continue; }
            LiveTargets[Each]->SetWorldLocation(Moving.Place());
            ShowMarker(Each, Moving.Place() + FVector(0, 0, Moving.ArrowAbove));
        }
        const UTNWKFocusTargetComponent* Focused = Player() ? Player()->GetFocus()->GetFocusedTarget() : nullptr;
        const int32 Index = LiveTargets.IndexOfByPredicate([Focused](const TObjectPtr<UTNWKFocusTargetComponent>& Each) { return Focused && Each == Focused; });

        const int32 Wanted = Shared->IsValidIndex(AutoOption) ? AutoOption : 0;
        SetGoal((*Shared)[Wanted].Place(), (*Shared)[Wanted].Range * (Shared->Num() > 1 ? 0.25f : 0.45f));
        if (Index == INDEX_NONE)
        {
            *Held = 0.0f;
            *bWorking = false;
            Hud->ClearPrompt();
            return false;
        }
        const FTNWKOpeningTarget& Target = (*Shared)[Index];
        const bool bHold = Target.HoldSeconds > 0.0f;
        const float Seconds = HoldTime(Target.HoldSeconds);
        Goal.bHoldPrimary = Index == Wanted && bHold;
        Goal.bTapPrimary = Index == Wanted && !bHold;

        bool bUsed = false;
        if (bHold)
        {
            // Let go and it starts again: a held verb, never a tapped one.
            *Held = IsWorking(*bWorking) ? *Held + DeltaSeconds : 0.0f;
            bUsed = *Held >= Seconds;
        }
        else
        {
            bUsed = Input().bPrimaryPressed;
        }
        FTNWKPlayPrompt Prompt;
        Prompt.Verb = Target.Verb;
        Prompt.bHold = bHold;
        Prompt.Progress = bHold ? *Held / Seconds : 0.0f;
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
        Sound->PlayAt(ETNWKSynthSound::Knock, Target.Place(), 0.22f);
        if (OnUsed) { OnUsed(Index); }
        return true;
    };
    return Step;
}

FTNWKOpeningStep ATNWKOpeningDirector::TurnTo(const FVector& Where)
{
    FTNWKOpeningStep Step;
    const TSharedRef<float> Spent = MakeShared<float>(0.0f);
    Step.Tick = [this, Where, Spent](float DeltaSeconds)
    {
        ATNWKPlayerCharacter* Amos = Player();
        const APlayerController* PC = Controller();
        if (!Amos || !PC || !PC->PlayerCameraManager) { return true; }
        const float Want = static_cast<float>((Where - Amos->GetActorLocation()).Rotation().Yaw);
        Amos->SetActorRotation(FMath::RInterpConstantTo(Amos->GetActorRotation(), FRotator(0, Want, 0), DeltaSeconds, 170.0f));
        const float Off = FMath::FindDeltaAngleDegrees(static_cast<float>(PC->PlayerCameraManager->GetCameraRotation().Yaw), Want);
        FTNWKPlayerInputFrame Turn;
        Turn.bInvertAlreadyApplied = true;
        Turn.LookMouseDegrees.X = FMath::Clamp(Off * 3.0f, -150.0f, 150.0f) * DeltaSeconds;
        Amos->GetGameplayCamera()->AddLookInput(Turn);
        return FMath::Abs(Off) < 5.0f || (*Spent += DeltaSeconds) > 2.5f;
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
    LatestTalk = Handle;
    return Handle;
}

bool ATNWKOpeningDirector::IsTalking(const FTNWKConversationHandle& Handle) const
{
    FTNWKConversationProgress Progress;
    return Handle.IsValid() && Conversations->GetProgress(Handle, Progress) && Progress.State != ETNWKConversationState::Inactive;
}

void ATNWKOpeningDirector::HandleLineStarted(const FTNWKLineEvent& Event)
{
    const AActor* Speaker = Event.Speaker == Lead ? nullptr : Person(Event.Speaker);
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
    if (PlayerFigure) { PlayerFigure->SetSpeaking(Event.Speaker == Lead); }
    HeardFrom = Event.Speaker;
    HeardLine = Event.LineId;
    LookFor = 0.9f;
}

void ATNWKOpeningDirector::HandleLineEnded(const FTNWKLineEvent& Event)
{
    if (ATNWKGreyboxPerson* Speaker = Person(Event.Speaker)) { Speaker->GetFigure()->SetSpeaking(false); }
    if (PlayerFigure && Event.Speaker == Lead) { PlayerFigure->SetSpeaking(false); }
}

void ATNWKOpeningDirector::Caption(const FText& Text, float Seconds)
{
    Subtitles->ShowCaption(FName(RunningStage), Text, Seconds);
}

// ---------------------------------------------------------------------------------------------------------------
// Helpers

ATNWKGreyboxPerson* ATNWKOpeningDirector::Person(FName Id) const
{
    // Seven years on, whoever has a figure of that age wears it.
    if (IsEpilogue())
    {
        if (const TObjectPtr<ATNWKGreyboxPerson>* Older = People.Find(FName(Id.ToString() + TEXT("_1910")))) { return Older->Get(); }
    }
    // In 1891 Harker is the foreman, in another coat.
    const TObjectPtr<ATNWKGreyboxPerson>* Found = Id == FName(TEXT("harker")) && RunningMission == MissionP02 && RunningStage == FName(TEXT("memory")) ? People.Find(TEXT("foreman")) : nullptr;
    if (!Found) { Found = People.Find(Id); }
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
    if (DayGlow)
    {
        DayGlow->SetVisibility(Hour >= 6 && Hour < 19);
        DayGlow->SetIntensity(Hour >= 8 && Hour < 16 ? 20000.0f : Hour >= 7 && Hour < 18 ? 12000.0f : 2500.0f);
    }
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
    if (Phase != ETNWKCoverPhase::Clear || Hud->IsMenuOpen() || FrontEnd->IsOpen())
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
    if (!bTargetIn && FMath::Abs(From.X) < 62.0 && From.Y > 800.0 && From.Y < 940.0)
    {
        return FVector(0, Far, 0);
    }
    const bool bAtDoor = FMath::Abs(From.X) < 14.0 && FMath::Abs(From.Y - FPlaces::Doorway.Y) < 160.0;
    return FVector(0, bAtDoor ? Far : Near, 0);
}

#undef LOCTEXT_NAMESPACE
