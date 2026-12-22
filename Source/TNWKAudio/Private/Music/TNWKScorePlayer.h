// The Names We Keep: unofficial fan concept. Plays the score: keeps the bars, strikes the strings, and lets parts in and
// out on the bar line (US-AUD-05).
#pragma once

#include "CoreMinimal.h"
#include "HAL/CriticalSection.h"
#include "Music/TNWKPcmSource.h"
#include "Music/TNWKScore.h"
#include "Music/TNWKSynthKit.h"

/** What the game wants to hear. Sent whole each time it changes; the player works out how to get there musically. */
struct FTNWKScoreCommand
{
    /** A new number starts the piece from its first bar. */
    uint32 Play = 0;
    TNWKScore::EPiece Piece = TNWKScore::EPiece::None;
    /** Bits from `TNWKScore::Bit`. */
    uint8 Stems = 0;
    /** 0 or below. Goes down in 0.15 s and comes back over at least 2 s. */
    float DuckDb = 0.f;
    float Volume = 1.f;
    /** Somebody is speaking: no new phrase begins until they stop. */
    bool bHoldPhrases = false;
    /** Above 0: everything fades out in this time, wherever the bar is. 0 lets the bar finish. */
    float CutSeconds = 0.f;
};

class FTNWKScorePlayer final : public ITNWKPcmSource
{
public:
    enum class ETrace : uint8 { PieceStart, PieceEnd, Bar, StemIn, StemOut, PhraseStart, Strike };

    /** What happened and when, for the tests. */
    struct FTrace
    {
        int64 Frame = 0;
        ETrace What = ETrace::Bar;
        int32 Value = 0;
    };

    FTNWKScorePlayer();

    /** Any thread. */
    void Send(const FTNWKScoreCommand& Command);

    virtual void RenderPcm(int16* Out, int32 Frames) override;

    /** Tests only, and only before the first render: records into Trace, which must outlive the player. */
    void SetTrace(TArray<FTrace>* InTrace) { Trace = InTrace; }

private:
    static constexpr int32 StringCount = 10;
    static constexpr int32 DrumCount = 3;
    static constexpr int32 BowCount = 3;
    static constexpr int32 WaitingCount = 24;

    struct FWaiting
    {
        int32 Samples = 0;
        TNWKScore::FNote Note = {};
        float Scale = 1.f;
        bool bUsed = false;
    };

    void Begin();
    void End(float ReleaseSeconds);
    void OnStep();
    void OnQuantum();
    void OnBar();
    void Strike(const TNWKScore::FNote& Note, float Scale);
    void SetBow();
    void KillEverything();
    void Mark(ETrace What, int32 Value = 0);
    void Mix(int16* Out, int32 Frames);

    FCriticalSection Lock;
    FTNWKScoreCommand Sent;
    FTNWKScoreCommand Wanted;

    // Strings, skins and bows.
    TNWKSynthKit::FPluck Strings[StringCount];
    uint32 StruckAt[StringCount] = {};
    uint32 StrikeCount = 0;
    TNWKSynthKit::FDrum Drums[DrumCount];
    int32 NextDrum = 0;
    TNWKSynthKit::FBow Bows[BowCount];
    int32 BowInUse = INDEX_NONE;
    TNWKSynthKit::FFilter Boxes[2][2];
    TNWKSynthKit::FRoom Room;
    TNWKSynthKit::FNoise Hand{ 0x7A3C21u };
    FWaiting Waiting[WaitingCount];

    // Where we are in the piece.
    const TNWKScore::FPiece* Piece = nullptr;
    uint32 Playing = 0;
    int32 BarsPlayed = 0;
    int32 Step = 0;
    double ToNextStep = 0.0;
    double SamplesPerStep = 0.0;
    int32 OrderAt = 0;
    int32 PhraseBar = 0;
    int32 RollBar = 0;
    bool bPhraseHeld = false;
    uint8 StemsIn = 0;
    float StemLevel[static_cast<int32>(TNWKScore::EStem::Count)] = {};

    // Levels.
    float DuckNow = 0.f;
    float VolumeNow = 1.f;
    float Fade = 1.f;
    float GainNow = 0.f;
    float BowPhase = 0.f;
    int32 QuietFrames = 0;
    bool bAsleep = true;

    int64 Frame = 0;
    TArray<FTrace>* Trace = nullptr;
};
