#include "TNWKPresetPicker.h"

namespace
{
    constexpr uint64 GiB = 1024ull * 1024ull * 1024ull;
}

bool FTNWKBenchmarkHardware::AllowsHigh() const
{
    return DedicatedVideoBytes >= 8 * GiB &&
        SystemMemoryBytes >= 16 * GiB &&
        bSupportsNaniteAndVirtualShadows;
}

bool FTNWKBenchmarkResult::ComputePercentiles(double& MedianMs, double& P95Ms) const
{
    if (GpuFrameTimesMs.IsEmpty())
    {
        return false;
    }

    for (const double TimeMs : GpuFrameTimesMs)
    {
        if (!FMath::IsFinite(TimeMs) || TimeMs <= 0.0)
        {
            return false;
        }
    }

    TArray<double> Sorted = GpuFrameTimesMs;
    Sorted.Sort();
    const int32 Count = Sorted.Num();
    MedianMs = 0.5 * Sorted[(Count - 1) / 2] + 0.5 * Sorted[Count / 2];
    const int32 P95Index = FMath::CeilToInt(0.95 * Count) - 1;
    P95Ms = Sorted[P95Index];
    return true;
}

FTNWKPresetPick FTNWKPresetPicker::Choose(
    const FTNWKBenchmarkHardware& Hardware,
    const FTNWKBenchmarkResult& LaptopPass,
    const FTNWKBenchmarkResult* HighPass,
    const FTNWKPresetPickerTuning& Tuning)
{
    const ETNWKUpscaler PreferredUpscaler = Hardware.bSupportsDP4a ? ETNWKUpscaler::XeSS : ETNWKUpscaler::TSR;

    double MedianMs = 0.0;
    double P95Ms = 0.0;
    const double Factor = Tuning.ThermalDerate;
    if (!FMath::IsFinite(Factor) || Factor < 1.0 || !LaptopPass.ComputePercentiles(MedianMs, P95Ms))
    {
        return {ETNWKPreset::Lowest, PreferredUpscaler};
    }

    const bool bLaptopFits = MedianMs * Factor <= Tuning.LaptopMedianBudgetMs &&
        P95Ms * Factor <= Tuning.LaptopP95BudgetMs;

    if (Hardware.AllowsHigh() && HighPass && HighPass->ComputePercentiles(MedianMs, P95Ms) &&
        MedianMs * Factor <= Tuning.HighMedianBudgetMs)
    {
        return {ETNWKPreset::High, PreferredUpscaler};
    }

    return {bLaptopFits ? ETNWKPreset::Laptop : ETNWKPreset::Lowest, PreferredUpscaler};
}
