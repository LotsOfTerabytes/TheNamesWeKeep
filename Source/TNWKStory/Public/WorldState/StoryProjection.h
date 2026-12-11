// The Names We Keep: unofficial fan concept. World-state core (US-NAR-02).
// FStoryProjection: story state built by replaying the journal, a port of project.js.
// Tolerant by design: an event this build does not understand is skipped with a warning, never fatal.
// The projection is a left fold, so an append applies one event; full replay happens only on load and restart.

#pragma once

#include "CoreMinimal.h"
#include "Misc/Optional.h"
#include "WorldState/StoryCoreTypes.h"
#include "WorldState/StoryJournal.h"

class FStoryContent;

/** A ledger entry as projected: the event's data plus the chapter of its date (project.js). */
struct TNWKSTORY_API FStoryLedgerRow
{
	FStoryLedgerSpec Entry;
	FName Source;
	FName Chapter;
	int32 Seq = 0;
};

struct TNWKSTORY_API FStoryFundRow
{
	FStoryFundSpec Entry;
	FName Source;
	int32 Seq = 0;
};

/** conduct.js:assess. Severity is 0 when the act is unknown or the victim protected (null in Node, which compares as 0). */
struct TNWKSTORY_API FStoryConductAssessment
{
	bool bProtected = false;
	int32 Severity = 0;
	bool bWarrant = false;
	int32 Harm = 0;
	/** Trust change per tracked person, in the order Node's object would hold them. */
	TArray<TPair<FName, int32>> Trust;
	bool bNeedsAck = false;
	bool bUnknown = false;

	int32 TrustFor(FName Person) const;
};

struct TNWKSTORY_API FStoryConductItem
{
	FStoryConductRecord Record;
	int32 Seq = 0;
	int32 Date = FStoryDay::None;
	FStoryConductAssessment Assess;
};

struct TNWKSTORY_API FStoryCheckpoint
{
	FName Mission;
	FName Stage;
	int32 JournalLength = 0;
};

/** An active harm (rules.js:harmsActive). */
struct TNWKSTORY_API FStoryActiveHarm
{
	FName Id;
	int32 Value = 0;
	FString Claimant;
	bool bFromConduct = false;
};

/**
 * Projected story state. Read it through FStoryRules or FStoryWorld; the public fields are the
 * fold's result and are written only by FStoryProjector. Derived answers (facts, harms, scores) are
 * cached on first use and dropped on every applied event, as rules.js:cached does per state.
 */
class TNWKSTORY_API FStoryProjection
{
public:
	int32 Date = FStoryDay::None;
	FName Zone;
	FName Active;
	FName Stage;
	TOptional<FStoryCheckpoint> Checkpoint;
	EStoryFreeRoam FreeRoam = EStoryFreeRoam::Mercy;
	/** Only missions the journal has touched; FStoryRules::MissionStatus derives the rest. */
	TMap<FName, EStoryMissionStatus> Missions;
	TMap<FName, FStoryCoreValue> Flags;
	TArray<FStoryLedgerRow> Ledger;
	TArray<FStoryFundRow> Fund;
	TArray<FStoryConductItem> Conduct;
	/** Conduct id to the reaction that acknowledged it. */
	TMap<FName, FName> Acks;
	/** Zone to the seq of the player's latest arrival there. */
	TMap<FName, int32> ZoneSeq;
	TSet<FName> ArcsExpired;
	int32 LastSeq = 0;
	TArray<FString> Warnings;

	/** s.missions.get(id): the touched status, or unset. */
	const EStoryMissionStatus* TouchedStatus(FName Mission) const { return Missions.Find(Mission); }
	bool IsComplete(FName Mission) const
	{
		const EStoryMissionStatus* S = Missions.Find(Mission);
		return S && *S == EStoryMissionStatus::Complete;
	}

	void InvalidateCaches() const;

private:
	friend struct FStoryRules;

	mutable bool bFactsCached = false;
	mutable TArray<bool> FactOn; // by content fact index
	mutable bool bHarmsCached = false;
	mutable TArray<FStoryActiveHarm> HarmsCache;
	mutable bool bPaidCached = false;
	mutable TMap<FName, int32> PaidCache;
	mutable TMap<TPair<FName, FName>, int32> ScoreCache;
};

/** project.js. */
struct TNWKSTORY_API FStoryProjector
{
	/** project.js:emptyState. */
	static void Reset(const FStoryContent& Content, FStoryProjection& State);

	/** Applies one event (one step of the fold). */
	static void Apply(const FStoryContent& Content, FStoryProjection& State, const FStoryEvent& Event);

	/** Replays events with seq <= UpTo (all when UpTo is MAX_int32). */
	static void Project(const FStoryContent& Content, const TArray<FStoryEvent>& Events, FStoryProjection& Out, int32 UpTo = MAX_int32);
};
