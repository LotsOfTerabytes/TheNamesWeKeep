#pragma once

#include "CoreMinimal.h"
#include "TNWKPlatformTypes.h"

enum class ETNWKUpscaler : uint8
{
    TSR,
    XeSS
};

struct TNWKPLATFORM_API FTNWKBenchmarkHardware
{
    uint32 VendorId = 0;
    uint64 DedicatedVideoBytes = 0;
    uint64 SharedVideoBytes = 0;
    uint64 SystemMemoryBytes = 0;
    bool bSupportsDP4a = false;
    bool bSupportsNaniteAndVirtualShadows = false;

    bool AllowsHigh() const;
};

struct TNWKPLATFORM_API FTNWKBenchmarkResult
{
    TArray<double> GpuFrameTimesMs;

    bool ComputePercentiles(double& MedianMs, double& P95Ms) const;
};

struct TNWKPLATFORM_API FTNWKPresetPickerTuning
{
    double ThermalDerate = 1.25;
    double LaptopMedianBudgetMs = 28.3;
    double LaptopP95BudgetMs = 33.3;
    double HighMedianBudgetMs = 14.2;
};

struct TNWKPLATFORM_API FTNWKPresetPick
{
    ETNWKPreset Preset = ETNWKPreset::Lowest;
    ETNWKUpscaler PreferredUpscaler = ETNWKUpscaler::TSR;
};

/** Selects a recommendation. Availability and activation of the XeSS runtime belong to US-ENG-03. */
struct TNWKPLATFORM_API FTNWKPresetPicker
{
    static FTNWKPresetPick Choose(
        const FTNWKBenchmarkHardware& Hardware,
        const FTNWKBenchmarkResult& LaptopPass,
        const FTNWKBenchmarkResult* HighPass,
        const FTNWKPresetPickerTuning& Tuning);
};
