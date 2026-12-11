// The Names We Keep: an unofficial fan concept. Original work.
// US-AI-01 Mercy daily life: the narrow interfaces daily life reads through.
//
// Daily life does not include other departments' in-progress types. Each interface below is the
// smallest slice of a published contract that daily life needs, and an adapter in the game module
// (or a test fake) implements it:
//   ITNWKDailyLifeClock        - the story date and game clock (open question in US-AI-01: the
//                                contracts table gives ai-behaviour no time-of-day clock yet).
//   ITNWKDailyLifeStoryView    - IStoryState (narrative-systems): beats, facts, outcomes, played
//                                acknowledgements, and a revision that changes with OnBeatChanged,
//                                OnOutcomeSet and OnDateChanged.
//   ITNWKRoutineObjectProvider - interactable data (character-animation, INT-11): the slots residents
//                                use, whether the player or a scene is using one, and named places.
//   ITNWKDailyLifeAgent        - what the director drives; UTNWKResidentComponent implements it.
//
// None of these store anything about the player's acts.

#pragma once

#include "CoreMinimal.h"
#include "DailyLife/TNWKDailyLifeTypes.h"

struct FTNWKResidentScheduleData;

/** The story date and the game clock. */
class TNWKAI_API ITNWKDailyLifeClock
{
public:
    virtual ~ITNWKDailyLifeClock() = default;

    /** Today's story date (world-state/data/calendar.json). */
    virtual FTNWKStoryDate GetStoryDate() const = 0;

    /** Game-clock minutes after midnight, [0, 1440). One game hour is two real minutes by default. */
    virtual float GetMinuteOfDay() const = 0;
};

/** Read-only story state, a slice of IStoryState. Implementations must not allocate in GetRevision. */
class TNWKAI_API ITNWKDailyLifeStoryView
{
public:
    virtual ~ITNWKDailyLifeStoryView() = default;

    /** Changes whenever the beat, an outcome, the date or the played acknowledgements change. Polled every frame. */
    virtual uint32 GetRevision() const = 0;

    /** The current beat position. Positions increase through the story: "M" while a mission runs, "M+" once complete. */
    virtual int32 GetBeatPosition() const = 0;

    /** Position of a beat ID such as "C4_04" or "C4_04+"; INDEX_NONE if the ID is unknown. */
    virtual int32 GetBeatPositionOf(FName BeatId) const = 0;

    /** IStoryState::Fact. */
    virtual bool HasFact(FName FactId) const = 0;

    /** IStoryState::Outcome(Key) == Value. */
    virtual bool HasOutcome(FName OutcomeKey, FName Value) const = 0;

    /**
     * Appends every acknowledgement played so far that a behaviour may still need (reactions.json IDs),
     * in journal order. Called only when the revision changes; the array is reset and reserved by the caller.
     */
    virtual void GetPlayedAcknowledgements(TArray<FTNWKAcknowledgementRecord>& OutRecords) const = 0;
};

/** Interactable slots and named places, a slice of the interactable data contract (INT-11). */
class TNWKAI_API ITNWKRoutineObjectProvider
{
public:
    virtual ~ITNWKRoutineObjectProvider() = default;

    /** Number of resident-usable slots on an interactable present in the world now; 0 if it is absent (no press before C1_04). */
    virtual int32 GetSlotCount(FName InteractableId) const = 0;

    /** Fills one slot. Returns false if the slot does not exist. */
    virtual bool GetSlot(FName InteractableId, int32 SlotIndex, FTNWKRoutineSlot& OutSlot) const = 0;

    /** True while the player, a companion's scene or anything outside daily life is using the slot. */
    virtual bool IsSlotUsedExternally(const FTNWKRoutineSlotHandle& Handle) const = 0;

    /** Transform of a named place such as "mercy.yard.tubs". Returns false if unknown. */
    virtual bool GetPlaceTransform(FName PlaceId, FTransform& OutTransform) const = 0;
};

/** What the daily-life director drives. Implemented by UTNWKResidentComponent and by test fakes. */
class TNWKAI_API ITNWKDailyLifeAgent
{
public:
    virtual ~ITNWKDailyLifeAgent() = default;

    /** Person ID (world.json). */
    virtual FName GetResidentId() const = 0;

    /** The schedule data; must stay valid while registered. */
    virtual const FTNWKResidentScheduleData* GetScheduleData() const = 0;

    /** World location, for significance. */
    virtual FVector GetAgentLocation() const = 0;

    /**
     * A new order. When bPlaceImmediately is true the agent is unseen (at spawn, on thaw or under cover)
     * and should stand at the target already performing; otherwise it walks there.
     */
    virtual void ReceiveOrder(const FTNWKActivityOrder& Order, bool bPlaceImmediately) = 0;

    /** Advance the current order. DeltaSeconds is the time since this agent's last update. Must not allocate. */
    virtual void UpdateRoutine(float DeltaSeconds, ETNWKSignificanceTier Tier) = 0;

    /** Roster change, applied only when the agent is unseen (D-WS-04). */
    virtual void SetPresent(bool bPresent) = 0;

    /**
     * Yield change. On a yield the agent sets down what it holds (INT-10) and stops; with bKeepSlot it stays
     * where it is (a conversation). On release it waits for the next order.
     */
    virtual void SetYielded(bool bYielded, ETNWKYieldReason Reason, bool bKeepSlot) = 0;
};
