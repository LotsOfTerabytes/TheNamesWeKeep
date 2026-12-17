// The Names We Keep: an unofficial fan concept. Original work.

#include "DailyLife/TNWKScheduleResolver.h"

#include "DailyLife/TNWKDailyLifeInterfaces.h"
#include "Misc/Crc.h"
#include "Misc/DateTime.h"

namespace TNWK::DailyLife
{
    ETNWKSeason SeasonForMonth(int32 Month)
    {
        // world-state/data/calendar.json: winter 12, 1, 2; spring 3-5; summer 6-8; autumn 9-11.
        switch (Month)
        {
        case 3: case 4: case 5:
            return ETNWKSeason::Spring;
        case 6: case 7: case 8:
            return ETNWKSeason::Summer;
        case 9: case 10: case 11:
            return ETNWKSeason::Autumn;
        default:
            return ETNWKSeason::Winter;
        }
    }

    int32 DayNumberFor(const FTNWKStoryDate& Date)
    {
        if (!FDateTime::Validate(Date.Year, Date.Month, Date.Day, 0, 0, 0, 0))
        {
            return 0;
        }
        const FTimespan Since = FDateTime(Date.Year, Date.Month, Date.Day) - FDateTime(1903, 1, 1);
        return static_cast<int32>(FMath::FloorToDouble(Since.GetTotalDays()));
    }

    uint32 StableNameHash(FName Name)
    {
        const FString Text = Name.ToString().ToLower();
        return FCrc::StrCrc32(*Text);
    }

    uint32 Mix(uint32 Value)
    {
        // MurmurHash3 finaliser.
        Value ^= Value >> 16;
        Value *= 0x85EBCA6Bu;
        Value ^= Value >> 13;
        Value *= 0xC2B2AE35u;
        Value ^= Value >> 16;
        return Value;
    }

    bool EvaluateGate(const FTNWKStoryGate& Gate, const ITNWKDailyLifeStoryView& Story)
    {
        if (!Gate.FromBeat.IsNone() || !Gate.ToBeat.IsNone())
        {
            const int32 Current = Story.GetBeatPosition();
            if (!Gate.FromBeat.IsNone())
            {
                const int32 From = Story.GetBeatPositionOf(Gate.FromBeat);
                if (From == INDEX_NONE || Current < From)
                {
                    return false;
                }
            }
            if (!Gate.ToBeat.IsNone())
            {
                const int32 To = Story.GetBeatPositionOf(Gate.ToBeat);
                if (To == INDEX_NONE || Current >= To)
                {
                    return false;
                }
            }
        }

        for (const FName Fact : Gate.RequireFacts)
        {
            if (!Story.HasFact(Fact))
            {
                return false;
            }
        }
        for (const FName Fact : Gate.ForbidFacts)
        {
            if (Story.HasFact(Fact))
            {
                return false;
            }
        }
        for (const FTNWKOutcomeTest& Test : Gate.Outcomes)
        {
            if (Story.HasOutcome(Test.Key, Test.Value) == Test.bNegate)
            {
                return false;
            }
        }
        return true;
    }

    int32 GateWordCount(const FTNWKResidentScheduleData& Data)
    {
        return FMath::Max(1, (Data.Blocks.Num() + 63) / 64);
    }

    void ComputeGateWords(const FTNWKResidentScheduleData& Data, const ITNWKDailyLifeStoryView& Story, TArrayView<uint64> OutWords)
    {
        for (uint64& Word : OutWords)
        {
            Word = 0;
        }
        const int32 Count = FMath::Min(Data.Blocks.Num(), OutWords.Num() * 64);
        for (int32 Index = 0; Index < Count; ++Index)
        {
            const FTNWKStoryGate& Gate = Data.Blocks[Index].Gate;
            if (Gate.IsUnconditional() || EvaluateGate(Gate, Story))
            {
                OutWords[Index >> 6] |= (uint64(1) << (Index & 63));
            }
        }
    }

    bool IsGateOpen(TConstArrayView<uint64> Words, int32 Index)
    {
        const int32 Word = Index >> 6;
        return Words.IsValidIndex(Word) && ((Words[Word] >> (Index & 63)) & 1) != 0;
    }

    void EffectiveWindow(const FTNWKScheduleBlock& Block, int32 BlockIndex, int32 InstanceDay, uint32 ResidentSeed,
        float VariationFraction, int32& OutStart, int32& OutEnd)
    {
        const int32 Start = FMath::Clamp(Block.StartMinute, 0, TNWKMinutesPerDay - 1);
        const int32 End = FMath::Clamp(Block.EndMinute, 0, TNWKMinutesPerDay - 1);
        int32 Duration = (End - Start + TNWKMinutesPerDay) % TNWKMinutesPerDay;
        if (Duration == 0)
        {
            Duration = TNWKMinutesPerDay;
        }

        OutStart = Start;
        OutEnd = Start + Duration;

        const float Fraction = FMath::Clamp(VariationFraction, 0.0f, TNWKMaxScheduleVariation);
        if (Fraction <= 0.0f || Duration >= TNWKMinutesPerDay)
        {
            return;
        }

        const uint32 DaySalt = static_cast<uint32>(InstanceDay) * 0x9E3779B9u;
        const uint32 BlockSalt = static_cast<uint32>(BlockIndex) * 0x85EBCA6Bu;
        const uint32 Hash = Mix(ResidentSeed ^ Mix(DaySalt + BlockSalt));
        const float U1 = static_cast<float>(Hash & 0xFFFFu) / 65535.0f;
        const float U2 = static_cast<float>(Hash >> 16) / 65535.0f;

        // Each end moves at most half the fraction, so the length changes by at most the fraction (20%).
        const float Half = 0.5f * Fraction * static_cast<float>(Duration);
        OutStart += FMath::TruncToInt((U1 * 2.0f - 1.0f) * Half);
        OutEnd += FMath::TruncToInt((U2 * 2.0f - 1.0f) * Half);
        if (OutEnd <= OutStart)
        {
            OutEnd = OutStart + 1;
        }
    }

    bool ResolveBlock(const FTNWKResidentScheduleData& Data, const FTNWKScheduleQuery& Query,
        TConstArrayView<uint64> GateWords, FTNWKResolvedBlock& OutBlock)
    {
        OutBlock = FTNWKResolvedBlock();
        OutBlock.InstanceDay = Query.DayNumber;
        OutBlock.StartMinute = 0;
        OutBlock.EndMinute = TNWKMinutesPerDay;

        const int32 SeasonBit = 1 << static_cast<int32>(Query.Season);
        const int32 QueryAbs = Query.DayNumber * TNWKMinutesPerDay + FMath::Clamp(Query.Minute, 0, TNWKMinutesPerDay - 1);
        const int32 Count = FMath::Min(Data.Blocks.Num(), TNWKMaxScheduleBlocks);

        int32 BestPriority = MIN_int32;
        int32 BestAbsStart = MIN_int32;
        bool bFound = false;

        for (int32 Index = 0; Index < Count; ++Index)
        {
            const FTNWKScheduleBlock& Block = Data.Blocks[Index];
            if ((Block.SeasonMask & SeasonBit) == 0 || !IsGateOpen(GateWords, Index))
            {
                continue;
            }

            // A block instance may start the day before (past midnight) or, after variation, spill into the next day.
            for (int32 Offset = -1; Offset <= 1; ++Offset)
            {
                const int32 InstanceDay = Query.DayNumber + Offset;
                int32 Start = 0;
                int32 End = 0;
                EffectiveWindow(Block, Index, InstanceDay, Query.ResidentSeed, Data.VariationFraction, Start, End);
                const int32 AbsStart = InstanceDay * TNWKMinutesPerDay + Start;
                const int32 AbsEnd = InstanceDay * TNWKMinutesPerDay + End;
                if (QueryAbs < AbsStart || QueryAbs >= AbsEnd)
                {
                    continue;
                }

                const bool bBetter = !bFound || Block.Priority > BestPriority ||
                    (Block.Priority == BestPriority && AbsStart > BestAbsStart);
                if (bBetter)
                {
                    bFound = true;
                    BestPriority = Block.Priority;
                    BestAbsStart = AbsStart;
                    OutBlock.BlockIndex = Index;
                    OutBlock.InstanceDay = InstanceDay;
                    OutBlock.StartMinute = Start;
                    OutBlock.EndMinute = End;
                }
            }
        }
        return bFound;
    }
}
