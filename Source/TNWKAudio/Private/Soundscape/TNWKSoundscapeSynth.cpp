// The Names We Keep: unofficial fan concept.
#include "Soundscape/TNWKSoundscapeSynth.h"

#include "Misc/ScopeLock.h"

namespace TNWKSoundscapeSynth
{
    using EPart = ETNWKSoundLayer;

    /** One whistle, hoot or croak: a tone that passes through three pitches. */
    struct FCallNote
    {
        float Gap;
        float Length;
        float From;
        float Middle;
        float To;
        float Level;
        float WobbleHz;
        float Wobble;
        /** Above 0: broken up at this rate, which makes a croak. */
        float Rasp;
    };

    struct FSong
    {
        EPart Layer;
        int32 Count;
        FCallNote Notes[7];
    };

    const FSong Songs[] =
    {
        // Three small birds that were never in a field guide.
        { EPart::Songbirds, 4, {
            { 0.f, 0.16f, 3300.f, 3420.f, 3350.f, 0.8f, 0.f, 0.f, 0.f },
            { 0.07f, 0.13f, 2900.f, 2960.f, 2850.f, 0.9f, 0.f, 0.f, 0.f },
            { 0.05f, 0.10f, 3700.f, 3500.f, 3150.f, 0.7f, 0.f, 0.f, 0.f },
            { 0.04f, 0.34f, 2700.f, 2820.f, 2600.f, 0.8f, 22.f, 0.05f, 0.f } } },
        { EPart::Songbirds, 5, {
            { 0.f, 0.07f, 4300.f, 4700.f, 4200.f, 0.6f, 0.f, 0.f, 0.f },
            { 0.06f, 0.07f, 4300.f, 4700.f, 4200.f, 0.7f, 0.f, 0.f, 0.f },
            { 0.06f, 0.07f, 4250.f, 4650.f, 4150.f, 0.8f, 0.f, 0.f, 0.f },
            { 0.06f, 0.07f, 4200.f, 4600.f, 4100.f, 0.7f, 0.f, 0.f, 0.f },
            { 0.06f, 0.08f, 4100.f, 4500.f, 3900.f, 0.5f, 0.f, 0.f, 0.f } } },
        { EPart::Songbirds, 2, {
            { 0.f, 0.30f, 2350.f, 2480.f, 2440.f, 0.9f, 0.f, 0.f, 0.f },
            { 0.12f, 0.42f, 2080.f, 2050.f, 1980.f, 0.8f, 6.f, 0.01f, 0.f } } },
        { EPart::Raven, 3, {
            { 0.f, 0.27f, 1080.f, 1220.f, 980.f, 0.9f, 0.f, 0.f, 92.f },
            { 0.30f, 0.25f, 1060.f, 1190.f, 960.f, 1.0f, 0.f, 0.f, 90.f },
            { 0.42f, 0.31f, 1020.f, 1130.f, 900.f, 0.7f, 0.f, 0.f, 84.f } } },
        { EPart::Owl, 4, {
            { 0.f, 0.30f, 330.f, 352.f, 338.f, 0.8f, 0.f, 0.f, 0.f },
            { 0.36f, 0.16f, 338.f, 350.f, 344.f, 0.6f, 0.f, 0.f, 0.f },
            { 0.10f, 0.42f, 340.f, 356.f, 330.f, 1.0f, 0.f, 0.f, 0.f },
            { 0.52f, 0.46f, 334.f, 344.f, 318.f, 0.8f, 0.f, 0.f, 0.f } } },
        { EPart::Coyote, 5, {
            { 0.f, 0.13f, 620.f, 760.f, 640.f, 0.5f, 0.f, 0.f, 0.f },
            { 0.09f, 0.14f, 640.f, 800.f, 660.f, 0.6f, 0.f, 0.f, 0.f },
            { 0.12f, 1.90f, 480.f, 930.f, 700.f, 1.0f, 5.2f, 0.012f, 0.f },
            { 0.70f, 1.50f, 560.f, 1080.f, 820.f, 0.6f, 6.0f, 0.016f, 0.f },
            { 0.25f, 1.10f, 520.f, 860.f, 560.f, 0.7f, 5.0f, 0.012f, 0.f } } }
    };

    /** How one kind of animal is heard: how long between calls, how loud, and how much the air takes off the top. */
    struct FKind
    {
        EPart Layer;
        float Soonest;
        float Latest;
        float Level;
        float NearHz;
        float FarHz;
        bool bWaitsForSpeech;
    };

    constexpr FKind Kinds[] =
    {
        { EPart::Songbirds, 1.2f, 6.f, 0.050f, 9000.f, 2600.f, false },
        { EPart::Raven, 25.f, 80.f, 0.090f, 3500.f, 1200.f, true },
        { EPart::Owl, 18.f, 55.f, 0.055f, 1800.f, 600.f, true },
        { EPart::Coyote, 70.f, 190.f, 0.050f, 1500.f, 700.f, true }
    };

    float Ease(float X) { return X * X * (3.f - 2.f * X); }
}

FTNWKSoundscapeSynth::FTNWKSoundscapeSynth()
{
    using namespace TNWKSynthKit;
    for (int32 Ear = 0; Ear < 2; ++Ear)
    {
        Leaves[Ear].Set(2300.f, 0.6f);
        Hiss[Ear].Set(3600.f, 0.5f);
        Roof[Ear].Set(Ear == 0 ? 520.f : 560.f, 0.6f);
        Splash[Ear].Set(Ear == 0 ? 1500.f : 1750.f, 3.f);
        Run[Ear].Set(Ear == 0 ? 700.f : 760.f, 0.6f);
        Bubble[Ear].Set(1300.f, 4.f);
    }
    Buzz.Set(5200.f, 3.f);
    Hills.Set(1.6f, 1500.f);
    for (const TNWKSoundscapeSynth::FKind& Kind : TNWKSoundscapeSynth::Kinds)
    {
        Due[static_cast<int32>(Kind.Layer)] = Chance.Range(0.2f, 0.6f) * Kind.Soonest;
    }
}

void FTNWKSoundscapeSynth::Send(const FTNWKSoundscapeCommand& Command)
{
    FScopeLock Hold(&Lock);
    Sent = Command;
}

void FTNWKSoundscapeSynth::RenderPcm(int16* Out, int32 Frames)
{
    {
        FScopeLock Hold(&Lock);
        Wanted = Sent;
    }
    while (Frames > 0)
    {
        if (bAsleep)
        {
            if (Wanted.Volume <= 0.f || Wanted.Mix[ETNWKSoundLayer::Wind] <= 0.f)
            {
                FMemory::Memzero(Out, Frames * 2 * static_cast<int32>(sizeof(int16)));
                return;
            }
            // Wakes into the right place, and only the volume comes up.
            Now = Wanted.Mix;
            Master = 0.f;
            bAsleep = false;
        }
        const int32 Step = FMath::Min(Chunk, Frames);
        MixChunk(Out, Step);
        Out += Step * 2;
        Frames -= Step;
    }
}

void FTNWKSoundscapeSynth::StartCalls(float Seconds)
{
    using namespace TNWKSoundscapeSynth;
    for (const FKind& Kind : Kinds)
    {
        const float Gain = Now[Kind.Layer];
        float& Left = Due[static_cast<int32>(Kind.Layer)];
        if (Gain < 0.05f) { continue; }
        Left -= Seconds * Gain;
        if (Left > 0.f || (Kind.bWaitsForSpeech && Wanted.bSpeech)) { continue; }
        Left = Chance.Range(Kind.Soonest, Kind.Latest);

        FCall* Free = nullptr;
        for (FCall& Each : Calls) { if (Each.Song == INDEX_NONE) { Free = &Each; break; } }
        if (Free == nullptr) { continue; }
        int32 Match[UE_ARRAY_COUNT(Songs)];
        int32 Matches = 0;
        for (int32 Index = 0; Index < static_cast<int32>(UE_ARRAY_COUNT(Songs)); ++Index)
        {
            if (Songs[Index].Layer == Kind.Layer) { Match[Matches++] = Index; }
        }
        const float Far = Chance.Unit();
        *Free = FCall();
        Free->Song = Match[FMath::Min(static_cast<int32>(Chance.Unit() * static_cast<float>(Matches)), Matches - 1)];
        Free->Pitch = Chance.Range(0.93f, 1.07f);
        Free->Level = Kind.Level * FMath::Lerp(1.f, 0.28f, Far);
        Free->Dull = TNWKSynthKit::Pole(FMath::Lerp(Kind.NearHz, Kind.FarHz, Far));
        TNWKSynthKit::Pan(Chance.Range(-0.9f, 0.9f), Free->Left, Free->Right);
        ++CallCount[static_cast<int32>(Kind.Layer)];
    }
}

bool FTNWKSoundscapeSynth::RenderCall(FCall& Call, float* Left, float* Right, int32 Frames)
{
    using namespace TNWKSoundscapeSynth;
    const FSong& Song = Songs[Call.Song];
    for (int32 Index = 0; Index < Frames; ++Index)
    {
        float Value = 0.f;
        if (Call.Note < Song.Count)
        {
            const FCallNote& Note = Song.Notes[Call.Note];
            if (Call.Wait > 0) { --Call.Wait; }
            else
            {
                const float Length = Note.Length * TNWKSynthKit::RateF;
                const float At = static_cast<float>(Call.Into) / Length;
                const float Time = static_cast<float>(Call.Into) / TNWKSynthKit::RateF;
                float Hz = At < 0.4f
                    ? FMath::Lerp(Note.From, Note.Middle, Ease(At / 0.4f))
                    : FMath::Lerp(Note.Middle, Note.To, Ease((At - 0.4f) / 0.6f));
                if (Note.Wobble > 0.f) { Hz *= 1.f + Note.Wobble * FMath::Sin(2.f * PI * Note.WobbleHz * Time); }
                Call.Phase += Hz * Call.Pitch / TNWKSynthKit::RateF;
                if (Call.Phase >= 1.f) { Call.Phase -= 1.f; }
                const float Swell = Ease(FMath::Min(1.f, At / 0.25f)) * Ease(FMath::Min(1.f, (1.f - At) / 0.45f));
                Value = FMath::Sin(2.f * PI * Call.Phase);
                Value += 0.16f * Value * Value * Value; // A little throat.
                if (Note.Rasp > 0.f)
                {
                    Call.Pulse += Note.Rasp * Call.Pitch / TNWKSynthKit::RateF;
                    if (Call.Pulse >= 1.f) { Call.Pulse -= 1.f; }
                    const float Open = FMath::Sin(PI * Call.Pulse);
                    Value = (Value + 0.5f * Chance.Next()) * Open * Open * Open;
                }
                Value *= Swell * Note.Level * Call.Level;
                if (static_cast<float>(++Call.Into) >= Length)
                {
                    ++Call.Note;
                    Call.Into = 0;
                    if (Call.Note < Song.Count) { Call.Wait = FMath::RoundToInt32(Song.Notes[Call.Note].Gap * TNWKSynthKit::RateF); }
                }
            }
        }
        Call.Dulled += Call.Dull * (Value - Call.Dulled) + 1.0e-18f;
        Left[Index] += Call.Dulled * Call.Left;
        Right[Index] += Call.Dulled * Call.Right;
    }
    return Call.Note < Song.Count || FMath::Abs(Call.Dulled) > 1.0e-6f;
}

void FTNWKSoundscapeSynth::MixChunk(int16* Out, int32 Frames)
{
    using namespace TNWKSynthKit;
    using ELayer = ETNWKSoundLayer;
    const float Seconds = static_cast<float>(Frames) / RateF;
    const float Follow = 1.f - FMath::Exp(-Seconds / (Wanted.bQuick ? 0.10f : 2.5f));

    const FTNWKSoundscapeMix Before = Now;
    for (int32 Index = 0; Index < FTNWKSoundscapeMix::LayerCount; ++Index)
    {
        Now.Gain[Index] += (Wanted.Mix.Gain[Index] - Now.Gain[Index]) * Follow;
        if (Now.Gain[Index] < 1.0e-4f && Wanted.Mix.Gain[Index] <= 0.f) { Now.Gain[Index] = 0.f; }
    }
    // Going through a door is quicker than weather.
    Now.Muffle += (Wanted.Mix.Muffle - Now.Muffle) * (1.f - FMath::Exp(-Seconds / 0.18f));
    const float MasterTo = Wanted.Volume * (Wanted.bSpeech ? 0.66f : 1.f);
    const float MasterFrom = Master;
    Master += (MasterTo - Master) * (1.f - FMath::Exp(-Seconds / 0.35f));
    const float MasterStep = (Master - MasterFrom) / static_cast<float>(Frames);

    Clock += Seconds;
    if (Clock > 40000.0) { Clock = 0.0; }
    const float T = static_cast<float>(Clock);
    // Gusts from three slow waves that never line up.
    const float Gust = 0.55f + 0.23f * FMath::Sin(T * 0.37f) + 0.14f * FMath::Sin(T * 0.151f + 1.3f) + 0.08f * FMath::Sin(T * 0.83f + 0.4f);
    const float WindTop = Pole(150.f + 420.f * Gust * (0.4f + 0.6f * Now[ELayer::Wind]));
    const float FloorAt = Pole(90.f);
    const float WallAt = Pole(FMath::Lerp(14000.f, 620.f, FMath::Sqrt(Now.Muffle)));
    const float WallGain = FMath::Lerp(1.f, 0.5f, Now.Muffle);

    const float WindLevel = Now[ELayer::Wind] * (0.35f + 0.65f * Gust) * 0.55f;
    const float LeafLevel = Now[ELayer::Wind] * Now[ELayer::Wind] * Gust * Gust * 0.050f;
    const float RainLevel = Now[ELayer::Rain] * 0.075f;
    const float RoofLevel = Now[ELayer::RainRoof] * 0.12f;
    const float CreekLevel = Now[ELayer::Creek] * 0.055f;
    const float InsectLevel = Now[ELayer::Insects] * 0.012f * (0.75f + 0.25f * FMath::Sin(T * 0.6f));
    const float CricketLevel = Now[ELayer::Crickets] * 0.0085f;
    const float DropChance = (Now[ELayer::Rain] + Now[ELayer::RainRoof]) * 0.0016f;
    const bool bRain = Now[ELayer::Rain] + Now[ELayer::RainRoof] > 0.f || Before[ELayer::Rain] + Before[ELayer::RainRoof] > 0.f;
    if (Now[ELayer::Creek] > 0.f) { for (int32 Ear = 0; Ear < 2; ++Ear) { Bubble[Ear].Set(1150.f + 350.f * FMath::Sin(T * (Ear == 0 ? 5.3f : 6.7f)) * FMath::Sin(T * 2.1f), 4.f); } }

    float Side[2][Chunk] = {};
    for (int32 Ear = 0; Ear < 2; ++Ear)
    {
        for (int32 Index = 0; Index < Frames; ++Index)
        {
            const float Air = Noise.Next();
            WindLow[Ear] += WindTop * (Air - WindLow[Ear]);
            WindFloor[Ear] += FloorAt * (WindLow[Ear] - WindFloor[Ear]);
            Side[Ear][Index] += WindLevel * (WindLow[Ear] - WindFloor[Ear]) + LeafLevel * Leaves[Ear].Band(Air);
        }
        if (bRain)
        {
            for (int32 Index = 0; Index < Frames; ++Index)
            {
                const float Air = Noise.Next();
                if (Noise.Unit() < DropChance) { Drop[Ear] = Noise.Range(0.3f, 1.f); }
                Drop[Ear] *= 0.985f;
                const float Splat = Splash[Ear].Band(Drop[Ear] * Air);
                Side[Ear][Index] += RainLevel * (Hiss[Ear].Band(Air) + 0.9f * Splat) + RoofLevel * (Roof[Ear].Band(Air) + 1.6f * Splat);
            }
        }
        if (Now[ELayer::Creek] > 0.f)
        {
            for (int32 Index = 0; Index < Frames; ++Index)
            {
                const float Air = Noise.Next();
                Side[Ear][Index] += CreekLevel * (Run[Ear].Band(Air) + 0.8f * Bubble[Ear].Band(Air));
            }
        }
    }
    if (Now[ELayer::Insects] > 0.f)
    {
        for (int32 Index = 0; Index < Frames; ++Index)
        {
            const float Song = InsectLevel * Buzz.Band(Noise.Next());
            Side[0][Index] += Song;
            Side[1][Index] += 0.6f * Song;
        }
    }
    if (Now[ELayer::Crickets] > 0.f)
    {
        static constexpr float Every[CricketCount] = { 0.83f, 1.09f, 0.71f };
        static constexpr float Hz[CricketCount] = { 4150.f, 4480.f, 3920.f };
        static constexpr float Near[CricketCount] = { 1.f, 0.7f, 0.35f };
        static constexpr float Where[CricketCount] = { 0.15f, 0.8f, 0.55f };
        for (int32 Cricket = 0; Cricket < CricketCount; ++Cricket)
        {
            for (int32 Index = 0; Index < Frames; ++Index)
            {
                CricketAt[Cricket] += 1.f / RateF;
                if (CricketAt[Cricket] >= Every[Cricket]) { CricketAt[Cricket] -= Every[Cricket]; }
                if (CricketAt[Cricket] > 0.135f) { continue; }
                const float Stroke = FMath::Sin(PI * CricketAt[Cricket] / 0.045f);
                CricketPhase[Cricket] += Hz[Cricket] / RateF;
                if (CricketPhase[Cricket] >= 1.f) { CricketPhase[Cricket] -= 1.f; }
                const float Song = CricketLevel * Near[Cricket] * Stroke * Stroke * FMath::Sin(2.f * PI * CricketPhase[Cricket]);
                Side[0][Index] += Song * (1.f - Where[Cricket]);
                Side[1][Index] += Song * Where[Cricket];
            }
        }
    }

    StartCalls(Seconds);
    float Far[2][Chunk] = {};
    for (FCall& Each : Calls)
    {
        if (Each.Song == INDEX_NONE) { continue; }
        EchoFor = 2.5f;
        if (!RenderCall(Each, Far[0], Far[1], Frames)) { Each.Song = INDEX_NONE; }
    }
    if (EchoFor > 0.f)
    {
        EchoFor -= Seconds;
        for (int32 Index = 0; Index < Frames; ++Index)
        {
            float EchoLeft = 0.f;
            float EchoRight = 0.f;
            Hills.Next(Far[0][Index], Far[1][Index], EchoLeft, EchoRight);
            Side[0][Index] += Far[0][Index] + 0.35f * EchoLeft;
            Side[1][Index] += Far[1][Index] + 0.35f * EchoRight;
        }
    }

    for (int32 Index = 0; Index < Frames; ++Index)
    {
        const float Level = (MasterFrom + MasterStep * static_cast<float>(Index + 1)) * WallGain;
        for (int32 Ear = 0; Ear < 2; ++Ear)
        {
            Wall[Ear] += WallAt * (Side[Ear][Index] - Wall[Ear]);
            Out[Index * 2 + Ear] = static_cast<int16>(SoftClip(Wall[Ear] * Level) * 32000.f);
        }
    }
    if (Wanted.Volume <= 0.f && Master < 2.0e-5f) { bAsleep = true; }
}
