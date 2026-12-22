// The Names We Keep: unofficial fan concept. Makes the outdoors out of noise, filters and a few whistles (US-AUD-01).
#pragma once

#include "CoreMinimal.h"
#include "HAL/CriticalSection.h"
#include "Music/TNWKPcmSource.h"
#include "Music/TNWKSynthKit.h"
#include "Soundscape/TNWKSoundscapeModel.h"

struct FTNWKSoundscapeCommand
{
    FTNWKSoundscapeMix Mix;
    float Volume = 1.f;
    /** Somebody is speaking: the beds sit back and nothing far off calls over them. */
    bool bSpeech = false;
    /** Under a cover: get there in half a second instead of several. */
    bool bQuick = false;
};

class FTNWKSoundscapeSynth final : public ITNWKPcmSource
{
public:
    FTNWKSoundscapeSynth();

    /** Any thread. */
    void Send(const FTNWKSoundscapeCommand& Command);

    virtual void RenderPcm(int16* Out, int32 Frames) override;

    // Tests only, between renders.
    float GetLevel(ETNWKSoundLayer Layer) const { return Now[Layer]; }
    int32 GetCallCount(ETNWKSoundLayer Layer) const { return CallCount[static_cast<int32>(Layer)]; }

private:
    static constexpr int32 Chunk = 32;
    static constexpr int32 CallSlots = 5;
    static constexpr int32 CricketCount = 3;

    /** One animal calling once, from one place. */
    struct FCall
    {
        int32 Song = INDEX_NONE;
        int32 Note = 0;
        /** Samples until the note begins; then how far into it we are. */
        int32 Wait = 0;
        int32 Into = 0;
        float Phase = 0.f;
        float Pulse = 0.f;
        float Pitch = 1.f;
        float Level = 0.f;
        float Left = 0.7f;
        float Right = 0.7f;
        float Dull = 1.f;
        float Dulled = 0.f;
    };

    void MixChunk(int16* Out, int32 Frames);
    void StartCalls(float Seconds);
    bool RenderCall(FCall& Call, float* Left, float* Right, int32 Frames);

    FCriticalSection Lock;
    FTNWKSoundscapeCommand Sent;
    FTNWKSoundscapeCommand Wanted;

    FTNWKSoundscapeMix Now;
    float Master = 0.f;
    bool bAsleep = true;
    double Clock = 0.0;

    TNWKSynthKit::FNoise Noise{ 0x3C6EF372u };
    TNWKSynthKit::FNoise Chance{ 0x0BB67AE8u };
    float WindLow[2] = {};
    float WindFloor[2] = {};
    TNWKSynthKit::FFilter Leaves[2];
    TNWKSynthKit::FFilter Hiss[2];
    TNWKSynthKit::FFilter Roof[2];
    float Drop[2] = {};
    TNWKSynthKit::FFilter Splash[2];
    TNWKSynthKit::FFilter Run[2];
    TNWKSynthKit::FFilter Bubble[2];
    TNWKSynthKit::FFilter Buzz;
    float Wall[2] = {};
    float CricketPhase[CricketCount] = {};
    float CricketAt[CricketCount] = { 0.f, 0.31f, 0.62f };

    FCall Calls[CallSlots];
    /** Seconds until each layer's next call. */
    float Due[FTNWKSoundscapeMix::LayerCount] = {};
    int32 CallCount[FTNWKSoundscapeMix::LayerCount] = {};
    float EchoFor = 0.f;
    TNWKSynthKit::FRoom Hills;
};
