#pragma once

#include "Engine/DataAsset.h"
#include "TNWKPresetPicker.h"
#include "TNWKPresetPickerTuningAsset.generated.h"

UCLASS()
class TNWKPLATFORM_API UTNWKPresetPickerTuningAsset final : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, meta = (ClampMin = "1.0"))
    double ThermalDerate = 1.25;

    UPROPERTY(EditAnywhere, meta = (ClampMin = "0.01"))
    double LaptopMedianBudgetMs = 28.3;

    UPROPERTY(EditAnywhere, meta = (ClampMin = "0.01"))
    double LaptopP95BudgetMs = 33.3;

    UPROPERTY(EditAnywhere, meta = (ClampMin = "0.01"))
    double HighMedianBudgetMs = 14.2;

    FTNWKPresetPickerTuning ToTuning() const
    {
        return {ThermalDerate, LaptopMedianBudgetMs, LaptopP95BudgetMs, HighMedianBudgetMs};
    }
};
