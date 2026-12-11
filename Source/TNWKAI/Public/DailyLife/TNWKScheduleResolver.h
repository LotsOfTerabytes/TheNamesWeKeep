// The Names We Keep: an unofficial fan concept. Original work.
// US-AI-01 Mercy daily life: schedule resolution as pure functions.
//
// A resident's activity is a pure function of (schedule, story date, clock minute, story state, resident seed),
// so thaw, load and tests always agree. Nothing here allocates except StableNameHash, which is called only at
// registration.

#pragma once

#include "CoreMinimal.h"
#include "DailyLife/TNWKDailyLifeTypes.h"

class ITNWKDailyLifeStoryView;

/** Largest number of blocks one schedule may hold (gate words are sized from it at registration). */
static constexpr int32 TNWKMaxScheduleBlocks = 256;

/** Most seeded variation allowed, as a fraction of block length (US-AI-01: within 20%). */
static constexpr float TNWKMaxScheduleVariation = 0.2f;

/** Minutes in a game day. */
static constexpr int32 TNWKMinutesPerDay = 1440;

/** The time a schedule is resolved at. */
struct TNWKAI_API FTNWKScheduleQuery
{
    /** Story day number, days since 1903-01-01. */
    int32 DayNumber = 0;
    ETNWKSeason Season = ETNWKSeason::Spring;
    /** Minute of the day, [0, 1440). */
    int32 Minute = 0;
    /** Stable per-resident seed (StableNameHash of the resident ID). */
    uint32 ResidentSeed = 0;
};

/** Which block covers the query, and its effective window. */
struct TNWKAI_API FTNWKResolvedBlock
{
    /** Block index, or INDEX_NONE for the default activity. */
    int32 BlockIndex = INDEX_NONE;
    /** Day the block instance started on (a block running past midnight started the day before). */
    int32 InstanceDay = 0;
    /** Effective start and end in minutes after midnight of InstanceDay, after seeded variation. */
    int32 StartMinute = 0;
    int32 EndMinute = 0;
};

namespace TNWK::DailyLife
{
    /** Season for a calendar month, per calendar.json. */
    TNWKAI_API ETNWKSeason SeasonForMonth(int32 Month);

    /** Days since 1903-01-01 (negative before). Invalid dates give 0. */
    TNWKAI_API int32 DayNumberFor(const FTNWKStoryDate& Date);

    /** A hash of a name that is the same in every run (unlike FName's index). Allocates; call at registration only. */
    TNWKAI_API uint32 StableNameHash(FName Name);

    /** Integer mixer used for every seeded choice. */
    TNWKAI_API uint32 Mix(uint32 Value);

    /** Evaluates a story gate against the story view. Unknown beat IDs close the gate. */
    TNWKAI_API bool EvaluateGate(const FTNWKStoryGate& Gate, const ITNWKDailyLifeStoryView& Story);

    /** Number of 64-bit words needed for a schedule's gate bits. */
    TNWKAI_API int32 GateWordCount(const FTNWKResidentScheduleData& Data);

    /** Sets bit i of OutWords when block i's gate holds. OutWords must hold GateWordCount words. */
    TNWKAI_API void ComputeGateWords(const FTNWKResidentScheduleData& Data, const ITNWKDailyLifeStoryView& Story, TArrayView<uint64> OutWords);

    /** True when bit Index is set. */
    TNWKAI_API bool IsGateOpen(TConstArrayView<uint64> Words, int32 Index);

    /**
     * The effective window of one block instance after seeded variation: start and end each move by at most
     * half of VariationFraction times the block's length, so the length changes by at most VariationFraction.
     * Minutes are relative to midnight of InstanceDay and may be negative or exceed 1440.
     */
    TNWKAI_API void EffectiveWindow(const FTNWKScheduleBlock& Block, int32 BlockIndex, int32 InstanceDay, uint32 ResidentSeed,
        float VariationFraction, int32& OutStart, int32& OutEnd);

    /**
     * Resolves which block covers the query. Blocks whose gate bit is clear or whose season mask excludes the season
     * are skipped. Returns true if a block covers it; false means the default activity (OutBlock.BlockIndex == INDEX_NONE).
     * Does not allocate.
     */
    TNWKAI_API bool ResolveBlock(const FTNWKResidentScheduleData& Data, const FTNWKScheduleQuery& Query,
        TConstArrayView<uint64> GateWords, FTNWKResolvedBlock& OutBlock);
}
