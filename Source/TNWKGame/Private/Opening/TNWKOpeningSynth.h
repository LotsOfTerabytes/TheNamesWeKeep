// The Names We Keep: unofficial fan concept. TEMP sound for the early playable, made entirely from arithmetic: filtered
// noise and damped tones, no recordings. It stands in for the soundscape and Foley (US-AUD) and must never ship.

#pragma once

#include "CoreMinimal.h"

enum class ETNWKSynthSound : uint8
{
    StepDirt,
    StepWood,
    Hoof,
    Knock,
    Scrape,
    Pour,
    Paper,
    Bell,
    Whistle,
    /** A pistol, out of doors: a crack, a push and what comes back off the hills. */
    Shot,
    /** A hammer on nothing, or a round going in. */
    Click,
    Count
};

/** Mixes one-shots, wind and wheels into stereo 16-bit frames. Safe to call from the game and audio threads. */
class FTNWKOpeningSynth
{
public:
    static constexpr int32 Rate = 48000;

    FTNWKOpeningSynth();

    /** Pan -1 left to 1 right. Speed is a playback rate. */
    void Play(ETNWKSynthSound Sound, float Gain, float Pan = 0.0f, float Speed = 1.0f);
    /** Continuous layers; each eases to its target. Master 0 is silence. */
    void SetBeds(float Wind, float Wheels, float WheelsPan, float InMaster);
    /** A fire's breath and crackle, and crickets. */
    void SetNight(float Fire, float FirePan, float Crickets);
    void Render(int16* Out, int32 Frames);

    const TArray<float>& GetBuffer(ETNWKSynthSound Sound) const { return Buffers[static_cast<int32>(Sound)]; }

private:
    struct FVoice
    {
        const TArray<float>* Data = nullptr;
        double At = 0.0;
        double Step = 1.0;
        float Left = 0.0f;
        float Right = 0.0f;
    };
    float Noise();

    TArray<float> Buffers[static_cast<int32>(ETNWKSynthSound::Count)];
    FCriticalSection Lock;
    TArray<FVoice> Voices;
    float Target[7] = {};
    float Now[7] = {};
    float FireLow[2] = {};
    float Crackle = 0.0f;
    float CrackleTone = 0.0f;
    uint32 Seed = 0x2F6E2B1u;
    double Clock = 0.0;
    float WindLow[2] = { 0, 0 };
    float WindBand[2] = { 0, 0 };
    float Rumble[2] = { 0, 0 };
};
