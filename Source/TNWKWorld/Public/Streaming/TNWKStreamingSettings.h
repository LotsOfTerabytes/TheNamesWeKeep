#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "TNWKStreamingSettings.generated.h"

enum class ETNWKPreset : uint8;

UCLASS(BlueprintType)
class TNWKWORLD_API UTNWKStreamingSettings final : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    static constexpr float MainCellSizeMeters = 128.f;
    static constexpr float MainGridRangeMeters = 512.f;

    static float DefaultRangeScale(ETNWKPreset Preset);
    float GetRangeScale(ETNWKPreset Preset) const;

    UPROPERTY(EditDefaultsOnly, Category = "Streaming", meta = (ClampMin = "0.01", ClampMax = "1.0"))
    float LowestRangeScale = 0.5f;

    UPROPERTY(EditDefaultsOnly, Category = "Streaming", meta = (ClampMin = "0.01", ClampMax = "1.0"))
    float LaptopRangeScale = 0.75f;

    UPROPERTY(EditDefaultsOnly, Category = "Streaming", meta = (ClampMin = "0.01", ClampMax = "1.0"))
    float HighRangeScale = 1.f;
};
