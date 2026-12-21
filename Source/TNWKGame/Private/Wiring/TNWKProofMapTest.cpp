// The Names We Keep: unofficial fan concept. Plays the generated proof map (-run=TNWKProofMap) end to end.
// Run it in the game: UnrealEditor-Cmd TheNamesWeKeep.uproject -game -ExecCmds="Automation RunTests TNWK.Game.ProofMap;Quit"
// With a renderer (no -nullrhi) it also saves Saved/Screenshots/ProofMap/<beat>.png for people to look at.

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && !UE_BUILD_SHIPPING

#include "Engine/GameInstance.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Player/TNWKPlayerCharacter.h"
#include "Tests/AutomationCommon.h"
#include "UnrealClient.h"
#include "WorldState/StoryState.h"
#include "WorldState/TNWKStorySubsystem.h"
#include "WorldState/TNWKWorldStateDirector.h"

namespace TNWKProofMapTest
{
    const TCHAR* const Map = TEXT("/Game/Maps/Proof/L_ProofMercy");

    struct FStep
    {
        const TCHAR* Mission;
        EStoryBeatPhase Phase;
        /** Expected L_Mercy_* layers, sorted (world-state/fixtures/layers-golden.json). */
        TArray<FName> MercyLayers;
        const TCHAR* Shot;
    };

    TArray<FStep> Steps()
    {
        return {
            { TEXT("P01"), EStoryBeatPhase::Running, { TEXT("L_Mercy_OldWindows"), TEXT("L_Mercy_Unfinished") }, TEXT("P01") },
            { TEXT("C1_04"), EStoryBeatPhase::After, { TEXT("L_Mercy_OldWindows"), TEXT("L_Mercy_PressRoom") }, TEXT("C1_04_After") },
            { TEXT("C5_04"), EStoryBeatPhase::Running, { TEXT("L_Mercy_Evacuated") }, TEXT("C5_04") },
            { TEXT("P01"), EStoryBeatPhase::Running, { TEXT("L_Mercy_OldWindows"), TEXT("L_Mercy_Unfinished") }, TEXT("P01_Again") }
        };
    }

    /** Active L_Mercy_* layers, sorted. */
    TArray<FName> MercyLayers(const UWorldStateDirector& Director)
    {
        TArray<FName> Out;
        for (const FName Layer : Director.GetActiveSpanLayers())
        {
            if (Layer.ToString().StartsWith(TEXT("L_Mercy_"))) { Out.Add(Layer); }
        }
        Out.Sort(FNameLexicalLess());
        return Out;
    }

    int32 CountBoxes(UWorld& World)
    {
        int32 Count = 0;
        for (TActorIterator<AStaticMeshActor> It(&World); It; ++It) { ++Count; }
        return Count;
    }

    FString Describe(const TArray<FName>& Names)
    {
        return FString::JoinBy(Names, TEXT(", "), [](FName Name) { return Name.ToString(); });
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKProofMapTest, "TNWK.Game.ProofMap",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTNWKProofMapTest::RunTest(const FString& Parameters)
{
    using namespace TNWKProofMapTest;
    if (!FPackageName::DoesPackageExist(Map))
    {
        AddError(FString::Printf(TEXT("%s is missing. Generate it with -run=TNWKProofMap."), Map));
        return false;
    }
    if (!AutomationOpenMap(Map))
    {
        AddError(TEXT("The proof map did not open."));
        return false;
    }
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));

    // 1. The player walks: hold a movement input for a second and expect to have gone somewhere.
    const TSharedRef<FVector> StartedAt = MakeShared<FVector>(FVector::ZeroVector);
    const TSharedRef<double> WalkUntil = MakeShared<double>(0.0);
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, StartedAt]()
    {
        UWorld* World = AutomationCommon::GetAnyGameWorld();
        const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
        const ATNWKPlayerCharacter* Player = Controller ? Cast<ATNWKPlayerCharacter>(Controller->GetPawn()) : nullptr;
        if (TestNotNull(TEXT("The player character is possessed"), Player))
        {
            *StartedAt = Player->GetActorLocation();
        }
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([WalkUntil]()
    {
        UWorld* World = AutomationCommon::GetAnyGameWorld();
        APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
        APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
        if (!Pawn) { return true; }
        if (*WalkUntil == 0.0) { *WalkUntil = World->GetTimeSeconds() + 1.0; }
        Pawn->AddMovementInput(Pawn->GetActorForwardVector(), 1.0f);
        return World->GetTimeSeconds() >= *WalkUntil;
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, StartedAt]()
    {
        UWorld* World = AutomationCommon::GetAnyGameWorld();
        const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
        if (const APawn* Pawn = Controller ? Controller->GetPawn() : nullptr)
        {
            const double Walked = FVector::Dist2D(*StartedAt, Pawn->GetActorLocation());
            TestTrue(FString::Printf(TEXT("The player walks (%.0f cm in a second)"), Walked), Walked > 50.0);
            TestTrue(TEXT("The player stays on the ground"), FMath::Abs(Pawn->GetActorLocation().Z - StartedAt->Z) < 20.0);
        }
    }));

    // 2. Mercy follows the story, forwards and back again, behind a cover.
    const TSharedRef<TMap<FString, int32>> Boxes = MakeShared<TMap<FString, int32>>();
    for (const FStep& Step : Steps())
    {
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Step]()
        {
            UWorld* World = AutomationCommon::GetAnyGameWorld();
            UTNWKStorySubsystem* Story = UTNWKStorySubsystem::Get(World);
            FString Error;
            if (TestNotNull(TEXT("Story subsystem"), Story))
            {
                TestTrue(FString::Printf(TEXT("%s is reachable %s"), Step.Shot, *Error), Story->DebugSetBeat(Step.Mission, Step.Phase, Error));
            }
        }));
        ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.0f)); // Fade out, change, fade in.
        ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Step, Boxes]()
        {
            UWorld* World = AutomationCommon::GetAnyGameWorld();
            const UWorldStateDirector* Director = World ? World->GetSubsystem<UWorldStateDirector>() : nullptr;
            if (!TestNotNull(TEXT("World State Director"), Director)) { return; }
            const TArray<FName> Active = MercyLayers(*Director);
            TestTrue(FString::Printf(TEXT("%s shows [%s], expected [%s]"), Step.Shot, *Describe(Active), *Describe(Step.MercyLayers)), Active == Step.MercyLayers);
            Boxes->Add(Step.Shot, CountBoxes(*World));
            AddInfo(FString::Printf(TEXT("%s: %d grey boxes loaded, layers [%s]"), Step.Shot, Boxes->FindRef(Step.Shot), *Describe(Active)));
            if (FApp::CanEverRender())
            {
                FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Screenshots/ProofMap") / FString(Step.Shot) + TEXT(".png"), false, false);
            }
        }));
        ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
    }
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, Boxes]()
    {
        TestNotEqual(TEXT("The press room loads different boxes from the unfinished yard"), Boxes->FindRef(TEXT("P01")), Boxes->FindRef(TEXT("C1_04_After")));
        TestEqual(TEXT("Going back to P01 restores the same boxes"), Boxes->FindRef(TEXT("P01_Again")), Boxes->FindRef(TEXT("P01")));
    }));
    return true;
}

#endif
