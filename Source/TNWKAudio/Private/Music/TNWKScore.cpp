// The Names We Keep: unofficial fan concept.
#include "Music/TNWKScore.h"

namespace TNWKScore
{
    namespace
    {
        constexpr EStem OnLead = EStem::Lead;
        constexpr EStem OnRoll = EStem::Roll;
        constexpr EStem OnDrum = EStem::Drum;

        // -----------------------------------------------------------------------------------------------------------
        // Mercy. Three in a bar, G, unhurried. The seven notes climb and fall by fourths and never quite settle.

        constexpr FNote MercyTune[] = {
            { 0, 0, 59, 92, OnLead }, { 0, 6, 64, 84, OnLead }, { 0, 8, 62, 78, OnLead },
            { 1, 0, 57, 86, OnLead },
            { 2, 0, 55, 82, OnLead }, { 2, 6, 60, 88, OnLead },
            { 3, 0, 59, 74, OnLead },
            { 0, 0, 43, 70, OnRoll }, { 0, 4, 50, 46, OnRoll }, { 0, 8, 55, 50, OnRoll },
            { 1, 0, 42, 62, OnRoll }, { 1, 4, 50, 44, OnRoll }, { 1, 8, 54, 46, OnRoll },
            { 2, 0, 48, 66, OnRoll }, { 2, 4, 52, 46, OnRoll }, { 2, 8, 55, 48, OnRoll },
            { 3, 0, 43, 60, OnRoll }, { 3, 4, 50, 42, OnRoll }, { 3, 8, 47, 44, OnRoll },
        };
        constexpr FNote MercyAnswer[] = {
            { 0, 0, 62, 82, OnLead }, { 0, 6, 67, 88, OnLead }, { 0, 8, 66, 74, OnLead },
            { 1, 2, 59, 76, OnLead },
            { 2, 0, 60, 80, OnLead }, { 2, 6, 64, 78, OnLead },
            { 3, 0, 62, 72, OnLead }, { 3, 8, 57, 52, OnLead },
            { 0, 0, 47, 66, OnRoll }, { 0, 4, 50, 44, OnRoll }, { 0, 8, 55, 48, OnRoll },
            { 1, 0, 52, 60, OnRoll }, { 1, 4, 55, 44, OnRoll }, { 1, 8, 47, 44, OnRoll },
            { 2, 0, 45, 64, OnRoll }, { 2, 4, 52, 46, OnRoll }, { 2, 8, 60, 46, OnRoll },
            { 3, 0, 50, 62, OnRoll }, { 3, 4, 54, 42, OnRoll }, { 3, 8, 57, 40, OnRoll },
        };
        constexpr FNote MercyLow[] = {
            { 0, 0, 43, 78, OnLead }, { 0, 6, 50, 62, OnLead },
            { 1, 4, 59, 66, OnLead },
            { 2, 0, 48, 72, OnLead }, { 2, 8, 57, 60, OnLead },
            { 3, 0, 43, 64, OnLead },
            { 0, 4, 55, 38, OnRoll }, { 2, 4, 52, 38, OnRoll }, { 3, 6, 50, 36, OnRoll },
        };
        constexpr FPhrase MercyPhrases[] = {
            { MercyTune, UE_ARRAY_COUNT(MercyTune), 4, 43, 50 },
            { MercyAnswer, UE_ARRAY_COUNT(MercyAnswer), 4, 43, 50 },
            { MercyLow, UE_ARRAY_COUNT(MercyLow), 4, 48, 55 },
        };
        constexpr int8 MercyOrder[] = { Breath, 0, Breath, 1, 2, Breath, 0, Breath };

        // -----------------------------------------------------------------------------------------------------------
        // The road. Four in a bar, D without a bright third, leaning over the bar line. The roll joins at a trot and the
        // drum at a canter.

        constexpr FNote RoadTune[] = {
            { 0, 0, 57, 88, OnLead }, { 0, 6, 60, 80, OnLead }, { 0, 10, 62, 90, OnLead },
            { 1, 4, 55, 78, OnLead }, { 1, 10, 52, 74, OnLead },
            { 2, 2, 57, 84, OnLead }, { 2, 8, 55, 70, OnLead }, { 2, 12, 60, 82, OnLead },
            { 3, 4, 50, 76, OnLead },
            { 0, 0, 50, 74, OnRoll }, { 0, 3, 57, 50, OnRoll }, { 0, 6, 62, 56, OnRoll }, { 0, 8, 50, 60, OnRoll }, { 0, 11, 57, 46, OnRoll }, { 0, 14, 64, 50, OnRoll },
            { 1, 0, 48, 70, OnRoll }, { 1, 3, 55, 48, OnRoll }, { 1, 6, 60, 52, OnRoll }, { 1, 8, 48, 58, OnRoll }, { 1, 11, 55, 44, OnRoll }, { 1, 14, 62, 48, OnRoll },
            { 2, 0, 45, 72, OnRoll }, { 2, 3, 57, 48, OnRoll }, { 2, 6, 60, 54, OnRoll }, { 2, 8, 45, 58, OnRoll }, { 2, 11, 57, 46, OnRoll }, { 2, 14, 64, 48, OnRoll },
            { 3, 0, 50, 72, OnRoll }, { 3, 3, 57, 48, OnRoll }, { 3, 6, 62, 52, OnRoll }, { 3, 8, 50, 56, OnRoll }, { 3, 14, 57, 44, OnRoll },
            { 0, 0, 0, 84, OnDrum }, { 0, 6, 0, 40, OnDrum }, { 0, 8, 0, 60, OnDrum }, { 0, 14, 0, 44, OnDrum },
            { 1, 0, 0, 78, OnDrum }, { 1, 6, 0, 38, OnDrum }, { 1, 8, 0, 58, OnDrum }, { 1, 14, 0, 42, OnDrum },
            { 2, 0, 0, 82, OnDrum }, { 2, 6, 0, 40, OnDrum }, { 2, 8, 0, 60, OnDrum }, { 2, 14, 0, 44, OnDrum },
            { 3, 0, 0, 78, OnDrum }, { 3, 6, 0, 38, OnDrum }, { 3, 10, 0, 56, OnDrum },
        };
        constexpr FNote RoadRise[] = {
            { 0, 0, 62, 86, OnLead }, { 0, 6, 65, 84, OnLead }, { 0, 12, 60, 74, OnLead },
            { 1, 4, 57, 80, OnLead },
            { 2, 0, 55, 76, OnLead }, { 2, 6, 58, 80, OnLead }, { 2, 10, 53, 70, OnLead },
            { 3, 2, 57, 78, OnLead }, { 3, 12, 50, 62, OnLead },
            { 0, 0, 46, 72, OnRoll }, { 0, 3, 58, 48, OnRoll }, { 0, 6, 62, 54, OnRoll }, { 0, 8, 46, 58, OnRoll }, { 0, 11, 58, 44, OnRoll }, { 0, 14, 65, 48, OnRoll },
            { 1, 0, 45, 70, OnRoll }, { 1, 3, 57, 46, OnRoll }, { 1, 6, 60, 52, OnRoll }, { 1, 8, 45, 56, OnRoll }, { 1, 11, 57, 44, OnRoll }, { 1, 14, 62, 46, OnRoll },
            { 2, 0, 43, 70, OnRoll }, { 2, 3, 55, 46, OnRoll }, { 2, 6, 58, 52, OnRoll }, { 2, 8, 43, 56, OnRoll }, { 2, 11, 55, 44, OnRoll }, { 2, 14, 62, 46, OnRoll },
            { 3, 0, 45, 70, OnRoll }, { 3, 3, 52, 46, OnRoll }, { 3, 6, 57, 50, OnRoll }, { 3, 8, 50, 56, OnRoll }, { 3, 14, 57, 42, OnRoll },
            { 0, 0, 0, 82, OnDrum }, { 0, 6, 0, 40, OnDrum }, { 0, 8, 0, 60, OnDrum }, { 0, 14, 0, 44, OnDrum },
            { 1, 0, 0, 78, OnDrum }, { 1, 6, 0, 38, OnDrum }, { 1, 8, 0, 58, OnDrum }, { 1, 14, 0, 42, OnDrum },
            { 2, 0, 0, 80, OnDrum }, { 2, 6, 0, 40, OnDrum }, { 2, 8, 0, 58, OnDrum }, { 2, 14, 0, 44, OnDrum },
            { 3, 0, 0, 76, OnDrum }, { 3, 6, 0, 36, OnDrum }, { 3, 10, 0, 54, OnDrum },
        };
        constexpr FPhrase RoadPhrases[] = {
            { RoadTune, UE_ARRAY_COUNT(RoadTune), 4, 38, 45 },
            { RoadRise, UE_ARRAY_COUNT(RoadRise), 4, 43, 50 },
        };
        constexpr int8 RoadOrder[] = { Breath, 0, Breath, 0, 1, Breath, Breath, 0, 1, Breath };

        // -----------------------------------------------------------------------------------------------------------
        // Night by the fire. Slow, A minor, more gap than note.

        constexpr FNote NightTune[] = {
            { 0, 0, 57, 74, OnLead }, { 0, 10, 59, 62, OnLead },
            { 1, 6, 52, 70, OnLead },
            { 2, 0, 55, 66, OnLead }, { 2, 10, 60, 72, OnLead },
            { 3, 4, 59, 58, OnLead },
            { 0, 0, 45, 58, OnRoll }, { 1, 0, 40, 50, OnRoll }, { 2, 0, 41, 54, OnRoll }, { 3, 0, 40, 46, OnRoll }, { 3, 12, 76, 22, OnRoll },
        };
        constexpr FNote NightDown[] = {
            { 0, 2, 64, 62, OnLead }, { 0, 12, 60, 58, OnLead },
            { 1, 8, 57, 64, OnLead },
            { 3, 0, 53, 60, OnLead }, { 3, 8, 52, 54, OnLead },
            { 0, 0, 41, 54, OnRoll }, { 1, 0, 48, 48, OnRoll }, { 2, 4, 55, 34, OnRoll }, { 3, 0, 38, 50, OnRoll },
        };
        constexpr FPhrase NightPhrases[] = {
            { NightTune, UE_ARRAY_COUNT(NightTune), 4, 45, 52 },
            { NightDown, UE_ARRAY_COUNT(NightDown), 4, 41, 48 },
        };
        constexpr int8 NightOrder[] = { Breath, 0, Breath, 1, 0, Breath };

        // -----------------------------------------------------------------------------------------------------------
        // Tension. Five in a bar, so it never lands where you expect. Mostly the bow.

        constexpr FNote TensionTread[] = {
            { 0, 0, 40, 78, OnLead }, { 0, 14, 41, 58, OnLead },
            { 2, 4, 47, 66, OnLead }, { 2, 10, 53, 54, OnLead },
            { 3, 0, 40, 70, OnLead },
            { 0, 0, 0, 72, OnDrum }, { 0, 12, 0, 44, OnDrum },
            { 1, 8, 0, 56, OnDrum },
            { 2, 0, 0, 68, OnDrum }, { 2, 14, 0, 40, OnDrum },
            { 3, 12, 0, 50, OnDrum },
        };
        constexpr FNote TensionWait[] = {
            { 0, 6, 52, 58, OnLead },
            { 1, 0, 41, 64, OnLead },
            { 0, 0, 0, 60, OnDrum }, { 1, 10, 0, 46, OnDrum },
        };
        constexpr FPhrase TensionPhrases[] = {
            { TensionTread, UE_ARRAY_COUNT(TensionTread), 4, 40, 53 },
            { TensionWait, UE_ARRAY_COUNT(TensionWait), 2, 41, 52 },
        };
        constexpr int8 TensionOrder[] = { Breath, 0, 1, 0, Breath, 1 };

        // -----------------------------------------------------------------------------------------------------------
        // 1891. Mercy's tune an octave down with three of its seven notes gone. The gaps keep their time.

        constexpr FNote MemoryTune[] = {
            { 0, 0, 47, 74, OnLead }, { 0, 6, 52, 64, OnLead },
            { 1, 0, 45, 68, OnLead },
            { 2, 6, 48, 60, OnLead },
        };
        constexpr FPhrase MemoryPhrases[] = { { MemoryTune, UE_ARRAY_COUNT(MemoryTune), 4, 40, 47 } };
        constexpr int8 MemoryOrder[] = { Breath, 0, Breath, Breath, 0, Breath };

        constexpr FPiece Pieces[] = {
            // Name, beats a minute, steps a bar, quantum, phrases, order, lead ring/bright, roll ring/bright, levels, drum, room
            { TEXT("Mercy"), 76.f, 12, 12, MercyPhrases, UE_ARRAY_COUNT(MercyPhrases), MercyOrder, UE_ARRAY_COUNT(MercyOrder),
                4.2f, 0.45f, 2.6f, 0.25f, 0.42f, 0.30f, 0.030f, 0.f, 62.f, 1.5f, 0.20f, false },
            { TEXT("Road"), 92.f, 16, 8, RoadPhrases, UE_ARRAY_COUNT(RoadPhrases), RoadOrder, UE_ARRAY_COUNT(RoadOrder),
                2.6f, 0.75f, 1.1f, 0.85f, 0.38f, 0.22f, 0.024f, 0.16f, 66.f, 1.2f, 0.16f, false },
            { TEXT("NightFire"), 56.f, 16, 16, NightPhrases, UE_ARRAY_COUNT(NightPhrases), NightOrder, UE_ARRAY_COUNT(NightOrder),
                5.5f, 0.20f, 6.0f, 0.10f, 0.36f, 0.30f, 0.026f, 0.f, 58.f, 2.4f, 0.26f, false },
            { TEXT("Tension"), 63.f, 20, 20, TensionPhrases, UE_ARRAY_COUNT(TensionPhrases), TensionOrder, UE_ARRAY_COUNT(TensionOrder),
                1.4f, 0.05f, 1.0f, 0.10f, 0.40f, 0.0f, 0.050f, 0.22f, 47.f, 1.8f, 0.22f, true },
            { TEXT("Memory1891"), 50.f, 12, 12, MemoryPhrases, UE_ARRAY_COUNT(MemoryPhrases), MemoryOrder, UE_ARRAY_COUNT(MemoryOrder),
                6.5f, 0.02f, 1.0f, 0.10f, 0.36f, 0.0f, 0.048f, 0.f, 50.f, 3.4f, 0.40f, false },
        };
        static_assert(UE_ARRAY_COUNT(Pieces) == static_cast<int32>(EPiece::Count) - 1);
    }

    const FPiece* Find(EPiece Piece)
    {
        return Piece == EPiece::None || Piece >= EPiece::Count ? nullptr : &Pieces[static_cast<int32>(Piece) - 1];
    }

    int32 FormBars(const FPiece& Piece)
    {
        int32 Bars = 0;
        for (int32 Index = 0; Index < Piece.OrderCount; ++Index)
        {
            Bars += Piece.Order[Index] == Breath ? 1 : Piece.Phrases[Piece.Order[Index]].Bars;
        }
        return Bars;
    }

    float SecondsPerBar(const FPiece& Piece)
    {
        return 60.f / Piece.Bpm * static_cast<float>(Piece.StepsPerBar) / 4.f;
    }
}
