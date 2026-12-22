// The Names We Keep: unofficial fan concept. Measuring sound in the headless audio tests.
#pragma once

#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Music/TNWKPcmSource.h"

namespace TNWKPcmProbe
{
    constexpr float ProbeRate = 48000.f;

    /** Appends Seconds of sound to Out, a 1,024-frame buffer at a time as the engine asks for it. */
    inline void Render(ITNWKPcmSource& Source, TArray<int16>& Out, float Seconds)
    {
        int32 Left = FMath::RoundToInt32(Seconds * ProbeRate);
        while (Left > 0)
        {
            const int32 Now = FMath::Min(Left, 1024);
            const int32 At = Out.AddZeroed(Now * 2);
            Source.RenderPcm(Out.GetData() + At, Now);
            Left -= Now;
        }
    }

    inline float Rms(const TArray<int16>& In, float From, float To)
    {
        const int32 First = FMath::Clamp(FMath::RoundToInt32(From * ProbeRate) * 2, 0, In.Num());
        const int32 Last = FMath::Clamp(FMath::RoundToInt32(To * ProbeRate) * 2, First, In.Num());
        double Sum = 0.0;
        for (int32 Index = First; Index < Last; ++Index) { Sum += FMath::Square(In[Index] / 32768.0); }
        return static_cast<float>(FMath::Sqrt(Sum / FMath::Max(1, Last - First)));
    }

    inline float Peak(const TArray<int16>& In)
    {
        int32 Most = 0;
        for (const int16 Value : In) { Most = FMath::Max(Most, FMath::Abs(static_cast<int32>(Value))); }
        return static_cast<float>(Most) / 32768.f;
    }

    inline float Mean(const TArray<int16>& In)
    {
        double Sum = 0.0;
        for (const int16 Value : In) { Sum += Value / 32768.0; }
        return static_cast<float>(Sum / FMath::Max(1, In.Num()));
    }

    /** The largest second difference: a join that isn't smooth shows here long before it shows as a peak. */
    inline float Kink(const TArray<int16>& In, float From, float To)
    {
        const int32 First = FMath::Max(4, FMath::RoundToInt32(From * ProbeRate) * 2);
        const int32 Last = FMath::Min(In.Num(), FMath::RoundToInt32(To * ProbeRate) * 2);
        int32 Most = 0;
        for (int32 Index = First; Index < Last; ++Index)
        {
            Most = FMath::Max(Most, FMath::Abs(static_cast<int32>(In[Index]) - 2 * In[Index - 2] + In[Index - 4]));
        }
        return static_cast<float>(Most) / 32768.f;
    }

    inline float ToDb(float Gain) { return 20.f * FMath::LogX(10.f, FMath::Max(Gain, 1.0e-7f)); }
}

#endif // WITH_DEV_AUTOMATION_TESTS
