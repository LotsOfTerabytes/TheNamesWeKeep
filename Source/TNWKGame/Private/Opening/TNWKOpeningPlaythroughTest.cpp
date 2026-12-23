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
#include "GameFramework/WorldSettings.h"
#include "Opening/TNWKGreybox.h"
#include "Opening/TNWKSolid.h"
#include "FreeRoam/TNWKFreeRoamDirector.h"
#include "Behaviour/TNWKHorseBehaviourComponent.h"
#include "Horse/TNWKHorse.h"
#include "Music/TNWKMusicDirector.h"
#include "Paper/TNWKPaperSubsystem.h"
#include "Weather/TNWKWeatherController.h"
#include "Wildlife/TNWKWildlifeDirector.h"
#include "FrontEnd/TNWKFrontEndSubsystem.h"
#include "Opening/TNWKOpeningPlaces.h"
#include "Play/TNWKPlayHudSubsystem.h"
#include "Player/TNWKGameplayCameraComponent.h"
#include "Player/TNWKPlayerCharacter.h"
#include "Player/TNWKPlayerController.h"
#include "SceneUtils.h"
#include "Tests/AutomationCommon.h"
#include "Save/TNWKSaveSubsystem.h"
#include "Subtitles/TNWKSubtitleSubsystem.h"
#include "UnrealClient.h"
#include "Prompts/TNWKPromptSubsystem.h"
#include "TNWKInputActionRegistry.h"
#include "TNWKInputSubsystem.h"
#include "Wiring/TNWKInputBindingList.h"
#include "Misc/ConfigCacheIni.h"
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

    UTNWKFrontEndSubsystem* Screens()
    {
        const ATNWKOpeningDirector* Director = FindDirector();
        return Director ? Director->GetGameInstance()->GetSubsystem<UTNWKFrontEndSubsystem>() : nullptr;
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
        TOptional<FTNWKPlayerSettings> Kept;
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
        if (FParse::Param(FCommandLine::Get(), TEXT("OnePressHolds")))
        {
            // The whole story with holds as one press, at a quicker hold time. For this run only.
            Run->Kept = Screens()->GetSettings();
            FTNWKPlayerSettings Settings = Run->Kept.GetValue();
            Settings.bToggleHolds = true;
            Settings.HoldSeconds = 0.5f;
            Settings.bContentNotices = false;
            Screens()->SetSettings(Settings, false);
        }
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
        if (FString Until; FParse::Value(FCommandLine::Get(), TEXT("OpeningUntil="), Until) && Director->HasDone(FName(Until))) { return true; } // -OpeningUntil=C2_05 stops after that mission.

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
        if (Run->Kept.IsSet()) { Screens()->SetSettings(Run->Kept.GetValue()); }
        AddInfo(FString::Printf(TEXT("Played in %.0f s of game time (%.0f s real)."), Director->GetWorld()->GetTimeSeconds() - Run->GameStartedAt, FPlatformTime::Seconds() - Run->StartedAt));
        for (const FString& Problem : Director->GetProblems()) { AddError(Problem); }

        // Each stage is reached in the record's order; the failed coach replays stop_coach once.
        TArray<FString> Stages;
        for (const FString& Stage : Director->GetStagesReached())
        {
            if (Stages.IsEmpty() || Stages.Last() != Stage) { Stages.Add(Stage); }
        }
        // Every mission is reached, its stages in its record's order, and nothing before what it waits for (the records say what).
        const FStoryWorld& Lived = UTNWKStorySubsystem::Get(Director->GetWorld())->GetJournalState()->World();
        FString After, Until;
        FParse::Value(FCommandLine::Get(), TEXT("OpeningFrom="), After);
        FParse::Value(FCommandLine::Get(), TEXT("OpeningUntil="), Until);
        for (const FName Mission : ATNWKOpeningDirector::GetPlayableMissions())
        {
            if (ATNWKOpeningDirector::IsMissionDraft(Mission)) { continue; }
            const FStoryMissionDef* Record = Lived.Content().FindMission(Mission);
            FString Want, Got;
            for (const FStoryStage& Stage : Record->Stages) { Want += Stage.Id.ToString().ToLower() + TEXT(" "); }
            for (const FString& Stage : Stages)
            {
                FString Of, Is;
                if (Stage.Split(TEXT("."), &Of, &Is) && Of == Mission.ToString()) { Got += Is.ToLower() + TEXT(" "); }
            }
            if (Until.IsEmpty() && After.IsEmpty()) { TestFalse(FString::Printf(TEXT("%s was played"), *Mission.ToString()), Got.IsEmpty()); }
            if (!Got.IsEmpty() && Mission.ToString() != Until) { TestEqual(FString::Printf(TEXT("%s, stage by stage"), *Mission.ToString()), Got, Want); }
        }
        TestEqual(TEXT("Restarts"), Director->GetRestarts(), Option == 1 && (After.IsEmpty() || After.StartsWith(TEXT("P"))) ? 1 : 0);

        const FStoryWorld& World = UTNWKStorySubsystem::Get(Director->GetWorld())->GetJournalState()->World();
        if (After.IsEmpty() && Until.IsEmpty()) TestEqual(TEXT("The farewell"), World.Flag(TEXT("c1_02.farewell")).ToJsString(), FString(Option == 0 ? TEXT("honoured") : TEXT("pressured")));
        if (After.IsEmpty() && Until.IsEmpty()) TestEqual(TEXT("What Dane heard"), World.Flag(TEXT("c1_03.dane_answer")).ToJsString(), FString(Option == 0 ? TEXT("limited_truth") : TEXT("lie")));
        if (After.IsEmpty() && Until.IsEmpty()) TestEqual(TEXT("The day promised to Nell"), World.Flag(TEXT("c1_04.press_promise")).ToJsString(), FString(Option == 0 ? TEXT("late") : TEXT("kept")));
        for (const FName Mission : ATNWKOpeningDirector::GetPlayableMissions())
        {
            if (ATNWKOpeningDirector::IsMissionDraft(Mission)) { continue; }
            if (Until.IsEmpty()) { TestTrue(FString::Printf(TEXT("%s is complete"), *Mission.ToString()), World.Status(Mission) == EStoryMissionStatus::Complete); }
        }
        if (After.IsEmpty() && Until.IsEmpty()) TestEqual(TEXT("The wages"), World.Flag(TEXT("c1_01.wage_packets")).ToJsString(), FString(Option == 0 ? TEXT("returned") : TEXT("kept")));
        if (After.IsEmpty() && Until.IsEmpty()) TestEqual(TEXT("The road"), World.Flag(TEXT("p02.approach")).ToJsString(), FString(Option == 0 ? TEXT("intimidate") : TEXT("restrained_fight")));
        if (After.IsEmpty() && Until.IsEmpty()) TestEqual(TEXT("The coach"), World.Flag(TEXT("c1_01.approach")).ToJsString(), FString(Option == 0 ? TEXT("switchback") : TEXT("roadblock")));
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
    void Key(const FKey& Which, bool bDown, bool bRepeat = false)
    {
        const uint32* Code = nullptr;
        const uint32* Char = nullptr;
        FInputKeyManager::Get().GetCodesFromKey(Which, Code, Char);
        // The calls the Windows message loop makes for a key press.
        if (bDown) { FSlateApplication::Get().OnKeyDown(Code ? *Code : 0, Char ? *Char : 0, bRepeat); }
        else { FSlateApplication::Get().OnKeyUp(Code ? *Code : 0, Char ? *Char : 0, false); }
    }

    void FindOfType(const TSharedRef<SWidget>& From, TConstArrayView<const TCHAR*> Types, TArray<TSharedRef<SWidget>>& Out)
    {
        for (const TCHAR* Type : Types)
        {
            if (From->GetTypeAsString() == Type) { Out.Add(From); }
        }
        FChildren* Children = From->GetAllChildren();
        for (int32 Index = 0; Index < Children->Num(); ++Index) { FindOfType(Children->GetChildAt(Index), Types, Out); }
    }

    void FindButtons(const TSharedRef<SWidget>& From, TArray<TSharedRef<SWidget>>& Out)
    {
        FindOfType(From, { TEXT("STNWKPaperButton"), TEXT("STNWKChoiceRow") }, Out);
    }

    /** A mouse click on a widget, by the route a real one takes. */
    bool ClickAt(const TSharedRef<SWidget>& Widget, const FVector2D& Share)
    {
        FSlateApplication& Slate = FSlateApplication::Get();
        const TSharedPtr<SWindow> Window = Slate.FindWidgetWindow(Widget);
        if (!Window.IsValid()) { return false; }
        const FVector2D At(Widget->GetCachedGeometry().GetAbsolutePositionAtCoordinates(Share));
        const TSet<FKey> Held = { EKeys::LeftMouseButton };
        Slate.ProcessMouseMoveEvent(FPointerEvent(0, At, At - FVector2D(3, 0), TSet<FKey>(), FKey(), 0.0f, FModifierKeysState()));
        Slate.ProcessMouseButtonDownEvent(Window->GetNativeWindow(), FPointerEvent(0, At, At, Held, EKeys::LeftMouseButton, 0.0f, FModifierKeysState()));
        Slate.ProcessMouseButtonUpEvent(FPointerEvent(0, At, At, TSet<FKey>(), EKeys::LeftMouseButton, 0.0f, FModifierKeysState()));
        return true;
    }

    /** The widgets of a type on the screen that has the keyboard. */
    TArray<TSharedRef<SWidget>> OnScreen(const TCHAR* Type)
    {
        TArray<TSharedRef<SWidget>> Out;
        const TSharedPtr<SWidget> Focused = FSlateApplication::Get().GetUserFocusedWidget(0);
        if (Focused.IsValid()) { FindOfType(Focused.ToSharedRef(), { Type }, Out); }
        return Out;
    }

    /** A mouse click in the middle of a button of the open menu or choice, by the route a real one takes. */
    bool Click(int32 Button)
    {
        const TSharedPtr<SWidget> Focused = FSlateApplication::Get().GetUserFocusedWidget(0);
        TArray<TSharedRef<SWidget>> Buttons;
        if (Focused.IsValid()) { FindButtons(Focused.ToSharedRef(), Buttons); }
        return Buttons.IsValidIndex(Button) && ClickAt(Buttons[Button], FVector2D(0.5, 0.5));
    }

    UTNWKInputSubsystem* InputLayer()
    {
        const ATNWKOpeningDirector* Director = FindDirector();
        return Director ? UTNWKInputSubsystem::Get(Director->GetWorld()->GetFirstPlayerController()) : nullptr;
    }

    /** The player's own settings and keys, put back when a test that changes them ends. */
    struct FKept
    {
        TOptional<FTNWKPlayerSettings> Settings;
        FTNWKInputBindingSet Bindings;

        void Keep()
        {
            Settings = Screens()->GetSettings();
            Bindings = InputLayer()->GetBindings();
        }
        void PutBack() const
        {
            if (!Settings.IsSet() || !Screens() || !InputLayer()) { return; }
            Screens()->SetSettings(Settings.GetValue());
            InputLayer()->SetBindings(Bindings);
            InputLayer()->SaveUserSettings();
        }
    };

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
    const TSharedRef<FKept> Kept = MakeShared<FKept>();
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Kept]()
    {
        Kept->Keep();
        FTNWKPlayerSettings Plain = Screens()->GetSettings();
        Plain.MouseX = Plain.MouseY = 1.0f;
        Screens()->SetSettings(Plain, false);
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this]()
    {
        const FTNWKPlayMenu* Menu = FindDirector()->GetGameInstance()->GetSubsystem<UTNWKPlayHudSubsystem>()->GetMenu();
        TestTrue(TEXT("A Settings button to click"), Menu && Click(Menu->Buttons.Num() - 3));
    }, 0.3f));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this]() { TestTrue(TEXT("The click opens Settings"), Screens()->IsOpen()); }, 0.3f));
    Shoot(TEXT("settings"));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this]()
    {
        // Mouse speed is the first row: further along its line, then a step back with the left arrow.
        const TArray<TSharedRef<SWidget>> Controls = OnScreen(TEXT("STNWKSettingControl"));
        TestTrue(TEXT("The mouse speed to click"), Controls.Num() > 0 && ClickAt(Controls[0], FVector2D(0.4, 0.5)));
    }, 0.3f));
    const TSharedRef<float> Speed = MakeShared<float>(1.0f);
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Speed]()
    {
        *Speed = Screens()->GetSettings().MouseX;
        TestTrue(FString::Printf(TEXT("A click turns the mouse speed up (%.2f)"), *Speed), *Speed > 1.5f);
        TestEqual(TEXT("And the mouse has it at once"), InputLayer()->GetTuning().MouseDegreesPerCountX, 0.05f * *Speed, 0.0001f);
    }, 0.1f));
    Tap(EKeys::Left);
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Speed, Kept]()
    {
        TestEqual(TEXT("Left steps it down"), Screens()->GetSettings().MouseX, *Speed - 0.05f, 0.001f);
        FTNWKPlayerSettings Plain = Kept->Settings.GetValue();
        Plain.MouseX = Plain.MouseY = 1.0f;
        Plain.bInvertMouseX = Plain.bInvertMouseY = false;
        Screens()->SetSettings(Plain, false); // The turn measured below is the one at 100%.
        const TArray<TSharedRef<SWidget>> Tabs = OnScreen(TEXT("STNWKPaperTab"));
        TestTrue(TEXT("Done, by the mouse alone"), Tabs.Num() > 0 && ClickAt(Tabs.Last(2), FVector2D(0.5, 0.5))); // Swap and Leave it come after it, unseen.
    }, 0.2f));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this]()
    {
        TestFalse(TEXT("Done closes Settings"), Screens()->IsOpen());
        TestEqual(TEXT("Back at the title"), MenuTitle(), FString(TEXT("The Names We Keep")));
    }, 0.3f));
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
    const TSharedRef<double> PitchFrom = MakeShared<double>(0.0);
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, YawFrom, PitchFrom]()
    {
        APlayerController* Controller = FindDirector()->GetWorld()->GetFirstPlayerController();
        const double Turned = FMath::Abs(FRotator::NormalizeAxis(Controller->PlayerCameraManager->GetCameraRotation().Yaw - *YawFrom));
        TestTrue(FString::Printf(TEXT("600 mouse counts turn the view 30 degrees (%.1f)"), Turned), FMath::IsNearlyEqual(Turned, 30.0, 1.5));
        *PitchFrom = Controller->PlayerCameraManager->GetCameraRotation().Pitch;
        FInputKeyEventArgs Args = FInputKeyEventArgs::CreateSimulated(EKeys::MouseY, IE_Axis, -200.0f, 1);
        Args.DeltaTime = 1.0f / 30.0f;
        Controller->InputKey(Args);
    }, 0.6f));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, PitchFrom]()
    {
        const double Tipped = FMath::Abs(FRotator::NormalizeAxis(FindDirector()->GetWorld()->GetFirstPlayerController()->PlayerCameraManager->GetCameraRotation().Pitch - *PitchFrom));
        TestTrue(FString::Printf(TEXT("200 counts down tip it 8 degrees (%.1f)"), Tipped), FMath::IsNearlyEqual(Tipped, 8.0, 0.8));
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
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Kept]() { Kept->PutBack(); }));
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKOpeningRebindTest, "TNWK.Game.OpeningRebind",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

/**
 * The player's own keys, start to finish and by real key events: change them from the pause menu, use them at once, find them
 * again after the level reloads, and get back out whatever they are. For a real restart run it twice: with -Rebind=leave it
 * stops with the new keys saved, and with -Rebind=check the next run begins by using them, then puts everything back.
 */
bool FTNWKOpeningRebindTest::RunTest(const FString& Parameters)
{
    using namespace TNWKOpeningTest;
    using EAction = ETNWKInputAction;
    if (!FApp::CanEverRender() || !FSlateApplication::IsInitialized()) { AddInfo(TEXT("Skipped: needs a window. Run it without -nullrhi.")); return true; }
    if (!AutomationOpenMap(Map, true)) { AddError(TEXT("The opening map did not open.")); return false; }
    FString Phase;
    FParse::Value(FCommandLine::Get(), TEXT("Rebind="), Phase);
    const bool bCheckOnly = Phase == TEXT("check");

    const auto Then = [](TFunction<void()> Work, float Wait = 0.15f) { ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Work = MoveTemp(Work)]() { Work(); }, Wait)); };
    const auto Tap = [Then](const FKey& Which)
    {
        Then([Which]() { Key(Which, true); }, 0.1f);
        Then([Which]() { Key(Which, false); }, 0.1f);
    };
    const auto Press = [Then](const FKey& Button)
    {
        const auto Send = [Button = Button.GetFName()](bool bDown)
        {
            const FPlatformUserId User = FPlatformUserId::CreateFromInternalId(0);
            const FInputDeviceId Device = FInputDeviceId::CreateFromInternalId(0);
            if (bDown) { FSlateApplication::Get().OnControllerButtonPressed(Button, User, Device, false); }
            else { FSlateApplication::Get().OnControllerButtonReleased(Button, User, Device, false); }
        };
        Then([Send]() { Send(true); }, 0.1f);
        Then([Send]() { Send(false); }, 0.1f);
    };
    const auto Shoot = [Then](const TCHAR* Name)
    {
        Then([Name]()
        {
            const FIntPoint Size = GEngine->GameViewport->Viewport->GetSizeXY();
            FScreenshotRequest::RequestScreenshot(FPaths::ScreenShotDir() / FString::Printf(TEXT("Opening/r_%d_%s.png"), Size.Y, Name), true, false);
        }, 0.4f);
        ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.4f));
    };
    const auto Bound = [this, Then](EAction Action, bool bPad, const FKey& Want, const TCHAR* What)
    {
        Then([this, Action, bPad, Want, What]()
        {
            const FKey Now = InputLayer()->GetBindings().GetFirstKey(FTNWKInputActionRegistry::FindRow(ETNWKInputContext::Shared, Action) != INDEX_NONE ? ETNWKInputContext::Shared : ETNWKInputContext::OnFoot,
                Action, bPad ? ETNWKInputFamily::Gamepad : ETNWKInputFamily::KeyboardMouse);
            TestEqual(What, Now.ToString(), Want.ToString());
        });
    };
    const auto MapOpen = [this, Then](bool bOpen, const TCHAR* What)
    {
        Then([this, bOpen, What]() { TestEqual(What, FindDirector()->GetGameInstance()->GetSubsystem<UTNWKPaperSubsystem>()->IsOpen(), bOpen); }, 0.5f);
    };
    const auto Paused = [this, Then](bool bPaused, const TCHAR* What)
    {
        Then([this, bPaused, What]()
        {
            TestEqual(What, MenuTitle(), FString(bPaused ? TEXT("Paused") : TEXT("")));
            TestEqual(FString(What) + TEXT(": play waits"), UGameplayStatics::IsGamePaused(FindDirector()), bPaused);
        }, 0.4f);
    };
    const auto Settings = [this, Then](bool bOpen, const TCHAR* What) { Then([this, bOpen, What]() { TestEqual(What, Screens()->IsOpen(), bOpen); }, 0.3f); };
    const TSharedRef<FVector> From = MakeShared<FVector>(FVector::ZeroVector);
    const auto Walk = [this, Then, From](const FKey& Which, bool bShould, const TCHAR* What)
    {
        Then([From, Which]() { *From = PawnLocation(); Key(Which, true); });
        Then([this, From, Which, bShould, What]()
        {
            Key(Which, false);
            const double Walked = FVector::Dist2D(*From, PawnLocation());
            TestTrue(FString::Printf(TEXT("%s (%.0f cm)"), What, Walked), bShould ? Walked > 60.0 : Walked < 5.0);
        }, 0.8f);
        ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.4f));
    };
    const auto Begin = [Then]()
    {
        ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));
        Then([]() { if (ATNWKOpeningDirector* Director = FindDirector()) { Director->SetAutoPlay(0, false); Director->DebugFreeDay(TEXT("P02")); } });
        ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(7.0f));
    };
    /** From play to a row of the page of keys, by the keyboard. The page opens on the first row. */
    const auto ToKeys = [Then, Tap, Settings](EAction Row, const FKey& PauseKey)
    {
        Tap(PauseKey);
        Tap(EKeys::Down);
        Tap(EKeys::Enter);
        Settings(true, TEXT("Settings opens from the pause menu"));
        Tap(EKeys::E); // The next tab: keys and buttons.
        for (int32 Index = 0; Index < FTNWKInputBindingList::Listed().Find(Row); ++Index) { Then([]() { Key(EKeys::Down, true); Key(EKeys::Down, false); }, 0.03f); }
    };
    const auto Out = [Tap]() { Tap(EKeys::Escape); Tap(EKeys::Escape); };

    const TSharedRef<FKept> Kept = MakeShared<FKept>();
    Begin();
    if (!bCheckOnly)
    {
        Then([Kept]()
        {
            Kept->Keep();
            InputLayer()->SetBindings(FTNWKInputBindingSet());
        });
        Walk(EKeys::W, true, TEXT("W walks to begin with"));

        ToKeys(EAction::Map, EKeys::Escape);
        Shoot(TEXT("keys"));
        Tap(EKeys::Enter);
        Shoot(TEXT("keys_listening"));
        Tap(EKeys::Escape);
        Settings(true, TEXT("Escape leaves the key alone, not the screen"));
        Bound(EAction::Map, false, EKeys::M, TEXT("The map keeps M"));
        Tap(EKeys::Enter);
        Tap(EKeys::N);
        Bound(EAction::Map, false, EKeys::N, TEXT("The map is on N"));
        Out();
        Paused(false, TEXT("Two Escapes back to play"));

        ToKeys(EAction::Primary, EKeys::Escape);
        Tap(EKeys::Enter);
        Tap(EKeys::F);
        Shoot(TEXT("keys_taken"));
        Bound(EAction::Primary, false, EKeys::E, TEXT("A taken key asks first"));
        Tap(EKeys::Escape);
        Bound(EAction::Mount, false, EKeys::F, TEXT("Leave it: Mount keeps F"));
        Settings(true, TEXT("Leaving it keeps the screen"));
        Tap(EKeys::Enter);
        Tap(EKeys::F);
        Tap(EKeys::Enter);
        Bound(EAction::Primary, false, EKeys::F, TEXT("Swapped: Use is F"));
        Bound(EAction::Mount, false, EKeys::E, TEXT("Swapped: Mount is E"));
        Tap(EKeys::Enter);
        Tap(EKeys::Y);
        Bound(EAction::Primary, false, EKeys::Y, TEXT("Use is Y"));
        Out();

        ToKeys(EAction::MoveForward, EKeys::Escape);
        Tap(EKeys::Enter);
        Tap(EKeys::I);
        Out();

        ToKeys(EAction::Pause, EKeys::Escape);
        Tap(EKeys::Enter);
        Tap(EKeys::P);
        Bound(EAction::Pause, false, EKeys::P, TEXT("Pause is P"));
        Shoot(TEXT("keys_changed"));
        Out();
        Paused(false, TEXT("Back in play"));

        // The controller, by the events a real one makes: Options, D-pad, Cross, R1, Circle.
        Press(EKeys::Gamepad_Special_Right);
        Paused(true, TEXT("Options pauses"));
        Press(EKeys::Gamepad_DPad_Down);
        Press(EKeys::Gamepad_FaceButton_Bottom);
        Settings(true, TEXT("Cross opens Settings"));
        Press(EKeys::Gamepad_RightShoulder);
        for (int32 Index = 0; Index < FTNWKInputBindingList::Listed().Find(EAction::Map); ++Index) { Press(EKeys::Gamepad_DPad_Down); }
        Press(EKeys::Gamepad_DPad_Right);
        Press(EKeys::Gamepad_FaceButton_Bottom);
        Press(EKeys::Gamepad_LeftShoulder);
        Bound(EAction::Map, true, EKeys::Gamepad_LeftShoulder, TEXT("The map is on L1"));
        Shoot(TEXT("keys_pad"));
        Press(EKeys::Gamepad_FaceButton_Right);
        Press(EKeys::Gamepad_FaceButton_Right);
        Paused(false, TEXT("Circle goes back to play"));
        Press(EKeys::Gamepad_DPad_Right);
        MapOpen(false, TEXT("D-pad right no longer opens the map"));
        Press(EKeys::Gamepad_LeftShoulder);
        MapOpen(true, TEXT("L1 does"));
        Press(EKeys::Gamepad_FaceButton_Right);
        MapOpen(false, TEXT("Circle puts it away"));
    }

    const auto UseThem = [this, Then, Tap, Press, Shoot, MapOpen, Paused, Walk](const TCHAR* When)
    {
        Then([this, When]() { AddInfo(When); });
        Walk(EKeys::I, true, TEXT("I walks"));
        Walk(EKeys::W, false, TEXT("W doesn't"));
        Tap(EKeys::M);
        MapOpen(false, TEXT("M does nothing"));
        Tap(EKeys::N);
        MapOpen(true, TEXT("N opens the map"));
        Tap(EKeys::N);
        MapOpen(false, TEXT("N puts it away"));
        Tap(EKeys::P);
        Paused(true, TEXT("P pauses"));
        Tap(EKeys::Escape);
        Paused(false, TEXT("Escape goes back"));
        Tap(EKeys::Escape);
        Paused(true, TEXT("Escape still pauses too"));
        Tap(EKeys::Escape);
        Paused(false, TEXT("And goes back again"));

        // A prompt by the pool: it shows Y, and Y does it.
        Then([]() { FindDirector()->DebugPlace(FTNWKValleyShape::Pool() + FVector2D(0, 2690), -90.0f); });
        ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.5f));
        Then([this]()
        {
            const UGameInstance* Game = FindDirector()->GetGameInstance();
            const TOptional<FTNWKPlayPrompt>& Up = Game->GetSubsystem<UTNWKPlayHudSubsystem>()->GetPrompt();
            TestTrue(TEXT("Something to do by the pool"), Up.IsSet());
            AddInfo(FString::Printf(TEXT("The prompt says \"%s\""), Up.IsSet() ? *Up->Verb.ToString() : TEXT("nothing")));
            const UTNWKPromptSubsystem* Prompts = Game->GetSubsystem<UTNWKPromptSubsystem>();
            TestTrue(TEXT("The prompt shows it"), Prompts->GetRow(0).bWanted && Up.IsSet() && Prompts->GetRow(0).Entry.Verb.EqualTo(Up->Verb));
            TestEqual(TEXT("With the key that is bound"), Prompts->GetKey(ETNWKPromptRole::Primary, false).ToString(), FString(TEXT("Y")));
            TestFalse(TEXT("Drawn as a key"), Prompts->IsUsingController());
        });
        Shoot(TEXT("prompt_key"));
        Press(EKeys::Gamepad_DPad_Left); // Nobody to warn here: only the symbols change.
        Shoot(TEXT("prompt_pad"));
        const auto Busy = [this, Then](bool bBusy, const TCHAR* What) { Then([this, bBusy, What]() { TestEqual(What, !UTNWKFreeRoamDirector::Get(FindDirector())->GetActiveActivity().IsNone(), bBusy); }, 0.4f); };
        Tap(EKeys::E);
        Busy(false, TEXT("E no longer does it"));

        // A choice is answered by the same key, and the key still held down is not also the next thing Amos does.
        const TSharedRef<int32> Chosen = MakeShared<int32>(INDEX_NONE);
        Then([Chosen]()
        {
            FTNWKChoiceRequest Request;
            Request.ConversationKey = -1;
            Request.ChoiceId = TEXT("rebind_test");
            for (int32 Index = 0; Index < 2; ++Index)
            {
                FTNWKChoiceOptionUI& Option = Request.Options.AddDefaulted_GetRef();
                Option.OptionIndex = Index;
                Option.Text = FText::AsNumber(Index);
            }
            FindDirector()->GetGameInstance()->GetSubsystem<UTNWKSubtitleSubsystem>()->OfferChoice(Request, FTNWKOnChoiceConfirmed::CreateLambda([Chosen](int64, int32 Option) { *Chosen = Option; }));
        });
        Tap(EKeys::E);
        Then([this, Chosen]() { TestEqual(TEXT("E no longer answers a choice"), *Chosen, static_cast<int32>(INDEX_NONE)); });
        Tap(EKeys::Down);
        Then([]() { Key(EKeys::Y, true); });
        Then([this, Chosen]()
        {
            TestEqual(TEXT("Y answers it"), *Chosen, 1);
            FindDirector()->GetGameInstance()->GetSubsystem<UTNWKSubtitleSubsystem>()->CloseChoice(-1);
        });
        for (int32 Index = 0; Index < 4; ++Index) { Then([]() { Key(EKeys::Y, true, true); }, 0.1f); }
        Busy(false, TEXT("Y held from the answer does nothing else"));
        Then([]() { Key(EKeys::Y, false); });
        Tap(EKeys::Y);
        Busy(true, TEXT("Y does it"));
        Tap(EKeys::Q);
        Busy(false, TEXT("Q gets up"));
    };
    UseThem(bCheckOnly ? TEXT("After a restart") : TEXT("At once"));
    if (Phase == TEXT("leave")) { return true; }

    if (!bCheckOnly)
    {
        // As a restart does it: forget the keys, read the file, open the level again.
        Then([this]()
        {
            FConfigFile OnDisk;
            // GGameUserSettingsIni is the file's name, not its path.
            OnDisk.Read(FConfigCacheIni::GetDestIniFilename(*GGameUserSettingsIni, nullptr, *FPaths::GeneratedConfigDir()));
            FTNWKInputBindingSet Saved;
            Saved.Read(OnDisk);
            TestEqual(TEXT("The file has the map on N"), Saved.GetFirstKey(ETNWKInputContext::Shared, EAction::Map, ETNWKInputFamily::KeyboardMouse).ToString(), FString(TEXT("N")));
            InputLayer()->SetBindings(FTNWKInputBindingSet());
            InputLayer()->SetBindings(Saved);
        });
        Then([this]() { if (!AutomationOpenMap(Map, true)) { AddError(TEXT("The opening map did not open again.")); } });
        Begin();
        UseThem(TEXT("After reloading"));
    }

    // The controls page and the prompt follow the device in hand.
    Press(EKeys::Gamepad_DPad_Left);
    Then([this]() { TestTrue(TEXT("A controller button brings its symbols"), FindDirector()->GetGameInstance()->GetSubsystem<UTNWKPromptSubsystem>()->IsUsingController()); });
    Press(EKeys::Gamepad_Special_Right);
    Press(EKeys::Gamepad_DPad_Down);
    Press(EKeys::Gamepad_DPad_Down);
    Press(EKeys::Gamepad_FaceButton_Bottom);
    Then([this]() { TestEqual(TEXT("The controls page"), MenuTitle(), FString(TEXT("Controls"))); }, 0.3f);
    Shoot(TEXT("controls_pad"));
    Then([]() { Key(EKeys::LeftShift, true); Key(EKeys::LeftShift, false); });
    Shoot(TEXT("controls_keys"));
    Tap(EKeys::Up);
    Tap(EKeys::Enter);
    Settings(true, TEXT("Change the keys opens the page of keys"));

    // Everything back as it came, from the same page, and the old keys work.
    Tap(EKeys::R);
    Bound(EAction::Map, false, EKeys::M, TEXT("Put back: the map is on M"));
    Then([this]()
    {
        // The game behind takes the keyboard: the screen takes it back, so Escape still gets out.
        FSlateApplication::Get().SetAllUserFocusToGameViewport();
    });
    Tap(EKeys::Escape);
    Settings(false, TEXT("Escape leaves the page even after losing the keyboard"));
    Tap(EKeys::Escape);
    Tap(EKeys::Escape);
    Paused(false, TEXT("Out to play"));
    Walk(EKeys::W, true, TEXT("W walks again"));
    Tap(EKeys::M);
    MapOpen(true, TEXT("M opens the map again"));
    Tap(EKeys::Escape);
    Then([Kept, bCheckOnly]()
    {
        if (bCheckOnly) { InputLayer()->ResetBindings(ETNWKInputFamily::Gamepad); InputLayer()->SaveUserSettings(); }
        else { Kept->PutBack(); }
    });
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKOpeningPictureTest, "TNWK.Game.OpeningPicture",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

/**
 * The picture is upscaled the way Settings says, from the title on, and turning smoother motion off lasts. For a real restart run
 * it twice: -Picture=leave stops with it off and saved, and -Picture=check begins by finding it off. -Picture=first expects a
 * player with nothing saved.
 */
bool FTNWKOpeningPictureTest::RunTest(const FString& Parameters)
{
    using namespace TNWKOpeningTest;
    if (!FApp::CanEverRender() || !FSlateApplication::IsInitialized()) { AddInfo(TEXT("Skipped: needs a window. Run it without -nullrhi.")); return true; }
    if (!AutomationOpenMap(Map, true)) { AddError(TEXT("The opening map did not open.")); return false; }
    FString Phase;
    FParse::Value(FCommandLine::Get(), TEXT("Picture="), Phase);
    const auto Then = [](TFunction<void()> Work, float Wait = 0.2f) { ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Work = MoveTemp(Work)]() { Work(); }, Wait)); };
    const auto Tap = [Then](const FKey& Which)
    {
        Then([Which]() { Key(Which, true); }, 0.1f);
        Then([Which]() { Key(Which, false); }, 0.1f);
    };
    const auto Expect = [this, Then](bool bSmoother, const TCHAR* When)
    {
        Then([this, bSmoother, When]()
        {
            const auto Value = [](const TCHAR* Name) { const IConsoleVariable* Found = IConsoleManager::Get().FindConsoleVariable(Name); return Found ? Found->GetFloat() : -1.0f; };
            TestEqual(FString::Printf(TEXT("%s: the setting"), When), Screens()->GetSettings().bSmootherMotion, bSmoother);
            // What the renderer itself picks for a view, after its own fallbacks.
            TestEqual(FString::Printf(TEXT("%s: the renderer's method"), When), static_cast<int32>(GetDefaultAntiAliasingMethod(FindDirector()->GetWorld()->GetFeatureLevel())),
                static_cast<int32>(bSmoother ? AAM_TemporalAA : AAM_TSR));
            TestEqual(FString::Printf(TEXT("%s: temporal AA does the upscaling"), When), Value(TEXT("r.TemporalAA.Upsampling")), 1.0f);
            TestTrue(FString::Printf(TEXT("%s: there is something to upscale (%.1f%%)"), When, Value(TEXT("r.ScreenPercentage"))), Value(TEXT("r.ScreenPercentage")) > 0.0f && Value(TEXT("r.ScreenPercentage")) < 100.0f);
        }, 0.5f);
    };
    const auto ToPicture = [this, Then]()
    {
        Then([]() { FindDirector()->OpenSettings([]() { FindDirector()->OpenTitle(); }, ETNWKSettingsPage::Picture); });
        Then([this]() { TestTrue(TEXT("The picture page is up"), Screens()->IsOpen()); });
    };
    const TSharedRef<FKept> Kept = MakeShared<FKept>();
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(4.0f));
    Then([Kept]() { FindDirector()->SetAutoPlay(0, false); FindDirector()->OpenTitle(); Kept->Keep(); });
    if (Phase == TEXT("first")) { Expect(true, TEXT("First launch, at the title")); }
    else if (Phase == TEXT("check")) { Expect(false, TEXT("After a restart, at the title")); }
    if (Phase != TEXT("check"))
    {
        Then([]() { Screens()->SetSettings(FTNWKPlayerSettings()); });
        Expect(true, TEXT("As it comes, at the title"));
        ToPicture();
        Tap(EKeys::Left); // Smoother motion is the page's first row.
        Expect(false, TEXT("Turned off"));
        Tap(EKeys::Escape);
        Then([this]() { TestFalse(TEXT("Saved and closed"), Screens()->IsOpen()); });
        if (Phase == TEXT("leave")) { return true; }
        Then([this]() { if (!AutomationOpenMap(Map, true)) { AddError(TEXT("The opening map did not open again.")); } });
        ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(4.0f));
        Then([]() { FindDirector()->SetAutoPlay(0, false); FindDirector()->OpenTitle(); });
        Expect(false, TEXT("The level again: still off"));
    }
    ToPicture();
    Tap(EKeys::R);
    Expect(true, TEXT("The page put back"));
    Tap(EKeys::Escape);
    Then([]() { FindDirector()->DebugFreeDay(TEXT("P02")); });
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(7.0f));
    Expect(true, TEXT("In play"));
    if (Phase != TEXT("check")) { Then([Kept]() { Kept->PutBack(); }); }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKOpeningScreensTest, "TNWK.Game.OpeningScreens",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

/** Every page of the settings screen and the controls page at two window sizes and two text sizes, for people to look at. */
bool FTNWKOpeningScreensTest::RunTest(const FString& Parameters)
{
    using namespace TNWKOpeningTest;
    if (!FApp::CanEverRender() || !FSlateApplication::IsInitialized()) { AddInfo(TEXT("Skipped: needs a window. Run it without -nullrhi.")); return true; }
    if (!AutomationOpenMap(Map, true)) { AddError(TEXT("The opening map did not open.")); return false; }
    const auto Then = [](TFunction<void()> Work, float Wait = 0.2f) { ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Work = MoveTemp(Work)]() { Work(); }, Wait)); };
    const auto Shoot = [Then](const FString& Name)
    {
        Then([Name]()
        {
            const FIntPoint Size = GEngine->GameViewport->Viewport->GetSizeXY();
            FScreenshotRequest::RequestScreenshot(FPaths::ScreenShotDir() / FString::Printf(TEXT("Opening/s_%d_%s.png"), Size.Y, *Name), true, false);
        }, 0.5f);
        ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.4f));
    };
    const TSharedRef<FKept> Kept = MakeShared<FKept>();
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));
    Then([Kept]() { FindDirector()->SetAutoPlay(0, false); Kept->Keep(); Screens()->SetSettings(FTNWKPlayerSettings(), false); });
    for (const TCHAR* Size : { TEXT("1280x720w"), TEXT("1920x1080w") })
    for (const ETNWKTextSize Text : { ETNWKTextSize::Percent100, ETNWKTextSize::Percent150 })
    {
        Then([Size]() { GEngine->Exec(FindDirector()->GetWorld(), *FString::Printf(TEXT("r.SetRes %s"), Size)); });
        ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.0f));
        const FString Big = Text == ETNWKTextSize::Percent150 ? TEXT("_big") : TEXT("");
        Then([Text]() { FTNWKPlayerSettings Now; Now.TextSize = Text; Screens()->SetSettings(Now, false); });
        for (int32 Page = 0; Page < static_cast<int32>(ETNWKSettingsPage::Count); ++Page)
        {
            Then([Page]() { FindDirector()->OpenSettings([]() {}, static_cast<ETNWKSettingsPage>(Page)); });
            Shoot(FString::Printf(TEXT("page%d%s"), Page, *Big));
            if (Page <= static_cast<int32>(ETNWKSettingsPage::Buttons))
            {
                Then([]() { Key(EKeys::Up, true); Key(EKeys::Up, false); }); // Round to the last row.
                Shoot(FString::Printf(TEXT("page%d_end%s"), Page, *Big));
            }
            Then([this]() { TestTrue(TEXT("The page is up"), Screens()->IsOpen()); Screens()->Close(); });
        }
        Then([]() { FindDirector()->OpenControls([]() {}); });
        Shoot(TEXT("controls") + Big);
        Then([]() { FindDirector()->OpenTitle(); });
    }
    Then([Kept]() { Kept->PutBack(); });
    return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKOpeningMemoryTest, "TNWK.Game.OpeningMemory",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

/** The 1891 memory by itself, from the card to the girl's name, with a picture every two and a half seconds when there is a renderer. */
bool FTNWKOpeningMemoryTest::RunTest(const FString& Parameters)
{
    using namespace TNWKOpeningTest;
    if (!AutomationOpenMap(Map, true)) { AddError(TEXT("The opening map did not open.")); return false; }
    struct FRun { double StartedAt = 0.0; double NextShotAt = 0.0; int32 Shot = 0; };
    const TSharedRef<FRun> Run = MakeShared<FRun>();
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Run]()
    {
        ATNWKOpeningDirector* Director = FindDirector();
        if (!TestNotNull(TEXT("The opening director"), Director)) { return; }
        ATNWKPlayerController* Controller = Cast<ATNWKPlayerController>(UGameplayStatics::GetPlayerController(Director, 0));
        Director->SetAutoPlay(0, false);
        UTNWKOpeningAutoInput* Input = NewObject<UTNWKOpeningAutoInput>(Controller);
        Input->Setup(Director, Controller);
        Controller->SetInputSource(Input);
        Director->DebugMemory();
        Run->StartedAt = FPlatformTime::Seconds();
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Run]()
    {
        const ATNWKOpeningDirector* Director = FindDirector();
        const double Now = FPlatformTime::Seconds();
        if (!Director || Director->IsMemoryOver()) { return true; }
        if (FApp::CanEverRender() && Now >= Run->NextShotAt)
        {
            Run->NextShotAt = Now + 2.5;
            FScreenshotRequest::RequestScreenshot(FPaths::ScreenShotDir() / FString::Printf(TEXT("Opening/m_%02d.png"), ++Run->Shot), true, false);
        }
        if (Now - Run->StartedAt > 110.0)
        {
            AddError(FString::Printf(TEXT("Stuck: %s"), *Director->Describe()));
            return true;
        }
        return false;
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Run]()
    {
        const ATNWKOpeningDirector* Director = FindDirector();
        if (!Director) { return; }
        TestTrue(TEXT("The memory came to its end"), Director->IsMemoryOver());
        for (const FString& Problem : Director->GetProblems()) { AddError(Problem); }
        AddInfo(FString::Printf(TEXT("The memory took %.0f s"), FPlatformTime::Seconds() - Run->StartedAt));
    }));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKOpeningTalkTest, "TNWK.Game.OpeningTalk",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

/** A free day with everything open: walk up to each person in Mercy, press the key, and they have something to say. By the real key. */
bool FTNWKOpeningTalkTest::RunTest(const FString& Parameters)
{
    using namespace TNWKOpeningTest;
    if (!FApp::CanEverRender() || !FSlateApplication::IsInitialized()) { AddInfo(TEXT("Skipped: needs a window. Run it without -nullrhi.")); return true; }
    if (!AutomationOpenMap(Map, true)) { AddError(TEXT("The opening map did not open.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([]()
    {
        if (ATNWKOpeningDirector* Director = FindDirector()) { Director->DebugFreeDay(TEXT("C1_01")); }
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(7.0f));
    for (const TCHAR* Who : { TEXT("rosa"), TEXT("tom"), TEXT("nell"), TEXT("bea"), TEXT("silas"), TEXT("june"), TEXT("nathan"), TEXT("archie") })
    {
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Who]()
        {
            ATNWKOpeningDirector* Director = FindDirector();
            const ATNWKGreyboxPerson* Someone = Director ? Director->DebugPerson(Who) : nullptr;
            if (!TestNotNull(Who, Someone)) { return; }
            // In front of them, on whichever side there is room, facing them.
            const FVector At = Someone->GetActorLocation();
            FVector Spot = At + FVector(130, 0, 0);
            for (int32 Turn = 0; Turn < 12; ++Turn)
            {
                const FVector Try = At + FRotator(0, Someone->GetActorRotation().Yaw + (Turn % 2 ? 30.0 : -30.0) * ((Turn + 1) / 2), 0).RotateVector(FVector(130, 0, 0));
                if (TNWKSolid::IsClear(*Director->GetWorld(), Try, 36.0)) { Spot = Try; break; }
            }
            Director->DebugPlace(FVector2D(Spot), static_cast<float>((At - Spot).Rotation().Yaw));
        }));
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Who]()
        {
            const ATNWKOpeningDirector* Director = FindDirector();
            const TOptional<FTNWKPlayPrompt>& Up = Director->GetGameInstance()->GetSubsystem<UTNWKPlayHudSubsystem>()->GetPrompt();
            const bool bOffered = Up.IsSet() && Up->Verb.ToString().StartsWith(TEXT("Talk to"));
            TestTrue(FString::Printf(TEXT("%s: the prompt offers a talk (%s)"), Who, Up.IsSet() ? *Up->Verb.ToString() : TEXT("none")), bOffered);
            if (!bOffered) { AddInfo(FString::Printf(TEXT("%s: %s"), Who, *Director->DebugTalkState(Who))); }
            Key(EKeys::E, true);
            Key(EKeys::E, false);
        }, 1.2f));
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([]()
        {
            // Those with an errand to offer ask first; this one only wants to pass the time.
            UTNWKSubtitleSubsystem* Subtitles = FindDirector()->GetGameInstance()->GetSubsystem<UTNWKSubtitleSubsystem>();
            if (Subtitles->IsChoiceOpen()) { Subtitles->ConfirmChoiceRow(1); }
        }, 0.6f));
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Who]()
        {
            ATNWKOpeningDirector* Director = FindDirector();
            TestEqual(FString::Printf(TEXT("%s is talking to Amos"), Who), Director->GetChatWith(), FName(Who));
            FScreenshotRequest::RequestScreenshot(FPaths::ScreenShotDir() / FString::Printf(TEXT("Opening/t_%s.png"), Who), true, false);
        }, 1.6f));
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([]() { FindDirector()->DebugPlace(FVector2D(0, -3600), 0.0f); }, 0.4f)); // Walking off ends it.
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Who]() { TestEqual(FString::Printf(TEXT("%s is left to it"), Who), FindDirector()->GetChatWith(), FName()); }, 1.0f));
    }
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this]()
    {
        const ATNWKOpeningDirector* Director = FindDirector();
        TestEqual(TEXT("One conversation heard with each"), Director->GetTalksHeard(), 8);
        for (const FString& Problem : Director->GetProblems()) { AddError(Problem); }
    }));
    return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKOpeningTalkBeaTest, "TNWK.Game.OpeningTalkBea",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

/** The morning Bea waits for an answer: talking to her offers the ride or a chat, and a chat leaves the day as it was. */
bool FTNWKOpeningTalkBeaTest::RunTest(const FString& Parameters)
{
    using namespace TNWKOpeningTest;
    if (!FApp::CanEverRender() || !FSlateApplication::IsInitialized()) { AddInfo(TEXT("Skipped: needs a window. Run it without -nullrhi.")); return true; }
    if (!AutomationOpenMap(Map, true)) { AddError(TEXT("The opening map did not open.")); return false; }
    const auto GoToBea = []()
    {
        ATNWKOpeningDirector* Director = FindDirector();
        const ATNWKGreyboxPerson* Bea = Director->DebugPerson(TEXT("bea"));
        const FVector At = Bea->GetActorLocation();
        const FVector Spot = At + Bea->GetActorRotation().Vector().GetSafeNormal2D() * 130.0;
        Director->DebugPlace(FVector2D(Spot), static_cast<float>((At - Spot).Rotation().Yaw));
    };
    const auto Choices = []() { return FindDirector()->GetGameInstance()->GetSubsystem<UTNWKSubtitleSubsystem>(); };
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([]() { if (ATNWKOpeningDirector* Director = FindDirector()) { Director->DebugFreeDay(TEXT("P02")); } }));
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(7.0f));
    for (int32 Pass = 0; Pass < 2; ++Pass)
    {
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand(GoToBea));
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this]()
        {
            AddInfo(FString::Printf(TEXT("Before the press: %s; %s"), *FindDirector()->DebugTalkState(TEXT("bea")), *FindDirector()->Describe()));
            Key(EKeys::E, true);
            Key(EKeys::E, false);
        }, 0.9f));
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Choices, Pass]()
        {
            TestTrue(TEXT("She is asked the one thing or the other"), Choices()->IsChoiceOpen());
            if (Pass == 0) { FScreenshotRequest::RequestScreenshot(FPaths::ScreenShotDir() / TEXT("Opening/t2_bea_choice.png"), true, false); }
        }, 0.6f));
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Choices, Pass]() { Choices()->ConfirmChoiceRow(Pass == 0 ? 1 : 0); }, 0.5f));
        if (Pass == 0)
        {
            ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this]() { TestEqual(TEXT("A chat, then"), FindDirector()->GetChatWith(), FName(TEXT("bea"))); }, 0.6f));
            ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return FindDirector()->GetChatWith().IsNone(); }, [this]() { AddError(TEXT("The chat never ended.")); return true; }, 40.0f));
            ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this]() { TestTrue(TEXT("The day goes on"), FindDirector()->IsRoaming()); }, 0.6f));
        }
        else
        {
            ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this]()
            {
                TestFalse(TEXT("And the ride begins"), FindDirector()->IsRoaming());
                for (const FString& Problem : FindDirector()->GetProblems()) { AddError(Problem); }
            }, 4.0f));
        }
    }
    return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKOpeningDismountTest, "TNWK.Game.OpeningDismount",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

/** Up and down off the horse all over the valley, on level ground and on slopes: he stands on the ground and can walk away. By the real keys. */
bool FTNWKOpeningDismountTest::RunTest(const FString& Parameters)
{
    using namespace TNWKOpeningTest;
    if (!FApp::CanEverRender() || !FSlateApplication::IsInitialized()) { AddInfo(TEXT("Skipped: needs a window. Run it without -nullrhi.")); return true; }
    if (!AutomationOpenMap(Map, true)) { AddError(TEXT("The opening map did not open.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([]() { if (ATNWKOpeningDirector* Director = FindDirector()) { Director->DebugFreeDay(TEXT("P02")); } }));
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(7.0f));
    // The steepest walkable ground near a spread of places, and two level ones.
    const TSharedRef<TArray<FVector2D>> Spots = MakeShared<TArray<FVector2D>>();
    for (const FVector2D& Near : { FVector2D(-1800, -3200), FVector2D(9000, 14000), FVector2D(-26000, 30000), FVector2D(30000, 33000), FVector2D(60000, -20000), FVector2D(-52000, 60000), FVector2D(16000, -21000) })
    {
        FVector2D Best = Near;
        double Steep = -1.0;
        for (int32 Try = 0; Try < 90; ++Try)
        {
            const FVector2D At = Near + FVector2D((Try % 10) * 260.0, (Try / 10) * 260.0);
            const double Rise = FMath::Abs(FTNWKValleyShape::Get().HeightAt(At.X + 60, At.Y) - FTNWKValleyShape::Get().HeightAt(At.X - 60, At.Y)) + FMath::Abs(FTNWKValleyShape::Get().HeightAt(At.X, At.Y + 60) - FTNWKValleyShape::Get().HeightAt(At.X, At.Y - 60));
            if (Rise > Steep && Rise < 70.0 && FTNWKValleyShape::CreekDistance(At) > 900.0) { Best = At; Steep = Rise; }
        }
        Spots->Add(Best);
    }
    for (int32 Index = 0; Index < Spots->Num(); ++Index)
    {
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Spots, Index]() { FindDirector()->DebugPlace((*Spots)[Index], 40.0f * Index); }));
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([]() { FindDirector()->DebugMount(); }, 0.7f));
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Index]()
        {
            const ATNWKPlayerCharacter* Amos = Cast<ATNWKPlayerCharacter>(UGameplayStatics::GetPlayerPawn(FindDirector(), 0));
            TestTrue(FString::Printf(TEXT("Place %d: in the saddle"), Index), Amos->IsMounted());
            Key(EKeys::F, true);
            Key(EKeys::F, false);
        }, 0.8f));
        const TSharedRef<FVector> Stood = MakeShared<FVector>();
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Index, Stood]()
        {
            const ATNWKPlayerCharacter* Amos = Cast<ATNWKPlayerCharacter>(UGameplayStatics::GetPlayerPawn(FindDirector(), 0));
            *Stood = Amos->GetActorLocation();
            const double Feet = Stood->Z - Amos->GetSimpleCollisionHalfHeight() - FTNWKValleyShape::Get().HeightAt(Stood->X, Stood->Y);
            TestFalse(FString::Printf(TEXT("Place %d: on his feet"), Index), Amos->IsMounted());
            TestTrue(FString::Printf(TEXT("Place %d: feet on the ground (%.0f cm off)"), Index, Feet), FMath::Abs(Feet) < 30.0);
            Key(EKeys::W, true);
        }, 2.4f));
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Index, Stood]()
        {
            Key(EKeys::W, false);
            const double Went = FVector::Dist2D(UGameplayStatics::GetPlayerPawn(FindDirector(), 0)->GetActorLocation(), *Stood);
            TestTrue(FString::Printf(TEXT("Place %d: he can walk away (%.0f cm)"), Index, Went), Went > 60.0);
        }, 1.2f));
    }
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKOpeningSolidTest, "TNWK.Game.OpeningSolid",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

/**
 * Nobody walks through things. The player holds the forward key at a barrel, a wagon, a wall, a table and a person, and must be stopped; a
 * person he goes on pushing steps aside; and Mercy's people walk their rounds for some minutes without passing through anything.
 */
bool FTNWKOpeningSolidTest::RunTest(const FString& Parameters)
{
    using namespace TNWKOpeningTest;
    if (!AutomationOpenMap(Map, true)) { AddError(TEXT("The opening map did not open.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this]()
    {
        if (ATNWKOpeningDirector* Director = FindDirector()) { Director->SetAutoPlay(0, false); Director->DebugFreeDay(TEXT("P02")); }
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(7.0f));

    // Where each stands, how near its middle a person's own middle may come, and from which way to walk at it.
    struct FThing { const TCHAR* Name; FVector2D At; double Nearest; float Yaw; };
    static const FThing Things[] = {
        { TEXT("the barrel by the reading room"), FVector2D(-452, 1060), 45.0, 0.0f }, { TEXT("the log pile"), FVector2D(700, 480), 50.0, 90.0f }, { TEXT("the reading room's wall"), FVector2D(-400, 1200), 40.0, 0.0f },
        { TEXT("a company house"), FVector2D(1400, 800), 270.0, 0.0f }, { TEXT("the trough"), FVector2D(-1900, 260), 70.0, 90.0f }, { TEXT("the wagon"), FVector2D(FTNWKOpeningPlaces::MercyWagon), 90.0, 0.0f },
        { TEXT("the campfire"), FVector2D(FTNWKOpeningPlaces::Fire), 70.0, -90.0f }, { TEXT("the table"), FVector2D(FTNWKOpeningPlaces::TableHome), 60.0, 90.0f } };
    for (const FThing& Thing : Things)
    {
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Thing]()
        {
            const FVector2D Way(FMath::Cos(FMath::DegreesToRadians(Thing.Yaw)), FMath::Sin(FMath::DegreesToRadians(Thing.Yaw)));
            FindDirector()->DebugPlace(Thing.At - Way * (Thing.Nearest + 130.0), Thing.Yaw);
        }));
        ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.8f));
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([]() { Key(EKeys::W, true); }));
        ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.2f));
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Thing]()
        {
            Key(EKeys::W, false);
            const FVector2D Way(FMath::Cos(FMath::DegreesToRadians(Thing.Yaw)), FMath::Sin(FMath::DegreesToRadians(Thing.Yaw)));
            const FVector2D From(PawnLocation());
            const double Along = FVector2D::DotProduct(Thing.At - From, Way);
            const double Aside = FMath::Abs(FVector2D::CrossProduct(Thing.At - From, Way));
            // Sliding round the side is fair; ending inside, or straight through to beyond, is not.
            TestTrue(FString::Printf(TEXT("%s stops him (%.0f cm short of its middle, %.0f aside)"), Thing.Name, Along, Aside), Along > Thing.Nearest - 25.0 || Aside > Thing.Nearest * 0.6);
            TestTrue(FString::Printf(TEXT("he did walk up to %s (%.0f cm short)"), Thing.Name, Along), Along < Thing.Nearest + 115.0);
        }));
    }

    // A person: solid at first, and out of the way soon after.
    const TSharedRef<FVector> Stood = MakeShared<FVector>(FVector::ZeroVector);
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Stood]()
    {
        ATNWKGreyboxPerson* Tom = nullptr;
        for (TActorIterator<ATNWKGreyboxPerson> It(FindDirector()->GetWorld()); It; ++It) { if (It->GetPersonId() == TEXT("tom")) { Tom = *It; } }
        Tom->Place(FVector(-1000, 1900, 0), 180.0f);
        *Stood = Tom->GetActorLocation();
        FindDirector()->DebugPlace(FVector2D(-1000 - 150, 1900), 0.0f);
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.6f));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([]() { Key(EKeys::W, true); }));
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.75f));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Stood]()
    {
        const double Apart = FVector::Dist2D(PawnLocation(), *Stood);
        TestTrue(FString::Printf(TEXT("Tom is solid (%.0f cm apart)"), Apart), Apart > 45.0 && PawnLocation().X < Stood->X);
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Stood]()
    {
        Key(EKeys::W, false);
        TestTrue(FString::Printf(TEXT("Tom lets him by when he keeps on (%.0f cm past)"), PawnLocation().X - Stood->X), PawnLocation().X > Stood->X);
        FindDirector()->DebugPlace(FVector2D(-3000, 3600), -45.0f); // Out of everyone's way.
    }));

    // Everyone's rounds, at several times the pace.
    struct FTally { int32 Looks = 0; int32 Walking = 0; TMap<FString, int32> Through; double Until = 0.0; };
    const TSharedRef<FTally> Tally = MakeShared<FTally>();
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Tally]()
    {
        FindDirector()->GetWorldSettings()->SetTimeDilation(6.0f);
        Tally->Until = FPlatformTime::Seconds() + 32.0;
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([Tally]()
    {
        UWorld* World = FindDirector()->GetWorld();
        for (TActorIterator<ATNWKGreyboxPerson> It(World); It; ++It)
        {
            if (It->IsHidden() || !It->IsWalking() || It->IsOnHorse() || It->GetActorLocation().Y < -50000.0) { continue; }
            ++Tally->Walking;
            if (!TNWKSolid::IsClear(*World, It->GetActorLocation(), 9.0)) { ++Tally->Through.FindOrAdd(FString::Printf(TEXT("%s at (%.0f, %.0f)"), *It->GetPersonId().ToString(), FMath::GridSnap(It->GetActorLocation().X, 100.0), FMath::GridSnap(It->GetActorLocation().Y, 100.0))); }
        }
        ++Tally->Looks;
        return FPlatformTime::Seconds() > Tally->Until;
    }, []() { return true; }, 60.0f));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Tally]()
    {
        FindDirector()->GetWorldSettings()->SetTimeDilation(1.0f);
        TestTrue(FString::Printf(TEXT("People walked their rounds (%d sightings in %d looks)"), Tally->Walking, Tally->Looks), Tally->Walking > 200);
        for (const TPair<FString, int32>& Each : Tally->Through) { AddError(FString::Printf(TEXT("%s walked through something solid (%d looks)"), *Each.Key, Each.Value)); }
        for (const FString& Problem : FindDirector()->GetProblems()) { AddError(Problem); }
    }));
    return true;
}
