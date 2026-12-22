// The Names We Keep: unofficial fan concept.
#include "Music/TNWKScorePlayer.h"

#include "Misc/ScopeLock.h"

namespace TNWKScorePlayer
{
    /** Levels move once a chunk and are joined up by straight lines, so nothing steps. */
    constexpr int32 Chunk = 32;
    constexpr float ChunkSeconds = static_cast<float>(Chunk) / TNWKSynthKit::RateF;
    constexpr float DuckDownDbPerSecond = 60.f;
    /** 9 dB in 2.5 s: criterion 2 asks for at least 2. */
    constexpr float DuckUpDbPerSecond = 3.6f;
    constexpr float BowSeconds = 2.4f;
}

FTNWKScorePlayer::FTNWKScorePlayer()
{
    for (int32 Side = 0; Side < 2; ++Side)
    {
        // The two lowest notes of a small guitar's box.
        Boxes[Side][0].Set(108.f, 3.f);
        Boxes[Side][1].Set(212.f, 2.5f);
    }
    Room.Set(1.5f, 2600.f);
}

void FTNWKScorePlayer::Send(const FTNWKScoreCommand& Command)
{
    FScopeLock Hold(&Lock);
    Sent = Command;
}

void FTNWKScorePlayer::Mark(ETrace What, int32 Value)
{
    if (Trace != nullptr)
    {
        Trace->Add({ Frame, What, Value });
    }
}

void FTNWKScorePlayer::RenderPcm(int16* Out, int32 Frames)
{
    using namespace TNWKScore;
    {
        FScopeLock Hold(&Lock);
        Wanted = Sent;
    }
    while (Frames > 0)
    {
        if (Wanted.CutSeconds > 0.f)
        {
            if (Fade <= 0.f && !bAsleep) { KillEverything(); }
        }
        else if (Piece == nullptr && Wanted.Piece != EPiece::None && Wanted.Play != Playing)
        {
            Begin();
        }

        if (bAsleep)
        {
            FMemory::Memzero(Out, Frames * 2 * static_cast<int32>(sizeof(int16)));
            Frame += Frames;
            return;
        }

        while (Piece != nullptr && ToNextStep <= 0.0)
        {
            OnStep();
            ToNextStep += SamplesPerStep;
        }
        int32 Now = FMath::Min(TNWKScorePlayer::Chunk, Frames);
        if (Piece != nullptr) { Now = FMath::Clamp(FMath::CeilToInt32(static_cast<float>(ToNextStep)), 1, Now); }
        Mix(Out, Now);
        ToNextStep -= Now;
        Frame += Now;
        Frames -= Now;
        Out += Now * 2;
    }
}

void FTNWKScorePlayer::Begin()
{
    using namespace TNWKScore;
    Piece = Find(Wanted.Piece);
    Playing = Wanted.Play;
    if (Piece == nullptr) { return; }
    BarsPlayed = 0;
    Step = 0;
    ToNextStep = 0.0;
    SamplesPerStep = 60.0 / Piece->Bpm / 4.0 * TNWKSynthKit::Rate;
    OrderAt = 0;
    PhraseBar = 0;
    RollBar = 0;
    bPhraseHeld = false;
    StemsIn = 0;
    BowInUse = INDEX_NONE;
    for (float& Level : StemLevel) { Level = 0.f; }
    if (bAsleep)
    {
        // Come up from nothing at the level already wanted, not down to it.
        DuckNow = Wanted.DuckDb;
        VolumeNow = Wanted.Volume;
        GainNow = 0.f;
        Fade = 1.f;
    }
    QuietFrames = 0;
    bAsleep = false;
    Room.Set(Piece->RoomSeconds, 2600.f);
    Mark(ETrace::PieceStart, static_cast<int32>(Wanted.Piece));
}

void FTNWKScorePlayer::End(float ReleaseSeconds)
{
    using namespace TNWKScore;
    // Strings ring out by themselves. Only the bow has to be lifted.
    for (TNWKSynthKit::FBow& Bow : Bows) { if (Bow.IsSounding()) { Bow.Release(ReleaseSeconds); } }
    for (int32 Stem = 0; Stem < static_cast<int32>(EStem::Count); ++Stem)
    {
        if ((StemsIn & Bit(static_cast<EStem>(Stem))) != 0) { Mark(ETrace::StemOut, Stem); }
    }
    for (FWaiting& Each : Waiting) { Each.bUsed = false; }
    StemsIn = 0;
    BowInUse = INDEX_NONE;
    Piece = nullptr;
    Mark(ETrace::PieceEnd);
}

void FTNWKScorePlayer::OnStep()
{
    using namespace TNWKScore;
    if (Step == 0)
    {
        OnBar();
        if (Piece == nullptr) { return; }
    }
    if (Step % Piece->Quantum == 0)
    {
        if (Wanted.Play != Playing || Wanted.Piece == EPiece::None)
        {
            End(TNWKScorePlayer::BowSeconds);
            return;
        }
        OnQuantum();
    }

    const int8 Entry = OrderAt < Piece->OrderCount ? Piece->Order[OrderAt] : Breath;
    if (Entry != Breath)
    {
        const FPhrase& Phrase = Piece->Phrases[Entry];
        const int32 LeadBar = bPhraseHeld ? INDEX_NONE : PhraseBar;
        for (int32 Index = 0; Index < Phrase.Count; ++Index)
        {
            const FNote& Note = Phrase.Notes[Index];
            if (Note.Step != Step || (StemsIn & Bit(Note.Stem)) == 0) { continue; }
            if (Note.Bar != (Note.Stem == EStem::Lead ? LeadBar : RollBar)) { continue; }
            if (Note.Force < 50 && Hand.Unit() < 0.12f) { continue; } // A light finger now and then misses.
            for (FWaiting& Each : Waiting)
            {
                if (Each.bUsed) { continue; }
                Each.bUsed = true;
                Each.Note = Note;
                Each.Scale = StemLevel[static_cast<int32>(Note.Stem)] * Hand.Range(0.90f, 1.f);
                // Up to 9 ms late, as fingers are.
                Each.Samples = FMath::RoundToInt32(Hand.Unit() * 430.f);
                break;
            }
        }
    }

    if (++Step < Piece->StepsPerBar) { return; }
    Step = 0;
    ++BarsPlayed;
    const int32 Bars = Entry == Breath ? 1 : Piece->Phrases[Entry].Bars;
    RollBar = (RollBar + 1) % Bars;
    if (!bPhraseHeld && ++PhraseBar >= Bars)
    {
        PhraseBar = 0;
        RollBar = 0;
        ++OrderAt;
        if (OrderAt >= Piece->OrderCount && Piece->bLoops) { OrderAt = 0; }
    }
}

void FTNWKScorePlayer::OnBar()
{
    using namespace TNWKScore;
    Mark(ETrace::Bar, BarsPlayed);
    if (!Piece->bLoops && BarsPlayed >= FormBars(*Piece))
    {
        End(3.5f);
        return;
    }
    if (PhraseBar != 0) { return; }
    const bool bPhrase = OrderAt < Piece->OrderCount && Piece->Order[OrderAt] != Breath;
    bPhraseHeld = bPhrase && Wanted.bHoldPhrases;
    if (bPhrase && !bPhraseHeld)
    {
        RollBar = 0;
        Mark(ETrace::PhraseStart, Piece->Order[OrderAt]);
    }
    if ((StemsIn & Bit(EStem::Drone)) != 0) { SetBow(); }
}

void FTNWKScorePlayer::OnQuantum()
{
    using namespace TNWKScore;
    for (int32 Index = 0; Index < static_cast<int32>(EStem::Count); ++Index)
    {
        const uint8 Mask = Bit(static_cast<EStem>(Index));
        const bool bWant = (Wanted.Stems & Mask) != 0;
        const bool bIs = (StemsIn & Mask) != 0;
        if (bWant && !bIs)
        {
            StemsIn |= Mask;
            StemLevel[Index] = 0.4f;
            Mark(ETrace::StemIn, Index);
            if (static_cast<EStem>(Index) == EStem::Drone) { SetBow(); }
        }
        else if (!bWant && bIs)
        {
            StemsIn &= static_cast<uint8>(~Mask);
            StemLevel[Index] = 0.f;
            Mark(ETrace::StemOut, Index);
            if (static_cast<EStem>(Index) == EStem::Drone && BowInUse != INDEX_NONE)
            {
                Bows[BowInUse].Release(TNWKScorePlayer::BowSeconds);
                BowInUse = INDEX_NONE;
            }
        }
        else if (bIs)
        {
            StemLevel[Index] = FMath::Min(1.f, StemLevel[Index] + 0.2f);
        }
    }
}

void FTNWKScorePlayer::SetBow()
{
    using namespace TNWKScore;
    // Under a breath the bow already holds the notes of the phrase to come.
    const FPhrase* Phrase = nullptr;
    for (int32 Ahead = 0; Ahead < Piece->OrderCount && Phrase == nullptr; ++Ahead)
    {
        const int8 Entry = Piece->Order[(OrderAt + Ahead) % Piece->OrderCount];
        if (Entry != Breath) { Phrase = &Piece->Phrases[Entry]; }
    }
    if (Phrase == nullptr) { return; }
    const float Root = TNWKSynthKit::MidiToHz(Phrase->Root);
    if (BowInUse != INDEX_NONE)
    {
        if (FMath::IsNearlyEqual(Bows[BowInUse].Step[0], Root / TNWKSynthKit::RateF, 1.0e-6f)) { return; }
        Bows[BowInUse].Release(TNWKScorePlayer::BowSeconds);
    }
    BowInUse = INDEX_NONE;
    for (int32 Index = 0; Index < BowCount; ++Index)
    {
        if (!Bows[Index].IsSounding()) { BowInUse = Index; break; }
    }
    // All three still sounding only if chords change faster than they fade; then this phrase goes without.
    if (BowInUse != INDEX_NONE)
    {
        Bows[BowInUse].Start(Root, TNWKSynthKit::MidiToHz(Phrase->Upper), Piece->DroneLevel, TNWKScorePlayer::BowSeconds);
    }
}

void FTNWKScorePlayer::Strike(const TNWKScore::FNote& Note, float Scale)
{
    using namespace TNWKScore;
    if (Piece == nullptr) { return; }
    const float Force = static_cast<float>(Note.Force) / 127.f;
    Mark(ETrace::Strike, static_cast<int32>(Note.Stem));
    if (Note.Stem == EStem::Drum)
    {
        Drums[NextDrum].Strike(Piece->DrumHz, Force * Force * Scale * Piece->DrumLevel);
        NextDrum = (NextDrum + 1) % DrumCount;
        return;
    }

    // A string that has stopped, else the one struck longest ago.
    int32 Best = 0;
    for (int32 Index = 0; Index < StringCount; ++Index)
    {
        if (!Strings[Index].bSounding) { Best = Index; break; }
        if (StruckAt[Index] < StruckAt[Best]) { Best = Index; }
    }
    StruckAt[Best] = ++StrikeCount;
    const bool bLead = Note.Stem == EStem::Lead;
    const float Cents = Hand.Next() * 2.5f;
    Strings[Best].Strike(TNWKSynthKit::MidiToHz(static_cast<float>(Note.Note) + Cents / 100.f),
        Force * Scale * (bLead ? Piece->LeadLevel : Piece->RollLevel),
        bLead ? Piece->LeadRing : Piece->RollRing,
        bLead ? Piece->LeadBright : Piece->RollBright,
        bLead ? -0.14f : 0.26f + 0.01f * (static_cast<float>(Note.Note) - 52.f),
        Hand);
}

void FTNWKScorePlayer::KillEverything()
{
    if (Piece != nullptr) { End(0.05f); }
    for (TNWKSynthKit::FPluck& Each : Strings) { Each.Silence(); }
    for (TNWKSynthKit::FDrum& Each : Drums) { Each.Silence(); }
    for (TNWKSynthKit::FBow& Each : Bows) { Each.Silence(); }
    for (int32 Side = 0; Side < 2; ++Side) { for (TNWKSynthKit::FFilter& Box : Boxes[Side]) { Box.Reset(); } }
    for (FWaiting& Each : Waiting) { Each.bUsed = false; }
    Room.Silence();
    GainNow = 0.f;
    QuietFrames = 0;
    bAsleep = true;
}

void FTNWKScorePlayer::Mix(int16* Out, int32 Frames)
{
    using namespace TNWKSynthKit;
    const float Seconds = static_cast<float>(Frames) / RateF;

    for (FWaiting& Each : Waiting)
    {
        if (Each.bUsed && (Each.Samples -= Frames) <= 0)
        {
            Each.bUsed = false;
            Strike(Each.Note, Each.Scale);
        }
    }

    // Where the levels will be at the end of this chunk.
    const float DuckTo = FMath::Min(Wanted.DuckDb, 0.f);
    DuckNow = DuckTo < DuckNow
        ? FMath::Max(DuckTo, DuckNow - TNWKScorePlayer::DuckDownDbPerSecond * Seconds)
        : FMath::Min(DuckTo, DuckNow + TNWKScorePlayer::DuckUpDbPerSecond * Seconds);
    VolumeNow += (FMath::Clamp(Wanted.Volume, 0.f, 1.5f) - VolumeNow) * FMath::Min(1.f, Seconds * 12.f);
    Fade = Wanted.CutSeconds > 0.f ? FMath::Max(0.f, Fade - Seconds / Wanted.CutSeconds) : FMath::Min(1.f, Fade + Seconds * 4.f);
    const float GainNext = DbToGain(DuckNow) * VolumeNow * Fade * Fade;
    const float GainStep = (GainNext - GainNow) / static_cast<float>(Frames);

    float Left[TNWKScorePlayer::Chunk] = {};
    float Right[TNWKScorePlayer::Chunk] = {};
    float Middle[TNWKScorePlayer::Chunk] = {};
    for (FPluck& Each : Strings)
    {
        if (!Each.bSounding && Each.Letting == 0.f) { continue; }
        for (int32 Index = 0; Index < Frames; ++Index)
        {
            const float Value = Each.Next();
            Left[Index] += Value * Each.Left;
            Right[Index] += Value * Each.Right;
        }
    }
    for (FDrum& Each : Drums)
    {
        if (!Each.IsSounding()) { continue; }
        for (int32 Index = 0; Index < Frames; ++Index) { Middle[Index] += Each.Next(); }
    }
    BowPhase += Seconds;
    if (BowPhase > 1000.f) { BowPhase -= 1000.f; }
    const float Slow = 0.84f + 0.11f * FMath::Sin(BowPhase * 2.f * PI * 0.21f) + 0.05f * FMath::Sin(BowPhase * 2.f * PI * 0.57f);
    for (FBow& Each : Bows)
    {
        if (!Each.IsSounding()) { continue; }
        for (int32 Index = 0; Index < Frames; ++Index) { Middle[Index] += Each.Next(Slow); }
    }

    const float RoomLevel = Piece != nullptr ? Piece->RoomLevel : 0.2f;
    float Most = 0.f;
    for (int32 Index = 0; Index < Frames; ++Index)
    {
        const float L = 0.75f * Left[Index] + 0.55f * Boxes[0][0].Band(Left[Index]) + 0.45f * Boxes[0][1].Band(Left[Index]);
        const float R = 0.75f * Right[Index] + 0.55f * Boxes[1][0].Band(Right[Index]) + 0.45f * Boxes[1][1].Band(Right[Index]);
        float RoomL = 0.f;
        float RoomR = 0.f;
        Room.Next(L + 0.35f * Middle[Index], R + 0.35f * Middle[Index], RoomL, RoomR);
        GainNow += GainStep;
        const float OutL = (L + 0.7f * Middle[Index] + RoomLevel * RoomL) * GainNow;
        const float OutR = (R + 0.7f * Middle[Index] + RoomLevel * RoomR) * GainNow;
        Most = FMath::Max(Most, FMath::Max(FMath::Abs(L) + FMath::Abs(R) + FMath::Abs(Middle[Index]), FMath::Abs(RoomL) + FMath::Abs(RoomR)));
        Out[Index * 2] = static_cast<int16>(SoftClip(OutL) * 32000.f);
        Out[Index * 2 + 1] = static_cast<int16>(SoftClip(OutR) * 32000.f);
    }
    GainNow = GainNext;

    // One string's rest check at a time; it reads the string's length.
    if ((Frame & 0xFF) < Frames) { Strings[(Frame >> 8) % StringCount].Rest(); }

    // Below hearing for a second with nothing left to play: stop working until the next piece.
    QuietFrames = Most < 6.0e-5f ? QuietFrames + Frames : 0;
    if (Piece == nullptr && QuietFrames > Rate) { KillEverything(); }
}
