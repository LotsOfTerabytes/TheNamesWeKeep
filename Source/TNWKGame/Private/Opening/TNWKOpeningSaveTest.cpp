// The Names We Keep: unofficial fan concept. The early playable keeps the player's place: autosaves, Continue, damaged and
// old saves, and a process killed in the middle of writing. Run them in the game, one name at a time or all of them:
//   UnrealEditor-Cmd TheNamesWeKeep.uproject -game -nullrhi -ExecCmds="Automation RunTests TNWK.Game.Saves;Quit"
// Where a restart is the point, the test starts the game a second time (TNWK.Game.SavesSecondRun) on the same saves and
// reads what that run found. Everything here is in the automated run's own save folder (FStorySaveFolder).

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && !UE_BUILD_SHIPPING

#include "Atmosphere/TNWKAtmosphereDirector.h"
#include "Cover/TNWKCoverSubsystem.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "FreeRoam/TNWKFreeRoamDirector.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Horse/TNWKHorse.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Opening/TNWKOpeningAutoInput.h"
#include "Opening/TNWKOpeningDirector.h"
#include "Opening/TNWKOpeningPlaces.h"
#include "Opening/TNWKOpeningValley.h"
#include "Play/TNWKPlayHudSubsystem.h"
#include "Player/TNWKPlayerCharacter.h"
#include "Player/TNWKPlayerController.h"
#include "Save/StorySaveCodec.h"
#include "Save/StorySaveFile.h"
#include "Save/StorySaveFolder.h"
#include "Save/TNWKSaveSubsystem.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Tests/AutomationCommon.h"
#include "UnrealClient.h"
#include "Weather/TNWKWeatherController.h"
#include "WorldState/StoryJournalState.h"
#include "WorldState/TNWKStorySubsystem.h"

namespace TNWKOpeningTest
{
    /** A key as the window's message loop gives it (TNWKOpeningPlaythroughTest.cpp). */
    void Key(const FKey& Which, bool bDown, bool bRepeat);
}

namespace TNWKSavesTest
{
    constexpr EAutomationTestFlags Flags = EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter;
    const TCHAR* const Map = TEXT("/Game/Maps/Proof/L_ProofMercy?game=/Script/TNWKGame.TNWKOpeningGameMode");

    ATNWKOpeningDirector* Play()
    {
        if (UWorld* World = AutomationCommon::GetAnyGameWorld())
        {
            for (TActorIterator<ATNWKOpeningDirector> It(World); It; ++It) { return *It; }
        }
        return nullptr;
    }
    UTNWKSaveSubsystem* Saves() { return UTNWKSaveSubsystem::Get(Play()); }
    UTNWKPlayHudSubsystem* Hud() { return Play()->GetGameInstance()->GetSubsystem<UTNWKPlayHudSubsystem>(); }
    const FStoryWorld& Story() { return UTNWKStorySubsystem::Get(Play()->GetWorld())->GetJournalState()->World(); }
    ATNWKPlayerCharacter* Amos() { return Cast<ATNWKPlayerController>(Play()->GetWorld()->GetFirstPlayerController())->GetPlayerCharacter(); }
    bool IsClear() { return Play()->GetGameInstance()->GetSubsystem<UTNWKCoverSubsystem>()->GetPhase() == ETNWKCoverPhase::Clear; }
    FString MenuTitle() { return Hud()->GetMenu() ? Hud()->GetMenu()->Title.ToString() : FString(); }

    /** Every file in this run's save folder, gone. */
    void EmptyFolder()
    {
        Saves()->CancelAutosave();
        Saves()->FlushWrites();
        IFileManager::Get().DeleteDirectory(*FStorySaveFolder::Get(), false, true);
    }

    FString FixturePath(const TCHAR* Name) { return FPaths::Combine(FPaths::ProjectDir(), TEXT("Source/TNWKGame/Private/Opening/Fixtures"), Name); }

    void AutoPlay(int32 Option)
    {
        ATNWKPlayerController* Controller = Cast<ATNWKPlayerController>(Play()->GetWorld()->GetFirstPlayerController());
        Play()->SetAutoPlay(Option, false);
        UTNWKOpeningAutoInput* Input = NewObject<UTNWKOpeningAutoInput>(Controller);
        Input->Setup(Play(), Controller);
        Controller->SetInputSource(Input);
    }

    /** Hurries play, as the full routes do: never more than 0.07 s of game a frame. */
    void Hurry(float Speed)
    {
        Play()->GetWorldSettings()->SetTimeDilation(static_cast<float>(FMath::Clamp(0.07 / FMath::Max(FApp::GetDeltaTime(), 0.001), 1.0, static_cast<double>(Speed))));
    }

    /** The moment, as a save should give it back. */
    TMap<FString, FString> Describe()
    {
        const FTNWKOpeningPlace Place = Play()->WhereNow();
        const FTNWKWeatherSave Weather = UTNWKWeatherController::Get(Play()->GetWorld())->GetSaveState();
        TMap<FString, FString> Out;
        const auto Number = [&Out](const TCHAR* Key, double Value) { Out.Add(Key, FString::SanitizeFloat(Value)); };
        Out.Add(TEXT("phase"), FString::FromInt(static_cast<int32>(Place.Phase)));
        Out.Add(TEXT("stages"), FString::Join(Play()->GetStagesReached(), TEXT(" ")));
        Out.Add(TEXT("active"), Story().State().Active.ToString());
        Out.Add(TEXT("stage"), Story().State().Stage.ToString());
        Out.Add(TEXT("journal"), FString::FromInt(Story().Journal().Num()));
        Out.Add(TEXT("problems"), FString::Join(Play()->GetProblems(), TEXT("; ")));
        Out.Add(TEXT("menu"), MenuTitle());
        Out.Add(TEXT("describe"), Play()->Describe());
        Out.Add(TEXT("riding"), Amos()->GetHorse() ? TEXT("1") : TEXT("0"));
        Number(TEXT("date"), Story().Date());
        Number(TEXT("clock"), Play()->GetWorld()->GetSubsystem<UTNWKAtmosphereDirector>()->GetClockMinutes());
        Number(TEXT("weather"), static_cast<double>(Weather.State));
        Number(TEXT("weather_to"), static_cast<double>(Weather.Target));
        Number(TEXT("weather_seed"), Weather.Seed);
        Number(TEXT("wet"), Weather.Wetness);
        const FVector At = Amos()->GetActorLocation();
        const FVector Horse = Play()->GetHorse()->GetActorLocation();
        Number(TEXT("x"), At.X); Number(TEXT("y"), At.Y); Number(TEXT("z"), At.Z);
        Number(TEXT("yaw"), Amos()->GetHorse() ? Play()->GetHorse()->GetActorRotation().Yaw : Amos()->GetActorRotation().Yaw);
        Number(TEXT("horse_x"), Horse.X); Number(TEXT("horse_y"), Horse.Y);
        Number(TEXT("horse_yaw"), Play()->GetHorse()->GetActorRotation().Yaw);
        return Out;
    }

    double Value(const TMap<FString, FString>& From, const TCHAR* Key) { return FCString::Atod(*From.FindRef(Key)); }

    void WriteReport(const FString& Path, const TMap<FString, FString>& Report)
    {
        TArray<FString> Lines;
        for (const TPair<FString, FString>& Each : Report) { Lines.Add(Each.Key + TEXT("=") + Each.Value); }
        FFileHelper::SaveStringArrayToFile(Lines, *Path);
    }

    bool ReadReport(const FString& Path, TMap<FString, FString>& Out)
    {
        TArray<FString> Lines;
        if (!FFileHelper::LoadFileToStringArray(Lines, *Path)) { return false; }
        for (const FString& Line : Lines)
        {
            FString Key;
            FString Text;
            if (Line.Split(TEXT("="), &Key, &Text)) { Out.Add(Key, Text); }
        }
        return Out.Num() > 0;
    }

    FString ReportPath(const TCHAR* Name) { return FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Automation"), FString::Printf(TEXT("Saves_%u_%s.txt"), FPlatformProcess::GetCurrentProcessId(), Name))); }

    /** The game again, as a process of its own, on this run's saves. */
    FProcHandle StartGame(const FString& Test, const FString& Extra)
    {
        const FString Project = FPaths::IsProjectFilePathSet() ? FPaths::ConvertRelativePathToFull(FPaths::GetProjectFilePath()) : FString();
        const FString Args = FString::Printf(TEXT("%s -ExecCmds=\"t.MaxFPS 200,Automation RunTests %s;Quit\" -TestExit=\"Automation Test Queue Empty\" -unattended -nosplash -nosound -nullrhi -AutomationSaves=%s %s"),
            FPlatformProperties::RequiresCookedData() ? TEXT("") : *FString::Printf(TEXT("\"%s\" -game"), *Project), *Test, *FPaths::GetCleanFilename(FStorySaveFolder::Get()), *Extra);
        return FPlatformProcess::CreateProc(FPlatformProcess::ExecutablePath(), *Args, true, true, true, nullptr, 0, nullptr, nullptr);
    }

    /** Runs steps in order. A wait gives up after its seconds, says where things stood, and stops the test. */
    struct FScript
    {
        explicit FScript(FAutomationTestBase& InTest) : Test(InTest) {}

        void Do(TFunction<void()> Work)
        {
            const TSharedRef<bool> bStop = bStopped;
            ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([Work, bStop]() { if (!*bStop) { Work(); } return true; }));
        }
        void Wait(float Seconds) { ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(Seconds)); }
        void Until(const FString& What, float Seconds, TFunction<bool()> Met)
        {
            const TSharedRef<bool> bStop = bStopped;
            const TSharedRef<double> Since = MakeShared<double>(0.0);
            FAutomationTestBase& In = Test;
            ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([What, Seconds, Met, bStop, Since, &In]()
            {
                if (*bStop) { return true; }
                const double Now = FPlatformTime::Seconds();
                if (*Since == 0.0) { *Since = Now; }
                if (Met()) { return true; }
                if (Now - *Since < Seconds) { return false; }
                In.AddError(FString::Printf(TEXT("Never happened: %s. %s; saving waits for %s; menu '%s'"), *What, Play() ? *Play()->Describe() : TEXT("no game"),
                    Play() && Play()->WhyNotSave() ? Play()->WhyNotSave() : TEXT("nothing"), Play() ? *MenuTitle() : TEXT("")));
                *bStop = true;
                return true;
            }));
        }
        /** The title of a fresh game, with an empty save folder of this run's own. */
        bool Open(bool bEmpty = true)
        {
            if (!AutomationOpenMap(Map, true)) { Test.AddError(TEXT("The opening map did not open.")); return false; }
            Wait(2.0f);
            FAutomationTestBase& In = Test;
            const TSharedRef<bool> bStop = bStopped;
            Do([&In, bStop, bEmpty]()
            {
                if (!Play() || !FStorySaveFolder::IsAutomated()) { In.AddError(TEXT("No opening, or not in a folder of its own.")); *bStop = true; return; }
                if (bEmpty) { EmptyFolder(); }
                Saves()->SetAutosaveThrottleForTests(0.0);
                Play()->OpenTitle();
            });
            return true;
        }
        /** Saved/Screenshots/Opening/s_<name>.png, for people to look at, when there is a renderer. */
        void Shoot(const TCHAR* Name)
        {
            if (!FApp::CanEverRender()) { return; }
            Do([Name]() { FScreenshotRequest::RequestScreenshot(FPaths::ScreenShotDir() / FString::Printf(TEXT("Opening/s_%s.png"), Name), true, false); });
            Wait(0.4f);
        }
        void NextSave(const FString& What, TFunction<void()> Cause, float Seconds = 20.0f)
        {
            const TSharedRef<int32> Before = MakeShared<int32>(0);
            Do([Before, Cause]() { *Before = Saves()->GetAutosavesStarted(); Cause(); });
            Until(What, Seconds, [Before]() { return Saves()->GetAutosavesStarted() > *Before; });
            Do([]() { Saves()->FlushWrites(); });
        }

        FAutomationTestBase& Test;
        TSharedRef<bool> bStopped = MakeShared<bool>(false);
    };

    void ExpectSame(FAutomationTestBase& Test, const TMap<FString, FString>& Was, const TMap<FString, FString>& Is, const TCHAR* When)
    {
        const auto Near = [&](const TCHAR* Key, double Within)
        {
            const double Off = FMath::Abs(Value(Was, Key) - Value(Is, Key));
            Test.TestTrue(FString::Printf(TEXT("%s: %s is as it was (%s, now %s)"), When, Key, *Was.FindRef(Key), *Is.FindRef(Key)), Off <= Within);
        };
        const auto Turned = [&](const TCHAR* Key)
        {
            Test.TestTrue(FString::Printf(TEXT("%s: %s is as it was (%s, now %s)"), When, Key, *Was.FindRef(Key), *Is.FindRef(Key)),
                FMath::Abs(FMath::FindDeltaAngleDegrees(Value(Was, Key), Value(Is, Key))) < 3.0);
        };
        for (const TCHAR* Key : { TEXT("phase"), TEXT("riding"), TEXT("journal"), TEXT("date"), TEXT("weather"), TEXT("weather_to"), TEXT("weather_seed") })
        {
            Test.TestEqual(FString::Printf(TEXT("%s: %s"), When, Key), Is.FindRef(Key), Was.FindRef(Key));
        }
        Near(TEXT("clock"), 4.0); // Half a game minute goes by each second.
        Near(TEXT("wet"), 0.05);
        for (const TCHAR* Key : { TEXT("x"), TEXT("y"), TEXT("z") }) { Near(Key, 30.0); }
        for (const TCHAR* Key : { TEXT("horse_x"), TEXT("horse_y") }) { Near(Key, 60.0); }
        Turned(TEXT("yaw"));
        Turned(TEXT("horse_yaw"));
        Test.TestEqual(FString::Printf(TEXT("%s: nothing went wrong"), When), Is.FindRef(TEXT("problems")), FString());
    }
}

// ---------------------------------------------------------------------------------------------------------------
// The second run. Skips itself unless another test started it.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKSavesSecondRunTest, "TNWK.Game.SavesSecondRun", TNWKSavesTest::Flags)

bool FTNWKSavesSecondRunTest::RunTest(const FString& Parameters)
{
    using namespace TNWKSavesTest;
    FString Report;
    if (!FParse::Value(FCommandLine::Get(), TEXT("SavesReport="), Report)) { AddInfo(TEXT("Skipped: the other TNWK.Game.Saves tests start this one.")); return true; }
    int32 WriteFrom = 0;
    FParse::Value(FCommandLine::Get(), TEXT("SavesWriteFrom="), WriteFrom);
    FString PlayTo;
    FParse::Value(FCommandLine::Get(), TEXT("SavesPlayTo="), PlayTo);

    const TSharedRef<FScript> Run = MakeShared<FScript>(*this);
    if (!Run->Open(false)) { return false; }
    if (WriteFrom > 0)
    {
        // Writes numbered saves without a rest until it is killed, noting each number once that save is finished.
        Run->Do([this, Report, WriteFrom]()
        {
            FString Error;
            if (!UTNWKStorySubsystem::Get(Play()->GetWorld())->DebugSetBeat(TEXT("C1_01"), EStoryBeatPhase::After, Error)) { AddError(Error); return; }
            const double Until = FPlatformTime::Seconds() + 40.0;
            for (int32 Number = WriteFrom; FPlatformTime::Seconds() < Until; ++Number)
            {
                const TSharedRef<FJsonObject> Mark = MakeShared<FJsonObject>();
                Mark->SetNumberField(TEXT("n"), Number);
                struct FMark final : ISaveContributor
                {
                    TSharedPtr<FJsonObject> Object;
                    virtual FString GetSaveContributorName() const override { return TEXT("mark"); }
                    virtual void SaveTo(FStorySavePhysical& Physical) override { Physical.Entities.WriteEntity(TEXT("prop.save_number"), Object.ToSharedRef()); }
                    virtual void LoadFrom(const FStorySavePhysical&) override {}
                } Contributor;
                Contributor.Object = Mark;
                Saves()->RegisterContributor(&Contributor);
                const bool bSaved = Saves()->Autosave(true, Error);
                Saves()->UnregisterContributor(&Contributor);
                if (!bSaved) { AddError(Error); return; }
                FFileHelper::SaveStringToFile(FString::Printf(TEXT("%d\n"), Number), *Report, FFileHelper::EEncodingOptions::ForceAnsi, &IFileManager::Get(), FILEWRITE_Append);
            }
        });
        return true;
    }

    // A player's Continue, from the title.
    Run->Do([this, PlayTo]()
    {
        TestEqual(TEXT("The title"), MenuTitle(), FString(TEXT("The Names We Keep")));
        TestEqual(TEXT("offers Continue first"), Hud()->GetMenu() ? Hud()->GetMenu()->Buttons[0].ToString() : FString(), FString(TEXT("Continue")));
        if (!PlayTo.IsEmpty()) { AutoPlay(1); }
        Hud()->ChooseMenuButton(0);
    });
    Run->Until(TEXT("Continue gives play back"), 30.0f, []() { return IsClear() && !Hud()->IsMenuOpen(); });
    Run->Do([Report]() { WriteReport(Report, Describe()); });
    if (!PlayTo.IsEmpty())
    {
        Run->Until(FString::Printf(TEXT("play goes on to %s"), *PlayTo), 150.0f, [PlayTo]() { Hurry(5.0f); return Play()->GetStagesReached().Contains(PlayTo); });
        Run->Do([Report]()
        {
            TMap<FString, FString> Now;
            ReadReport(Report, Now);
            Now.Add(TEXT("played_on"), TEXT("1"));
            Now.Add(TEXT("problems"), FString::Join(Play()->GetProblems(), TEXT("; ")));
            WriteReport(Report, Now);
        });
    }
    return true;
}

namespace TNWKSavesTest
{
    /** Starts the game again, waits for its report, and hands it over. */
    void SecondRun(FScript& Script, const TCHAR* Name, const FString& PlayTo, TFunction<void(const TMap<FString, FString>&)> Check)
    {
        const TSharedRef<FProcHandle> Process = MakeShared<FProcHandle>();
        const FString Report = ReportPath(Name);
        FAutomationTestBase& Test = Script.Test;
        Script.Do([Process, Report, PlayTo]()
        {
            Saves()->FlushWrites();
            IFileManager::Get().Delete(*Report, false, true, true);
            *Process = StartGame(TEXT("TNWK.Game.SavesSecondRun"), FString::Printf(TEXT("-SavesReport=\"%s\" %s"), *Report, PlayTo.IsEmpty() ? TEXT("") : *FString::Printf(TEXT("-SavesPlayTo=%s"), *PlayTo)));
        });
        Script.Until(FString::Printf(TEXT("the second run (%s) ends"), Name), 260.0f, [Process]() { return Process->IsValid() && !FPlatformProcess::IsProcRunning(*Process); });
        Script.Do([&Test, Process, Report, Check, Name, PlayTo]()
        {
            FPlatformProcess::CloseProc(*Process);
            TMap<FString, FString> Found;
            if (!Test.TestTrue(FString::Printf(TEXT("%s: the second run reported"), Name), ReadReport(Report, Found))) { return; }
            Test.AddInfo(FString::Printf(TEXT("%s: the second run found %s"), Name, *Found.FindRef(TEXT("describe"))));
            if (!PlayTo.IsEmpty()) { Test.TestTrue(FString::Printf(TEXT("%s: and played on to %s"), Name, *PlayTo), Found.Contains(TEXT("played_on"))); }
            Test.TestEqual(FString::Printf(TEXT("%s: nothing went wrong there"), Name), Found.FindRef(TEXT("problems")), FString());
            Check(Found);
            IFileManager::Get().Delete(*Report, false, true, true);
        });
    }
}

// ---------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKSavesFreeDayTest, "TNWK.Game.SavesFreeDay", TNWKSavesTest::Flags)

/** A free day comes back whole: on foot in this run, then riding far out, in the rain, in the evening, in a second one. */
bool FTNWKSavesFreeDayTest::RunTest(const FString& Parameters)
{
    using namespace TNWKSavesTest;
    const TSharedRef<FScript> Run = MakeShared<FScript>(*this);
    if (!Run->Open()) { return false; }
    const TSharedRef<TMap<FString, FString>> Was = MakeShared<TMap<FString, FString>>();

    Run->NextSave(TEXT("the morning is saved"), []() { Play()->DebugFreeDay(TEXT("P02")); }, 30.0f);
    Run->Until(TEXT("the day begins"), 20.0f, []() { return IsClear() && Play()->IsRoaming(); });

    // On foot by the road north, the horse left in the yard, in the afternoon.
    Run->Do([]()
    {
        Play()->DebugPlace(FVector2D(9000, -3200), 40.0f);
        Play()->GetWorld()->GetSubsystem<UTNWKAtmosphereDirector>()->SetClockMinutes(15 * 60 + 20);
        FTNWKWeatherSave Weather;
        Weather.State = Weather.Target = ETNWKWeather::Overcast;
        Weather.Progress = 0.3;
        Weather.Seed = 4242;
        Weather.Wetness = 0.4;
        UTNWKWeatherController::Get(Play()->GetWorld())->RestoreSaveState(Weather);
    });
    Run->Wait(1.5f);
    Run->NextSave(TEXT("stopping to rest saves"), [Was]() { *Was = Describe(); Play()->DebugPause(); });
    Run->Shoot(TEXT("pause"));
    Run->Do([this]()
    {
        TestEqual(TEXT("The pause page"), MenuTitle(), FString(TEXT("Paused")));
        TestFalse(TEXT("no longer says only after missions"), Hud()->GetMenu()->Footnote.ToString().Contains(TEXT("finished mission")));
        Hud()->ChooseMenuButton(0);
        TestTrue(TEXT("a sign says so, briefly"), Hud()->GetSavedOpacity() > 0.0f);
    });
    Run->Wait(0.3f);
    Run->Shoot(TEXT("saved_sign"));
    Run->Do([this]()
    {
        Play()->DebugPlace(FVector2D(0, 690), -90.0f); // Somewhere else, so coming back means something.
        Play()->OpenTitle();
        TestTrue(TEXT("Continue"), Play()->ContinueGame());
    });
    Run->Until(TEXT("the same day again"), 20.0f, []() { return IsClear() && Play()->IsRoaming(); });
    Run->Do([this, Was]()
    {
        ExpectSame(*this, *Was, Describe(), TEXT("On foot"));
        TestTrue(TEXT("The day still leads to the pass"), Play()->Describe().Contains(TEXT("find Bea")));
    });
    Run->Until(TEXT("the sign goes by itself"), 4.0f, []() { return Hud()->GetSavedOpacity() <= 0.0f; });

    // Riding by the claim in the evening, rain coming on.
    Run->Do([]()
    {
        Play()->DebugPlace(FVector2D(100, -400), 0.0f);
        Play()->DebugMount();
        Play()->DebugPlace(FVector2D(26500, 30500), 50.0f);
        Play()->GetWorld()->GetSubsystem<UTNWKAtmosphereDirector>()->SetClockMinutes(19 * 60 + 5);
        FTNWKWeatherSave Weather;
        Weather.State = ETNWKWeather::Overcast;
        Weather.Target = ETNWKWeather::Rain;
        Weather.Progress = 0.5;
        Weather.Seed = 99;
        Weather.Wetness = 0.2;
        UTNWKWeatherController::Get(Play()->GetWorld())->RestoreSaveState(Weather);
    });
    Run->Wait(2.0f);
    Run->NextSave(TEXT("a quiet moment on horseback is saved"), [this, Was]()
    {
        TestTrue(TEXT("In the saddle"), Amos()->GetHorse() != nullptr);
        *Was = Describe();
        Play()->DebugPause();
    });
    Run->Do([]() { Hud()->ChooseMenuButton(0); });
    SecondRun(*Run, TEXT("riding"), FString(), [this, Was](const TMap<FString, FString>& Found) { ExpectSame(*this, *Was, Found, TEXT("Riding, after a restart")); });

    // Not while anything is in the way.
    Run->Do([this]()
    {
        TestTrue(TEXT("Nothing in the way on horseback"), Play()->WhyNotSave() == nullptr);
        const double Worst = Saves()->GetWorstSaveMs();
        AddInfo(FString::Printf(TEXT("%d saves; the most game thread one took was %.3f ms"), Saves()->GetAutosavesStarted(), Worst));
        TestTrue(FString::Printf(TEXT("A save takes at most 1 ms of game thread (%.3f)"), Worst), Worst <= 1.0);
        // And at the other end of the story, with the whole campaign's journal.
        FString Error;
        TestTrue(TEXT("the whole campaign"), UTNWKStorySubsystem::Get(Play()->GetWorld())->DebugSetBeat(TEXT("E04"), EStoryBeatPhase::After, Error));
        TArray<double> Took;
        for (int32 Index = 0; Index < 20; ++Index)
        {
            TestTrue(TEXT("saved"), Saves()->SaveToSlotAsync(UTNWKSaveSubsystem::ManualSlot(1), Error));
            Took.Add(Saves()->GetLastSaveMs());
            Saves()->FlushWrites();
        }
        // By the clock on the wall, so one of them may hold a moment in which Windows ran something else: the middle one is the cost.
        Took.Sort();
        AddInfo(FString::Printf(TEXT("With %d journal events, 20 saves took %.3f to %.3f ms, the middle one %.3f"), Story().Journal().Num(), Took[0], Took.Last(), Took[10]));
        TestTrue(FString::Printf(TEXT("At the end of the story too (%.3f)"), Took[10]), Took[10] <= 1.0);
    });
    return true;
}

// ---------------------------------------------------------------------------------------------------------------

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FTNWKSavesMissionTest, "TNWK.Game.SavesMission", TNWKSavesTest::Flags)

void FTNWKSavesMissionTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
    // mission, first stage, checkpoint stage, the stage after it, words of the objective after Continue
    OutBeautifiedNames.Add(TEXT("P01"));
    OutTestCommands.Add(TEXT("P01,carry,supper,promise,Pour coffee"));
    OutBeautifiedNames.Add(TEXT("P02"));
    OutTestCommands.Add(TEXT("P02,ride,roadside,mail,"));
    OutBeautifiedNames.Add(TEXT("C1_01"));
    OutTestCommands.Add(TEXT("C1_01,plan,stop_coach,allocate,"));
}

/** Saved as the mission begins and at its checkpoint; Continue starts each of those stages again, staged from nothing. */
bool FTNWKSavesMissionTest::RunTest(const FString& Parameters)
{
    using namespace TNWKSavesTest;
    TArray<FString> Parts;
    Parameters.ParseIntoArray(Parts, TEXT(","), false);
    const FName Mission(*Parts[0]);
    const FString First = Parts[0] + TEXT(".") + Parts[1];
    const FString Checkpoint = Parts[0] + TEXT(".") + Parts[2];
    const FString After = Parts[0] + TEXT(".") + Parts[3];
    const FString Words = Parts[4];
    const TSharedRef<FScript> Run = MakeShared<FScript>(*this);
    if (!Run->Open()) { return false; }

    // The start.
    Run->NextSave(TEXT("the mission's start is saved"), [Mission]() { AutoPlay(1); Play()->DebugStartMission(Mission); }, 30.0f);
    Run->Do([this, First]() { TestEqual(TEXT("Saved at the first stage"), FString::Join(Play()->GetStagesReached(), TEXT(" ")), First); });
    Run->Do([this]() { Play()->OpenTitle(); TestTrue(TEXT("Continue from the start"), Play()->ContinueGame()); });
    Run->Until(TEXT("the mission begins again"), 25.0f, [First]() { return IsClear() && Play()->GetStagesReached().Num() == 2; });
    Run->Do([this, First]()
    {
        TestEqual(TEXT("At its first stage"), FString::Join(Play()->GetStagesReached(), TEXT(" ")), First + TEXT(" ") + First);
        TestEqual(TEXT("And nothing was written over it"), Saves()->GetNewest()[0].bBackup, false);
    });

    // On to the checkpoint by the player's own input, and a little past it, so the save has to be taken back to it.
    Run->Until(TEXT("play reaches the checkpoint"), 200.0f, [Checkpoint]() { Hurry(5.0f); return Play()->GetStagesReached().Contains(Checkpoint); });
    const TSharedRef<int32> Journal = MakeShared<int32>(0);
    Run->Do([this, Journal]()
    {
        Play()->GetWorldSettings()->SetTimeDilation(1.0f);
        Saves()->FlushWrites();
        *Journal = Story().Journal().Num();
        FStorySaveLoadResult Newest;
        FString Text;
        bool bBackup = false;
        const FStorySaveCandidate Latest = Saves()->GetNewest()[0];
        if (FStorySaveFile::Read(UTNWKSaveSubsystem::GetSlotPath(Latest.Slot, Latest.bBackup), Text, bBackup)) { Newest = FStorySaveCodec::Load(Story().ContentShared(), Text); }
        TestTrue(TEXT("The newest save is good"), Newest.bOk && Newest.World.IsValid());
        if (Newest.World.IsValid())
        {
            TestEqual(TEXT("and is the checkpoint"), Newest.World->State().Stage.ToString(), Story().State().Stage.ToString());
            TestEqual(TEXT("to the event"), Newest.World->Journal().Num(), *Journal);
        }
        TestEqual(TEXT("nothing went wrong"), FString::Join(Play()->GetProblems(), TEXT("; ")), FString());
    });
    SecondRun(*Run, *Parts[0], After, [this, Checkpoint, Journal, Words](const TMap<FString, FString>& Found)
    {
        TestEqual(TEXT("The second run starts at the checkpoint"), Found.FindRef(TEXT("stages")), Checkpoint);
        TestEqual(TEXT("with its journal and no more"), Found.FindRef(TEXT("journal")), FString::FromInt(*Journal));
        if (!Words.IsEmpty()) { TestTrue(FString::Printf(TEXT("and its scene: %s"), *Found.FindRef(TEXT("describe"))), Found.FindRef(TEXT("describe")).Contains(Words)); }
    });
    return true;
}

// ---------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKSavesBlockedTest, "TNWK.Game.SavesBlocked", TNWKSavesTest::Flags)

/** Plays P02 and C1_01 with a save always asked for: none is made in a carry, a choice, a talk, the coach stop or 1891. */
bool FTNWKSavesBlockedTest::RunTest(const FString& Parameters)
{
    using namespace TNWKSavesTest;
    const TSharedRef<FScript> Run = MakeShared<FScript>(*this);
    if (!Run->Open()) { return false; }
    struct FSeen { TMap<FString, int32> Refused; int32 Started = 0; int32 Bad = 0; FString Before; };
    const TSharedRef<FSeen> Seen = MakeShared<FSeen>();
    Run->Do([]() { AutoPlay(1); Play()->DebugStartMission(TEXT("P02")); });
    Run->Until(TEXT("the story plays to its end"), 500.0f, [this, Seen]()
    {
        Hurry(5.0f);
        const TCHAR* Why = Play()->WhyNotSave();
        const int32 Started = Saves()->GetAutosavesStarted();
        // Counted since the last frame: a save begun in a frame that was blocked before and after it was made in the wrong place.
        if (Started > Seen->Started && Why && Seen->Before == Why) { AddError(FString::Printf(TEXT("Saved during %s: %s"), Why, *Play()->Describe())); }
        Seen->Started = Started;
        Seen->Before = Why ? Why : TEXT("");
        if (Why)
        {
            ++Seen->Refused.FindOrAdd(Why);
        }
        Saves()->RequestAutosave(EStoryAutosaveReason::SafePoint);
        return Play()->IsAtEnd();
    });
    Run->Do([this, Seen]()
    {
        for (const TCHAR* Why : { TEXT("a carry"), TEXT("a choice"), TEXT("a conversation"), TEXT("a fight"), TEXT("the coach stop"), TEXT("the 1891 memory") })
        {
            TestTrue(FString::Printf(TEXT("%s was waited out (%d frames)"), Why, Seen->Refused.FindRef(Why)), Seen->Refused.FindRef(Why) > 0);
        }
        AddInfo(FString::Printf(TEXT("%d saves on the way; the most game thread one took was %.3f ms"), Saves()->GetAutosavesStarted(), Saves()->GetWorstSaveMs()));
        TestEqual(TEXT("nothing went wrong"), FString::Join(Play()->GetProblems(), TEXT("; ")), FString());
        Play()->GetWorldSettings()->SetTimeDilation(1.0f);
    });
    return true;
}

// ---------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKSavesDamagedTest, "TNWK.Game.SavesDamaged", TNWKSavesTest::Flags)

/** A cut-off, scribbled-on, empty or newer newest save: the one before it, and a plain word about it. Then none at all. */
bool FTNWKSavesDamagedTest::RunTest(const FString& Parameters)
{
    using namespace TNWKSavesTest;
    const TSharedRef<FScript> Run = MakeShared<FScript>(*this);
    if (!Run->Open()) { return false; }
    const auto Newest = []() { const FStorySaveCandidate Each = Saves()->GetNewest()[0]; return UTNWKSaveSubsystem::GetSlotPath(Each.Slot, Each.bBackup); };

    struct FHarm { const TCHAR* What; TFunction<void(FString&)> Do; const TCHAR* Says; };
    const TArray<FHarm> Harms = {
        { TEXT("cut off"), [](FString& Text) { Text.LeftInline(Text.Len() / 2); }, TEXT("could not be read") },
        { TEXT("one letter changed"), [](FString& Text) { Text.ReplaceInline(TEXT("1903-04-18"), TEXT("1903-04-19")); }, TEXT("could not be read") },
        { TEXT("empty"), [](FString& Text) { Text.Reset(); }, TEXT("could not be read") },
        { TEXT("from a newer game"), [](FString& Text) { Text.ReplaceInline(TEXT("\"schemaVersion\": 1"), TEXT("\"schemaVersion\": 2")); }, TEXT("newer version") } };

    Run->NextSave(TEXT("a first save"), []() { Play()->DebugFreeDay(TEXT("P01")); }, 30.0f);
    for (const FHarm& Harm : Harms)
    {
        Run->Until(TEXT("the day"), 20.0f, []() { return IsClear() && Play()->IsRoaming(); });
        const TSharedRef<FString> Kept = MakeShared<FString>();
        Run->NextSave(TEXT("a good save"), []() { Play()->DebugPlace(FVector2D(900, -300), 10.0f); Play()->DebugPause(); });
        Run->Do([]() { Hud()->ChooseMenuButton(0); });
        Run->Wait(0.2f);
        Run->Do([Kept, Newest]() { *Kept = Newest(); });
        Run->NextSave(TEXT("a newer one"), []() { Play()->DebugPlace(FVector2D(0, 690), -90.0f); Play()->DebugPause(); });
        Run->Do([this, Harm, Kept, Newest]()
        {
            Hud()->ChooseMenuButton(0);
            const FString Hurt = Newest();
            TestNotEqual(TEXT("two different files"), Hurt, *Kept);
            FString Text;
            FFileHelper::LoadFileToString(Text, *Hurt);
            const int32 Length = Text.Len();
            const FString Whole = Text;
            Harm.Do(Text);
            if (Harm.Says == FString(TEXT("newer version")))
            {
                // Sealed again, as the newer game would have: only its version is strange.
                const FStorySaveLoadResult Check = FStorySaveCodec::Load(Story().ContentShared(), Whole);
                TestTrue(TEXT("whole before"), Check.bOk);
                TSharedPtr<FJsonObject> Object;
                FJsonSerializer::Deserialize(TJsonReaderFactory<TCHAR>::Create(Text), Object);
                FStorySaveCodec::Reseal(Object.ToSharedRef());
                Text = FStorySaveCodec::ToText(Object.ToSharedRef());
            }
            TestTrue(FString::Printf(TEXT("%s: the file is harmed (%d characters)"), Harm.What, Length), !Text.Equals(Whole, ESearchCase::CaseSensitive));
            FFileHelper::SaveStringToFile(Text, *Hurt, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
            Play()->OpenTitle();
            TestTrue(TEXT("Continue still works"), Play()->ContinueGame());
            TestTrue(FString::Printf(TEXT("%s: and says so"), Harm.What), Hud()->IsMenuOpen() && Hud()->GetMenu()->Line.ToString().Contains(Harm.Says));
        });
        if (&Harm == &Harms[0]) { Run->Shoot(TEXT("earlier_save")); }
        Run->Do([]() { Hud()->ChooseMenuButton(0); });
        Run->Until(TEXT("the day before the harm"), 20.0f, []() { return IsClear() && Play()->IsRoaming(); });
        Run->Do([this, Harm, Kept]()
        {
            const FVector At = Amos()->GetActorLocation();
            TestTrue(FString::Printf(TEXT("%s: back where the good save was (%s)"), Harm.What, *At.ToCompactString()), FVector::Dist2D(At, FVector(900, -300, 0)) < 60.0);
            TestTrue(TEXT("the good save is still there"), IFileManager::Get().FileExists(**Kept));
        });
    }

    // Nothing left that loads: a plain page, the title again, and the files as they were.
    Run->Do([this]()
    {
        Saves()->CancelAutosave();
        Saves()->FlushWrites();
        TArray<FStorySaveCandidate> All = Saves()->GetNewest();
        for (const FStorySaveCandidate& Each : All) { FFileHelper::SaveStringToFile(TEXT("{ \"format\": "), *UTNWKSaveSubsystem::GetSlotPath(Each.Slot, Each.bBackup)); }
        Play()->OpenTitle();
        TestFalse(TEXT("Continue can't"), Play()->ContinueGame());
        TestTrue(TEXT("and says so"), Hud()->GetMenu() && Hud()->GetMenu()->Title.ToString().Contains(TEXT("could not be read")));
        Hud()->ChooseMenuButton(0);
        TestEqual(TEXT("then the title"), MenuTitle(), FString(TEXT("The Names We Keep")));
        TestEqual(TEXT("the files are left alone"), Saves()->GetNewest().Num(), All.Num());
    });
    return true;
}

// ---------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKSavesOldBuildTest, "TNWK.Game.SavesOldBuild", TNWKSavesTest::Flags)

/** Saves made by the build before autosaves (its real files, one slot, auto_1) load, lose nothing, and are not written over first. */
bool FTNWKSavesOldBuildTest::RunTest(const FString& Parameters)
{
    using namespace TNWKSavesTest;
    const TSharedRef<FScript> Run = MakeShared<FScript>(*this);
    if (!IFileManager::Get().FileExists(*FixturePath(TEXT("old-build-after-p01.json")))) { AddInfo(TEXT("Skipped: the old saves are in the source folder, not the package.")); return true; }
    struct FOld { const TCHAR* File; const TCHAR* Completed; const TCHAR* Then; bool bDay; };
    for (const FOld& Old : { FOld{ TEXT("old-build-after-p01.json"), TEXT("P01"), TEXT("Turn in for the night"), false }, FOld{ TEXT("old-build-after-p02.json"), TEXT("P02"), TEXT("Turn in for the night"), false },
        FOld{ TEXT("old-build-after-c1_01.json"), TEXT("C1_01"), TEXT("The valley is open"), true } })
    {
        if (!Run->Open()) { return false; }
        const TSharedRef<FString> Bytes = MakeShared<FString>();
        Run->Do([this, Old, Bytes]()
        {
            const FString Path = UTNWKSaveSubsystem::GetSlotPath(TEXT("auto_1"));
            IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true);
            TestTrue(TEXT("the old save is in place"), IFileManager::Get().Copy(*Path, *FixturePath(Old.File)) == COPY_OK);
            FFileHelper::LoadFileToString(*Bytes, *Path);
            Saves()->SetAutosaveThrottleForTests(1.0e18); // One save at a time from here, when this test asks.
            Play()->OpenTitle();
            TestEqual(TEXT("Continue is offered"), Hud()->GetMenu()->Buttons[0].ToString(), FString(TEXT("Continue")));
            Hud()->ChooseMenuButton(0);
        });
        Run->Until(FString::Printf(TEXT("the old save after %s goes on"), Old.Completed), 25.0f, []() { return IsClear() && !Hud()->IsMenuOpen(); });
        Run->Do([this, Old]()
        {
            TestTrue(FString::Printf(TEXT("%s: %s"), Old.Completed, *Play()->Describe()), Play()->Describe().Contains(Old.Then));
            TestEqual(TEXT("a day or its evening"), Play()->IsRoaming(), Old.bDay);
            for (const TCHAR* Mission : { TEXT("P01"), TEXT("P02"), TEXT("C1_01") })
            {
                const bool bDone = FCString::Strcmp(Mission, Old.Completed) == 0 || Story().Content().FindMission(Mission)->WindowEarliest < Story().Content().FindMission(Old.Completed)->WindowEarliest;
                TestEqual(FString::Printf(TEXT("%s is as it was"), Mission), Story().Status(Mission) == EStoryMissionStatus::Complete, bDone);
            }
            if (Old.bDay) { TestEqual(TEXT("the wages"), Story().Flag(TEXT("c1_01.wage_packets")).ToJsString(), FString(TEXT("returned"))); }
            TestEqual(TEXT("nothing went wrong"), FString::Join(Play()->GetProblems(), TEXT("; ")), FString());
        });
        if (!Old.bDay) { continue; }
        // The first two new saves go beside it; when the third replaces it there are two newer ones that load.
        for (int32 Index = 0; Index < 3; ++Index)
        {
            Run->NextSave(TEXT("a new save"), []() { Saves()->SetAutosaveThrottleForTests(0.0); Play()->DebugPause(); });
            Run->Do([this, Bytes, Index]()
            {
                Saves()->SetAutosaveThrottleForTests(1.0e18);
                Hud()->ChooseMenuButton(0);
                FString Now;
                FFileHelper::LoadFileToString(Now, *UTNWKSaveSubsystem::GetSlotPath(TEXT("auto_1")));
                const bool bThere = Now.Equals(*Bytes, ESearchCase::CaseSensitive);
                int32 Newer = 0;
                for (const TCHAR* Slot : { TEXT("auto_2"), TEXT("auto_3") })
                {
                    FString Text;
                    Newer += FFileHelper::LoadFileToString(Text, *UTNWKSaveSubsystem::GetSlotPath(Slot), FFileHelper::EHashOptions::None, FILEREAD_Silent) && FStorySaveCodec::Load(Story().ContentShared(), Text).bOk ? 1 : 0;
                }
                AddInfo(FString::Printf(TEXT("New save %d: the old one is %s, %d newer beside it"), Index + 1, bThere ? TEXT("untouched") : TEXT("replaced"), Newer));
                TestEqual(TEXT("newer saves that load"), Newer, FMath::Min(Index + 1, 2));
                TestEqual(TEXT("the old save is untouched until then"), bThere, Index < 2);
            });
            Run->Wait(0.2f);
        }
        Run->Do([this]() { TestTrue(TEXT("and Continue would take a new one"), FDateTime::UtcNow() - Saves()->GetNewest()[0].Modified < FTimespan::FromMinutes(1)); });
    }

    // New game asks before it writes over anything, and keeps to the side of the old save at first.
    Run->Do([this]()
    {
        Play()->OpenTitle();
        Hud()->ChooseMenuButton(1);
        TestEqual(TEXT("New game asks"), MenuTitle(), FString(TEXT("Begin again?")));
        TestEqual(TEXT("with the careful answer first"), Hud()->GetMenu()->FirstSelected, 0);
    });
    Run->Shoot(TEXT("begin_again"));
    Run->Do([this]()
    {
        const int32 Files = Saves()->GetNewest().Num();
        Hud()->ChooseMenuButton(0);
        TestEqual(TEXT("Keep my game goes back"), MenuTitle(), FString(TEXT("The Names We Keep")));
        TestEqual(TEXT("and nothing changed"), Saves()->GetNewest().Num(), Files);
        Hud()->ChooseMenuButton(1);
        Hud()->ChooseMenuButton(1);
    });
    Run->Until(TEXT("a new game begins"), 25.0f, []() { return Play()->GetStagesReached().Contains(TEXT("P01.carry")); });
    Run->Do([this]()
    {
        TestTrue(TEXT("with nothing done"), Story().Status(TEXT("P01")) == EStoryMissionStatus::Active);
        TestTrue(TEXT("and no place found"), UTNWKFreeRoamDirector::Get(Play())->GetMemory(TEXT("mercy")) == ETNWKPlaceMemory::Unknown);
    });
    return true;
}

// ---------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKSavesEveningTest, "TNWK.Game.SavesEvening", TNWKSavesTest::Flags)

/** Saved as a mission ends: the talk by the fire is still to come. Heard: it isn't sat through twice. Slept on: the next morning. */
bool FTNWKSavesEveningTest::RunTest(const FString& Parameters)
{
    using namespace TNWKSavesTest;
    const TSharedRef<FScript> Run = MakeShared<FScript>(*this);
    if (!Run->Open()) { return false; }
    Run->Do([]() { AutoPlay(0); Play()->DebugStartMission(TEXT("P01")); });
    Run->Until(TEXT("P01 is finished and saved"), 250.0f, []() { Hurry(5.0f); return Play()->GetPhase() == ETNWKOpeningPhase::Evening; });
    Run->Do([this]()
    {
        Play()->GetWorldSettings()->SetTimeDilation(1.0f);
        Saves()->FlushWrites();
        Play()->OpenTitle();
        TestTrue(TEXT("Continue"), Play()->ContinueGame());
    });
    Run->Until(TEXT("the fire, and the talk not yet had"), 25.0f, []() { return IsClear() && Play()->Describe().Contains(TEXT("Join Rosa and Tom")); });
    Run->NextSave(TEXT("the talk, once heard, is saved"), []() {}, 150.0f);
    Run->Do([this]()
    {
        TestTrue(TEXT("still that evening"), Play()->GetPhase() == ETNWKOpeningPhase::Evening);
        Play()->OpenTitle();
        TestTrue(TEXT("Continue again"), Play()->ContinueGame());
    });
    Run->Until(TEXT("the same evening, straight to bed"), 25.0f, []() { return IsClear() && Play()->Describe().Contains(TEXT("Turn in for the night")); });
    Run->NextSave(TEXT("sleeping saves"), []() {}, 60.0f);
    Run->Do([this]()
    {
        TestTrue(TEXT("in the morning"), Play()->GetPhase() == ETNWKOpeningPhase::Day);
        Play()->OpenTitle();
        TestTrue(TEXT("Continue once more"), Play()->ContinueGame());
    });
    Run->Until(TEXT("the morning"), 25.0f, []() { return IsClear() && Play()->IsRoaming(); });
    Run->Do([this]() { TestTrue(TEXT("Rosa is waiting"), Play()->Describe().Contains(TEXT("Rosa's wagon"))); });
    return true;
}

// ---------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKSavesNoticeTest, "TNWK.Game.SavesNotice", TNWKSavesTest::Flags)

/** A save inside P02 that doesn't say the content notice was answered: it comes before anything else, by the real keys. Then never again. */
bool FTNWKSavesNoticeTest::RunTest(const FString& Parameters)
{
    using namespace TNWKSavesTest;
    if (!FApp::CanEverRender() || !FSlateApplication::IsInitialized()) { AddInfo(TEXT("Skipped: needs a window. Run it without -nullrhi.")); return true; }
    const TSharedRef<FScript> Run = MakeShared<FScript>(*this);
    if (!Run->Open()) { return false; }
    const auto Cover = []() { return Play()->GetGameInstance()->GetSubsystem<UTNWKCoverSubsystem>(); };
    const auto Tap = [Run](const FKey& Which)
    {
        Run->Wait(2.0f); // A notice ignores keys at first.
        Run->Do([Which]() { TNWKOpeningTest::Key(Which, true, false); });
        Run->Wait(0.15f);
        Run->Do([Which]() { TNWKOpeningTest::Key(Which, false, false); });
    };
    const auto Rides = []() { return Play()->GetStagesReached().FilterByPredicate([](const FString& Stage) { return Stage == TEXT("P02.ride"); }).Num(); };

    // Automated play turns the notice off, so this mission starts without one, and its save says so.
    Run->NextSave(TEXT("P02 is saved"), []() { AutoPlay(0); Play()->DebugStartMission(TEXT("P02")); }, 30.0f);
    Run->Do([this, Cover, Rides]()
    {
        TestEqual(TEXT("P02 has begun"), Rides(), 1);
        TestEqual(TEXT("with no notice answered"), Play()->WhereNow().Notices.Num(), 0);
        Cover()->SetContentNoticesEnabled(true);
        Play()->OpenTitle();
        TestTrue(TEXT("Continue"), Play()->ContinueGame());
    });
    Run->Wait(2.0f);
    Run->Do([this, Rides]() { TestEqual(TEXT("The mission waits for the answer"), Rides(), 1); });
    Tap(EKeys::Escape);
    Run->Until(TEXT("not yet goes back to the title"), 8.0f, []() { return MenuTitle() == TEXT("The Names We Keep"); });
    Run->Do([this, Rides]()
    {
        TestEqual(TEXT("and nothing has begun"), Rides(), 1);
        TestTrue(TEXT("Continue again"), Play()->ContinueGame());
    });
    Tap(EKeys::Enter);
    Run->Until(TEXT("then P02 goes on"), 25.0f, [Rides]() { return IsClear() && Rides() == 2; });
    Run->NextSave(TEXT("another save"), []() { Saves()->RequestAutosave(EStoryAutosaveReason::Checkpoint); });
    Run->Do([this]()
    {
        TestTrue(TEXT("The answer is kept"), Play()->WhereNow().Notices.Contains(TEXT("P02")));
        Play()->OpenTitle();
        TestTrue(TEXT("Continue once more"), Play()->ContinueGame());
    });
    Run->Until(TEXT("and it isn't asked twice"), 25.0f, [Rides]() { return IsClear() && Rides() == 3; });
    Run->Do([Cover]() { Cover()->SetContentNoticesEnabled(true); });
    return true;
}

// ---------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKSavesKilledTest, "TNWK.Game.SavesKilled", TNWKSavesTest::Flags)

/** A real second process, killed while it writes one save after another. The last one it finished is never lost. -SavesKills=N for more. */
bool FTNWKSavesKilledTest::RunTest(const FString& Parameters)
{
    using namespace TNWKSavesTest;
    int32 Kills = 4;
    FParse::Value(FCommandLine::Get(), TEXT("SavesKills="), Kills);
    const TSharedRef<FScript> Run = MakeShared<FScript>(*this);
    if (!Run->Open()) { return false; }
    const TSharedRef<int32> Last = MakeShared<int32>(0);
    const FString Report = ReportPath(TEXT("killed"));
    const auto Finished = [Report]()
    {
        TArray<FString> Lines;
        FString Text;
        FFileHelper::LoadFileToString(Text, *Report, FFileHelper::EHashOptions::None, FILEREAD_AllowWrite | FILEREAD_Silent);
        Text.Left(Text.Find(TEXT("\n"), ESearchCase::CaseSensitive, ESearchDir::FromEnd)).ParseIntoArrayLines(Lines); // Whole lines only.
        return Lines.IsEmpty() ? 0 : FCString::Atoi(*Lines.Last());
    };
    for (int32 Kill = 0; Kill < Kills; ++Kill)
    {
        const TSharedRef<FProcHandle> Process = MakeShared<FProcHandle>();
        const int32 Enough = 8 + FMath::RandRange(0, 25);
        Run->Do([Process, Report, Last]()
        {
            IFileManager::Get().Delete(*Report, false, true, true);
            *Process = StartGame(TEXT("TNWK.Game.SavesSecondRun"), FString::Printf(TEXT("-SavesReport=\"%s\" -SavesWriteFrom=%d"), *Report, *Last + 1));
        });
        Run->Until(TEXT("the second run writes saves"), 120.0f, [Finished, Last, Enough]() { return Finished() >= *Last + Enough; });
        Run->Do([this, Process, Finished, Last, Kill]()
        {
            FPlatformProcess::Sleep(FMath::FRandRange(0.0f, 0.02f));
            TestTrue(TEXT("still writing when it is killed"), FPlatformProcess::IsProcRunning(*Process));
            FPlatformProcess::TerminateProc(*Process, true);
            FPlatformProcess::WaitForProc(*Process);
            FPlatformProcess::CloseProc(*Process);
            const int32 Done = Finished();
            FStorySaveRecovery Recovery;
            const FStorySaveLoadResult Back = Saves()->LoadNewest(Recovery);
            double Number = 0.0;
            const TSharedPtr<FJsonObject> Mark = Back.Physical.Entities.ReadEntity(TEXT("prop.save_number"));
            if (Mark.IsValid()) { Mark->TryGetNumberField(TEXT("n"), Number); }
            TestTrue(FString::Printf(TEXT("Kill %d: a save loads (%s)"), Kill + 1, *Back.Message), Back.bOk);
            TestTrue(FString::Printf(TEXT("Kill %d: it is the last one finished, %d, or the one after (%d)"), Kill + 1, Done, static_cast<int32>(Number)), Number >= Done && Number <= Done + 1);
            TestEqual(TEXT("and no save was left half written in a slot"), Recovery.Refused.Num(), 0);
            const bool bTemp = IFileManager::Get().FileExists(*(UTNWKSaveSubsystem::GetSlotPath(TEXT("auto_1")) + TEXT(".tmp"))) || IFileManager::Get().FileExists(*(UTNWKSaveSubsystem::GetSlotPath(TEXT("auto_2")) + TEXT(".tmp"))) || IFileManager::Get().FileExists(*(UTNWKSaveSubsystem::GetSlotPath(TEXT("auto_3")) + TEXT(".tmp")));
            AddInfo(FString::Printf(TEXT("Kill %d: %d saves finished, number %d loaded from %s%s%s"), Kill + 1, Done - *Last, static_cast<int32>(Number), *Recovery.Loaded.Slot, Recovery.Loaded.bBackup ? TEXT(" (backup)") : TEXT(""), bTemp ? TEXT("; a cut-off file was left beside the slots") : TEXT("")));
            *Last = FMath::Max(Done, static_cast<int32>(Number));
        });
    }
    Run->Do([Report]() { IFileManager::Get().Delete(*Report, false, true, true); });
    return true;
}

#endif
