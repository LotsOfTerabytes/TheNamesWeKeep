#include "TNWKPlatformSubsystem.h"
#include "TNWKPresetSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTNWKSubsystemDefaultsTest,
    "TNWK.Platform.SubsystemDefaults",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTNWKSubsystemDefaultsTest::RunTest(const FString& Parameters)
{
    const UGameInstance* Instance = nullptr;
    for (const FWorldContext& Context : GEngine->GetWorldContexts())
    {
        const UWorld* World = Context.World();
        if (World && World->IsGameWorld() && Context.OwningGameInstance != nullptr)
        {
            Instance = Context.OwningGameInstance;
            break;
        }
    }

    if (!TestNotNull(TEXT("A standalone game instance has started"), Instance))
    {
        return false;
    }

    const UTNWKPresetSubsystem* Presets = Instance->GetSubsystem<UTNWKPresetSubsystem>();
    const UTNWKPlatformSubsystem* Platform = Instance->GetSubsystem<UTNWKPlatformSubsystem>();
    const bool bHasPresets = TestNotNull(TEXT("Preset subsystem is available"), Presets);
    const bool bHasPlatform = TestNotNull(TEXT("Platform subsystem is available"), Platform);
    if (!bHasPresets || !bHasPlatform)
    {
        return false;
    }

    TestTrue(TEXT("Laptop is the initial preset"), Presets->GetCurrentPreset() == ETNWKPreset::Laptop);
    const ETNWKPowerSource Power = Platform->GetPowerSource();
    TestTrue(TEXT("Power source has a valid initial state"),
        Power == ETNWKPowerSource::Unknown || Power == ETNWKPowerSource::Mains || Power == ETNWKPowerSource::Battery);
    TestTrue(TEXT("Thermal state starts unknown"), Platform->GetThermalState() == ETNWKThermalState::Unknown);
    TestFalse(TEXT("Driver version always has a value"), Platform->GetDriverVersion().IsEmpty());
    TestTrue(TEXT("Input starts unknown"), Platform->GetInputDevice() == ETNWKInputDevice::Unknown);
    return true;
}
#endif
