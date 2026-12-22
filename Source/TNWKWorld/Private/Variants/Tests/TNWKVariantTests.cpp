#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ChangePolicy/TNWKWorldChangeSubsystem.h"
#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "Variants/TNWKMissionSetSubsystem.h"
#include "Variants/TNWKStateVariantComponent.h"
#include "Variants/TNWKVariantSubsystem.h"

#define TNWK_VARIANT_TEST_FLAGS (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

namespace TNWKVariantTests
{
    /** A bare game world with a story and a cover the test controls. */
    struct FStage
    {
        UWorld* World = nullptr;
        FName Mission;
        FName Variant;
        bool bCovered = false;

        FStage()
        {
            World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("TNWKVariantTestWorld"));
            FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
            WorldContext.SetCurrentWorld(World);
        }

        ~FStage()
        {
            if (UTNWKWorldChangeSubsystem* Changes = UTNWKWorldChangeSubsystem::Get(World))
            {
                Changes->Unwire(); // The feed points at this object.
            }
            GEngine->DestroyWorldContext(World);
            World->DestroyWorld(false);
        }

        void Wire()
        {
            FTNWKWorldFeed Feed;
            Feed.RunningMission = [this]() { return Mission; };
            Feed.ResolveVariant = [this](FName ObjectId, FName& OutVariantId)
            {
                OutVariantId = Variant;
                return true;
            };
            Feed.IsCovered = [this]() { return bCovered; };
            UTNWKWorldChangeSubsystem::Get(World)->Wire(MoveTemp(Feed), World);
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKVariantSwapTest, "TNWK.World.Variants.Swap", TNWK_VARIANT_TEST_FLAGS)
bool FTNWKVariantSwapTest::RunTest(const FString& Parameters)
{
    TNWKVariantTests::FStage Stage;
    UTNWKVariantSubsystem* Variants = UTNWKVariantSubsystem::Get(Stage.World);
    UTNWKWorldChangeSubsystem* Changes = UTNWKWorldChangeSubsystem::Get(Stage.World);
    if (!TestNotNull(TEXT("The variant subsystem exists"), Variants) || !TestNotNull(TEXT("The change subsystem exists"), Changes))
    {
        return false;
    }
    const FName ObjectId(TEXT("mercy.table.short_leg"));
    const FName Rocking(TEXT("rocking"));
    const FName Card(TEXT("folded_card"));
    Stage.Variant = Rocking;
    Stage.Wire();

    AActor* Table = Stage.World->SpawnActor<AActor>();
    USceneComponent* Root = NewObject<USceneComponent>(Table, TEXT("Root"));
    USceneComponent* Folded = NewObject<USceneComponent>(Table, TEXT("Folded"));
    Table->SetRootComponent(Root);
    Folded->SetupAttachment(Root);
    UTNWKStateVariantComponent* Leg = NewObject<UTNWKStateVariantComponent>(Table);
    Leg->ObjectId = ObjectId;
    Leg->AddVariant(Rocking, TConstArrayView<USceneComponent*>());
    Leg->AddVariant(Card, MakeArrayView(&Folded, 1));

    Variants->Register(Leg);
    TestEqual(TEXT("The first variant shows at once"), Variants->GetShownVariant(ObjectId), Rocking);
    TestFalse(TEXT("No card yet"), Folded->IsVisible());

    // The actor has no bounds, so only a cover may swap it.
    Stage.Variant = Card;
    Variants->RefreshAll(false);
    TestEqual(TEXT("Nothing changes in view"), Variants->GetShownVariant(ObjectId), Rocking);
    TestEqual(TEXT("One change waits"), Changes->GetPendingCount(), 1);
    Stage.Variant = Rocking;
    Variants->RefreshAll(false);
    TestEqual(TEXT("The story moving back cancels it"), Changes->GetPendingCount(), 0);

    Stage.Variant = Card;
    Stage.bCovered = true;
    Variants->HoldVariant(ObjectId);
    Variants->RefreshAll(false);
    TestEqual(TEXT("Held, it stays even under cover"), Variants->GetShownVariant(ObjectId), Rocking);
    Variants->ReleaseVariant(ObjectId);
    TestEqual(TEXT("Released under cover, it changes"), Variants->GetShownVariant(ObjectId), Card);
    TestTrue(TEXT("The card shows"), Folded->IsVisible());
    Variants->Unregister(Leg);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKMissionSetTest, "TNWK.World.MissionSets.Lifecycle", TNWK_VARIANT_TEST_FLAGS)
bool FTNWKMissionSetTest::RunTest(const FString& Parameters)
{
    TestEqual(TEXT("P01"), UTNWKMissionSetSubsystem::GetMissionOf(TEXT("M_P01_TableCarry")), FName(TEXT("P01")));
    TestEqual(TEXT("C4_04"), UTNWKMissionSetSubsystem::GetMissionOf(TEXT("M_C4_04_WhatCameBack")), FName(TEXT("C4_04")));
    TestEqual(TEXT("A_ROSA_1"), UTNWKMissionSetSubsystem::GetMissionOf(TEXT("M_A_ROSA_1_Barn")), FName(TEXT("A_ROSA_1")));
    TestTrue(TEXT("A span layer isn't a set"), UTNWKMissionSetSubsystem::GetMissionOf(TEXT("L_Mercy_PressRoom")).IsNone());

    TNWKVariantTests::FStage Stage;
    UTNWKMissionSetSubsystem* Sets = UTNWKMissionSetSubsystem::Get(Stage.World);
    if (!TestNotNull(TEXT("The mission-set subsystem exists"), Sets))
    {
        return false;
    }
    Stage.Wire();
    const FName SetName(TEXT("M_C4_04_WhatCameBack"));
    int32 Built = 0;
    int32 Removed = 0;
    FTNWKMissionSetHooks Hooks;
    Hooks.OnActivate = [&Built]() { ++Built; };
    Hooks.OnRelease = [&Removed]() { ++Removed; };
    Sets->RegisterSet(SetName, MoveTemp(Hooks));

    Stage.Mission = FName(TEXT("P01"));
    AddExpectedError(TEXT("belongs to C4_04, but P01 is running"), EAutomationExpectedErrorFlags::Contains, 1);
    TestFalse(TEXT("Another mission can't bring it in"), Sets->Activate(SetName));

    Stage.Mission = FName(TEXT("C4_04"));
    TestTrue(TEXT("Its own mission can"), Sets->Activate(SetName));
    TestTrue(TEXT("In view, it waits"), Sets->GetState(SetName) == ETNWKMissionSetState::Activating && Built == 0);
    Sets->Release(SetName);
    TestTrue(TEXT("Never shown, it just goes"), Sets->GetState(SetName) == ETNWKMissionSetState::Unloaded && Removed == 0);

    Stage.bCovered = true;
    for (int32 Restart = 0; Restart < 50; ++Restart)
    {
        Sets->Activate(SetName);
    }
    TestEqual(TEXT("Fifty restarts, one set"), Built, 1);

    Stage.bCovered = false;
    Stage.Mission = NAME_None;
    Sets->ReleaseFinishedMissions();
    TestTrue(TEXT("Its mission over, it waits to go"), Sets->GetState(SetName) == ETNWKMissionSetState::Releasing && Removed == 0);
    Stage.Mission = FName(TEXT("C4_04"));
    Sets->Activate(SetName);
    TestTrue(TEXT("A restart keeps what still stands"), Sets->GetState(SetName) == ETNWKMissionSetState::Active && Built == 1);

    Stage.bCovered = true;
    Stage.Mission = NAME_None;
    Sets->ReleaseFinishedMissions();
    TestTrue(TEXT("Under cover it goes"), Sets->GetState(SetName) == ETNWKMissionSetState::Unloaded && Removed == 1);
    return true;
}

#endif
