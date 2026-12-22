// The Names We Keep: unofficial fan concept. Plays P01, P02 and C1_01 from the title screen to the end card through the
// player's own input frame, once for each answer to every choice.
// Run it in the game: UnrealEditor-Cmd TheNamesWeKeep.uproject -game -ExecCmds="Automation RunTests TNWK.Game.Opening;Quit"
// With a renderer it saves Saved/Screenshots/Opening/<run>_<stage>.png for people to look at.

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && !UE_BUILD_SHIPPING

#include "AudioDevice.h"
#include "Cover/TNWKCoverSubsystem.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "ImageUtils.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Opening/TNWKOpeningAutoInput.h"
#include "Opening/TNWKOpeningDirector.h"
#include "Opening/TNWKOpeningValley.h"
#include "FreeRoam/TNWKFreeRoamDirector.h"
#include "Behaviour/TNWKHorseBehaviourComponent.h"
#include "Horse/TNWKHorse.h"
#include "Music/TNWKMusicDirector.h"
#include "Paper/TNWKPaperSubsystem.h"
#include "Weather/TNWKWeatherController.h"
#include "Wildlife/TNWKWildlifeDirector.h"
#include "Opening/TNWKOpeningSettings.h"
#include "Opening/TNWKOpeningPlaces.h"
#include "Play/TNWKPlayHudSubsystem.h"
#include "Player/TNWKGameplayCameraComponent.h"
#include "Player/TNWKPlayerCharacter.h"
#include "Player/TNWKPlayerController.h"
#include "Tests/AutomationCommon.h"
#include "Save/TNWKSaveSubsystem.h"
#include "UnrealClient.h"
#include "Widgets/SWidget.h"
#include "Widgets/SWindow.h"
#include "WorldState/StoryJournalState.h"
#include "WorldState/TNWKStorySubsystem.h"

namespace TNWKOpeningTest
{
    const TCHAR* const Map = TEXT("/Game/Maps/Proof/L_ProofMercy?game=/Script/TNWKGame.TNWKOpeningGameMode");

    ATNWKOpeningDirector* FindDirector()
    {
        UWorld* World = AutomationCommon::GetAnyGameWorld();
        if (World)
        {
            for (TActorIterator<ATNWKOpeningDirector> It(World); It; ++It) { return *It; }
        }
        return nullptr;
    }

    const TArray<FString>& ExpectedStages()
    {
        static const TArray<FString> Stages = {
            TEXT("P01.carry"), TEXT("P01.doorway"), TEXT("P01.level"), TEXT("P01.supper"), TEXT("P01.promise"),
            TEXT("P02.ride"), TEXT("P02.roadside"), TEXT("P02.mail"), TEXT("P02.notice"), TEXT("P02.memory"), TEXT("P02.hide_reply"),
            TEXT("C1_01.plan"), TEXT("C1_01.ride"), TEXT("C1_01.stop_coach"), TEXT("C1_01.allocate"), TEXT("C1_01.supper") };
        return Stages;
    }

    struct FRun
    {
        double StartedAt = 0.0;
        double GameStartedAt = 0.0;
        double FrameSeconds = 0.033;
        float Speed = 1.0f;
        FString LastSeen;
        double LastProgressAt = 0.0;
        double NextShotAt = 0.0;
        double NextBeatAt = 0.0;
        int32 Shot = 0;
    };
}

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FTNWKOpeningPlaythroughTest, "TNWK.Game.Opening",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

void FTNWKOpeningPlaythroughTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
    // First answers: switchback, wages returned. Second answers: tree, wages kept, and the first coach gets away.
    OutBeautifiedNames.Add(TEXT("WagesReturned"));
    OutTestCommands.Add(TEXT("0"));
    OutBeautifiedNames.Add(TEXT("WagesKeptAfterRestart"));
    OutTestCommands.Add(TEXT("1"));
}

bool FTNWKOpeningPlaythroughTest::RunTest(const FString& Parameters)
{
    using namespace TNWKOpeningTest;
    const int32 Option = FCString::Atoi(*Parameters);
    if (!AutomationOpenMap(Map, true))
    {
        AddError(TEXT("The opening map did not open."));
        return false;
    }
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));

    const TSharedRef<FRun> Run = MakeShared<FRun>();
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Option, Run]()
    {
        ATNWKOpeningDirector* Director = FindDirector();
        if (!TestNotNull(TEXT("The opening director"), Director)) { return; }
        ATNWKPlayerController* Controller = Cast<ATNWKPlayerController>(Director->GetWorld()->GetFirstPlayerController());
        UTNWKPlayHudSubsystem* Hud = Director->GetGameInstance()->GetSubsystem<UTNWKPlayHudSubsystem>();
        TestTrue(TEXT("The title menu is open"), Hud->IsMenuOpen());
        if (FApp::CanEverRender())
        {
            FScreenshotRequest::RequestScreenshot(FPaths::ScreenShotDir() / FString::Printf(TEXT("Opening/%d_00_title.png"), Option), true, false);
        }
        Director->SetAutoPlay(Option, Option == 1);
        UTNWKOpeningAutoInput* Input = NewObject<UTNWKOpeningAutoInput>(Controller);
        Input->Setup(Director, Controller);
        Controller->SetInputSource(Input);
        Run->StartedAt = Run->LastProgressAt = FPlatformTime::Seconds();
        Run->GameStartedAt = Director->GetWorld()->GetTimeSeconds();
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Option, Run]()
    {
        if (ATNWKOpeningDirector* Director = FindDirector())
        {
            // -OpeningFrom=P01 or P02 begins after that mission, to look at one part.
            FString After;
            if (FParse::Value(FCommandLine::Get(), TEXT("OpeningFrom="), After)) { Director->DebugStartAfter(FName(After)); }
            else { Director->StartNewGame(); }
            // Faster than life for a check run; -OpeningSpeed=1 plays it at real speed.
            float Speed = 3.0f;
            FParse::Value(FCommandLine::Get(), TEXT("OpeningSpeed="), Speed);
            Run->Speed = Speed;
        }
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Option, Run]()
    {
        ATNWKOpeningDirector* Director = FindDirector();
        if (!Director) { AddError(TEXT("The opening director went away.")); return true; }
        if (Director->IsAtEnd()) { return true; }

        const double Now = FPlatformTime::Seconds();
        // Never more than 0.07 s of game a frame: past that Amos takes metre-long strides and can't aim for a doorway.
        Run->FrameSeconds = FMath::Lerp(Run->FrameSeconds, FApp::GetDeltaTime(), 0.2);
        Director->GetWorldSettings()->SetTimeDilation(static_cast<float>(FMath::Clamp(0.07 / FMath::Max(Run->FrameSeconds, 0.001), 1.0, static_cast<double>(Run->Speed))));
        const FString Seen = Director->Describe();
        FString Where = Seen;
        Where.Split(TEXT(", player at"), &Where, nullptr);
        if (Where != Run->LastSeen)
        {
            Run->LastSeen = Where;
            Run->LastProgressAt = Now;
            Run->NextShotAt = FMath::Min(Run->NextShotAt, Now + 1.2);
            UE_LOG(LogTNWKOpening, Display, TEXT("[%.0f s] %s"), Now - Run->StartedAt, *Seen);
        }
        if (FApp::CanEverRender() && Now >= Run->NextShotAt)
        {
            Run->NextShotAt = Now + 6.0;
            FString Stage = Where.Left(Where.Find(TEXT(" ")));
            FScreenshotRequest::RequestScreenshot(FPaths::ScreenShotDir() / FString::Printf(TEXT("Opening/%d_%02d_%s.png"), Option, ++Run->Shot, *Stage), true, false);
        }
        if (Now >= Run->NextBeatAt)
        {
            Run->NextBeatAt = Now + 3.0;
            UE_LOG(LogTNWKOpening, Display, TEXT("    ... %s, going to %s"), *Seen, Director->GetGoal().MoveTo.IsSet() ? *Director->GetGoal().MoveTo->ToCompactString() : TEXT("nowhere"));
        }
        if (Now - Run->LastProgressAt > 40.0)
        {
            AddError(FString::Printf(TEXT("Stuck: %s"), *Seen));
            return true;
        }
        return false;
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Option, Run]()
    {
        ATNWKOpeningDirector* Director = FindDirector();
        if (!Director) { return; }
        AddInfo(FString::Printf(TEXT("Played in %.0f s of game time (%.0f s real)."), Director->GetWorld()->GetTimeSeconds() - Run->GameStartedAt, FPlatformTime::Seconds() - Run->StartedAt));
        for (const FString& Problem : Director->GetProblems()) { AddError(Problem); }

        // Each stage is reached in the record's order; the failed coach replays stop_coach once.
        TArray<FString> Stages;
        for (const FString& Stage : Director->GetStagesReached())
        {
            if (Stages.IsEmpty() || Stages.Last() != Stage) { Stages.Add(Stage); }
        }
        TArray<FString> Expected = ExpectedStages();
        FString After;
        if (FParse::Value(FCommandLine::Get(), TEXT("OpeningFrom="), After)) { Expected.RemoveAt(0, After == TEXT("P01") ? 5 : 11); }
        TestEqual(TEXT("Stages in order"), FString::Join(Stages, TEXT(" ")), FString::Join(Expected, TEXT(" ")));
        TestEqual(TEXT("Restarts"), Director->GetRestarts(), Option == 1 ? 1 : 0);

        const FStoryWorld& World = UTNWKStorySubsystem::Get(Director->GetWorld())->GetJournalState()->World();
        for (const TCHAR* Mission : { TEXT("P01"), TEXT("P02"), TEXT("C1_01") })
        {
            TestTrue(FString::Printf(TEXT("%s is complete"), Mission), World.Status(Mission) == EStoryMissionStatus::Complete);
        }
        TestEqual(TEXT("The wages"), World.Flag(TEXT("c1_01.wage_packets")).ToJsString(), FString(Option == 0 ? TEXT("returned") : TEXT("kept")));
        if (After != TEXT("P02")) TestEqual(TEXT("The road"), World.Flag(TEXT("p02.approach")).ToJsString(), FString(Option == 0 ? TEXT("intimidate") : TEXT("restrained_fight")));
        TestEqual(TEXT("The coach"), World.Flag(TEXT("c1_01.approach")).ToJsString(), FString(Option == 0 ? TEXT("switchback") : TEXT("roadblock")));
        if (FApp::CanEverRender())
        {
            FScreenshotRequest::RequestScreenshot(FPaths::ScreenShotDir() / FString::Printf(TEXT("Opening/%d_99_end.png"), Option), true, false);
        }
        Director->GetWorldSettings()->SetTimeDilation(1.0f);
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
    return true;
}

/** The real keyboard path, through the window: Enter on the title, W to walk, Escape to pause, Enter to go on, W again. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKOpeningKeysTest, "TNWK.Game.OpeningKeys",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

namespace TNWKOpeningTest
{
    void Key(const FKey& Which, bool bDown)
    {
        const uint32* Code = nullptr;
        const uint32* Char = nullptr;
        FInputKeyManager::Get().GetCodesFromKey(Which, Code, Char);
        // The calls the Windows message loop makes for a key press.
        if (bDown) { FSlateApplication::Get().OnKeyDown(Code ? *Code : 0, Char ? *Char : 0, false); }
        else { FSlateApplication::Get().OnKeyUp(Code ? *Code : 0, Char ? *Char : 0, false); }
    }

    void FindButtons(const TSharedRef<SWidget>& From, TArray<TSharedRef<SWidget>>& Out)
    {
        if (From->GetTypeAsString() == TEXT("STNWKPaperButton") || From->GetTypeAsString() == TEXT("STNWKChoiceRow")) { Out.Add(From); }
        FChildren* Children = From->GetAllChildren();
        for (int32 Index = 0; Index < Children->Num(); ++Index) { FindButtons(Children->GetChildAt(Index), Out); }
    }

    /** A mouse click in the middle of a button of the open menu or choice, by the route a real one takes. */
    bool Click(int32 Button)
    {
        FSlateApplication& Slate = FSlateApplication::Get();
        const TSharedPtr<SWidget> Focused = Slate.GetUserFocusedWidget(0);
        TArray<TSharedRef<SWidget>> Buttons;
        if (Focused.IsValid()) { FindButtons(Focused.ToSharedRef(), Buttons); }
        const TSharedPtr<SWindow> Window = Focused.IsValid() ? Slate.FindWidgetWindow(Focused.ToSharedRef()) : nullptr;
        if (!Buttons.IsValidIndex(Button) || !Window.IsValid()) { return false; }
        const FGeometry& Where = Buttons[Button]->GetCachedGeometry();
        const FVector2D At(Where.GetAbsolutePositionAtCoordinates(FVector2D(0.5, 0.5)));
        const TSet<FKey> Held = { EKeys::LeftMouseButton };
        Slate.ProcessMouseMoveEvent(FPointerEvent(0, At, At - FVector2D(3, 0), TSet<FKey>(), FKey(), 0.0f, FModifierKeysState()));
        Slate.ProcessMouseButtonDownEvent(Window->GetNativeWindow(), FPointerEvent(0, At, At, Held, EKeys::LeftMouseButton, 0.0f, FModifierKeysState()));
        Slate.ProcessMouseButtonUpEvent(FPointerEvent(0, At, At, TSet<FKey>(), EKeys::LeftMouseButton, 0.0f, FModifierKeysState()));
        return true;
    }

    FString MenuTitle()
    {
        const ATNWKOpeningDirector* Director = FindDirector();
        const FTNWKPlayMenu* Menu = Director ? Director->GetGameInstance()->GetSubsystem<UTNWKPlayHudSubsystem>()->GetMenu() : nullptr;
        return Menu ? Menu->Title.ToString() : FString();
    }

    FVector PawnLocation()
    {
        const ATNWKOpeningDirector* Director = FindDirector();
        const APlayerController* Controller = Director ? Director->GetWorld()->GetFirstPlayerController() : nullptr;
        return Controller && Controller->GetPawn() ? Controller->GetPawn()->GetActorLocation() : FVector::ZeroVector;
    }
}

bool FTNWKOpeningKeysTest::RunTest(const FString& Parameters)
{
    using namespace TNWKOpeningTest;
    if (!FApp::CanEverRender() || !FSlateApplication::IsInitialized())
    {
        AddInfo(TEXT("Skipped: needs a window. Run it without -nullrhi."));
        return true;
    }
    if (!AutomationOpenMap(Map, true)) { AddError(TEXT("The opening map did not open.")); return false; }

    const auto Tap = [](const FKey& Which)
    {
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Which]() { Key(Which, true); }, 0.1f));
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Which]() { Key(Which, false); }, 0.1f));
    };
    const TSharedRef<FVector> From = MakeShared<FVector>(FVector::ZeroVector);
    const auto Walk = [this, From](const TCHAR* When)
    {
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([From]() { *From = PawnLocation(); Key(EKeys::W, true); }, 0.1f));
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, From, When]()
        {
            Key(EKeys::W, false);
            const double Walked = FVector::Dist2D(*From, PawnLocation());
            TestTrue(FString::Printf(TEXT("W walks %s (%.0f cm)"), When, Walked), Walked > 60.0);
        }, 1.0f));
    };
    const auto Expect = [this](const TCHAR* What, bool bMenu, bool bPaused)
    {
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, What, bMenu, bPaused]()
        {
            const ATNWKOpeningDirector* Director = FindDirector();
            if (!TestNotNull(TEXT("The opening director"), Director)) { return; }
            TestEqual(FString::Printf(TEXT("%s: menu open"), What), Director->GetGameInstance()->GetSubsystem<UTNWKPlayHudSubsystem>()->IsMenuOpen(), bMenu);
            TestEqual(FString::Printf(TEXT("%s: paused"), What), UGameplayStatics::IsGamePaused(Director), bPaused);
        }, 0.4f));
    };

    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(4.0f));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([]()
    {
        // The save slot of an automated run, so a player's Continue is never offered here or overwritten.
        if (ATNWKOpeningDirector* Director = FindDirector()) { Director->SetAutoPlay(0, false); Director->OpenTitle(); }
    }));
    Expect(TEXT("Title"), true, false);
    const auto ClickOn = [this](int32 FromLast, const TCHAR* Opens)
    {
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, FromLast]()
        {
            const FTNWKPlayMenu* Menu = FindDirector()->GetGameInstance()->GetSubsystem<UTNWKPlayHudSubsystem>()->GetMenu();
            TestTrue(TEXT("The pointer shows over a menu"), FindDirector()->GetWorld()->GetFirstPlayerController()->ShouldShowMouseCursor());
            TestTrue(TEXT("A button to click"), Menu && Click(Menu->Buttons.Num() - 1 - FromLast));
        }, 0.3f));
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Opens]() { TestEqual(TEXT("The click opens"), MenuTitle(), FString(Opens)); }, 0.3f));
    };
    const auto Shoot = [](const TCHAR* Name)
    {
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Name]() { FScreenshotRequest::RequestScreenshot(FPaths::ScreenShotDir() / FString::Printf(TEXT("Opening/k_%s.png"), Name), true, false); }, 0.3f));
        ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.3f));
    };
    Shoot(TEXT("title"));
    ClickOn(2, TEXT("Settings"));
    Shoot(TEXT("settings"));
    ClickOn(9, TEXT("Settings")); // Mouse speed, one step up; then back down with the left arrow.
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this]() { TestEqual(TEXT("A click steps the mouse speed up"), UTNWKOpeningSettings::Get()->MouseSpeed, 6); }, 0.1f));
    Tap(EKeys::Left);
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this]() { TestEqual(TEXT("Left steps it down"), UTNWKOpeningSettings::Get()->MouseSpeed, 5); }, 0.2f));
    ClickOn(0, TEXT("The Names We Keep"));
    ClickOn(1, TEXT("Controls"));
    Shoot(TEXT("controls"));
    Tap(EKeys::Escape); // Back by key after a click: the menu still has the keyboard.
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this]() { TestEqual(TEXT("Escape goes back to the title"), MenuTitle(), FString(TEXT("The Names We Keep"))); }, 0.2f));
    const TSharedRef<bool> bNeedsDown = MakeShared<bool>(false);
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([bNeedsDown]()
    {
        // With an old automated save the first button is Continue; New game is the one below it.
        const ATNWKOpeningDirector* Director = FindDirector();
        *bNeedsDown = Director && Director->HasSave();
        if (*bNeedsDown) { Key(EKeys::Down, true); Key(EKeys::Down, false); }
    }));
    Tap(EKeys::Enter);
    Expect(TEXT("After New game"), false, false);
    const TSharedRef<double> CardFrom = MakeShared<double>(0.0);
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, CardFrom]()
    {
        // The chapter card, then play.
        const double Now = FPlatformTime::Seconds();
        if (*CardFrom == 0.0) { *CardFrom = Now; }
        const ATNWKOpeningDirector* Director = FindDirector();
        const UTNWKCoverSubsystem* Cover = Director ? Director->GetGameInstance()->GetSubsystem<UTNWKCoverSubsystem>() : nullptr;
        const bool bClear = Cover && Cover->GetPhase() == ETNWKCoverPhase::Clear;
        if (bClear || Now - *CardFrom > 25.0)
        {
            AddInfo(FString::Printf(TEXT("Cover phase %d after %.1f s"), Cover ? static_cast<int32>(Cover->GetPhase()) : -1, Now - *CardFrom));
            if (!bClear && Cover)
            {
                TArray<FString> Lines;
                Cover->GetDebugLines(Lines);
                for (const FString& Line : Lines) { AddInfo(Line); }
                AddInfo(Director->Describe());
            }
            TestTrue(TEXT("The chapter card gives way to play"), bClear);
            return true;
        }
        return false;
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this]()
    {
        const TSharedPtr<SWidget> Focused = FSlateApplication::Get().GetUserFocusedWidget(0);
        const APlayerController* Controller = FindDirector() ? FindDirector()->GetWorld()->GetFirstPlayerController() : nullptr;
        UGameViewportClient* Client = FindDirector() ? FindDirector()->GetWorld()->GetGameViewport() : nullptr;
        AddInfo(FString::Printf(TEXT("Focus is on %s; ignore input %d; controller input %d; viewport focus %d"), Focused ? *Focused->ToString() : TEXT("nothing"),
            Client ? Client->IgnoreInput() : -1, Controller ? Controller->InputEnabled() : -1, Client && Client->Viewport ? Client->Viewport->HasFocus() : -1));
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this]()
    {
        const ATNWKOpeningDirector* Director = FindDirector();
        TestTrue(TEXT("P01 has begun"), Director && Director->GetStagesReached().Contains(TEXT("P01.carry")));
    }));
    Walk(TEXT("after the title"));
    const TSharedRef<double> YawFrom = MakeShared<double>(0.0);
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([YawFrom]()
    {
        // 600 counts of raw mouse, the way the viewport hands them over.
        APlayerController* Controller = FindDirector()->GetWorld()->GetFirstPlayerController();
        *YawFrom = Controller->PlayerCameraManager->GetCameraRotation().Yaw;
        FInputKeyEventArgs Args = FInputKeyEventArgs::CreateSimulated(EKeys::MouseX, IE_Axis, 600.0f, 1);
        Args.DeltaTime = 1.0f / 30.0f;
        Controller->InputKey(Args);
    }, 0.3f));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, YawFrom]()
    {
        const double Turned = FMath::Abs(FRotator::NormalizeAxis(FindDirector()->GetWorld()->GetFirstPlayerController()->PlayerCameraManager->GetCameraRotation().Yaw - *YawFrom));
        TestTrue(FString::Printf(TEXT("600 mouse counts turn the view 30 degrees (%.1f)"), Turned), FMath::IsNearlyEqual(Turned, 30.0, 1.5));
    }, 0.6f));
    Tap(EKeys::Escape);
    Expect(TEXT("After Escape"), true, true);
    Shoot(TEXT("pause"));
    ClickOn(1, TEXT("Controls"));
    Expect(TEXT("Controls from pause"), true, true);
    ClickOn(0, TEXT("Paused"));
    Expect(TEXT("Back to pause"), true, true);
    Tap(EKeys::Enter);
    Expect(TEXT("After Go on"), false, false);
    Walk(TEXT("after pausing"));
    Tap(EKeys::Escape);
    Expect(TEXT("Escape again"), true, true);
    Tap(EKeys::Escape);
    Expect(TEXT("Escape goes back"), false, false);
    return true;
}

/** Continue from a save after P01, answer P02's content notice with Escape (not yet), then with Enter, all by keyboard. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKOpeningNightTest, "TNWK.Game.OpeningNight",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

/** The yard after dark must be readable whichever way the player looks: measured on the pixels, since that is what they see. */
bool FTNWKOpeningNightTest::RunTest(const FString& Parameters)
{
    using namespace TNWKOpeningTest;
    if (!FApp::CanEverRender())
    {
        AddInfo(TEXT("Skipped: needs a renderer."));
        return true;
    }
    if (!AutomationOpenMap(Map, true)) { AddError(TEXT("The opening map did not open.")); return false; }
    const auto Picture = [](const TCHAR* After, int32 Turn) { return FPaths::ConvertRelativePathToFull(FPaths::ScreenShotDir() / FString::Printf(TEXT("Opening/n_%s_%d.png"), After, Turn)); };
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));
    for (const TCHAR* After : { TEXT("P01"), TEXT("P02") })
    {
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, After]()
        {
            ATNWKOpeningDirector* Director = FindDirector();
            if (!TestNotNull(TEXT("The opening director"), Director)) { return; }
            Director->SetAutoPlay(0, false);
            Director->DebugStartAfter(After);
        }));
        ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(5.0f));
        for (int32 Turn = 0; Turn < 4; ++Turn)
        {
            ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([After, Turn, Picture]()
            {
                IFileManager::Get().Delete(*Picture(After, Turn), false, true, true);
                ATNWKOpeningDirector* Director = FindDirector();
                ATNWKPlayerCharacter* Amos = Director ? Cast<ATNWKPlayerCharacter>(UGameplayStatics::GetPlayerPawn(Director, 0)) : nullptr;
                if (!Amos || Turn == 0) { return; }
                FTNWKPlayerInputFrame Look;
                Look.bInvertAlreadyApplied = true;
                Look.LookMouseDegrees.X = 90.0f;
                Amos->GetGameplayCamera()->AddLookInput(Look);
            }));
            ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
            ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([After, Turn, Picture]() { FScreenshotRequest::RequestScreenshot(Picture(After, Turn), false, false); }));
            ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
            ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, After, Turn, Picture]()
            {
                FImage Shot;
                if (!FImageUtils::LoadImage(*Picture(After, Turn), Shot)) { AddError(TEXT("No picture to measure.")); return; }
                Shot.ChangeFormat(ERawImageFormat::BGRA8, EGammaSpace::sRGB);
                const TArrayView64<FColor> Pixels = Shot.AsBGRA8();
                double Sum = 0.0;
                int32 Black = 0;
                int32 Burnt = 0;
                for (const FColor& Pixel : Pixels)
                {
                    const double Level = 0.2126 * Pixel.R + 0.7152 * Pixel.G + 0.0722 * Pixel.B;
                    Sum += Level;
                    Black += Level < 10.0 ? 1 : 0;
                    Burnt += Level > 245.0 ? 1 : 0;
                }
                const double Mean = Sum / Pixels.Num();
                const double Lost = 100.0 * Black / Pixels.Num();
                AddInfo(FString::Printf(TEXT("After %s, view %d: average level %.0f of 255, %.0f%% of the picture nearly black, %.0f%% burnt out"), After, Turn, Mean, Lost, 100.0 * Burnt / Pixels.Num()));
                TestTrue(FString::Printf(TEXT("After %s, view %d: the night can be seen"), After, Turn), Mean > 22.0 && Lost < 35.0);
                TestTrue(FString::Printf(TEXT("After %s, view %d: it still looks like night"), After, Turn), Mean < 140.0 && Burnt < Pixels.Num() / 20);
            }));
            ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.4f));
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKOpeningSoundTest, "TNWK.Game.OpeningSound",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

/** Records what the game really sends to the speakers by the fire in Mercy: first the night alone, then people talking. Run it without -nosound, at normal speed. */
bool FTNWKOpeningSoundTest::RunTest(const FString& Parameters)
{
    using namespace TNWKOpeningTest;
    if (!AutomationOpenMap(Map, true)) { AddError(TEXT("The opening map did not open.")); return false; }
    if (!FApp::CanEverRenderAudio() || !GEngine->GetMainAudioDevice())
    {
        AddInfo(TEXT("Skipped: needs an audio device. Run it without -nosound."));
        return true;
    }
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this]()
    {
        FApp::SetUnfocusedVolumeMultiplier(1.0f);
        ATNWKOpeningDirector* Director = FindDirector();
        if (!TestNotNull(TEXT("The opening director"), Director)) { return; }
        Director->SetAutoPlay(0, false);
        Director->GetGameInstance()->GetSubsystem<UTNWKCoverSubsystem>()->SetContentNoticesEnabled(false);
        Director->DebugStartAfter(TEXT("P01"));
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([]()
    {
        GEngine->GetMainAudioDevice()->StartRecording(nullptr, 30.0f);
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(5.0f)); // The fire and the crickets alone.
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([]()
    {
        if (ATNWKOpeningDirector* Director = FindDirector()) { Director->DebugTalk({ TEXT("p01_rosa_0040"), TEXT("p01_amos_0190"), TEXT("p01_rosa_0050"), TEXT("p01_tom_0030"), TEXT("p01_tom_0040") }); }
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(19.0f));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this]()
    {
        float Channels = 0.0f;
        float Rate = 0.0f;
        const Audio::FAlignedFloatBuffer& Heard = GEngine->GetMainAudioDevice()->StopRecording(nullptr, Channels, Rate);
        const int32 Window = FMath::Max(1, FMath::RoundToInt32(Channels * Rate * 0.5f));
        TArray<float> Levels;
        FString Line;
        float Peak = 0.0f;
        for (int32 From = 0; From + Window <= Heard.Num(); From += Window)
        {
            double Sum = 0.0;
            for (int32 Index = From; Index < From + Window; ++Index) { Sum += FMath::Square(static_cast<double>(Heard[Index])); Peak = FMath::Max(Peak, FMath::Abs(Heard[Index])); }
            Levels.Add(static_cast<float>(FMath::Sqrt(Sum / Window)));
            Line += FString::Printf(TEXT("%.3f "), Levels.Last());
        }
        AddInfo(FString::Printf(TEXT("Heard %.0f seconds, %.0f channels, peak %.2f. Level each half second: %s"), Heard.Num() / FMath::Max(1.0f, Channels * Rate), Channels, Peak, *Line));
        if (!TestTrue(TEXT("Something was recorded"), Levels.Num() > 40)) { return; }
        Levels.Sort();
        TestTrue(TEXT("The background is never dead silent once the scene is up"), Levels[Levels.Num() / 4] > 0.0008f);
        TestTrue(TEXT("Voices stand well clear of the background"), Levels[Levels.Num() * 9 / 10] > 0.02f);
        TestTrue(TEXT("Nothing clips"), Peak < 0.99f);
    }));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKOpeningContinueTest, "TNWK.Game.OpeningContinue",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTNWKOpeningContinueTest::RunTest(const FString& Parameters)
{
    using namespace TNWKOpeningTest;
    if (!FApp::CanEverRender() || !FSlateApplication::IsInitialized())
    {
        AddInfo(TEXT("Skipped: needs a window. Run it without -nullrhi."));
        return true;
    }
    if (!AutomationOpenMap(Map, true)) { AddError(TEXT("The opening map did not open.")); return false; }

    const auto Tap = [](const FKey& Which)
    {
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Which]() { Key(Which, true); }, 0.1f));
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Which]() { Key(Which, false); }, 0.15f));
    };
    const auto WaitFor = [this](const TCHAR* What, TFunction<bool(const ATNWKOpeningDirector&, const UTNWKCoverSubsystem&)> Met)
    {
        const TSharedRef<double> Since = MakeShared<double>(0.0);
        ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, What, Met, Since]()
        {
            const double Now = FPlatformTime::Seconds();
            if (*Since == 0.0) { *Since = Now; }
            const ATNWKOpeningDirector* Director = FindDirector();
            const UTNWKCoverSubsystem* Cover = Director ? Director->GetGameInstance()->GetSubsystem<UTNWKCoverSubsystem>() : nullptr;
            if (Cover && Met(*Director, *Cover)) { return true; }
            if (Now - *Since < 20.0) { return false; }
            AddError(FString::Printf(TEXT("Never happened: %s. %s, cover phase %d"), What, Director ? *Director->Describe() : TEXT("no director"), Cover ? static_cast<int32>(Cover->GetPhase()) : -1));
            return true;
        }));
    };
    const auto InMercy = [](const ATNWKOpeningDirector& Director, const UTNWKCoverSubsystem& Cover)
    {
        return Cover.GetPhase() == ETNWKCoverPhase::Clear && Director.Describe().Contains(TEXT("Rosa's wagon"));
    };
    const auto AskToRide = [this, Tap, WaitFor]()
    {
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this]()
        {
            const ATNWKOpeningDirector* Director = FindDirector();
            const APlayerController* Controller = Director ? Director->GetWorld()->GetFirstPlayerController() : nullptr;
            APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
            if (!TestNotNull(TEXT("The player"), Pawn)) { return; }
            // A couple of steps short of the wagon, facing it.
            FVector At = FTNWKOpeningPlaces::MercyWagon + FVector(100, 0, 0) - FRotator(0, Controller->GetControlRotation().Yaw, 0).Vector() * 200.0;
            At.Z = Pawn->GetActorLocation().Z;
            Pawn->SetActorLocation(At, false, nullptr, ETeleportType::TeleportPhysics);
        }, 0.3f));
        ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
        Tap(EKeys::E);
        WaitFor(TEXT("the notice covers the screen"), [](const ATNWKOpeningDirector&, const UTNWKCoverSubsystem& Cover) { return Cover.GetPhase() == ETNWKCoverPhase::Covered; });
        ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f)); // It ignores keys at first, so nobody skips it by accident.
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this]()
        {
            const ATNWKOpeningDirector* Director = FindDirector();
            TestTrue(TEXT("P02 waits for the answer"), Director && !Director->GetStagesReached().ContainsByPredicate([](const FString& Stage) { return Stage.StartsWith(TEXT("P02")); }));
            FScreenshotRequest::RequestScreenshot(FPaths::ScreenShotDir() / TEXT("Opening/k_notice.png"), true, false);
        }));
        ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
    };

    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this]()
    {
        ATNWKOpeningDirector* Director = FindDirector();
        if (!TestNotNull(TEXT("The opening director"), Director)) { return; }
        Director->SetAutoPlay(0, false); // An automated run's slot, never the player's.
        Director->GetGameInstance()->GetSubsystem<UTNWKCoverSubsystem>()->SetContentNoticesEnabled(true);
        FString Error;
        const bool bSaved = UTNWKStorySubsystem::Get(Director->GetWorld())->DebugSetBeat(TEXT("P01"), EStoryBeatPhase::After, Error)
            && UTNWKSaveSubsystem::Get(Director)->SaveToSlot(Director->SaveSlot(), Error);
        TestTrue(FString::Printf(TEXT("Saved after P01 %s"), *Error), bSaved);
        Director->OpenTitle();
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
    Tap(EKeys::Enter); // Continue comes first when there is a save.
    WaitFor(TEXT("Continue puts the player in Mercy after P01, that night"), [](const ATNWKOpeningDirector& Director, const UTNWKCoverSubsystem& Cover)
    {
        return Cover.GetPhase() == ETNWKCoverPhase::Clear && Director.Describe().Contains(TEXT("Turn in"));
    });
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this]()
    {
        APawn* Pawn = UGameplayStatics::GetPlayerPawn(FindDirector(), 0);
        if (!TestNotNull(TEXT("The player"), Pawn)) { return; }
        FVector At = FTNWKOpeningPlaces::Bedroll - FRotator(0, Pawn->GetControlRotation().Yaw, 0).Vector() * 90.0;
        At.Z = Pawn->GetActorLocation().Z;
        Pawn->SetActorLocation(At, false, nullptr, ETeleportType::TeleportPhysics);
    }, 0.3f));
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
    Tap(EKeys::E);
    WaitFor(TEXT("Sleep brings the free day"), InMercy);
    AskToRide();
    Tap(EKeys::Escape);
    WaitFor(TEXT("Not yet gives the same day back"), [InMercy](const ATNWKOpeningDirector& Director, const UTNWKCoverSubsystem& Cover) { return InMercy(Director, Cover) && Director.IsRoaming(); });
    AskToRide();
    Tap(EKeys::Enter);
    WaitFor(TEXT("P02 begins"), [](const ATNWKOpeningDirector& Director, const UTNWKCoverSubsystem& Cover)
    {
        return Cover.GetPhase() == ETNWKCoverPhase::Clear && Director.GetStagesReached().ContainsByPredicate([](const FString& Stage) { return Stage.StartsWith(TEXT("P02")); });
    });
    // The notice took the keyboard: the game has it back.
    Tap(EKeys::Escape);
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this]()
    {
        const ATNWKOpeningDirector* Director = FindDirector();
        TestTrue(TEXT("Escape pauses after the notice"), Director && UGameplayStatics::IsGamePaused(Director));
    }, 0.4f));
    Tap(EKeys::Escape);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKOpeningLivingTest, "TNWK.Game.OpeningLiving",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

/** The valley is alive on a free day: animals about, a horse that comes when called, a map and a notebook to open. By the real keys. */
bool FTNWKOpeningLivingTest::RunTest(const FString& Parameters)
{
    using namespace TNWKOpeningTest;
    if (!FApp::CanEverRender() || !FSlateApplication::IsInitialized()) { AddInfo(TEXT("Skipped: needs a window. Run it without -nullrhi.")); return true; }
    if (!AutomationOpenMap(Map, true)) { AddError(TEXT("The opening map did not open.")); return false; }
    const auto Tap = [](const FKey& Which)
    {
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Which]() { Key(Which, true); Key(Which, false); }, 0.1f));
    };
    const auto Shoot = [](const TCHAR* Name)
    {
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Name]() { FScreenshotRequest::RequestScreenshot(FPaths::ScreenShotDir() / FString::Printf(TEXT("Opening/l_%s.png"), Name), true, false); }));
        ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
    };
    const auto Reading = [this](bool bOpen, const TCHAR* What)
    {
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, bOpen, What]()
        {
            const ATNWKOpeningDirector* Director = FindDirector();
            if (!TestNotNull(TEXT("The opening director"), Director)) { return; }
            TestEqual(What, Director->GetGameInstance()->GetSubsystem<UTNWKPaperSubsystem>()->IsOpen(), bOpen);
            TestEqual(FString::Printf(TEXT("%s: play waits only while it is open"), What), UGameplayStatics::IsGamePaused(Director), bOpen);
        }, 0.7f));
    };
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([]()
    {
        if (ATNWKOpeningDirector* Director = FindDirector()) { Director->DebugFreeDay(TEXT("P02")); }
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(7.0f));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([]() { FindDirector()->DebugPlace(FVector2D(-6500, 17000), 100.0f); }));
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(8.0f));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this]()
    {
        ATNWKOpeningDirector* Director = FindDirector();
        const FTNWKWildlifeSimulation& Animals = UTNWKWildlifeDirector::Get(Director)->GetSimulation();
        const FVector Here = UGameplayStatics::GetPlayerPawn(Director, 0)->GetActorLocation();
        double Nearest = 1.0e9;
        double WorstGround = 0.0;
        TMap<FName, int32> Kinds;
        for (const FTNWKWildlifeAgent& Each : Animals.GetAgents())
        {
            Nearest = FMath::Min(Nearest, FVector::Dist2D(Each.Position, Here));
            if (Each.State == ETNWKWildlifeState::Feeding) { WorstGround = FMath::Max(WorstGround, FMath::Abs(Each.Position.Z - FTNWKValleyShape::Get().HeightAt(Each.Position.X, Each.Position.Y))); }
            Kinds.FindOrAdd(Animals.GetSpecies()[Each.Species].SpeciesId)++;
        }
        FString List;
        for (const TPair<FName, int32>& Each : Kinds) { List += FString::Printf(TEXT("%s %d, "), *Each.Key.ToString(), Each.Value); }
        AddInfo(FString::Printf(TEXT("Animals: %snearest %.0f m; feeding animals at most %.0f cm off the ground"), *List, Nearest / 100.0, WorstGround));
        TestTrue(TEXT("There are animals about"), Animals.GetAgents().Num() > 0);
        AddInfo(FString::Printf(TEXT("Weather %d, music sounding: %d"), static_cast<int32>(UTNWKWeatherController::Get(Director->GetWorld())->GetNow().State), UTNWKMusicDirector::Get(Director)->IsSounding() ? 1 : 0));
        // Leave the horse forty metres off, then call it.
        ATNWKHorse* Horse = Director->GetHorse();
        Horse->GetBehaviour()->Stay();
        Horse->SetActorLocation(FTNWKValleyShape::Get().On(Here.X - 2800.0, Here.Y + 2800.0, 99.0), false, nullptr, ETeleportType::TeleportPhysics);
    }));
    Shoot(TEXT("valley"));
    Tap(EKeys::H);
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(12.0f));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this]()
    {
        const ATNWKOpeningDirector* Director = FindDirector();
        const double Off = FVector::Dist2D(Director->GetHorse()->GetActorLocation(), UGameplayStatics::GetPlayerPawn(Director, 0)->GetActorLocation());
        TestTrue(FString::Printf(TEXT("The horse comes to a whistle (%.1f m away)"), Off / 100.0), Off < 700.0);
    }));
    Shoot(TEXT("whistle"));
    Tap(EKeys::M);
    Reading(true, TEXT("M opens the map"));
    Shoot(TEXT("map"));
    Tap(EKeys::J);
    Reading(true, TEXT("J turns to the notebook"));
    Shoot(TEXT("notebook"));
    Tap(EKeys::J);
    Reading(false, TEXT("J puts it away"));
    Tap(EKeys::M);
    Reading(true, TEXT("The map again"));
    Tap(EKeys::Escape);
    Reading(false, TEXT("Escape puts it away"));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this]()
    {
        const ATNWKOpeningDirector* Director = FindDirector();
        TestFalse(TEXT("Escape did not open the pause menu as well"), Director->GetGameInstance()->GetSubsystem<UTNWKPlayHudSubsystem>()->IsMenuOpen());
        for (const FString& Problem : Director->GetProblems()) { AddError(Problem); }
    }, 0.3f));
    return true;
}

#endif

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKOpeningValleyTest, "TNWK.Game.OpeningValley",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

/** A free day: the ground holds at every named place, a horse can be ridden there, and there is something to do. */
bool FTNWKOpeningValleyTest::RunTest(const FString& Parameters)
{
    using namespace TNWKOpeningTest;
    if (!AutomationOpenMap(Map, true)) { AddError(TEXT("The opening map did not open.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this]()
    {
        if (ATNWKOpeningDirector* Director = FindDirector()) { Director->SetAutoPlay(0, false); Director->DebugFreeDay(TEXT("P02")); }
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(7.0f));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this]()
    {
        const ATNWKOpeningDirector* Director = FindDirector();
        if (!TestNotNull(TEXT("The opening director"), Director)) { return; }
        TestTrue(TEXT("The day belongs to the player"), Director->IsRoaming());
        TestTrue(TEXT("Things to do"), UTNWKFreeRoamDirector::Get(Director)->NumActivities() >= 20);
        for (const FString& Problem : Director->GetProblems()) { AddError(Problem); }
    }));

    struct FView { const TCHAR* Name; FVector2D At; float Yaw; };
    static const FView Views[] = {
        { TEXT("yard"), FVector2D(0, 690), -90.0f }, { TEXT("yard_north"), FVector2D(-2600, -300), 20.0f }, { TEXT("road_north"), FVector2D(9000, -3200), 0.0f },
        { TEXT("pool"), FVector2D(44100, -3600), -90.0f }, { TEXT("claim"), FVector2D(28800, 32300), 50.0f }, { TEXT("bridge"), FVector2D(-9500, -4900), 222.0f },
        { TEXT("archive"), FVector2D(-20500, 69500), 115.0f }, { TEXT("ruins"), FVector2D(-61500, 67600), 155.0f }, { TEXT("pass"), FVector2D(72600, -25600), 155.0f }, { TEXT("valley"), FVector2D(-6500, 17000), 100.0f } };
    int32 Index = 0;
    for (const FView& View : Views)
    {
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([View]() { FindDirector()->DebugPlace(View.At, View.Yaw); }));
        ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.6f));
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, View, Index]()
        {
            const double Ground = FTNWKValleyShape::Get().HeightAt(View.At);
            const double Feet = PawnLocation().Z - 90.0;
            TestTrue(FString::Printf(TEXT("%s: stands on the ground (%.0f cm off)"), View.Name, Feet - Ground), FMath::Abs(Feet - Ground) < 60.0);
            if (FApp::CanEverRender()) { FScreenshotRequest::RequestScreenshot(FPaths::ScreenShotDir() / FString::Printf(TEXT("Opening/v_%02d_%s.png"), Index, View.Name), true, false); }
        }));
        ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
        ++Index;
    }
    return true;
}
