// The Names We Keep: an unofficial fan concept. Original work.
// US-AI-01 Mercy daily life: shared value types for schedules, orders and significance.

#pragma once

#include "CoreMinimal.h"
#include "TNWKDailyLifeTypes.generated.h"

/** Season of the story date, matching world-state/data/calendar.json (winter 12-2, spring 3-5, summer 6-8, autumn 9-11). */
UENUM(BlueprintType)
enum class ETNWKSeason : uint8
{
    Winter,
    Spring,
    Summer,
    Autumn,
    Count UMETA(Hidden)
};

/** Update rate a resident gets this frame, chosen from distance and whether it is on screen. */
UENUM(BlueprintType)
enum class ETNWKSignificanceTier : uint8
{
    /** Within the full radius (15 m): updated every frame. */
    Full,
    /** Beyond the full radius and on screen: reduced rate (4 Hz). */
    ReducedOnScreen,
    /** Beyond the full radius and off screen, inside the frozen radius: reduced rate (1 Hz). */
    ReducedOffScreen,
    /** Off screen beyond the frozen radius (120 m): not updated at all. */
    Frozen
};

/** Why a resident has stopped its routine. Missions and scenes take the person; a conversation only pauses them. */
UENUM(BlueprintType)
enum class ETNWKYieldReason : uint8
{
    /** A conversation from the conversation director: pause in place and keep the claimed slot. */
    Conversation,
    /** Gameplay's mission runtime has taken this person: release everything. */
    Mission,
    /** A cinematic or playable scene has taken this person: release everything. */
    Scene,
    Count UMETA(Hidden)
};

/** Where a resident is in running its current order. */
UENUM(BlueprintType)
enum class ETNWKRoutinePhase : uint8
{
    /** Off the roster: hidden, no collision, no routine. */
    Absent,
    /** On the roster but waiting for an order. */
    Idle,
    /** Walking to the order's place or slot. */
    Travelling,
    /** At the place or slot, performing the activity. */
    Performing,
    /** Yielded to a conversation, mission or scene. */
    Yielded
};

/** What produced an order. */
UENUM(BlueprintType)
enum class ETNWKOrderSource : uint8
{
    /** A schedule block with its preferred interactable. */
    Schedule,
    /** A schedule block's fallback, because every preferred slot was taken or used by someone else. */
    Fallback,
    /** No block covered this minute: the schedule's default activity at home. */
    Default,
    /** A story reaction replaced the block's activity. */
    Reaction
};

/** Effect of a story reaction rule on a resident. */
UENUM(BlueprintType)
enum class ETNWKReactionEffect : uint8
{
    /** When the resolved block's activity is WhenActivity, do the replacement instead. */
    ReplaceActivity,
    /** Ambient talk pauses while the player is within the rule's radius (ack.mercy.talk). */
    PauseAmbientTalk
};

/** A calendar date in the story. The clock interface supplies it; nothing here stores it. */
USTRUCT(BlueprintType)
struct TNWKAI_API FTNWKStoryDate
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Daily Life")
    int32 Year = 1903;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Daily Life")
    int32 Month = 4;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Daily Life")
    int32 Day = 18;
};

/** One outcome test: Outcome(Key) == Value, or != Value when negated. */
USTRUCT(BlueprintType)
struct TNWKAI_API FTNWKOutcomeTest
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Daily Life")
    FName Key;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Daily Life")
    FName Value;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Daily Life")
    bool bNegate = false;
};

/**
 * A condition on story state, read through IStoryState and never stored.
 * The beat span is [FromBeat, ToBeat) in beat positions: "C4_04" while the mission runs, "C4_04+" once it is complete.
 * An empty FromBeat means from the start; an empty ToBeat means to the end.
 */
USTRUCT(BlueprintType)
struct TNWKAI_API FTNWKStoryGate
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Daily Life")
    FName FromBeat;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Daily Life")
    FName ToBeat;

    /** Every fact listed must hold (for example bea.died). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Daily Life")
    TArray<FName> RequireFacts;

    /** No fact listed may hold. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Daily Life")
    TArray<FName> ForbidFacts;

    /** Every outcome test must pass (for example c6_02.mercy_status). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Daily Life")
    TArray<FTNWKOutcomeTest> Outcomes;

    bool IsUnconditional() const
    {
        return FromBeat.IsNone() && ToBeat.IsNone() && RequireFacts.Num() == 0 && ForbidFacts.Num() == 0 && Outcomes.Num() == 0;
    }
};

/**
 * One block of a resident's day: an activity at a place, on an interactable where one is named,
 * between two game-clock minutes, in some seasons, while a story gate holds.
 */
USTRUCT(BlueprintType)
struct TNWKAI_API FTNWKScheduleBlock
{
    GENERATED_BODY()

    /** Activity ID, for example "work.tubs", "cook.supper", "meal.supper". */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Daily Life")
    FName Activity;

    /** Start, minutes after midnight on the game clock [0, 1440). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Daily Life", meta = (ClampMin = "0", ClampMax = "1439"))
    int32 StartMinute = 0;

    /** End, minutes after midnight [0, 1440). An end at or before the start runs past midnight; equal to the start means all day. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Daily Life", meta = (ClampMin = "0", ClampMax = "1439"))
    int32 EndMinute = 0;

    /** Seasons the block applies in. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Daily Life", meta = (Bitmask, BitmaskEnum = "/Script/TNWKAI.ETNWKSeason"))
    int32 SeasonMask = 0xF;

    /** Story condition for the block (beat span, facts, outcomes). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Daily Life")
    FTNWKStoryGate Gate;

    /** Place ID where the activity happens, for example "mercy.yard.tubs". */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Daily Life")
    FName Place;

    /** Interactable IDs from the shared interactable data (INT-11), in order of preference. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Daily Life")
    TArray<FName> Interactables;

    /** Verb used on the interactable, for example "Wash", "Sit", "Cook". */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Daily Life")
    FName Verb;

    /** Activity when every preferred slot is taken or in use by the player. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Daily Life")
    FName FallbackActivity;

    /** Place for the fallback; empty means the block's place. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Daily Life")
    FName FallbackPlace;

    /** Interactables for the fallback, in order of preference; may be empty (stand at the place). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Daily Life")
    TArray<FName> FallbackInteractables;

    /** When blocks overlap, the higher priority wins; ties go to the most recently started. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Daily Life")
    int32 Priority = 0;

    /** True when the bible does not name this work: a new detail for the writers to approve. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Daily Life")
    bool bNewDetail = false;
};

/** A resident's schedule: presence on the roster, home, default activity and blocks. Pure data. */
USTRUCT(BlueprintType)
struct TNWKAI_API FTNWKResidentScheduleData
{
    GENERATED_BODY()

    /** Person ID from world-state/data/world.json, for example "tom". */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Daily Life")
    FName ResidentId;

    /** While this gate holds the resident is on Mercy's roster; otherwise absent. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Daily Life")
    FTNWKStoryGate Presence;

    /** Place used by the default activity. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Daily Life")
    FName HomePlace;

    /** Activity when no block covers the minute. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Daily Life")
    FName DefaultActivity = TEXT("idle");

    /** Seeded variation of block start and end, as a fraction of block length; at most 0.2 (20%). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Daily Life", meta = (ClampMin = "0.0", ClampMax = "0.2"))
    float VariationFraction = 0.15f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Daily Life")
    TArray<FTNWKScheduleBlock> Blocks;
};

/** Identifies one usable slot (an approach point) on an interactable. */
USTRUCT(BlueprintType)
struct TNWKAI_API FTNWKRoutineSlotHandle
{
    GENERATED_BODY()

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Daily Life")
    FName InteractableId;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Daily Life")
    int32 SlotIndex = INDEX_NONE;

    bool IsValid() const { return !InteractableId.IsNone() && SlotIndex != INDEX_NONE; }

    bool operator==(const FTNWKRoutineSlotHandle& Other) const
    {
        return InteractableId == Other.InteractableId && SlotIndex == Other.SlotIndex;
    }

    bool operator!=(const FTNWKRoutineSlotHandle& Other) const { return !(*this == Other); }
};

/** One slot as the interactable provider reports it. */
USTRUCT(BlueprintType)
struct TNWKAI_API FTNWKRoutineSlot
{
    GENERATED_BODY()

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Daily Life")
    FTNWKRoutineSlotHandle Handle;

    /** Where the user stands or sits to use the slot, in world space. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Daily Life")
    FTransform Approach;
};

/** What a resident is told to do now. Derived from schedule, clock and story every time; never saved. */
USTRUCT(BlueprintType)
struct TNWKAI_API FTNWKActivityOrder
{
    GENERATED_BODY()

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Daily Life")
    FName ResidentId;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Daily Life")
    FName Activity;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Daily Life")
    FName Place;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Daily Life")
    FName Verb;

    /** The claimed slot; invalid when the activity happens at the place without an interactable. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Daily Life")
    FTNWKRoutineSlotHandle Slot;

    /** Where to stand: the slot's approach, else the place's transform. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Daily Life")
    FTransform Target;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Daily Life")
    bool bHasTarget = false;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Daily Life")
    ETNWKOrderSource Source = ETNWKOrderSource::Default;

    /** Index of the block in the schedule, or INDEX_NONE for the default activity. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Daily Life")
    int32 BlockIndex = INDEX_NONE;

    /** Story day number on which this block instance started (days since 1903-01-01). */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Daily Life")
    int32 InstanceDay = 0;

    /** Effective start and end after seeded variation, minutes after midnight of InstanceDay (may exceed 1440). */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Daily Life")
    int32 StartMinute = 0;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Daily Life")
    int32 EndMinute = 0;

    /** Identity of the order within this session; a change means a new order. Not stable across runs; never saved. */
    uint32 Key = 0;
};

/** Significance tunables. Distances are in centimetres. Defaults follow US-AI-01 criterion 7. */
USTRUCT(BlueprintType)
struct TNWKAI_API FTNWKSignificanceSettings
{
    GENERATED_BODY()

    /** Within this distance a resident updates every frame (15 m). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Daily Life", meta = (ClampMin = "0"))
    float FullRadius = 1500.0f;

    /** Off screen beyond this distance a resident does not update (120 m). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Daily Life", meta = (ClampMin = "0"))
    float FrozenRadius = 12000.0f;

    /** Seconds between updates on screen beyond the full radius (4 Hz). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Daily Life", meta = (ClampMin = "0.01"))
    float OnScreenInterval = 0.25f;

    /** Seconds between updates off screen inside the frozen radius (1 Hz). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Daily Life", meta = (ClampMin = "0.01"))
    float OffScreenInterval = 1.0f;

    /** Added to half the camera's field of view when deciding whether a resident is on screen. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Daily Life", meta = (ClampMin = "0", ClampMax = "45"))
    float ViewConeMarginDegrees = 10.0f;

    /** A resident within this distance of the camera counts as on screen whatever the angle (it may fill the edge of frame). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Daily Life", meta = (ClampMin = "0"))
    float AlwaysVisibleRadius = 300.0f;
};

/** The camera and player this frame, as the significance pass sees them. */
struct TNWKAI_API FTNWKDailyLifeViewer
{
    FVector ViewLocation = FVector::ZeroVector;
    FVector ViewForward = FVector::ForwardVector;
    /** Cosine of half the horizontal field of view plus the margin. */
    float ViewConeCos = 0.5f;
    FVector PlayerLocation = FVector::ZeroVector;
    bool bValid = false;
};

/** A played acknowledgement from the story journal (reactions.json), as IStoryState reports it. */
struct TNWKAI_API FTNWKAcknowledgementRecord
{
    /** Reaction ID, for example "ack.supper.refusal". */
    FName ReactionId;
    /** Position of the play in the journal; stable across save and load. */
    int32 Ordinal = 0;
    /** Story day number and game minute when it played. */
    int32 DayNumber = 0;
    int32 Minute = 0;
};

/** One entry in the routine log (criterion 1 reads it). */
USTRUCT(BlueprintType)
struct TNWKAI_API FTNWKRoutineLogEntry
{
    GENERATED_BODY()

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Daily Life")
    FName ResidentId;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Daily Life")
    FName Activity;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Daily Life")
    FName Place;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Daily Life")
    FTNWKRoutineSlotHandle Slot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Daily Life")
    ETNWKOrderSource Source = ETNWKOrderSource::Default;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Daily Life")
    int32 DayNumber = 0;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Daily Life")
    int32 Minute = 0;
};
