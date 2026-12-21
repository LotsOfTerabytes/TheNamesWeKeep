#include "TNWKPresetSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/GameInstance.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "TNWKPresetDefinition.h"

namespace
{
    constexpr const TCHAR* FixtureMap = TEXT("/Game/Performance/FT_PresetLookInvariance");

    template <typename ActorType>
    const ActorType* FindFixtureActor(UWorld& World)
    {
        const TActorIterator<ActorType> Found(&World);
        return Found ? *Found : nullptr;
    }

    template <typename ValueType>
    void AppendValue(TArray<uint8>& Result, const ValueType& Value)
    {
        Result.Append(reinterpret_cast<const uint8*>(&Value), sizeof(Value));
    }

    struct FLookSnapshot
    {
        TArray<uint8> Sun;
        TArray<uint8> Sky;
        TArray<uint8> Fog;
        TArray<uint8> Exposure;
        TArray<uint8> Grade;
        TArray<FString> GlobalOverrides;

        bool Read(UWorld& World)
        {
            const ADirectionalLight* SunActor = FindFixtureActor<ADirectionalLight>(World);
            const ASkyLight* SkyActor = FindFixtureActor<ASkyLight>(World);
            const AExponentialHeightFog* FogActor = FindFixtureActor<AExponentialHeightFog>(World);
            const APostProcessVolume* Post = FindFixtureActor<APostProcessVolume>(World);
            if (!SunActor || !SkyActor || !FogActor || !Post)
            {
                return false;
            }
            const UDirectionalLightComponent* SunLight = SunActor->FindComponentByClass<UDirectionalLightComponent>();
            const USkyLightComponent* SkyLight = SkyActor->GetLightComponent();
            const UExponentialHeightFogComponent* HeightFog = FogActor->GetComponent();
            if (!SunLight || !SkyLight || !HeightFog)
            {
                return false;
            }
            const FPostProcessSettings& Settings = Post->Settings;
            AppendValue(Sun, SunLight->GetDirection());
            AppendValue(Sun, SunLight->Intensity);
            AppendValue(Sky, SkyLight->LightColor);
            AppendValue(Sky, SkyLight->Intensity);
            AppendValue(Fog, HeightFog->FogInscatteringLuminance);
            AppendValue(Fog, HeightFog->SkyAtmosphereAmbientContributionColorScale);
            AppendValue(Exposure, Settings.AutoExposureMethod.GetValue());
            AppendValue(Exposure, Settings.AutoExposureMinBrightness);
            AppendValue(Exposure, Settings.AutoExposureMaxBrightness);
            AppendValue(Exposure, Settings.AutoExposureBias);
            AppendValue(Exposure, bool(Settings.bOverride_AutoExposureMinBrightness));
            AppendValue(Exposure, bool(Settings.bOverride_AutoExposureMaxBrightness));
            AppendValue(Grade, Settings.ColorSaturation);
            AppendValue(Grade, Settings.ColorContrast);
            AppendValue(Grade, Settings.ColorGamma);
            AppendValue(Grade, Settings.ColorGain);
            AppendValue(Grade, Settings.ColorOffset);
            AppendValue(Grade, Settings.FilmSlope);
            AppendValue(Grade, Settings.FilmToe);
            AppendValue(Grade, Settings.FilmShoulder);
            AppendValue(Grade, Settings.ColorGradingLUT.Get());
            AppendValue(Grade, Settings.ColorGradingIntensity);

            for (const TCHAR* Name : {TEXT("r.SkylightIntensityMultiplier"), TEXT("r.EyeAdaptationQuality"),
                TEXT("r.Tonemapper.Quality"), TEXT("r.Color.Grading"), TEXT("r.VolumetricFog")})
            {
                const IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name);
                GlobalOverrides.Add(Variable ? Variable->GetString() : TEXT("<unregistered>"));
            }
            return true;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTNWKPresetLookInvarianceTest,
    "TNWK.Platform.FT_PresetLookInvariance",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTNWKPresetLookInvarianceTest::RunTest(const FString& Parameters)
{
    if (!TestTrue(TEXT("Open the cooked preset look fixture"), AutomationOpenMap(FixtureMap)))
    {
        return false;
    }

    ADD_LATENT_AUTOMATION_COMMAND(FDelayedFunctionLatentCommand([this]()
    {
        UWorld* World = AutomationCommon::GetAnyGameWorld();
        if (!World || World->GetPackage()->GetName() != FixtureMap || !World->GetGameInstance())
        {
            AddError(TEXT("The look fixture did not load in a standalone game world."));
            return;
        }

        UTNWKPresetSubsystem* Presets = World->GetGameInstance()->GetSubsystem<UTNWKPresetSubsystem>();
        if (!TestNotNull(TEXT("Preset subsystem"), Presets))
        {
            return;
        }

        FLookSnapshot Original;
        if (!TestTrue(TEXT("Fixture contains the sun, sky, fog and grade"), Original.Read(*World)))
        {
            return;
        }

        const ETNWKPreset OriginalPreset = Presets->GetCurrentPreset();
        for (const ETNWKPreset Preset : {ETNWKPreset::Lowest, ETNWKPreset::Laptop, ETNWKPreset::High})
        {
            const UTNWKPresetDefinition* Definition = nullptr;
            for (const UTNWKPresetDefinition* Candidate : Presets->Definitions)
            {
                if (Candidate->Preset == Preset && Candidate->IsAsset())
                {
                    Definition = Candidate;
                    break;
                }
            }
            const FString Label = UEnum::GetValueAsString(Preset);
            if (!TestNotNull(Label + TEXT(" data asset loaded"), Definition))
            {
                continue;
            }

            // Compare the content/quality path for all definitions, even on an SM5 test client.
            // The public request remains hardware-gated for actual High gameplay.
            if (!TestTrue(Label + TEXT(" quality settings applied"),
                Presets->ApplyPreset(Preset, ETNWKPresetChangeReason::Restore, false, true)))
            {
                continue;
            }
            IConsoleManager::Get().CallAllConsoleVariableSinks();

            FLookSnapshot Applied;
            if (TestTrue(Label + TEXT(" has an authored scene"), Applied.Read(*World)))
            {
                TestTrue(Label + TEXT(" sun remains bit-identical"), Applied.Sun == Original.Sun);
                TestTrue(Label + TEXT(" sky remains bit-identical"), Applied.Sky == Original.Sky);
                TestTrue(Label + TEXT(" fog remains bit-identical"), Applied.Fog == Original.Fog);
                TestTrue(Label + TEXT(" exposure remains bit-identical"), Applied.Exposure == Original.Exposure);
                TestTrue(Label + TEXT(" grade remains bit-identical"), Applied.Grade == Original.Grade);
                TestTrue(Label + TEXT(" look console variables remain unchanged"),
                    Applied.GlobalOverrides == Original.GlobalOverrides);
            }
        }

        Presets->ApplyPreset(OriginalPreset, ETNWKPresetChangeReason::Restore, false, true);
        IConsoleManager::Get().CallAllConsoleVariableSinks();
    }));
    return true;
}

#endif
