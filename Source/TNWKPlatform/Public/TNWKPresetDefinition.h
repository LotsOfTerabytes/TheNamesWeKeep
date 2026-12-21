#pragma once

#include "Engine/DataAsset.h"
#include "TNWKPlatformTypes.h"
#include "TNWKPresetDefinition.generated.h"

USTRUCT()
struct TNWKPLATFORM_API FTNWKPresetCVar
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere)
    FName Name;

    UPROPERTY(EditAnywhere)
    FString Value;

    UPROPERTY(EditAnywhere)
    bool bRequiresRestart = false;
};

USTRUCT()
struct TNWKPLATFORM_API FTNWKPresetSection
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere)
    FName Department;

    UPROPERTY(EditAnywhere)
    TArray<FTNWKPresetCVar> ConsoleVariables;
};

/** Engine scalability groups limited to settings whose expansion preserves the authored look. */
USTRUCT()
struct TNWKPLATFORM_API FTNWKSafeScalabilityGroups
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, meta = (ClampMin = "0", ClampMax = "3"))
    int32 ViewDistance = 1;

    UPROPERTY(EditAnywhere, meta = (ClampMin = "0", ClampMax = "3"))
    int32 AntiAliasing = 1;

    UPROPERTY(EditAnywhere, meta = (ClampMin = "0", ClampMax = "3"))
    int32 Texture = 1;
};

UENUM()
enum class ETNWKPresetUpscalerMode : uint8
{
    Performance,
    Quality
};

UCLASS()
class TNWKPLATFORM_API UTNWKPresetDefinition final : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere)
    ETNWKPreset Preset = ETNWKPreset::Laptop;

    UPROPERTY(EditAnywhere)
    FIntPoint OutputResolution = FIntPoint(1920, 1080);

    UPROPERTY(EditAnywhere)
    FIntPoint InternalResolution = FIntPoint(1280, 720);

    UPROPERTY(EditAnywhere)
    ETNWKPresetUpscalerMode UpscalerMode = ETNWKPresetUpscalerMode::Quality;

    UPROPERTY(EditAnywhere)
    int32 TargetFramesPerSecond = 30;

    UPROPERTY(EditAnywhere)
    int32 TexturePoolMiB = 1536;

    UPROPERTY(EditAnywhere)
    FTNWKSafeScalabilityGroups Scalability;

    UPROPERTY(EditAnywhere)
    TArray<FTNWKPresetSection> DepartmentSections;

    /** Also used by content lint so untrusted asset entries cannot bypass runtime policy. */
    static bool IsProtectedConsoleVariable(FName Name);
};
