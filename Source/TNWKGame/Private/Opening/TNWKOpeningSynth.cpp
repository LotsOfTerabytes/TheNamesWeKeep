#include "Opening/TNWKOpeningSynth.h"

#include "Math/RandomStream.h"
#include "Misc/ScopeLock.h"

namespace
{
    constexpr float RateF = static_cast<float>(FTNWKOpeningSynth::Rate);

    /** One-pole low pass coefficient. */
    float Pole(float Hz) { return 1.0f - FMath::Exp(-2.0f * PI * Hz / RateF); }

    struct FTone { float Hz; float Gain; float Decay; };

    /** Damped tones and band-limited noise: enough for boots, hooves, wood and bells. */
    TArray<float> Strike(int32 Seed, float Seconds, std::initializer_list<FTone> Tones, float NoiseGain, float LowHz, float HighHz, float NoiseDecay, float Attack = 0.002f)
    {
        FRandomStream Random(Seed);
        TArray<float> Out;
        Out.SetNumZeroed(FMath::RoundToInt32(Seconds * RateF));
        float Low = 0.0f, Lower = 0.0f, High = 0.0f;
        for (int32 Index = 0; Index < Out.Num(); ++Index)
        {
            const float T = static_cast<float>(Index) / RateF;
            float Value = 0.0f;
            for (const FTone& Tone : Tones) { Value += Tone.Gain * FMath::Sin(2.0f * PI * Tone.Hz * T) * FMath::Exp(-T / Tone.Decay); }
            const float White = Random.FRandRange(-1.0f, 1.0f);
            Low += Pole(HighHz) * (White - Low);
            Lower += Pole(HighHz) * (Low - Lower);
            High += Pole(LowHz) * (Lower - High);
            Value += NoiseGain * (Lower - High) * FMath::Exp(-T / NoiseDecay);
            const float Tail = FMath::Clamp((Seconds - T) / 0.012f, 0.0f, 1.0f);
            Out[Index] = Value * FMath::Clamp(T / Attack, 0.0f, 1.0f) * Tail;
        }
        return Out;
    }

    /** Noise under a hand-drawn envelope: a drag, a pour, a page. */
    TArray<float> Rub(int32 Seed, float Seconds, float LowHz, float HighHz, TFunctionRef<float(float)> Envelope)
    {
        TArray<float> Out = Strike(Seed, Seconds, {}, 1.0f, LowHz, HighHz, 1000.0f, 0.004f);
        for (int32 Index = 0; Index < Out.Num(); ++Index) { Out[Index] *= Envelope(static_cast<float>(Index) / Out.Num()); }
        return Out;
    }

    void Normalise(TArray<float>& Data, float Peak)
    {
        float Most = 1.0e-6f;
        for (const float Value : Data) { Most = FMath::Max(Most, FMath::Abs(Value)); }
        for (float& Value : Data) { Value *= Peak / Most; }
    }
}

FTNWKOpeningSynth::FTNWKOpeningSynth()
{
    const auto Slot = [this](ETNWKSynthSound Sound) -> TArray<float>& { return Buffers[static_cast<int32>(Sound)]; };
    Slot(ETNWKSynthSound::StepDirt) = Strike(3, 0.16f, { { 72.0f, 0.5f, 0.025f } }, 2.2f, 180.0f, 1500.0f, 0.032f, 0.004f);
    Slot(ETNWKSynthSound::StepWood) = Strike(5, 0.20f, { { 118.0f, 0.7f, 0.035f }, { 236.0f, 0.3f, 0.022f } }, 1.4f, 250.0f, 1900.0f, 0.016f);
    Slot(ETNWKSynthSound::Hoof) = Strike(7, 0.18f, { { 88.0f, 0.9f, 0.030f }, { 410.0f, 0.12f, 0.012f } }, 1.8f, 220.0f, 1700.0f, 0.020f);
    Slot(ETNWKSynthSound::Knock) = Strike(9, 0.28f, { { 196.0f, 0.7f, 0.055f }, { 431.0f, 0.4f, 0.035f }, { 790.0f, 0.2f, 0.018f } }, 1.0f, 300.0f, 2600.0f, 0.008f);
    Slot(ETNWKSynthSound::Scrape) = Rub(11, 0.75f, 260.0f, 1300.0f, [](float A) { return FMath::Sin(PI * A) * (0.72f + 0.28f * FMath::Sin(A * 95.0f)); });
    Slot(ETNWKSynthSound::Pour) = Rub(13, 1.1f, 500.0f, 2600.0f, [](float A) { return FMath::Min(A * 9.0f, 1.0f) * FMath::Min((1.0f - A) * 5.0f, 1.0f) * (0.8f + 0.2f * FMath::Sin(A * 160.0f) * FMath::Sin(A * 47.0f)); });
    Slot(ETNWKSynthSound::Paper) = Rub(15, 0.34f, 1800.0f, 6500.0f, [](float A) { return FMath::Square(FMath::Sin(PI * FMath::Min(A * 1.7f, 1.0f))) + 0.5f * FMath::Square(FMath::Sin(PI * FMath::Clamp(A * 2.6f - 1.4f, 0.0f, 1.0f))); });
    Slot(ETNWKSynthSound::Bell) = Strike(17, 0.75f, { { 2093.0f, 0.5f, 0.16f }, { 3340.0f, 0.28f, 0.10f }, { 4710.0f, 0.12f, 0.06f } }, 0.0f, 200.0f, 2000.0f, 0.01f);
    {
        // Two notes through the teeth, the second rising: a tone with breath in it.
        TArray<float>& Out = Slot(ETNWKSynthSound::Whistle);
        Out.SetNumZeroed(FMath::RoundToInt32(0.85f * RateF));
        FRandomStream Breath(19);
        float Phase = 0.0f;
        for (int32 Index = 0; Index < Out.Num(); ++Index)
        {
            const float T = static_cast<float>(Index) / RateF;
            const bool bSecond = T > 0.32f;
            const float A = bSecond ? (T - 0.32f) / 0.53f : T / 0.26f;
            if (A >= 1.0f) { continue; }
            const float Hz = bSecond ? 1500.0f + 620.0f * FMath::Square(FMath::Sin(A * PI * 0.62f)) : 1980.0f - 260.0f * A;
            Phase += 2.0f * PI * Hz / RateF;
            Out[Index] = FMath::Pow(FMath::Sin(PI * A), 0.6f) * (FMath::Sin(Phase) + 0.10f * Breath.FRandRange(-1.0f, 1.0f));
        }
    }
    {
        TArray<float>& Out = Slot(ETNWKSynthSound::Shot);
        Out = Strike(23, 1.2f, { { 62.0f, 1.0f, 0.045f }, { 121.0f, 0.5f, 0.022f } }, 5.0f, 260.0f, 7000.0f, 0.011f, 0.0006f);
        const TArray<float> Body = Strike(29, 1.2f, {}, 3.0f, 110.0f, 1500.0f, 0.075f, 0.001f);
        const TArray<float> Hills = Strike(31, 1.2f, {}, 0.9f, 120.0f, 700.0f, 0.26f, 0.09f);
        for (int32 Index = 0; Index < Out.Num(); ++Index) { Out[Index] += Body[Index] + Hills[Index]; }
    }
    Slot(ETNWKSynthSound::Click) = Strike(37, 0.09f, { { 2350.0f, 0.5f, 0.006f }, { 3900.0f, 0.3f, 0.004f }, { 640.0f, 0.4f, 0.010f } }, 0.8f, 900.0f, 6000.0f, 0.004f, 0.0005f);
    for (TArray<float>& Buffer : Buffers) { Normalise(Buffer, 0.7f); }
}

float FTNWKOpeningSynth::Noise()
{
    Seed ^= Seed << 13;
    Seed ^= Seed >> 17;
    Seed ^= Seed << 5;
    return static_cast<float>(static_cast<int32>(Seed)) / 2147483648.0f;
}

void FTNWKOpeningSynth::Play(ETNWKSynthSound Sound, float Gain, float Pan, float Speed)
{
    if (Gain < 0.004f || Sound == ETNWKSynthSound::Count) { return; }
    FScopeLock Hold(&Lock);
    if (Voices.Num() >= 24) { return; }
    FVoice& Voice = Voices.AddDefaulted_GetRef();
    Voice.Data = &Buffers[static_cast<int32>(Sound)];
    Voice.Step = FMath::Clamp(Speed, 0.5f, 2.0f);
    const float Angle = (FMath::Clamp(Pan, -1.0f, 1.0f) + 1.0f) * PI * 0.25f; // Equal power.
    Voice.Left = FMath::Min(Gain, 1.0f) * FMath::Cos(Angle);
    Voice.Right = FMath::Min(Gain, 1.0f) * FMath::Sin(Angle);
}

void FTNWKOpeningSynth::SetBeds(float Wind, float Wheels, float WheelsPan, float InMaster)
{
    FScopeLock Hold(&Lock);
    Target[0] = FMath::Clamp(Wind, 0.0f, 1.0f);
    Target[1] = FMath::Clamp(Wheels, 0.0f, 1.0f);
    Target[2] = FMath::Clamp(WheelsPan, -1.0f, 1.0f);
    Target[3] = FMath::Clamp(InMaster, 0.0f, 1.0f);
}

void FTNWKOpeningSynth::SetNight(float Fire, float FirePan, float Crickets)
{
    FScopeLock Hold(&Lock);
    Target[4] = FMath::Clamp(Fire, 0.0f, 1.0f);
    Target[5] = FMath::Clamp(FirePan, -1.0f, 1.0f);
    Target[6] = FMath::Clamp(Crickets, 0.0f, 1.0f);
}

void FTNWKOpeningSynth::Render(int16* Out, int32 Frames)
{
    FScopeLock Hold(&Lock);
    static const float Ease = Pole(0.6f);
    static const float WindFloor = Pole(110.0f);
    static const float RumbleTop = Pole(150.0f);
    static const float FireTop = Pole(420.0f);
    for (int32 Frame = 0; Frame < Frames; ++Frame)
    {
        for (int32 Bed = 0; Bed < 7; ++Bed) { Now[Bed] += Ease * 4.0f * (Target[Bed] - Now[Bed]); }
        Clock += 1.0 / Rate;
        if (Clock > 100000.0) { Clock = 0.0; }
        float Side[2] = { 0.0f, 0.0f };

        // Wind: noise through a slowly wandering low pass, with gusts that never repeat in step.
        const float T = static_cast<float>(Clock);
        const float Gust = 0.55f + 0.25f * FMath::Sin(T * 0.37f) + 0.20f * FMath::Sin(T * 0.151f + 1.3f);
        const float WindTop = FMath::Clamp(2.0f * PI * (170.0f + 330.0f * Gust) / RateF, 0.0f, 1.0f);
        // Wheels: a low rumble with the unevenness of the road in it.
        const float Uneven = 0.7f + 0.3f * FMath::Sin(T * 9.1f) * FMath::Sin(T * 3.7f);
        for (int32 Ear = 0; Ear < 2; ++Ear)
        {
            WindLow[Ear] += WindTop * (Noise() - WindLow[Ear]);
            WindBand[Ear] += WindFloor * (WindLow[Ear] - WindBand[Ear]);
            Side[Ear] += Now[0] * Gust * 0.75f * (WindLow[Ear] - WindBand[Ear]);
            Rumble[Ear] += RumbleTop * (Noise() - Rumble[Ear]);
            Side[Ear] += Now[1] * Uneven * 1.3f * Rumble[Ear] * (1.0f + (Ear == 0 ? -0.6f : 0.6f) * Now[2]);
        }
        if (Now[4] > 0.001f)
        {
            // A low breath, and sparks at no fixed rate: now and then a loud one.
            if (Noise() > 0.99955f) { Crackle = 0.25f + 0.75f * FMath::Square(FMath::Abs(Noise())); CrackleTone = 0.3f + 0.7f * FMath::Abs(Noise()); }
            Crackle *= 0.9955f;
            const float Snap = Crackle * Crackle * Noise() * CrackleTone;
            for (int32 Ear = 0; Ear < 2; ++Ear)
            {
                FireLow[Ear] += FireTop * (Noise() - FireLow[Ear]);
                Side[Ear] += Now[4] * (0.30f * FireLow[Ear] * (0.8f + 0.2f * FMath::Sin(T * 1.9f)) + 0.32f * Snap) * (1.0f + (Ear == 0 ? -0.6f : 0.6f) * Now[5]);
            }
        }
        if (Now[6] > 0.001f)
        {
            // Two crickets, never quite together: three quick strokes and a rest.
            for (int32 Cricket = 0; Cricket < 2; ++Cricket)
            {
                const double Every = Cricket == 0 ? 0.83 : 1.09;
                const float Into = static_cast<float>(FMath::Fmod(Clock, Every));
                if (Into > 0.135f) { continue; }
                const float Stroke = FMath::Square(FMath::Sin(PI * Into / 0.045f));
                const float Song = 0.016f * Now[6] * Stroke * static_cast<float>(FMath::Sin(2.0 * UE_DOUBLE_PI * (Cricket == 0 ? 4150.0 : 4480.0) * Into));
                Side[Cricket] += Song;
                Side[1 - Cricket] += Song * 0.35f;
            }
        }
        for (FVoice& Voice : Voices)
        {
            const int32 Index = static_cast<int32>(Voice.At);
            if (Index + 1 >= Voice.Data->Num()) { continue; }
            const float Value = FMath::Lerp((*Voice.Data)[Index], (*Voice.Data)[Index + 1], static_cast<float>(Voice.At - Index));
            Side[0] += Value * Voice.Left;
            Side[1] += Value * Voice.Right;
            Voice.At += Voice.Step;
        }
        for (int32 Ear = 0; Ear < 2; ++Ear)
        {
            // A soft knee, so a busy moment rounds off instead of clipping.
            const float Mixed = FMath::Tanh(Side[Ear] * Now[3]) * 0.9f;
            Out[Frame * 2 + Ear] = static_cast<int16>(FMath::Clamp(Mixed, -1.0f, 1.0f) * 32000.0f);
        }
    }
    Voices.RemoveAllSwap([](const FVoice& Voice) { return static_cast<int32>(Voice.At) + 1 >= Voice.Data->Num(); }, EAllowShrinking::No);
}
