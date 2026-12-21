#pragma once

#include "TNWKPresetDefinition.h"
#include "TNWKPresetPickerTuningAsset.h"
#include "TNWKPresetCatalog.generated.h"

USTRUCT()
struct FTNWKPresetTemplate
{
    GENERATED_BODY()

    UPROPERTY()
    ETNWKPreset Preset = ETNWKPreset::Laptop;

    UPROPERTY()
    FIntPoint OutputResolution = FIntPoint::ZeroValue;

    UPROPERTY()
    FIntPoint InternalResolution = FIntPoint::ZeroValue;

    UPROPERTY()
    ETNWKPresetUpscalerMode UpscalerMode = ETNWKPresetUpscalerMode::Quality;

    UPROPERTY()
    int32 TargetFramesPerSecond = 0;

    UPROPERTY()
    int32 TexturePoolMiB = 0;

    UPROPERTY()
    FTNWKSafeScalabilityGroups Scalability;
};

/** Holds the authored asset references and data for seeding missing development assets. */
UCLASS(Config = Game, DefaultConfig)
class TNWKPLATFORM_API UTNWKPresetCatalog final : public UObject
{
    GENERATED_BODY()

public:
    UPROPERTY(Config)
    TArray<TSoftObjectPtr<UTNWKPresetDefinition>> Definitions;

    UPROPERTY(Config)
    TArray<FTNWKPresetTemplate> Templates;

    UPROPERTY(Config)
    TSoftObjectPtr<UWorld> FirstLaunchBenchmarkMap;

    UPROPERTY(Config)
    TSoftObjectPtr<UTNWKPresetPickerTuningAsset> PickerTuning;
};
