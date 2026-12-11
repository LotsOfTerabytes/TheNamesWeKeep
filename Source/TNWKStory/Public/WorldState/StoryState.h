// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-01 contract, US-NAR-02 backend).
// IStoryState: the read-only story interface every other department consumes (backlog contracts table).
// Plain C++ so it needs only Core; a UObject wrapper (game-instance subsystem, Blueprint library) can sit
// on top without changing consumers. Nothing here writes: gameplay writes through the mission runtime.

#pragma once

#include "CoreMinimal.h"
#include "Misc/Optional.h"
#include "Delegates/Delegate.h"
#include "WorldState/StoryCoreTypes.h"

struct FStoryVariantDef;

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

	/** Fired in this order after any change: date once if it moved, outcomes once each, beat last. */
	virtual FOnStoryDateChanged& OnDateChanged() = 0;
	virtual FOnStoryOutcomeSet& OnOutcomeSet() = 0;
	virtual FOnStoryBeatChanged& OnBeatChanged() = 0;
};
