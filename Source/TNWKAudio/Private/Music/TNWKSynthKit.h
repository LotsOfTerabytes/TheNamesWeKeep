// The Names We Keep: unofficial fan concept. The few sound-making parts the score and the soundscape share: noise,
// filters, a plucked string, a bowed string, a soft drum and a small room. Audio thread only; nothing here allocates
// after construction.
#pragma once

#include "CoreMinimal.h"

namespace TNWKSynthKit
{
    constexpr int32 Rate = 48000;
    constexpr float RateF = 48000.f;

    /** One-pole low-pass coefficient for a cutoff. */
    inline float Pole(float Hz) { return 1.f - FMath::Exp(-2.f * PI * Hz / RateF); }

    inline float MidiToHz(float Note) { return 440.f * FMath::Pow(2.f, (Note - 69.f) / 12.f); }

    inline float DbToGain(float Db) { return FMath::Pow(10.f, Db / 20.f); }

    /** Rounds off above about half scale and never passes 1. Cheaper than a tanh and just as quiet about it. */
    inline float SoftClip(float X)
    {
        X = FMath::Clamp(X, -3.f, 3.f);
        const float Squared = X * X;
        return X * (27.f + Squared) / (27.f + 9.f * Squared);
    }

    struct FNoise
    {
        uint32 Seed = 0x2F6E2B1u;

        explicit FNoise(uint32 InSeed = 0x2F6E2B1u) : Seed(InSeed != 0 ? InSeed : 1u) {}

        /** -1 to 1. */
        float Next()
        {
            Seed ^= Seed << 13;
            Seed ^= Seed >> 17;
            Seed ^= Seed << 5;
            return static_cast<float>(static_cast<int32>(Seed)) / 2147483648.f;
        }

        /** 0 to 1. */
        float Unit() { return 0.5f + 0.5f * Next(); }

        float Range(float Low, float High) { return Low + (High - Low) * Unit(); }
    };

    /** State-variable filter: low, band and high from one input. Stable to about a sixth of the sample rate. */
    struct FFilter
    {
        float LowState = 0.f;
        float BandState = 0.f;
        float Drive = 0.1f;
        float Damp = 1.f;

        void Set(float Hz, float Q)
        {
            Drive = 2.f * FMath::Sin(PI * FMath::Min(Hz, 7500.f) / RateF);
            Damp = 1.f / FMath::Max(Q, 0.5f);
        }

        void Step(float In)
        {
            LowState += Drive * BandState;
            // The whisper of an offset keeps an emptying filter out of denormal numbers, which are very slow.
            const float High = In + 1.0e-18f - LowState - Damp * BandState;
            BandState += Drive * High;
        }

        float Low(float In) { Step(In); return LowState; }
        /** Unity gain at the centre whatever the Q. */
        float Band(float In) { Step(In); return BandState * Damp; }
        void Reset() { LowState = 0.f; BandState = 0.f; }
    };

    /** Equal-power pan, -1 left to 1 right. */
    inline void Pan(float Where, float& OutLeft, float& OutRight)
    {
        const float Angle = (FMath::Clamp(Where, -1.f, 1.f) + 1.f) * PI * 0.25f;
        OutLeft = FMath::Cos(Angle);
        OutRight = FMath::Sin(Angle);
    }

    /**
     * A plucked string: a burst of noise the length of the string, going round a delay line that loses a little top
     * and a little level each time (Karplus and Strong, with an all-pass for tuning and a pick position).
     */
    struct FPluck
    {
        static constexpr int32 Size = 2048;

        TArray<float> Line;
        int32 Write = 0;
        int32 Whole = 100;
        float Tune = 0.f;
        float TuneIn = 0.f;
        float TuneOut = 0.f;
        float Dull = 0.5f;
        float Loss = 0.99f;
        float Before = 0.f;
        float Left = 0.7f;
        float Right = 0.7f;
        float Level = 0.f;
        float Attack = 0.f;
        /** What the last strike cut off, let go gently so a stolen string never clicks. */
        float Letting = 0.f;
        float LastOut = 0.f;
        bool bSounding = false;

        FPluck() { Line.SetNumZeroed(Size); }

        /** Ring is the time to fall 60 dB; Bright 0 (thumb) to 1 (nail). */
        void Strike(float Hz, float Velocity, float Ring, float Bright, float Where, FNoise& Noise)
        {
            Letting += LastOut;
            LastOut = 0.f;
            const float Period = RateF / FMath::Clamp(Hz, 30.f, 2000.f);
            Dull = FMath::Lerp(0.5f, 0.16f, FMath::Clamp(Bright, 0.f, 1.f));
            const float Rest = Period - Dull - 0.2f;
            Whole = FMath::Clamp(FMath::FloorToInt32(Rest), 8, Size - 2);
            const float Fraction = Period - Dull - static_cast<float>(Whole);
            Tune = (1.f - Fraction) / (1.f + Fraction);
            TuneIn = 0.f;
            TuneOut = 0.f;
            Before = 0.f;
            Loss = FMath::Pow(10.f, -3.f * Period / (RateF * FMath::Max(Ring, 0.05f)));
            Level = Velocity;
            Attack = 0.f;
            Pan(Where, Left, Right);

            // Harder is brighter. The pick sits a seventh of the way along, which hollows out every seventh partial.
            const float Top = Pole(FMath::Lerp(900.f, 5200.f, FMath::Clamp(Velocity * (0.4f + 0.6f * Bright), 0.f, 1.f)));
            float First = 0.f;
            float Second = 0.f;
            float Mean = 0.f;
            const int32 Pick = FMath::Max(1, Whole / 7);
            for (int32 Index = 0; Index < Whole; ++Index)
            {
                First += Top * (Noise.Next() - First);
                Second += Top * (First - Second);
                Line[Index] = Second;
                Mean += Second;
            }
            Mean /= static_cast<float>(Whole);
            float Power = 1.0e-9f;
            for (int32 Index = Whole - 1; Index >= 0; --Index)
            {
                const float Comb = Index >= Pick ? Line[Index - Pick] : Line[Index - Pick + Whole];
                Line[Index] = Line[Index] - Mean - 0.7f * (Comb - Mean);
                Power += Line[Index] * Line[Index];
            }
            // The same loudness whatever the noise happened to be.
            const float Even = 0.30f / FMath::Sqrt(Power / static_cast<float>(Whole));
            float Drift = 0.f;
            for (int32 Index = 0; Index < Whole; ++Index) { Drift += Line[Index]; }
            Drift /= static_cast<float>(Whole);
            for (int32 Index = 0; Index < Whole; ++Index) { Line[Index] = (Line[Index] - Drift) * Even; }
            Write = Whole & (Size - 1);
            bSounding = true;
        }

        /** Damps the string with the side of the hand. */
        void Mute() { Loss = FMath::Min(Loss, 0.90f); }

        float Next()
        {
            float Out = Letting;
            Letting *= 0.996f;
            if (FMath::Abs(Letting) < 1.0e-6f) { Letting = 0.f; }
            if (bSounding)
            {
                const float Read = Line[(Write - Whole + Size) & (Size - 1)];
                const float Soft = (1.f - Dull) * Read + Dull * Before;
                Before = Read;
                const float Tuned = Tune * (Soft - TuneOut) + TuneIn;
                TuneIn = Soft;
                TuneOut = Tuned;
                Line[Write] = Loss * Tuned;
                Write = (Write + 1) & (Size - 1);
                Attack = FMath::Min(1.f, Attack + 1.f / 96.f);
                LastOut = Read * Level * Attack;
                Out += LastOut;
            }
            return Out;
        }

        /** Called now and then; a string too quiet to hear costs nothing until it is struck again. */
        void Rest()
        {
            if (!bSounding) { return; }
            float Most = 0.f;
            for (int32 Index = 0; Index < Whole; Index += 3) { Most = FMath::Max(Most, FMath::Abs(Line[(Write - 1 - Index + Size) & (Size - 1)])); }
            if (Most * Level < 4.0e-5f)
            {
                Letting += LastOut;
                LastOut = 0.f;
                bSounding = false;
            }
        }

        void Silence()
        {
            bSounding = false;
            Letting = 0.f;
            LastOut = 0.f;
        }
    };

    /** Two notes held on a low fiddle: three slightly unsteady saws through a dark body, with rosin in the bow. */
    struct FBow
    {
        float Phase[3] = {};
        float Step[3] = {};
        float Drift = 0.f;
        float Swell = 0.f;
        float Target = 0.f;
        float Rise = 0.f;
        float Fall = 0.f;
        float Level = 0.f;
        FFilter Body;
        FFilter Box;
        FFilter Rosin;
        FNoise Noise{ 0x51ED270Bu };

        bool IsSounding() const { return Swell > 0.f || Target > 0.f; }

        void Start(float RootHz, float UpperHz, float InLevel, float Seconds)
        {
            Step[0] = RootHz / RateF;
            Step[1] = RootHz * 1.0021f / RateF;
            Step[2] = UpperHz * 0.9988f / RateF;
            Level = InLevel;
            Target = 1.f;
            Rise = 1.f / (FMath::Max(Seconds, 0.05f) * RateF);
            Body.Set(FMath::Clamp(RootHz * 5.f, 320.f, 900.f), 0.8f);
            Box.Set(235.f, 2.2f);
            Rosin.Set(1700.f, 1.2f);
        }

        void Release(float Seconds)
        {
            Target = 0.f;
            Fall = 1.f / (FMath::Max(Seconds, 0.05f) * RateF);
        }

        /** A saw with its corner rounded over one sample, so it doesn't fizz. */
        static float Saw(float At, float By)
        {
            float Value = 2.f * At - 1.f;
            if (At < By) { const float T = At / By; Value -= T + T - T * T - 1.f; }
            else if (At > 1.f - By) { const float T = (At - 1.f) / By; Value -= T * T + T + T + 1.f; }
            return Value;
        }

        /** Slow is one value a block: the bow's uneven pressure, near 1. */
        float Next(float Slow)
        {
            Swell = Target > Swell ? FMath::Min(Target, Swell + Rise) : FMath::Max(Target, Swell - Fall);
            float Sum = 0.f;
            for (int32 Index = 0; Index < 3; ++Index)
            {
                Phase[Index] += Step[Index];
                if (Phase[Index] >= 1.f) { Phase[Index] -= 1.f; }
                Sum += Saw(Phase[Index], Step[Index]) * (Index == 2 ? 0.55f : 0.5f);
            }
            const float Scrape = Rosin.Band(Noise.Next()) * 0.10f;
            const float Dark = Body.Low(Sum + Scrape);
            const float Out = 0.72f * Dark + 0.5f * Box.Band(Sum);
            return Out * Level * Slow * Swell * Swell * (3.f - 2.f * Swell);
        }

        void Silence()
        {
            Swell = 0.f;
            Target = 0.f;
            Body.Reset();
            Box.Reset();
            Rosin.Reset();
        }
    };

    /** A hand on a loose skin: a falling low tone and a dull knock. */
    struct FDrum
    {
        float Phase = 0.f;
        float Hz = 60.f;
        float Bend = 0.f;
        float Tone = 0.f;
        float Knock = 0.f;
        float Low = 0.f;
        float Lower = 0.f;
        float Open = 0.f;
        float KnockTop = Pole(340.f);
        FNoise Noise{ 0x1B873593u };

        bool IsSounding() const { return Tone > 1.0e-5f || Knock > 1.0e-5f; }

        void Strike(float InHz, float Velocity)
        {
            Hz = InHz;
            Bend = 0.55f;
            Tone = FMath::Max(Tone, 0.f) * 0.3f + Velocity;
            Knock = Velocity * 0.8f;
            Open = 0.f;
        }

        float Next()
        {
            Phase += Hz * (1.f + Bend) / RateF;
            if (Phase >= 1.f) { Phase -= 1.f; }
            Bend *= 0.99925f;
            Tone *= 0.99988f;
            Knock *= 0.9985f;
            Open = FMath::Min(1.f, Open + 1.f / 160.f);
            Low += KnockTop * (Noise.Next() - Low);
            Lower += KnockTop * (Low - Lower);
            // Not a whole cycle's start at once: Open keeps a second strike from clicking.
            return FMath::Sin(2.f * PI * Phase) * Tone * Open + Lower * Knock * 3.f * Open;
        }

        void Silence() { Tone = 0.f; Knock = 0.f; }
    };

    /** A small wooden room, or a long way off out of doors: four delay lines that feed one another. */
    struct FRoom
    {
        static constexpr int32 Size = 4096;
        static constexpr int32 Lines = 4;

        TArray<float> Line[Lines];
        float Dark[Lines] = {};
        int32 Write = 0;
        float Keep = 0.72f;
        float Top = 0.35f;

        FRoom() { for (TArray<float>& Each : Line) { Each.SetNumZeroed(Size); } }

        void Set(float Seconds, float TopHz)
        {
            Keep = FMath::Pow(10.f, -3.f * 0.047f / FMath::Max(Seconds, 0.1f));
            Top = Pole(TopHz);
        }

        void Next(float InLeft, float InRight, float& OutLeft, float& OutRight)
        {
            static constexpr int32 Length[Lines] = { 1559, 1951, 2417, 2963 };
            float Tap[Lines];
            for (int32 Index = 0; Index < Lines; ++Index)
            {
                const float Read = Line[Index][(Write - Length[Index] + Size) & (Size - 1)];
                Dark[Index] += Top * (Read - Dark[Index]);
                Tap[Index] = Dark[Index] * Keep;
            }
            const float Half = 0.5f * (Tap[0] + Tap[1] + Tap[2] + Tap[3]);
            Line[0][Write] = InLeft + Tap[0] - Half + 1.0e-18f;
            Line[1][Write] = InRight + Tap[1] - Half + 1.0e-18f;
            Line[2][Write] = InLeft + Tap[2] - Half + 1.0e-18f;
            Line[3][Write] = InRight + Tap[3] - Half + 1.0e-18f;
            Write = (Write + 1) & (Size - 1);
            OutLeft = Tap[0] + 0.7f * Tap[2];
            OutRight = Tap[1] + 0.7f * Tap[3];
        }

        void Silence()
        {
            for (int32 Index = 0; Index < Lines; ++Index)
            {
                FMemory::Memzero(Line[Index].GetData(), Line[Index].Num() * sizeof(float));
                Dark[Index] = 0.f;
            }
        }
    };
}
