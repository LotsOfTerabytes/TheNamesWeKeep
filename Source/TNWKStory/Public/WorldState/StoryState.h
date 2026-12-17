// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-01 contract, US-NAR-02 backend).
// IStoryState: the read-only story interface every other department consumes (backlog contracts table).
// Plain C++ so it needs only Core; a UObject wrapper (game-instance subsystem, Blueprint library) can sit
// on top without changing consumers. Nothing here writes: gameplay writes through the mission runtime.

#pragma once

#include "CoreMinimal.h"
#include "Misc/Optional.h"
#include "Delegates/Delegate.h"
#include "WorldState/StoryCoreTypes.h"
#include "WorldState/StoryCondition.h"

struct FStoryVariantDef;

/** One mission as IStoryState reports it (rules.js:missionStatus plus the running stage and its outcomes). */
struct TNWKSTORY_API FStoryMissionView
{
	FName Mission;
	/** Locked or Available: not started. Active: running. Complete. Expired: a companion arc closed. */
	EStoryMissionStatus Status = EStoryMissionStatus::Locked;
	/** While running: the stage last reached ("missionStart" right after it starts). None otherwise. */
	FName Stage;
	/** Every flag this mission records (choices, approach, freeze points, promises) that is set, in content order. */
	TArray<TPair<FName, FStoryCoreValue>> Outcomes;

	bool HasStarted() const { return Status == EStoryMissionStatus::Active || Status == EStoryMissionStatus::Complete; }
	bool IsRunning() const { return Status == EStoryMissionStatus::Active; }
	bool IsComplete() const { return Status == EStoryMissionStatus::Complete; }
};

/**
 * A played acknowledgement: one Acknowledged journal event (reactions.json). The core plays them, as Node's
 * world.js:_trigger does, when the player arrives in a zone and when a required mission starts; nothing else
 * marks one played, so every build and every load agrees.
 */
struct TNWKSTORY_API FStoryAcknowledgement
{
	FName ReactionId;
	/** The conduct ids it acknowledged. */
	TArray<FName> Items;
	/** Journal position (seq); stable across save and load. */
	int32 Ordinal = 0;
	/** Story day it played (FStoryDay). */
	int32 Date = 0;
};

/**
 * A compiled condition, returned by IStoryState::CompileCondition and valid for the life of that state
 * object (loading a save or picking a debug beat keeps it). Compile once at load; evaluate every time.
 */
struct TNWKSTORY_API FStoryConditionHandle
{
	int32 Index = INDEX_NONE;

	bool IsValid() const { return Index != INDEX_NONE; }
	bool operator==(const FStoryConditionHandle& Other) const { return Index == Other.Index; }
	bool operator!=(const FStoryConditionHandle& Other) const { return Index != Other.Index; }
};

/** Where the story stands (US-NAR-01's beat definition). */
enum class EStoryBeatPhase : uint8
{
	NewGame, // nothing required has started yet
	Running, // a required mission is running
	After    // between required missions; a running companion mission also counts as After
};

/**
 * Running(X) orders before After(X), which orders before Running(next), so a span [C1_04, ...) is not
 * active after C1_03. Ordinal = 2 x (index of the required mission in bible order) + (After ? 1 : 0);
 * NewGame is -1.
 */
struct TNWKSTORY_API FStoryBeat
{
	FName Mission;
	EStoryBeatPhase Phase = EStoryBeatPhase::NewGame;
	int32 Ordinal = -1;

	bool operator==(const FStoryBeat& Other) const { return Mission == Other.Mission && Phase == Other.Phase; }
	bool operator!=(const FStoryBeat& Other) const { return !(*this == Other); }
	FString ToString() const;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FOnStoryBeatChanged, const FStoryBeat& /*NewBeat*/);
/** Value is unset when a restart removed the outcome. */
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnStoryOutcomeSet, FName /*Key*/, const FStoryCoreValue& /*Value*/);
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnStoryDateChanged, int32 /*OldDay*/, int32 /*NewDay*/);

class TNWKSTORY_API IStoryState
{
public:
	virtual ~IStoryState() = default;

	virtual FStoryBeat CurrentBeat() const = 0;
	/** Alias of CurrentBeat for the proof of concept's wording. */
	FStoryBeat CurrentPosition() const { return CurrentBeat(); }

	/** FStoryDay number; FStoryDay::Format gives Node's YYYY-MM-DD. */
	virtual int32 StoryDate() const = 0;
	virtual FName Chapter() const = 0;
	virtual FName Season() const = 0;
	virtual FName Protagonist() const = 0;

	/** A story fact; unset until it holds. Facts never come from choices (D-WS-02). */
	virtual TOptional<FStoryCoreValue> Fact(FName Key) const = 0;
	/** An outcome or choice flag (`c1_01.wage_packets`, `c6_02.mercy_status`); unset until recorded. */
	virtual TOptional<FStoryCoreValue> Outcome(FName Key) const = 0;
	virtual bool Knows(FName Knower, FName FactKey) const = 0;

	/** Which variant of a world object shows now (id and asset); nullptr for an unknown object. */
	virtual const FStoryVariantDef* Resolve(FName ObjectId) const = 0;

	/** For conditions in code only: bands are never displayed (D-CH-10). */
	virtual EStoryCoreBand Band(FName Track, FName Person = NAME_None) const = 0;
	/** A named value (`fund.balance`, `warrants.count` ...); unset for an unknown name. */
	virtual TOptional<int32> Value(FName Name) const = 0;

	virtual EStoryFreeRoam FreeRoam() const = 0;
	virtual TArray<FName> AvailableMissions() const = 0;
	virtual TArray<FString> WhyNotStart(FName MissionId) const = 0;
	virtual TArray<FName> ExpiringArcs(FName BeforeMission) const = 0;
	/** Conduct ids still owed an acknowledgement, worst first. */
	virtual TArray<FName> PendingAcks() const = 0;

	/** Every acknowledgement played so far, oldest first. */
	virtual void GetPlayedAcknowledgements(TArray<FStoryAcknowledgement>& Out) const = 0;
	/** rules.js:acknowledged: played for this conduct item, or covered by its own mission's scenes. */
	virtual bool IsAcknowledged(FName ConductId) const = 0;

	// ---- beat positions: "M" = 2i while required mission i (bible order) runs, "M+" = 2i + 1 once it is complete, "END" = 2N ----

	/** Ordinal of Running(M) or After(M); NewGame is -1; INDEX_NONE for anything not a required mission. */
	virtual int32 BeatOrdinal(FName MissionId, EStoryBeatPhase Phase) const = 0;
	/** Ordinal of a position name: "C4_04", "C4_04+" or "END". INDEX_NONE for an unknown name. */
	virtual int32 BeatPositionOrdinal(FName Position) const = 0;
	/** 2N, one past After(E04): the open end of a span. */
	virtual int32 EndOrdinal() const = 0;
	/** The beat at an ordinal (0 .. 2N-1, or -1 for NewGame). False for END and out of range. */
	virtual bool BeatAtOrdinal(int32 Ordinal, FStoryBeat& Out) const = 0;
	/** "C4_04", "C4_04+" or "END"; None out of range. */
	virtual FName BeatPositionName(int32 Ordinal) const = 0;

	/** A mission's status, running stage and recorded outcomes. False (Out untouched) for an unknown mission. */
	virtual bool GetMission(FName MissionId, FStoryMissionView& Out) const = 0;

	/**
	 * Compiles a condition in world-state's language (common.schema.json#/$defs/condition, the `when` clauses of
	 * objects.json and reactions.json), for example {"all":[{"fact":"amos.executed"},{"flag":"c6_02.mercy_status","eq":"lease"}]}.
	 * Every name is checked against the content (content.js:checkCondition). Returns an invalid handle and the
	 * reasons on any problem. The same text compiles to the same handle. Compiling never changes story state.
	 */
	virtual FStoryConditionHandle CompileCondition(const FString& ConditionJson, FString* OutError = nullptr) const = 0;

	/** Compiles an already flattened tree (US-TLS-01's imported FTNWKConditionNode arrays). */
	virtual FStoryConditionHandle CompileConditionTree(const FTNWKConditionTree& Tree, FString* OutError = nullptr) const = 0;

	/** rules.js:evalCond against the current state. An invalid handle is false. */
	virtual bool EvaluateCondition(FStoryConditionHandle Handle) const = 0;

	/** Evaluates a tree without compiling it (no name checks); prefer handles. */
	virtual bool EvaluateConditionTree(const FTNWKConditionTree& Tree) const = 0;

	/** Fired in this order after any change: date once if it moved, outcomes once each, beat last. */
	virtual FOnStoryDateChanged& OnDateChanged() = 0;
	virtual FOnStoryOutcomeSet& OnOutcomeSet() = 0;
	virtual FOnStoryBeatChanged& OnBeatChanged() = 0;
};
