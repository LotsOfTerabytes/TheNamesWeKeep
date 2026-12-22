// The Names We Keep: unofficial fan concept. The original score as notes (US-AUD-05). Written for this game; it quotes
// nothing. Mercy's tune has seven notes, one for each place at the P01 table, and the 1891 memory is the same tune
// with three of them missing.
#pragma once

#include "CoreMinimal.h"

namespace TNWKScore
{
    enum class EPiece : uint8 { None, Mercy, Road, NightFire, Tension, Memory1891, Count };

    enum class EStem : uint8 { Lead, Roll, Drone, Drum, Count };

    constexpr uint8 Bit(EStem Stem) { return static_cast<uint8>(1u << static_cast<uint8>(Stem)); }

    /** One struck note. Step counts sixteenths from the bar line; Note is a MIDI number; Force is 1 to 127. */
    struct FNote
    {
        uint8 Bar;
        uint8 Step;
        uint8 Note;
        uint8 Force;
        EStem Stem;
    };

    struct FPhrase
    {
        const FNote* Notes;
        int32 Count;
        int32 Bars;
        /** The bow's two notes under this phrase. */
        uint8 Root;
        uint8 Upper;
    };

    /** In a piece's order: one bar with nothing struck. */
    constexpr int8 Breath = -1;

    struct FPiece
    {
        const TCHAR* Name;
        float Bpm;
        int32 StepsPerBar;
        /** Stems enter and leave on multiples of this many steps: a bar, or half a bar for the road. */
        int32 Quantum;
        const FPhrase* Phrases;
        int32 PhraseCount;
        const int8* Order;
        int32 OrderCount;
        /** Plucked strings: seconds to ring, and thumb (0) to nail (1). */
        float LeadRing;
        float LeadBright;
        float RollRing;
        float RollBright;
        float LeadLevel;
        float RollLevel;
        float DroneLevel;
        float DrumLevel;
        float DrumHz;
        float RoomSeconds;
        float RoomLevel;
        /** Tension goes round until the threat ends; everything else plays once and rests. */
        bool bLoops;
    };

    /** None and Count return null. */
    const FPiece* Find(EPiece Piece);

    /** Bars in one time through, breaths included. */
    int32 FormBars(const FPiece& Piece);

    float SecondsPerBar(const FPiece& Piece);
}
