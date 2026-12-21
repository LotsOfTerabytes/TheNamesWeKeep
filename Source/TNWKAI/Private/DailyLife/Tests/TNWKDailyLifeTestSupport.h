// The Names We Keep: an unofficial fan concept. Original work.
// US-AI-01 tests: fakes for the daily-life interfaces, a reference data set and an allocation counter.

#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DailyLife/TNWKDailyLifeInterfaces.h"
#include "DailyLife/TNWKDailyLifeTypes.h"
#include "DailyLife/TNWKStoryReactionTable.h"
#include "HAL/MemoryBase.h"
#include "HAL/PlatformTLS.h"

namespace TNWK::DailyLife::Tests
{
    inline constexpr int32 Hours(int32 Hour, int32 Minute = 0) { return Hour * 60 + Minute; }

    inline FTNWKStoryDate MakeDate(int32 Year, int32 Month, int32 Day)
    {
        FTNWKStoryDate Date;
        Date.Year = Year;
        Date.Month = Month;
        Date.Day = Day;
        return Date;
    }

    inline constexpr int32 SeasonBit(ETNWKSeason Season) { return 1 << static_cast<int32>(Season); }

    // ---- Fakes -------------------------------------------------------------------------------------

    class FFakeClock final : public ITNWKDailyLifeClock
    {
    public:
        FTNWKStoryDate Date;
        float Minute = 720.0f;

        void Set(int32 Year, int32 Month, int32 Day, float InMinute)
        {
            Date.Year = Year;
            Date.Month = Month;
            Date.Day = Day;
            Minute = InMinute;
        }

        virtual FTNWKStoryDate GetStoryDate() const override { return Date; }
        virtual float GetMinuteOfDay() const override { return Minute; }
    };

    /** Beat positions as FStoryBeat::Ordinal counts them, facts, outcomes and played acknowledgements. */
    class FFakeStory final : public ITNWKDailyLifeStoryView
    {
    public:
        FFakeStory()
        {
            const TCHAR* const Missions[] = {
                TEXT("P01"), TEXT("P02"),
                TEXT("C1_01"), TEXT("C1_02"), TEXT("C1_03"), TEXT("C1_04"), TEXT("C1_05"),
                TEXT("C2_01"), TEXT("C2_02"), TEXT("C2_03"), TEXT("C2_04"), TEXT("C2_05"),
                TEXT("C3_01"), TEXT("C3_02"), TEXT("C3_03"), TEXT("C3_04"), TEXT("C3_05"),
                TEXT("C4_01"), TEXT("C4_02"), TEXT("C4_03"), TEXT("C4_04"), TEXT("C4_05"),
                TEXT("C5_01"), TEXT("C5_02"), TEXT("C5_03"), TEXT("C5_04"), TEXT("C5_05"),
                TEXT("C6_01"), TEXT("C6_02"), TEXT("C6_03"), TEXT("C6_04"), TEXT("C6_05"),
                TEXT("E01"), TEXT("E02"), TEXT("E03"), TEXT("E04"),
            };
            for (int32 Index = 0; Index < static_cast<int32>(UE_ARRAY_COUNT(Missions)); ++Index)
            {
                const FString Id(Missions[Index]);
                Positions.Add(FName(*Id), Index * 2);
                Positions.Add(FName(*(Id + TEXT("+"))), Index * 2 + 1);
            }
        }

        uint32 Revision = 1;
        int32 Beat = 0;
        TMap<FName, int32> Positions;
        TSet<FName> Facts;
        TMap<FName, FName> Outcomes;
        TArray<FTNWKAcknowledgementRecord> Acks;

        void SetBeat(const TCHAR* BeatId)
        {
            Beat = Positions.FindChecked(FName(BeatId));
            ++Revision;
        }

        void AddFact(const TCHAR* Fact)
        {
            Facts.Add(FName(Fact));
            ++Revision;
        }

        void AddAck(const TCHAR* ReactionId, int32 Ordinal, int32 DayNumber, int32 Minute)
        {
            FTNWKAcknowledgementRecord& Record = Acks.AddDefaulted_GetRef();
            Record.ReactionId = FName(ReactionId);
            Record.Ordinal = Ordinal;
            Record.DayNumber = DayNumber;
            Record.Minute = Minute;
            ++Revision;
        }

        virtual uint32 GetRevision() const override { return Revision; }
        virtual int32 GetBeatPosition() const override { return Beat; }
        virtual int32 GetBeatPositionOf(FName BeatId) const override
        {
            const int32* Position = Positions.Find(BeatId);
            return Position != nullptr ? *Position : INDEX_NONE;
        }
        virtual bool HasFact(FName FactId) const override { return Facts.Contains(FactId); }
        virtual bool HasOutcome(FName Key, FName Value) const override
        {
            const FName* Stored = Outcomes.Find(Key);
            return Stored != nullptr && *Stored == Value;
        }
        virtual void GetPlayedAcknowledgements(TArray<FTNWKAcknowledgementRecord>& OutRecords) const override
        {
            OutRecords.Append(Acks);
        }
    };

    /** Interactables with slots, places, and slots marked as used by the player. */
    class FFakeObjects final : public ITNWKRoutineObjectProvider
    {
    public:
        struct FEntry
        {
            FName Id;
            TArray<FTransform> Slots;
        };

        TArray<FEntry> Interactables;
        TArray<TPair<FName, FTransform>> Places;
        TArray<FTNWKRoutineSlotHandle> External;

        void AddInteractable(const TCHAR* Id, int32 SlotCount, const FVector& Origin)
        {
            FEntry& Entry = Interactables.AddDefaulted_GetRef();
            Entry.Id = FName(Id);
            for (int32 Index = 0; Index < SlotCount; ++Index)
            {
                Entry.Slots.Add(FTransform(Origin + FVector(60.0 * Index, 0.0, 0.0)));
            }
        }

        void AddPlace(const TCHAR* Id, const FVector& Location)
        {
            Places.Emplace(FName(Id), FTransform(Location));
        }

        virtual int32 GetSlotCount(FName InteractableId) const override
        {
            for (const FEntry& Entry : Interactables)
            {
                if (Entry.Id == InteractableId)
                {
                    return Entry.Slots.Num();
                }
            }
            return 0;
        }

        virtual bool GetSlot(FName InteractableId, int32 SlotIndex, FTNWKRoutineSlot& OutSlot) const override
        {
            for (const FEntry& Entry : Interactables)
            {
                if (Entry.Id == InteractableId && Entry.Slots.IsValidIndex(SlotIndex))
                {
                    OutSlot.Handle.InteractableId = InteractableId;
                    OutSlot.Handle.SlotIndex = SlotIndex;
                    OutSlot.Approach = Entry.Slots[SlotIndex];
                    return true;
                }
            }
            return false;
        }

        virtual bool IsSlotUsedExternally(const FTNWKRoutineSlotHandle& Handle) const override
        {
            for (const FTNWKRoutineSlotHandle& Used : External)
            {
                if (Used == Handle)
                {
                    return true;
                }
            }
            return false;
        }

        virtual bool GetPlaceTransform(FName PlaceId, FTransform& OutTransform) const override
        {
            for (const TPair<FName, FTransform>& Place : Places)
            {
                if (Place.Key == PlaceId)
                {
                    OutTransform = Place.Value;
                    return true;
                }
            }
            return false;
        }
    };

    /** Records what the director tells it; places itself only when told to. */
    class FFakeAgent final : public ITNWKDailyLifeAgent
    {
    public:
        FTNWKResidentScheduleData Data;
        FVector Location = FVector::ZeroVector;
        FTNWKActivityOrder Last;
        int32 Orders = 0;
        int32 Placements = 0;
        int32 Updates = 0;
        bool bPresent = true;
        int32 PresenceChanges = 0;
        bool bYielded = false;

        explicit FFakeAgent(const FTNWKResidentScheduleData& InData, const FVector& InLocation = FVector::ZeroVector)
            : Data(InData)
            , Location(InLocation)
        {
        }

        virtual FName GetResidentId() const override { return Data.ResidentId; }
        virtual const FTNWKResidentScheduleData* GetScheduleData() const override { return &Data; }
        virtual FVector GetAgentLocation() const override { return Location; }
        virtual void ReceiveOrder(const FTNWKActivityOrder& Order, bool bPlaceImmediately) override
        {
            Last = Order;
            ++Orders;
            if (bPlaceImmediately && Order.bHasTarget)
            {
                Location = Order.Target.GetLocation();
                ++Placements;
            }
        }
        virtual void UpdateRoutine(float, ETNWKSignificanceTier) override { ++Updates; }
        virtual void SetPresent(bool bInPresent) override
        {
            bPresent = bInPresent;
            ++PresenceChanges;
        }
        virtual void SetYielded(bool bInYielded, ETNWKYieldReason, bool) override { bYielded = bInYielded; }
    };

    // ---- Reference data --------------------------------------------------------------------------
    // Work the bible names: Tom at the stove, Nell at the accounts and later the press, Rosa at the wagons,
    // June at the tubs, Bea counting supplies. Hours, places and Archie's play are New detail (bNewDetail).

    inline FTNWKScheduleBlock MakeBlock(const TCHAR* Activity, int32 Start, int32 End, const TCHAR* Place,
        const TCHAR* Interactable = nullptr, const TCHAR* Fallback = nullptr, int32 Seasons = 0xF, int32 Priority = 0, bool bNewDetail = true)
    {
        FTNWKScheduleBlock Block;
        Block.Activity = FName(Activity);
        Block.StartMinute = Start;
        Block.EndMinute = End;
        Block.Place = FName(Place);
        if (Interactable != nullptr)
        {
            Block.Interactables.Add(FName(Interactable));
        }
        Block.FallbackActivity = Fallback != nullptr ? FName(Fallback) : NAME_None;
        Block.SeasonMask = Seasons;
        Block.Priority = Priority;
        Block.bNewDetail = bNewDetail;
        return Block;
    }

    inline FTNWKScheduleBlock Supper()
    {
        return MakeBlock(TEXT("meal.supper"), Hours(18), Hours(19, 30), TEXT("mercy.reading_room"), TEXT("mercy.table"), TEXT("meal.eat_standing"));
    }

    inline FTNWKScheduleBlock Sleep()
    {
        return MakeBlock(TEXT("sleep"), Hours(21, 30), Hours(5, 30), TEXT("mercy.bunks"));
    }

    inline FTNWKResidentScheduleData MakeResident(const TCHAR* Id, float Variation = 0.0f)
    {
        FTNWKResidentScheduleData Data;
        Data.ResidentId = FName(Id);
        Data.HomePlace = FName(TEXT("mercy.yard"));
        Data.DefaultActivity = FName(TEXT("idle"));
        Data.VariationFraction = Variation;
        return Data;
    }

    /** June: the tubs, earlier in summer than in winter (bible: laundress; hours New detail). On the roster for [P01, C1_02). */
    inline FTNWKResidentScheduleData June(float Variation = 0.0f)
    {
        FTNWKResidentScheduleData Data = MakeResident(TEXT("june"), Variation);
        Data.Presence.ToBeat = FName(TEXT("C1_02"));
        const int32 Warm = SeasonBit(ETNWKSeason::Spring) | SeasonBit(ETNWKSeason::Summer);
        const int32 Cold = SeasonBit(ETNWKSeason::Autumn) | SeasonBit(ETNWKSeason::Winter);
        Data.Blocks.Add(MakeBlock(TEXT("work.tubs"), Hours(6), Hours(11), TEXT("mercy.yard.tubs"), TEXT("mercy.yard.tubs"), TEXT("work.mending"), Warm));
        Data.Blocks.Add(MakeBlock(TEXT("work.tubs"), Hours(8), Hours(12), TEXT("mercy.yard.tubs"), TEXT("mercy.yard.tubs"), TEXT("work.mending"), Cold));
        Data.Blocks.Add(Supper());
        Data.Blocks.Add(Sleep());
        return Data;
    }

    /** Tom: breakfast and supper at the stove, then the table (bible: cook). */
    inline FTNWKResidentScheduleData Tom(float Variation = 0.0f)
    {
        FTNWKResidentScheduleData Data = MakeResident(TEXT("tom"), Variation);
        Data.Blocks.Add(MakeBlock(TEXT("cook.breakfast"), Hours(5, 30), Hours(7), TEXT("mercy.kitchen"), TEXT("mercy.stove"), TEXT("cook.prep_bench")));
        Data.Blocks.Add(MakeBlock(TEXT("cook.supper"), Hours(16, 30), Hours(18), TEXT("mercy.kitchen"), TEXT("mercy.stove"), TEXT("cook.prep_bench")));
        Data.Blocks.Add(Supper());
        Data.Blocks.Add(Sleep());
        return Data;
    }

    /** Nell: the accounts all day before C1_04, the press in the afternoon from C1_04 (no press slot before). */
    inline FTNWKResidentScheduleData Nell(float Variation = 0.0f)
    {
        FTNWKResidentScheduleData Data = MakeResident(TEXT("nell"), Variation);
        Data.Blocks.Add(MakeBlock(TEXT("work.accounts"), Hours(8), Hours(17), TEXT("mercy.reading_room"), TEXT("mercy.table"), TEXT("work.accounts_standing")));
        FTNWKScheduleBlock Press = MakeBlock(TEXT("work.press"), Hours(13), Hours(17), TEXT("mercy.reading_room.press"), TEXT("mercy.press"), TEXT("work.clean_type"), 0xF, 1);
        Press.Gate.FromBeat = FName(TEXT("C1_04"));
        Data.Blocks.Add(Press);
        Data.Blocks.Add(Supper());
        Data.Blocks.Add(Sleep());
        return Data;
    }

    /** Bea: counting supplies; on the roster until bea.died. */
    inline FTNWKResidentScheduleData Bea(float Variation = 0.0f)
    {
        FTNWKResidentScheduleData Data = MakeResident(TEXT("bea"), Variation);
        Data.Presence.ForbidFacts.Add(FName(TEXT("bea.died")));
        Data.Blocks.Add(MakeBlock(TEXT("work.tally"), Hours(9), Hours(11), TEXT("mercy.reading_room"), TEXT("mercy.table"), TEXT("work.tally_standing")));
        Data.Blocks.Add(Supper());
        Data.Blocks.Add(Sleep());
        return Data;
    }

    /** Rosa: the wagons (bible: freight driver and mechanic). */
    inline FTNWKResidentScheduleData Rosa(float Variation = 0.0f)
    {
        FTNWKResidentScheduleData Data = MakeResident(TEXT("rosa"), Variation);
        Data.Blocks.Add(MakeBlock(TEXT("work.wagons"), Hours(7), Hours(16), TEXT("mercy.yard.wagons"), TEXT("mercy.yard.wagon_2"), TEXT("work.harness")));
        Data.Blocks.Add(Supper());
        Data.Blocks.Add(Sleep());
        return Data;
    }

    /** The C4_04 reaction (bible: "Tom cannot begin his usual supper routine") and ack.supper.refusal. */
    inline void ReferenceRules(TArray<FTNWKStoryReactionRule>& OutRules)
    {
        FTNWKStoryReactionRule& Grief = OutRules.AddDefaulted_GetRef();
        Grief.RuleId = FName(TEXT("c4_04.tom_cannot_begin"));
        Grief.Gate.FromBeat = FName(TEXT("C4_04"));
        Grief.Gate.ToBeat = FName(TEXT("C4_04+"));
        Grief.Residents.Add(FName(TEXT("tom")));
        Grief.WhenActivity = FName(TEXT("cook.supper"));
        Grief.ReplacementActivity = FName(TEXT("stand.at_stove"));

        FTNWKStoryReactionRule& Refusal = OutRules.AddDefaulted_GetRef();
        Refusal.RuleId = FName(TEXT("ack.supper.refusal"));
        Refusal.AcknowledgementId = FName(TEXT("ack.supper.refusal"));
        Refusal.bPickOne = true;
        Refusal.WhenActivity = FName(TEXT("meal.supper"));
        Refusal.ReplacementActivity = FName(TEXT("meal.eat_standing_apart"));
        Refusal.ReplacementPlace = FName(TEXT("mercy.yard.apart"));
        Refusal.LastsMinutes = 1440;
    }

    /** Every interactable and place the reference data names, with enough slots for nine at the table. */
    inline void ReferenceObjects(FFakeObjects& Objects)
    {
        Objects.AddInteractable(TEXT("mercy.yard.tubs"), 1, FVector(1000.0, 0.0, 0.0));
        Objects.AddInteractable(TEXT("mercy.stove"), 1, FVector(0.0, 1000.0, 0.0));
        Objects.AddInteractable(TEXT("mercy.table"), 9, FVector(0.0, 0.0, 0.0));
        Objects.AddInteractable(TEXT("mercy.press"), 1, FVector(-500.0, 0.0, 0.0));
        Objects.AddInteractable(TEXT("mercy.yard.wagon_2"), 2, FVector(2000.0, 500.0, 0.0));
        const TCHAR* const PlaceIds[] = {
            TEXT("mercy.yard"), TEXT("mercy.yard.tubs"), TEXT("mercy.kitchen"), TEXT("mercy.reading_room"),
            TEXT("mercy.reading_room.press"), TEXT("mercy.bunks"), TEXT("mercy.yard.wagons"), TEXT("mercy.yard.apart"),
        };
        for (int32 Index = 0; Index < static_cast<int32>(UE_ARRAY_COUNT(PlaceIds)); ++Index)
        {
            Objects.AddPlace(PlaceIds[Index], FVector(300.0 * Index, -800.0, 0.0));
        }
    }

    // ---- Allocation counter --------------------------------------------------------------------------

    /**
     * Forwards to the real allocator and counts allocations made on one thread. Installed as GMalloc only for
     * the measured window; never deleted, so a thread that loaded the pointer late still reaches the allocator.
     */
    class FCountingMalloc final : public FMalloc
    {
    public:
        FMalloc* Inner = nullptr;
        volatile int32 Count = 0;
        uint32 WatchedThread = 0;

        virtual void* Malloc(SIZE_T Size, uint32 Alignment) override { Note(); return Inner->Malloc(Size, Alignment); }
        virtual void* TryMalloc(SIZE_T Size, uint32 Alignment) override { Note(); return Inner->TryMalloc(Size, Alignment); }
        virtual void* Realloc(void* Original, SIZE_T Size, uint32 Alignment) override { Note(); return Inner->Realloc(Original, Size, Alignment); }
        virtual void* TryRealloc(void* Original, SIZE_T Size, uint32 Alignment) override { Note(); return Inner->TryRealloc(Original, Size, Alignment); }
        virtual void Free(void* Original) override { Inner->Free(Original); }
        virtual bool GetAllocationSize(void* Original, SIZE_T& SizeOut) override { return Inner->GetAllocationSize(Original, SizeOut); }
        virtual SIZE_T QuantizeSize(SIZE_T Size, uint32 Alignment) override { return Inner->QuantizeSize(Size, Alignment); }
        virtual bool IsInternallyThreadSafe() const override { return Inner->IsInternallyThreadSafe(); }
        virtual const TCHAR* GetDescriptiveName() override { return TEXT("TNWKCountingMalloc"); }

    private:
        void Note()
        {
            if (FPlatformTLS::GetCurrentThreadId() == WatchedThread)
            {
                FPlatformAtomics::InterlockedIncrement(&Count);
            }
        }
    };

    /** Counts game-thread allocations between Begin and End. Live() is false if GMalloc is not on the FMemory path. */
    class FAllocationWindow
    {
    public:
        void Begin()
        {
            static FCountingMalloc* Counter = new FCountingMalloc();
            Shared = Counter;
            if (UE::Private::GMalloc == Counter)
            {
                return;
            }
            Counter->Inner = UE::Private::GMalloc;
            Counter->WatchedThread = FPlatformTLS::GetCurrentThreadId();
            Previous = UE::Private::GMalloc;
            UE::Private::GMalloc = Counter;

            // Calibrate: one deliberate allocation must be seen, or the counter is not live in this build.
            Counter->Count = 0;
            void* Probe = FMemory::Malloc(32);
            FMemory::Free(Probe);
            bLive = Counter->Count > 0;
            Counter->Count = 0;
        }

        int32 End()
        {
            const int32 Seen = Shared != nullptr ? Shared->Count : 0;
            if (Previous != nullptr)
            {
                UE::Private::GMalloc = Previous;
                Previous = nullptr;
            }
            return Seen;
        }

        bool Live() const { return bLive; }

    private:
        FCountingMalloc* Shared = nullptr;
        FMalloc* Previous = nullptr;
        bool bLive = false;
    };
}

#endif // WITH_DEV_AUTOMATION_TESTS
