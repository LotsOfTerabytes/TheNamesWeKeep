// The Names We Keep: unofficial fan concept. TNWK.Game.OpeningFight: the combat kit in the early playable, by real keys and a
// real mouse: tins on the fence, the road men, and the coach guard held up, disarmed, shot, and left alone too long.
// It needs a window or -RenderOffscreen, and saves Saved/Screenshots/Opening/f_*.png to look at.

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && !UE_BUILD_SHIPPING

#include "Camera/PlayerCameraManager.h"
#include "Combat/TNWKCombatComponent.h"
#include "Cover/TNWKCoverSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/PlatformTime.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "Opening/TNWKGreybox.h"
#include "Opening/TNWKOpeningAutoInput.h"
#include "Opening/TNWKOpeningDirector.h"
#include "Opening/TNWKOpeningFight.h"
#include "Opening/TNWKOpeningPlaces.h"
#include "Horse/TNWKHorse.h"
#include "Play/TNWKPlayHudSubsystem.h"
#include "Player/TNWKPlayerCharacter.h"
#include "Player/TNWKPlayerController.h"
#include "TNWKInputSubsystem.h"
#include "Tests/AutomationCommon.h"
#include "UnrealClient.h"
#include "Widgets/SWindow.h"
#include "Wiring/TNWKInputLayerSource.h"
#include "WorldState/StoryJournalState.h"
#include "WorldState/TNWKStorySubsystem.h"

namespace TNWKOpeningTest
{
    /** A key as the window's message loop gives it (TNWKOpeningPlaythroughTest.cpp). */
    void Key(const FKey& Which, bool bDown, bool bRepeat);
}

namespace TNWKFightTest
{
    const TCHAR* const FightMap = TEXT("/Game/Maps/Proof/L_ProofMercy?game=/Script/TNWKGame.TNWKOpeningGameMode");

    ATNWKOpeningDirector* Stage()
    {
        if (UWorld* World = AutomationCommon::GetAnyGameWorld())
        {
            for (TActorIterator<ATNWKOpeningDirector> It(World); It; ++It) { return *It; }
        }
        return nullptr;
    }
    ATNWKOpeningFight& Fight() { return *Stage()->GetFight(); }
    FTNWKCombatMachine& Machine() { return Fight().GetCombat()->GetMachine(); }
    ATNWKPlayerController& PC() { return *Cast<ATNWKPlayerController>(Stage()->GetWorld()->GetFirstPlayerController()); }
    FVector Here() { return PC().GetPlayerCharacter()->GetActorLocation(); }
    bool IsClear() { return Stage()->GetGameInstance()->GetSubsystem<UTNWKCoverSubsystem>()->GetPhase() == ETNWKCoverPhase::Clear; }

    /** A mouse button as the window gives it, in the middle of the picture. */
    void Mouse(const FKey& Which, bool bDown)
    {
        FSlateApplication& Slate = FSlateApplication::Get();
        const TSharedPtr<SWindow> Window = Stage()->GetWorld()->GetGameViewport()->GetWindow();
        if (!Window.IsValid()) { return; }
        const FVector2D At = FVector2D(Window->GetPositionInScreen()) + FVector2D(Window->GetSizeInScreen()) * 0.5;
        const FPointerEvent Event(0, At, At, bDown ? TSet<FKey>({ Which }) : TSet<FKey>(), Which, 0.0f, FModifierKeysState());
        if (bDown) { Slate.ProcessMouseButtonDownEvent(Window->GetNativeWindow(), Event); }
        else { Slate.ProcessMouseButtonUpEvent(Event); }
    }

    /** One frame of a hand on the mouse, towards a place. Answers how far off it still is, in degrees. */
    float AimAt(const FVector& Where, float MostDegrees = 9.0f)
    {
        ATNWKPlayerController& Controller = PC();
        const FTNWKInputTuning& Tuning = UTNWKInputSubsystem::Get(&Controller)->GetTuning();
        const FRotator Now = Controller.PlayerCameraManager->GetCameraRotation();
        const FRotator Want = (Where - Controller.PlayerCameraManager->GetCameraLocation()).Rotation();
        const float Yaw = static_cast<float>(FMath::FindDeltaAngleDegrees(Now.Yaw, Want.Yaw));
        const float Pitch = static_cast<float>(FMath::FindDeltaAngleDegrees(Now.Pitch, Want.Pitch));
        const auto Push = [&Controller](const FKey& Axis, float Counts)
        {
            FInputKeyEventArgs Args = FInputKeyEventArgs::CreateSimulated(Axis, IE_Axis, Counts, 1);
            Args.DeltaTime = 1.0f / 30.0f;
            Controller.InputKey(Args);
        };
        Push(EKeys::MouseX, 0.6f * FMath::Clamp(Yaw, -MostDegrees, MostDegrees) / Tuning.MouseDegreesPerCountX);
        Push(EKeys::MouseY, 0.6f * FMath::Clamp(Pitch, -MostDegrees, MostDegrees) / Tuning.MouseDegreesPerCountY);
        return FMath::Sqrt(Yaw * Yaw + Pitch * Pitch);
    }

    void Picture(const FString& Name) { FScreenshotRequest::RequestScreenshot(FPaths::ScreenShotDir() / FString::Printf(TEXT("Opening/f_%s.png"), *Name), true, false); }

    int32 Acts(FName Act)
    {
        int32 Total = 0;
        for (const FStoryEvent& Each : UTNWKStorySubsystem::Get(Stage()->GetWorld())->GetJournalState()->World().Journal())
        {
            Total += Each.Type == EStoryEventType::ConductRecorded && Each.Conduct.Act == Act ? 1 : 0;
        }
        return Total;
    }

    /** The automated player for the parts that are not the fight; the keyboard and mouse for the parts that are. */
    void LetItPlay(bool bAuto)
    {
        ATNWKPlayerController& Controller = PC();
        Stage()->GetWorldSettings()->SetTimeDilation(bAuto ? 2.0f : 1.0f);
        if (bAuto)
        {
            UTNWKOpeningAutoInput* Input = NewObject<UTNWKOpeningAutoInput>(&Controller);
            Input->Setup(Stage(), &Controller);
            Controller.SetInputSource(Input);
        }
        else { Controller.SetInputSource(NewObject<UTNWKInputLayerSource>(&Controller)); }
    }

    /** What the test is doing, and since when; a part ends by setting Next. */
    struct FScript
    {
        int32 Part = 0;
        double Since = 0.0;
        double PressedAt = 0.0;
        int32 Shots = 0;
        int32 Count = 0;
        float Turned = 0.0f;
        bool bFlag = false;
        FName Who;

        double For() const { return FPlatformTime::Seconds() - Since; }
        void Go(int32 Next)
        {
            Part = Next;
            Since = PressedAt = FPlatformTime::Seconds();
            bFlag = false;
        }
        /** At most this often. */
        bool Every(double Seconds)
        {
            if (FPlatformTime::Seconds() - PressedAt < Seconds) { return false; }
            PressedAt = FPlatformTime::Seconds();
            return true;
        }
    };

    const FTNWKFoe* GuardFoe()
    {
        const FTNWKCombatTarget* Man = Machine().GetTargets().FindByPredicate([](const FTNWKCombatTarget& Each) { return Each.Class == FName(TEXT("security")); });
        return Man ? Fight().GetFoes().Find(Man->Id) : nullptr;
    }

    /** The dry pass, well up it: flat, empty and long. */
    FVector Ground(double X, double Y) { return FTNWKOpeningPlaces::Pass + FVector(X, 7000.0 + Y, 0); }

    void Crate(double X, double Y, const FVector& Size)
    {
        ATNWKGreyboxSet* Box = Stage()->GetWorld()->SpawnActor<ATNWKGreyboxSet>(Ground(X, Y), FRotator::ZeroRotator);
        Box->Add(TNWKGreybox::EShape::Cube, FVector(0, 0, Size.Z * 0.5), Size, TNWKGreybox::PaleWood, FRotator::ZeroRotator, true);
    }

    /** Amos at the near end, whoever it is up the road, and something for each of them to stand behind. */
    void SetGuns(bool bCrateForAmos, int32 Many, float Nerve, bool bFriend)
    {
        PC().GetPlayerCharacter()->SetActorLocationAndRotation(Ground(0, 0) + FVector(0, 0, 92), FRotator(0, 90, 0), false, nullptr, ETeleportType::TeleportPhysics);
        if (bCrateForAmos) { Crate(0, 100, FVector(170, 60, 92)); }
        const FVector2D Spots[] = { { -330, 1500 }, { 380, 1750 }, { 60, 2250 }, { -640, 2000 }, { 760, 2300 } };
        const TCHAR* Names[] = { TEXT("suit"), TEXT("suit_2"), TEXT("suit_3"), TEXT("suit_4"), TEXT("road_man") };
        TArray<FTNWKGunman> Foes;
        for (int32 Index = 0; Index < Many; ++Index)
        {
            const FVector2D At = Spots[Index];
            Crate(At.X, At.Y, FVector(150, 60, Index == 1 ? 190 : 92)); // One of them has to lean out round his.
            FTNWKGunman& Man = Foes.AddDefaulted_GetRef();
            Man.Who = Names[Index];
            Man.At = Ground(At.X * 1.6, At.Y + 900.0);
            Man.Cover = { Ground(At.X, At.Y + 75.0) };
            Man.After = 0.9f * Index;
            Man.bShotgun = Index == 2;
            Man.Nerve = Nerve < 0.0f ? 0.3f + 0.35f * Index : Nerve;
        }
        FTNWKGunfightRules Rules;
        if (bFriend)
        {
            ATNWKGreyboxPerson* Silas = Fight().DebugPerson(TEXT("silas"));
            Silas->SetActorHiddenInGame(false);
            Silas->Place(Ground(-330, 60), 90.0f);
            Rules.Friends = { TEXT("silas") };
        }
        Fight().DebugGunfight(Foes, Rules);
    }

    const FTNWKGunHand* Showing()
    {
        const FTNWKGunHand* Best = nullptr;
        for (const FTNWKGunHand& Hand : Fight().GetGunfight().GetHands())
        {
            if ((Hand.IsUp() || Hand.Act == ETNWKGunAct::Moving) && (!Best || Hand.Away < Best->Away)) { Best = &Hand; }
        }
        return Best;
    }

    ATNWKGreyboxPerson* NearestRoadMan()
    {
        ATNWKGreyboxPerson* Best = nullptr;
        for (const TCHAR* Who : { TEXT("road_man"), TEXT("road_man_2") })
        {
            ATNWKGreyboxPerson* Man = Fight().DebugPerson(Who);
            if (!Fight().IsStillFighting(Who)) { continue; }
            if (!Best || FVector::Dist2D(Man->GetActorLocation(), Here()) < FVector::Dist2D(Best->GetActorLocation(), Here())) { Best = Man; }
        }
        return Best;
    }
}

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FTNWKOpeningFightTest, "TNWK.Game.OpeningFight", EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

void FTNWKOpeningFightTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
    for (const TCHAR* Each : { TEXT("Fence"), TEXT("Road"), TEXT("RoadLost"), TEXT("GuardHeldUp"), TEXT("GuardDisarmed"), TEXT("GuardShot"), TEXT("Guns"), TEXT("GunsLost"), TEXT("GunsAuto"), TEXT("Saddle"), TEXT("Neighbours") })
    {
        OutBeautifiedNames.Add(Each);
        OutTestCommands.Add(Each);
    }
}

bool FTNWKOpeningFightTest::RunTest(const FString& Which)
{
    using namespace TNWKFightTest;
    using TNWKOpeningTest::Key;
    if (!FApp::CanEverRender() || !FSlateApplication::IsInitialized()) { AddInfo(TEXT("Skipped: needs a window. Run it without -nullrhi.")); return true; }
    if (!AutomationOpenMap(FightMap, true)) { AddError(TEXT("The opening map did not open.")); return false; }
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f));
    const TSharedRef<FScript> Run = MakeShared<FScript>();
    const auto Tap = [](const FKey& Button) { Key(Button, true, false); Key(Button, false, false); };
    const auto Click = [Run](double Every)
    {
        // Down on one frame, up on a later one, as a finger does it.
        const double Since = FPlatformTime::Seconds() - Run->PressedAt;
        if (Run->bFlag && Since > 0.08) { Mouse(EKeys::LeftMouseButton, false); Run->bFlag = false; return false; }
        if (!Run->bFlag && Since > Every) { Mouse(EKeys::LeftMouseButton, true); Run->bFlag = true; Run->PressedAt = FPlatformTime::Seconds(); return true; }
        return false;
    };

    if (Which == TEXT("Fence"))
    {
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Run]() { Stage()->DebugFreeDay(TEXT("P02")); Run->Go(0); }));
        ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Run, Tap, Click]()
        {
            const FVector Rail = ATNWKOpeningFight::BottlePlace();
            const auto Prompt = []() { const TOptional<FTNWKPlayPrompt>& Up = Stage()->GetGameInstance()->GetSubsystem<UTNWKPlayHudSubsystem>()->GetPrompt(); return Up.IsSet() ? Up->Verb.ToString() : FString(); };
            if (Run->For() > 60.0) { AddError(FString::Printf(TEXT("Stuck in part %d"), Run->Part)); return true; }
            switch (Run->Part)
            {
            case 0: // The yard, with Archie in it.
                if (!IsClear() || Run->For() < 6.0) { return false; }
                AddInfo(FString::Printf(TEXT("Mouse captured: %d"), Stage()->GetWorld()->GetGameViewport()->Viewport->HasMouseCapture()));
                Stage()->DebugPlace(FVector2D(100, -300), 90.0f);
                Run->Go(1);
                return false;
            case 1:
                if (Run->For() < 1.0) { return false; }
                if (!Run->bFlag) { Mouse(EKeys::RightMouseButton, true); Run->bFlag = true; }
                if (Run->For() < 2.2) { return false; }
                TestTrue(TEXT("The button is felt"), PC().GetLastInputFrame().bAimActive);
                TestTrue(TEXT("Nobody draws with Archie in the yard"), Machine().GetStance() == ETNWKWeaponStance::Holstered);
                Picture(TEXT("near_archie"));
                Run->Go(2);
                return false;
            case 2:
                if (Run->For() < 0.3) { return false; }
                Mouse(EKeys::RightMouseButton, false);
                Stage()->DebugPlace(FVector2D(Rail.X, Rail.Y + 130.0), -90.0f);
                Run->Go(3);
                return false;
            case 3:
                if (Run->For() < 1.5) { return false; }
                TestTrue(FString::Printf(TEXT("Something to do at the rail (%s)"), *Prompt()), Prompt().StartsWith(TEXT("Stand some")));
                Tap(EKeys::E);
                Run->Go(4);
                return false;
            case 4:
                if (Run->For() < 0.5) { return false; }
                TestEqual(TEXT("Five on the rail"), Fight().NumStandingBottles(), 5);
                Stage()->DebugPlace(FVector2D(Rail.X, Rail.Y + 720.0), -90.0f);
                Run->Go(5);
                return false;
            case 5:
                if (Run->For() < 0.8) { return false; }
                Picture(TEXT("hip"));
                Run->Go(6);
                return false;
            case 6:
                if (Run->For() < 0.3) { return false; }
                Mouse(EKeys::RightMouseButton, true);
                Run->Go(7);
                return false;
            case 7:
                AimAt(Fight().GetBottle(0));
                if (Run->For() < 1.4) { return false; }
                TestTrue(TEXT("Drawn and raised"), Machine().GetStance() == ETNWKWeaponStance::Aimed);
                TestEqual(TEXT("Five in the chambers"), Machine().GetLoaded(), 5);
                Picture(TEXT("aim"));
                Run->Go(8);
                return false;
            case 8:
            {
                // One after another, loading when it clicks empty.
                int32 Next = 0;
                while (Next < 5 && Fight().GetBottle(Next).IsZero()) { ++Next; }
                if (Next == 5)
                {
                    if (Run->bFlag) { Mouse(EKeys::LeftMouseButton, false); }
                    TestEqual(TEXT("All five down"), Fight().NumDownBottles(), 5);
                    AddInfo(FString::Printf(TEXT("%d shots for five"), Run->Shots));
                    TestTrue(TEXT("By aim, not by luck"), Run->Shots <= 8);
                    Picture(TEXT("five"));
                    Run->Go(17);
                    return false;
                }
                const float Off = AimAt(Fight().GetBottle(Next), 6.0f);
                if (Run->Shots == 3 && Run->Turned == 0.0f && FPlatformTime::Seconds() - Run->PressedAt > 0.18) { Picture(TEXT("smoke")); Run->Turned = 1.0f; }
                if (Run->bFlag) { Click(0.0); return false; }
                if (Machine().GetLoaded() == 0)
                {
                    if (Run->Every(5.0)) { Tap(EKeys::R); }
                    return false;
                }
                if (Off < 0.12f && Click(0.9))
                {
                    ++Run->Shots;
                    if (Run->Shots == 2) { Picture(TEXT("shot")); }
                }
                return false;
            }
            case 17: // And one into the fence, to see what a miss does.
                AimAt(Rail + FVector(-110.0, 0, 84), 6.0f);
                if (Machine().GetLoaded() == 0)
                {
                    if (Run->Every(6.0) || Run->Count != 17) { Run->Count = 17; Tap(EKeys::R); }
                    if (Run->For() > 1.2 && Run->Count == 17 && Run->Turned == 1.0f) { Picture(TEXT("loading")); Run->Turned = 2.0f; }
                    return false;
                }
                if (Run->For() < 3.0 || AimAt(Rail + FVector(-110.0, 0, 84), 6.0f) > 0.3f) { return false; }
                Mouse(EKeys::LeftMouseButton, true);
                Run->Go(18);
                return false;
            case 18:
                if (!Run->bFlag && Run->For() > 0.12) { Mouse(EKeys::LeftMouseButton, false); Picture(TEXT("impact")); Run->bFlag = true; }
                if (Run->For() < 0.9) { return false; }
                Picture(TEXT("impact_mark"));
                Run->Go(9);
                return false;
            case 9:
                if (Run->For() < 0.6) { return false; }
                Mouse(EKeys::RightMouseButton, false);
                Run->Count = Machine().GetLoaded();
                Tap(EKeys::R);
                Run->Go(10);
                return false;
            case 10:
                if (Run->For() < 2.2) { return false; }
                TestTrue(TEXT("One press loads several"), Machine().GetLoaded() > Run->Count + 1 || Machine().GetLoaded() == 6);
                TestTrue(TEXT("Out, and lowered"), Machine().GetStance() == ETNWKWeaponStance::Lowered);
                Picture(TEXT("lowered"));
                Stage()->DebugPlace(FVector2D(Rail.X, Rail.Y + 130.0), -90.0f);
                Run->Go(11);
                return false;
            case 11:
                if (Run->For() < 1.2) { return false; }
                TestTrue(FString::Printf(TEXT("They can go back up (%s)"), *Prompt()), Prompt().StartsWith(TEXT("Set them up")));
                Tap(EKeys::E);
                Run->Go(12);
                return false;
            case 12:
                if (Run->For() < 0.5) { return false; }
                TestEqual(TEXT("Five on the rail again"), Fight().NumStandingBottles(), 5);
                TestEqual(TEXT("And nothing remembered"), Fight().NumDownBottles(), 0);
                {
                    // Now somebody Amos lives with: Silas, by the corral.
                    const FVector Silas = Fight().DebugPerson(TEXT("silas"))->GetActorLocation();
                    Stage()->DebugPlace(FVector2D(Silas.X, Silas.Y - 520.0), 90.0f);
                }
                Mouse(EKeys::RightMouseButton, true);
                Run->Go(13);
                return false;
            case 13:
                AimAt(Fight().DebugPerson(TEXT("silas"))->GetActorLocation() + FVector(0, 0, 122));
                if (Run->For() < 1.8 || Machine().GetLoaded() < 6) { return false; }
                Run->Count = Machine().GetLoaded();
                TestTrue(TEXT("The sights know him"), Fight().GetCombat()->IsOnProtected());
                TestTrue(TEXT("And the muzzle goes down"), Machine().GetStance() == ETNWKWeaponStance::Lowered);
                Picture(TEXT("protected"));
                Run->Go(14);
                return false;
            case 14:
                AimAt(Fight().DebugPerson(TEXT("silas"))->GetActorLocation() + FVector(0, 0, 122));
                if (Run->For() < 2.2)
                {
                    if (Run->For() > 0.4) { Click(0.5); }
                    return false;
                }
                if (Run->bFlag) { Mouse(EKeys::LeftMouseButton, false); }
                TestEqual(TEXT("The trigger does nothing"), Machine().GetLoaded(), Run->Count);
                TestEqual(TEXT("Nothing for the record"), Acts(TEXT("assault")) + Acts(TEXT("threaten")) + Acts(TEXT("kill")), 0);
                Mouse(EKeys::RightMouseButton, false);
                Run->Go(15);
                return false;
            case 15:
                if (Run->For() < 0.4) { return false; }
                Tap(EKeys::X);
                Run->Go(16);
                return false;
            default:
                if (Run->For() < 0.5) { return false; }
                TestTrue(TEXT("Put away"), Machine().GetStance() == ETNWKWeaponStance::Holstered);
                for (const FString& Problem : Stage()->GetProblems()) { AddError(Problem); }
                return true;
            }
        }));
        return true;
    }

    if (Which.StartsWith(TEXT("Guns")))
    {
        const bool bAuto = Which == TEXT("GunsAuto");
        const bool bLose = Which == TEXT("GunsLost");
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Run, bAuto]()
        {
            Stage()->SetAutoPlay(bAuto ? 0 : INDEX_NONE, false);
            Stage()->DebugStartMission(TEXT("C1_01"));
            Run->Go(0);
        }));
        ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Run, Tap, Click, bAuto, bLose]()
        {
            if (Run->For() > 100.0) { AddError(FString::Printf(TEXT("Stuck in part %d: %s"), Run->Part, *Stage()->Describe())); return true; }
            const FTNWKGunfight& Guns = Fight().GetGunfight();
            const FTNWKGunHand* Up = Showing();
            const FTNWKCombatTarget* Him = Up ? Machine().FindTarget(Up->TargetId) : nullptr;
            switch (Run->Part)
            {
            case 0:
                if (!IsClear() || Run->For() < 5.0) { return false; }
                SetGuns(!bLose, bAuto ? 5 : 3, bAuto ? 0.9f : bLose ? 1.0f : -1.0f, !bLose && !bAuto);
                if (bAuto) { LetItPlay(true); }
                Run->Turned = static_cast<float>(Stage()->GetWorld()->GetTimeSeconds());
                Run->Go(bAuto ? 20 : bLose ? 10 : 1);
                return false;

            // Behind his crate: he gets down by himself, and they have to come up to shoot.
            case 1:
                if (Him) { AimAt(Him->Location + FVector(0, 0, 100)); }
                if (Up && Up->Act == ETNWKGunAct::Levelled && !Run->bFlag) { Picture(TEXT("guns_low")); Run->bFlag = true; }
                if (Run->For() < 7.0) { return false; }
                TestTrue(TEXT("He is down behind it"), Fight().IsAmosLow());
                TestTrue(TEXT("They came in"), Guns.GetHands().Num() == 3 && Guns.GetHands()[0].Act != ETNWKGunAct::Waiting);
                Mouse(EKeys::RightMouseButton, true);
                Run->Go(2);
                return false;
            case 2:
                if (!Fight().IsOn())
                {
                    if (Run->bFlag) { Mouse(EKeys::LeftMouseButton, false); }
                    Mouse(EKeys::RightMouseButton, false);
                    AddInfo(FString::Printf(TEXT("Over in %.0f s with %d shots; %d threatened, %d wounded, %d killed"), Run->For(), Run->Shots, Acts(TEXT("threaten")), Acts(TEXT("assault")), Acts(TEXT("kill"))));
                    TestEqual(TEXT("All of them out of it"), Guns.NumOut(), 3);
                    TestEqual(TEXT("Without starting again"), Stage()->GetRestarts(), 0);
                    TestEqual(TEXT("Nobody had to die"), Acts(TEXT("kill")), 0);
                    Picture(TEXT("guns_over"));
                    Run->Go(3);
                    return false;
                }
                if (Run->Count == 1 && Run->Every(0.25)) { Picture(TEXT("guns_smoke")); Run->Count = 2; }
                if (Run->bFlag) { Click(0.0); return false; }
                if (!Him) { return false; }
                {
                    const float Off = AimAt(Him->Location + FVector(0, 0, 84), 7.0f); // The body, and low.
                    if (Up->Act == ETNWKGunAct::Levelled && Run->Turned > 0.0f && Off < 2.0f) { Picture(TEXT("guns_aim")); Run->Turned = 0.0f; return false; }
                    if (Machine().GetLoaded() == 0) { if (Run->Every(5.0)) { Tap(EKeys::R); } return false; }
                    if (Machine().GetAimedAt() == Up->TargetId && Machine().GetStance() == ETNWKWeaponStance::Aimed && Click(0.9))
                    {
                        if (++Run->Shots == 1) { Run->Count = 1; }
                    }
                }
                return false;
            case 3:
                if (Run->For() < 1.0) { return false; }
                for (const FString& Problem : Stage()->GetProblems()) { AddError(Problem); }
                return true;

            // In the open with his hands in his pockets.
            case 10:
                if (Guns.GetHurt() > 0.45f && !Run->bFlag && Run->Every(0.35)) { Picture(TEXT("guns_hurt")); Run->bFlag = true; }
                if (!Fight().HasLost() && Stage()->GetRestarts() == 0) { return false; }
                AddInfo(FString::Printf(TEXT("Down after %.0f s"), Run->For()));
                TestTrue(TEXT("Not before there was time to do something"), Run->For() > 8.0);
                Run->Go(11);
                return false;
            case 11:
                if (Stage()->GetRestarts() == 0) { return false; }
                if (Run->Count == 0) { Picture(TEXT("guns_card")); Run->Count = 1; }
                if (!IsClear() || Run->For() < 4.0) { return false; }
                TestEqual(TEXT("Started again once"), Stage()->GetRestarts(), 1);
                TestFalse(TEXT("With nobody shooting"), Fight().IsOn());
                TestFalse(TEXT("And Amos on his feet"), Fight().HasLost());
                for (const FString& Problem : Stage()->GetProblems()) { AddError(Problem); }
                return true;

            default:
                if (Fight().IsOn()) { return false; }
                {
                    const float Took = static_cast<float>(Stage()->GetWorld()->GetTimeSeconds()) - Run->Turned;
                    AddInfo(FString::Printf(TEXT("The automated player beat five bold ones in %.0f s of play"), Took));
                    TestTrue(FString::Printf(TEXT("Under twenty-five seconds (%.1f)"), Took), Took < 25.0f);
                    TestEqual(TEXT("On his feet"), Stage()->GetRestarts(), 0);
                }
                LetItPlay(false);
                return true;
            }
        }));
        ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.7f));
        return true;
    }

    if (Which == TEXT("Saddle") || Which == TEXT("Neighbours"))
    {
        const bool bSaddle = Which == TEXT("Saddle");
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Run]() { Stage()->DebugFreeDay(TEXT("C1_02")); Run->Go(0); }));
        ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Run, Tap, Click, bSaddle]()
        {
            if (Run->For() > 60.0) { AddError(FString::Printf(TEXT("Stuck in part %d"), Run->Part)); return true; }
            switch (Run->Part)
            {
            case 0:
                if (!IsClear() || Run->For() < 6.0) { return false; }
                if (bSaddle)
                {
                    Stage()->DebugMount();
                    Stage()->DebugPlace(FVector2D(-5200, -3600), 180.0f);
                }
                else
                {
                    const FVector Rosa = Fight().DebugPerson(TEXT("rosa"))->GetActorLocation();
                    Stage()->DebugPlace(FVector2D(Rosa.X - 420.0, Rosa.Y - 330.0), 40.0f);
                }
                Run->Go(1);
                return false;
            case 1:
                if (Run->For() < 1.5) { return false; }
                Mouse(EKeys::RightMouseButton, true);
                Run->Go(2);
                return false;
            case 2:
                if (!bSaddle) { AimAt(Fight().DebugPerson(TEXT("rosa"))->GetActorLocation() + FVector(0, 260, 10)); }
                if (Run->For() < 1.6) { return false; }
                TestTrue(TEXT("Out and raised"), Machine().GetStance() == ETNWKWeaponStance::Aimed);
                TestEqual(TEXT("In the saddle"), PC().GetPlayerCharacter()->GetHorse() != nullptr, bSaddle);
                Run->Count = Machine().GetLoaded();
                if (bSaddle) { Picture(TEXT("saddle_aim")); }
                Run->Go(3);
                return false;
            case 3:
                if (Run->For() < 0.3) { return false; }
                Mouse(EKeys::LeftMouseButton, true);
                Run->Go(4);
                return false;
            case 4:
                if (!Run->bFlag && Run->For() > 0.1) { Mouse(EKeys::LeftMouseButton, false); Run->bFlag = true; }
                if (Run->For() < 0.45) { return false; }
                TestEqual(TEXT("One round gone"), Machine().GetLoaded(), Run->Count - 1);
                Picture(bSaddle ? TEXT("saddle_shot") : TEXT("neighbours"));
                Mouse(EKeys::RightMouseButton, false);
                Run->Go(5);
                return false;
            case 5:
                // At a gallop he can't load; standing, he can.
                if (!bSaddle)
                {
                    if (Run->For() < 4.0) { return false; }
                    TestEqual(TEXT("Nothing on the record"), Acts(TEXT("assault")) + Acts(TEXT("threaten")), 0);
                    for (const FString& Problem : Stage()->GetProblems()) { AddError(Problem); }
                    return true;
                }
                if (Run->For() < 0.2) { return false; }
                Key(EKeys::W, true, false);
                Key(EKeys::LeftShift, true, false);
                Run->Go(6);
                return false;
            case 6:
                if (PC().GetPlayerCharacter()->GetHorse()->GetVelocity().Size2D() < 620.0 && Run->For() < 8.0) { return false; }
                TestTrue(FString::Printf(TEXT("Galloping (%.0f)"), PC().GetPlayerCharacter()->GetHorse()->GetVelocity().Size2D()), PC().GetPlayerCharacter()->GetHorse()->GetVelocity().Size2D() > 600.0);
                Run->Count = Machine().GetLoaded();
                Tap(EKeys::R);
                Run->Go(7);
                return false;
            case 7:
                if (Run->For() < 1.4) { return false; }
                TestEqual(TEXT("No loading at a gallop"), Machine().GetLoaded(), Run->Count);
                Key(EKeys::W, false, false);
                Key(EKeys::LeftShift, false, false);
                Run->Go(8);
                return false;
            case 8:
                if (Run->For() < 3.5) { return false; }
                Tap(EKeys::R);
                Run->Go(9);
                return false;
            default:
                if (Run->For() < 1.6) { return false; }
                TestTrue(TEXT("Standing, he can"), Machine().GetLoaded() > Run->Count);
                for (const FString& Problem : Stage()->GetProblems()) { AddError(Problem); }
                return true;
            }
        }));
        return true;
    }

    const bool bRoad = Which.StartsWith(TEXT("Road"));
    const FName Mission = bRoad ? FName(TEXT("P02")) : FName(TEXT("C1_01"));
    const int32 Option = bRoad || Which == TEXT("GuardDisarmed") ? 1 : 0;
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([Run, Mission, Option]()
    {
        Stage()->SetAutoPlay(Option, false);
        Stage()->DebugStartMission(Mission);
        LetItPlay(true);
        Run->Go(0);
    }));

    if (Which == TEXT("RoadLost"))
    {
        // Hands in his pockets: down in the end, and back before the log with the same choice to make.
        ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Run]()
        {
            if (Run->For() > 150.0) { AddError(FString::Printf(TEXT("Stuck in part %d: %s"), Run->Part, *Stage()->Describe())); return true; }
            switch (Run->Part)
            {
            case 0:
                if (!Fight().IsOn()) { return false; }
                LetItPlay(false);
                Run->Go(1);
                return false;
            case 1:
                if (Stage()->GetRestarts() == 0) { return false; }
                AddInfo(FString::Printf(TEXT("%d blows, %.0f s"), Fight().GetBlows().Y, Run->For()));
                LetItPlay(true);
                Run->Go(2);
                return false;
            default:
                if (!Stage()->GetStagesReached().Contains(TEXT("P02.mail"))) { return false; }
                TestEqual(TEXT("Once was enough"), Stage()->GetRestarts(), 1);
                for (const FString& Problem : Stage()->GetProblems()) { AddError(Problem); }
                return true;
            }
        }));
        return true;
    }
    if (bRoad)
    {
        ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Run, Tap, Click]()
        {
            if (Run->For() > 150.0) { AddError(FString::Printf(TEXT("Stuck in part %d: %s"), Run->Part, *Stage()->Describe())); return true; }
            ATNWKGreyboxPerson* Man = Run->Part > 0 ? NearestRoadMan() : nullptr;
            const double Away = Man ? FVector::Dist2D(Man->GetActorLocation(), Here()) : 1.0e6;
            if (Man) { AimAt(Man->GetActorLocation() + FVector(0, 0, 118)); }
            switch (Run->Part)
            {
            case 0:
                if (!Fight().IsOn()) { return false; }
                LetItPlay(false);
                Run->Go(1);
                return false;
            case 1: // Guard up and let them come.
                if (!Run->bFlag && Run->For() > 0.4) { Mouse(EKeys::RightMouseButton, true); Run->bFlag = true; Picture(TEXT("road_start")); }
                if (Run->Count == 0 && Man)
                {
                    const FTNWKFoe* Foe = Fight().GetFoes().Find(Fight().GetFoes().GetTurn());
                    if (Foe && Foe->Act == ETNWKFoeAct::WindUp && Foe->Seconds > 0.45f) { Picture(TEXT("road_windup")); Run->Count = 1; }
                }
                if (Run->Count == 1)
                {
                    const FTNWKFoe* Foe = Fight().GetFoes().Find(Fight().GetFoes().GetTurn());
                    if (Foe && Foe->Act == ETNWKFoeAct::Strike && Foe->Seconds > 0.05f) { Picture(TEXT("road_strike")); Run->Count = 2; }
                }
                if (Fight().GetBlows().X == 0 && Run->For() < 14.0) { return false; }
                TestTrue(TEXT("A raised guard stops a blow"), Fight().GetBlows().X > 0);
                TestTrue(TEXT("The revolver stays where it is"), Machine().GetStance() == ETNWKWeaponStance::Holstered);
                Picture(TEXT("road_block"));
                Mouse(EKeys::RightMouseButton, false);
                Run->Go(2);
                return false;
            case 2: // Take hold of one.
                if (Man && Away > 118.0) { Key(EKeys::W, true, false); }
                else { Key(EKeys::W, false, false); }
                if (Man && Away < 135.0 && !Run->bFlag && Run->Every(0.3)) { Mouse(EKeys::LeftMouseButton, true); Run->bFlag = true; }
                if (Run->bFlag && Machine().GetPhase() == ETNWKMovePhase::Holding && Machine().GetMove() == ETNWKCombatMove::Grapple)
                {
                    Run->Go(3);
                    return false;
                }
                if (Run->bFlag && FPlatformTime::Seconds() - Run->PressedAt > 2.5) { Mouse(EKeys::LeftMouseButton, false); Run->bFlag = false; Run->PressedAt = FPlatformTime::Seconds(); } // Missed him: again.
                return false;
            case 3:
                Key(EKeys::W, false, false);
                if (Run->For() < 0.7) { return false; }
                if (!Run->bFlag) { Picture(TEXT("road_hold")); Run->bFlag = true; }
                if (Run->For() < 1.0) { return false; }
                TestTrue(TEXT("Held"), Machine().FindTarget(Machine().GetMoveTarget()) && Machine().FindTarget(Machine().GetMoveTarget())->Posture == ETNWKPosture::Held);
                Mouse(EKeys::LeftMouseButton, false);
                Run->Go(4);
                return false;
            case 4: // And shove until they have had enough.
                if (!Fight().IsOn())
                {
                    Key(EKeys::W, false, false);
                    if (Run->bFlag) { Mouse(EKeys::LeftMouseButton, false); }
                    AddInfo(FString::Printf(TEXT("%d blows met, %d taken, over in %.0f s"), Fight().GetBlows().X, Fight().GetBlows().Y, Run->For()));
                    TestEqual(TEXT("Nobody was killed"), Acts(TEXT("kill")), 0);
                    TestEqual(TEXT("Without starting again"), Stage()->GetRestarts(), 0);
                    Picture(TEXT("road_run"));
                    Run->Go(5);
                    return false;
                }
                if (!Man) { return false; }
                Key(EKeys::W, Away > 120.0, false);
                if (Fight().GetPosture(TEXT("road_man")) == ETNWKPosture::HandsUp && Run->Count < 3) { Picture(TEXT("road_enough")); Run->Count = 3; }
                if (Machine().GetMove() == ETNWKCombatMove::Shove && Machine().GetPhase() == ETNWKMovePhase::Recovery && Run->Shots == 0) { Picture(TEXT("road_shove")); Run->Shots = 1; }
                if (Run->bFlag || Away < 140.0) { Click(0.75); }
                return false;
            case 5:
                if (Run->For() < 1.0) { return false; }
                LetItPlay(true);
                Run->Go(6);
                return false;
            default:
                if (!Stage()->GetStagesReached().Contains(TEXT("P02.mail"))) { return false; }
                for (const FString& Problem : Stage()->GetProblems()) { AddError(Problem); }
                return true;
            }
        }));
        return true;
    }

    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Run, Tap, Click, Which]()
    {
        const FName Guard(TEXT("guard"));
        if (Run->For() > 170.0) { AddError(FString::Printf(TEXT("Stuck in part %d: %s"), Run->Part, *Stage()->Describe())); return true; }
        const FVector Him = Fight().DebugPerson(Guard)->GetActorLocation();
        const auto Finish = [Run]() { LetItPlay(true); Run->Go(20); };
        switch (Run->Part)
        {
        case 0:
            if (!Fight().IsOn()) { return false; }
            LetItPlay(false);
            Run->Go(Which == TEXT("GuardHeldUp") ? 1 : Which == TEXT("GuardDisarmed") ? 8 : 12);
            return false;

        // Left alone, he picks it up and uses it.
        case 1:
            AimAt(Him + FVector(0, 0, 120));
            if (const FTNWKFoe* Foe = GuardFoe())
            {
                if (Foe->Act == ETNWKFoeAct::Reaching && Run->Count == 0 && Foe->Seconds > 1.0f) { Picture(TEXT("guard_reach")); Run->Count = 1; }
                if (Foe->Act == ETNWKFoeAct::Levelled && Run->Count == 1 && Foe->Seconds > 0.6f) { Picture(TEXT("guard_level")); Run->Count = 2; }
            }
            if (!Fight().GetFoes().IsPlayerDown()) { return false; }
            Run->Go(2);
            return false;
        case 2:
            if (!Run->bFlag && Run->For() > 0.22) { Picture(TEXT("guard_down")); Run->bFlag = true; }
            if (Stage()->GetRestarts() == 0) { return false; }
            LetItPlay(true);
            Run->Go(3);
            return false;
        case 3: // Back at the checkpoint, and stopped again.
            if (Run->For() < 3.0 || !Fight().IsOn()) { return false; }
            TestEqual(TEXT("Started again once"), Stage()->GetRestarts(), 1);
            TestTrue(TEXT("Amos is on his feet"), !Fight().GetFoes().IsPlayerDown());
            LetItPlay(false);
            Mouse(EKeys::RightMouseButton, true);
            Run->Go(4);
            return false;

        // At gunpoint he gives up, and stays given up.
        case 4:
            AimAt(Him + FVector(0, 0, 120));
            if (Run->Count == 2 && Run->For() > 1.6) { Picture(TEXT("guard_gunpoint")); Run->Count = 3; }
            if (Fight().GetPosture(Guard) != ETNWKPosture::HandsUp) { return false; }
            AddInfo(FString::Printf(TEXT("He gave up in %.1f s"), Run->For()));
            TestEqual(TEXT("Without a shot"), Machine().GetLoaded(), 5);
            Run->Go(5);
            return false;
        case 5:
            AimAt(Him + FVector(0, 0, 120));
            if (Run->For() < 1.0) { return false; }
            Picture(TEXT("guard_hands_up"));
            Mouse(EKeys::RightMouseButton, false);
            Run->Go(6);
            return false;
        case 6:
            if (Run->For() < 5.0) { return false; }
            TestTrue(TEXT("He keeps them up with nobody aiming"), Fight().GetPosture(Guard) == ETNWKPosture::HandsUp);
            TestEqual(TEXT("A threat is on the record"), Acts(TEXT("threaten")), 1);
            TestEqual(TEXT("Nobody hurt"), Acts(TEXT("assault")) + Acts(TEXT("kill")), 0);
            Finish();
            return false;

        // Walked up to, and relieved of it.
        case 8:
        {
            AimAt(Him + FVector(0, 0, 110));
            const double Away = FVector::Dist2D(Him, Here());
            Key(EKeys::W, Away > 118.0, false);
            if (Away < 132.0 && Run->Every(0.5)) { Tap(EKeys::R); }
            const FTNWKCombatTarget* Target = Machine().GetTargets().FindByPredicate([](const FTNWKCombatTarget& Each) { return Each.Class == FName(TEXT("security")); });
            if (Target && Target->bArmed) { return false; }
            Key(EKeys::W, false, false);
            Picture(TEXT("guard_disarm"));
            TestTrue(TEXT("The revolver stayed in its holster"), Machine().GetStance() == ETNWKWeaponStance::Holstered);
            Run->Go(9);
            return false;
        }
        case 9:
            if (Run->For() < 2.5) { return false; }
            TestTrue(TEXT("With nothing in his hands he gives up"), Fight().GetPosture(Guard) == ETNWKPosture::HandsUp);
            TestEqual(TEXT("Nothing on the record"), Acts(TEXT("threaten")) + Acts(TEXT("assault")) + Acts(TEXT("kill")), 0);
            Finish();
            return false;

        // Shot in the leg: he is out of it, and it is remembered.
        case 12:
            if (!Run->bFlag) { Mouse(EKeys::RightMouseButton, true); Run->bFlag = true; }
            AimAt(Him + FVector(0, 0, 58));
            if (Machine().GetStance() != ETNWKWeaponStance::Aimed || Run->For() < 1.2) { return false; }
            Run->Go(13);
            return false;
        case 13:
            if (AimAt(Him + FVector(0, 0, 58)) < 0.4f || Run->bFlag) { Click(0.9); }
            if (Fight().GetPosture(Guard) != ETNWKPosture::Down) { return false; }
            Run->Go(14);
            return false;
        case 14:
            if (Run->For() < 1.0) { return false; }
            Mouse(EKeys::LeftMouseButton, false);
            Picture(TEXT("guard_shot"));
            TestEqual(TEXT("One assault on the record"), Acts(TEXT("assault")), 1);
            TestEqual(TEXT("No killing"), Acts(TEXT("kill")), 0);
            Mouse(EKeys::RightMouseButton, false);
            Finish();
            return false;

        default:
            if (!Stage()->GetStagesReached().Contains(TEXT("C1_01.allocate"))) { return false; }
            if (Run->Part == 20) { Run->Go(21); return false; }
            if (Run->For() < 2.0) { return false; }
            Picture(FString::Printf(TEXT("after_%s"), *Which));
            TestTrue(TEXT("He is as he was left when the box is opened"), Fight().GetPosture(Guard) == (Which == TEXT("GuardShot") ? ETNWKPosture::Down : ETNWKPosture::HandsUp));
            for (const FString& Problem : Stage()->GetProblems()) { AddError(Problem); }
            return true;
        }
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.7f));
    return true;
}

#endif
