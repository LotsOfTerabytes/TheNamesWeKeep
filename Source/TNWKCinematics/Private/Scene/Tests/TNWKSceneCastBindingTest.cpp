// The Names We Keep - unofficial fan concept. Cinematics department (US-CIN-01).
// Cast binding: live characters by role, never stand-ins (D-CH-07).

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "Scene/TNWKSceneCast.h"
#include "Scene/TNWKSceneLimits.h"
#include "Scene/TNWKSceneRules.h"
#include "Scene/TNWKSceneTypes.h"

namespace
{
    FTNWKSceneCastSlot MakeSlot(const TCHAR* Role, bool bRequired, bool bSpeaker = false)
    {
        FTNWKSceneCastSlot Slot;
        Slot.Role = FName(Role);
        Slot.BindingTag = FName(*FString::Printf(TEXT("Bind.%s"), Role));
        Slot.bRequired = bRequired;
        Slot.bSpeaker = bSpeaker;
        return Slot;
    }

    /** A transient game world for the test's lifetime. */
    struct FTNWKScopedTestWorld
    {
        UWorld* World = nullptr;

        FTNWKScopedTestWorld()
        {
            World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("TNWKSceneCastTestWorld"));
            FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
            Context.SetCurrentWorld(World);
        }

        ~FTNWKScopedTestWorld()
        {
            if (World)
            {
                GEngine->DestroyWorldContext(World);
                World->DestroyWorld(false);
            }
        }

        AActor* Spawn(const TCHAR* Tag)
        {
            AActor* Actor = World->SpawnActor<AActor>();
            if (Actor && Tag)
            {
                Actor->Tags.Add(FName(Tag));
            }
            return Actor;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTNWKSceneCastBindingTest,
    "TNWK.Cinematics.Scene.CastBinding",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FTNWKSceneCastBindingTest::RunTest(const FString& Parameters)
{
    // Tag parsing.
    TestTrue(TEXT("Cast.Amos names Amos"), FTNWKActorTagCastSource::RoleFromTag(TEXT("Cast.Amos")) == FName(TEXT("Amos")));
    TestTrue(TEXT("Prefix is case-insensitive"), FTNWKActorTagCastSource::RoleFromTag(TEXT("cast.Nell")) == FName(TEXT("Nell")));
    TestTrue(TEXT("A bare prefix names no role"), FTNWKActorTagCastSource::RoleFromTag(TEXT("Cast.")).IsNone());
    TestTrue(TEXT("Other tags name no role"), FTNWKActorTagCastSource::RoleFromTag(TEXT("Lamp")).IsNone());

    FTNWKScopedTestWorld TestWorld;
    if (!TestNotNull(TEXT("Test world created"), TestWorld.World))
    {
        return false;
    }

    AActor* Amos = TestWorld.Spawn(TEXT("Cast.Amos"));
    AActor* Nell = TestWorld.Spawn(TEXT("Cast.Nell"));
    AActor* HattieDecoy = TestWorld.Spawn(TEXT("Cast.Hattie"));
    AActor* Hattie = TestWorld.Spawn(nullptr);
    TestWorld.Spawn(TEXT("Lamp"));

    FTNWKActorTagCastSource Source;
    Source.Register(TEXT("Hattie"), Hattie);
    Source.Gather(TestWorld.World);

    TestTrue(TEXT("Tagged Amos found"), Source.FindCastMember(TEXT("Amos")) == Amos);
    TestTrue(TEXT("Registered character wins over a tag"), Source.FindCastMember(TEXT("Hattie")) == Hattie);
    TestTrue(TEXT("Decoy not chosen"), Source.FindCastMember(TEXT("Hattie")) != HattieDecoy);
    TestNull(TEXT("No controlled pawn in this world"), Source.FindCastMember(TNWKScene::PlayerRole));

    auto Lookup = [&Source](FName Role) { return Source.FindCastMember(Role); };

    // A supper with an absent optional resident.
    {
        TArray<FTNWKSceneCastSlot> Slots;
        Slots.Add(MakeSlot(TEXT("Amos"), true, true));
        Slots.Add(MakeSlot(TEXT("Nell"), true, true));
        Slots.Add(MakeSlot(TEXT("Hattie"), false));
        Slots.Add(MakeSlot(TEXT("Silas"), false));

        const FTNWKCastBindingResult Result = FTNWKScenePlaybackRules::BindCast(Slots, Lookup);
        TestTrue(TEXT("Supper can play"), Result.CanPlay());
        TestEqual(TEXT("Three characters bound"), Result.Bound.Num(), 3);
        TestTrue(TEXT("Amos bound to his live actor"), Result.FindActor(TEXT("Amos")) == Amos);
        TestTrue(TEXT("Binding tag carried"), Result.FindRole(TEXT("Nell")) && Result.FindRole(TEXT("Nell"))->BindingTag == FName(TEXT("Bind.Nell")));
        TestTrue(TEXT("Speaker flag carried"), Result.FindRole(TEXT("Nell")) && Result.FindRole(TEXT("Nell"))->bSpeaker);
        TestTrue(TEXT("Absent optional role reported"), Result.MissingOptional.Contains(FName(TEXT("Silas"))));
        TestNull(TEXT("No stand-in for an absent character"), Result.FindActor(TEXT("Silas")));
    }

    // A required character missing from play stops the scene.
    {
        TArray<FTNWKSceneCastSlot> Slots;
        Slots.Add(MakeSlot(TEXT("Amos"), true));
        Slots.Add(MakeSlot(TEXT("Dane"), true));
        const FTNWKCastBindingResult Result = FTNWKScenePlaybackRules::BindCast(Slots, Lookup);
        TestFalse(TEXT("Missing required role blocks play"), Result.CanPlay());
        TestTrue(TEXT("Dane reported missing"), Result.MissingRequired.Contains(FName(TEXT("Dane"))));
    }

    // One character cannot play two roles.
    {
        TArray<FTNWKSceneCastSlot> Slots;
        Slots.Add(MakeSlot(TEXT("Amos"), true));
        Slots.Add(MakeSlot(TEXT("Elder"), true));
        const FTNWKCastBindingResult Result = FTNWKScenePlaybackRules::BindCast(Slots, [Amos](FName) { return Amos; });
        TestFalse(TEXT("Duplicate blocks play"), Result.CanPlay());
        TestTrue(TEXT("Second role reported"), Result.DuplicateActorRoles.Contains(FName(TEXT("Elder"))));
    }

    // Capacity: 16 slots bind, the 17th is invalid.
    {
        TArray<AActor*> Extras;
        TArray<FTNWKSceneCastSlot> Slots;
        for (int32 Index = 0; Index < TNWKScene::MaxCast + 1; ++Index)
        {
            Extras.Add(TestWorld.Spawn(nullptr));
            Slots.Add(MakeSlot(*FString::Printf(TEXT("Resident%d"), Index), true));
        }
        const FTNWKCastBindingResult Result = FTNWKScenePlaybackRules::BindCast(Slots, [&Extras](FName Role)
        {
            const int32 Index = FCString::Atoi(*Role.ToString().RightChop(8));
            return Extras.IsValidIndex(Index) ? Extras[Index] : nullptr;
        });
        TestEqual(TEXT("Sixteen bound"), Result.Bound.Num(), TNWKScene::MaxCast);
        TestEqual(TEXT("One slot over capacity"), Result.InvalidSlots.Num(), 1);
        TestFalse(TEXT("Over-capacity scene does not play"), Result.CanPlay());
    }

    // A destroyed character is absent, not bound to a dead actor.
    {
        Nell->Destroy();
        TArray<FTNWKSceneCastSlot> Slots;
        Slots.Add(MakeSlot(TEXT("Nell"), false));
        const FTNWKCastBindingResult Result = FTNWKScenePlaybackRules::BindCast(Slots, Lookup);
        TestTrue(TEXT("Destroyed character reported absent"), Result.MissingOptional.Contains(FName(TEXT("Nell"))));
    }

    return true;
}

#endif
