#include "Preview/TNWKMercyPreviewGameMode.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKMercyPreviewTest, "TNWK.Game.MercyPreview",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTNWKMercyPreviewTest::RunTest(const FString& Parameters)
{
    if (!AutomationOpenMap(TEXT("/Game/World/Debug/L_MercyYardPreview")))
    {
        AddError(TEXT("Mercy yard preview could not load."));
        return false;
    }

    auto CheckBeat = [this](bool bLater)
    {
        UWorld* World = AutomationCommon::GetAnyGameWorld();
        ATNWKMercyPreviewGameMode* Mode = World ? World->GetAuthGameMode<ATNWKMercyPreviewGameMode>() : nullptr;
        if (!TestNotNull(TEXT("Preview game mode"), Mode))
        {
            return;
        }
        TestTrue(TEXT("Preview displays the expected Node beat and date"), Mode->GetBeatCaption().StartsWith(
            bLater ? TEXT("C4_04  |  1903-09-02") : TEXT("P01  |  1903-04-18")));
        for (const FName Tag : {FName(TEXT("TNWK.Yard.Hat")), FName(TEXT("TNWK.Yard.JarHalf")), FName(TEXT("TNWK.Yard.JarLow"))})
        {
            bool bFound = false;
            for (TActorIterator<AActor> It(World); It; ++It)
            {
                if (It->ActorHasTag(Tag))
                {
                    const bool bExpectedVisible = Tag == TEXT("TNWK.Yard.JarHalf") ? !bLater : bLater;
                    TestEqual(FString::Printf(TEXT("Visibility of %s"), *Tag.ToString()), !It->IsHidden(), bExpectedVisible);
                    bFound = true;
                }
            }
            TestTrue(FString::Printf(TEXT("Yard contains %s"), *Tag.ToString()), bFound);
        }
    };

    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this, CheckBeat]()
    {
        CheckBeat(false);
        UWorld* World = AutomationCommon::GetAnyGameWorld();
        ATNWKMercyPreviewController* Controller = World ? Cast<ATNWKMercyPreviewController>(World->GetFirstPlayerController()) : nullptr;
        if (TestNotNull(TEXT("Preview controller"), Controller))
        {
            TestNotNull(TEXT("Walking pawn is possessed"), Controller->GetPawn().Get());
            Controller->PickC404();
        }
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.6f));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([CheckBeat]()
    {
        CheckBeat(true);
        if (UWorld* World = AutomationCommon::GetAnyGameWorld())
        {
            if (ATNWKMercyPreviewController* Controller = Cast<ATNWKMercyPreviewController>(World->GetFirstPlayerController()))
            {
                Controller->PickP01();
            }
        }
    }));
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.6f));
    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([CheckBeat]() { CheckBeat(false); }));
    return true;
}
#endif
