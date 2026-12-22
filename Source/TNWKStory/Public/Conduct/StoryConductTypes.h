// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-05, conduct, D-WS-05).
// Plain types for acts of violence or crime: what gameplay reports, and what dialogue, residents and lawmen may
// read back. The rules are world-state/data/conduct.json, applied by FStoryRules::Assess for a mission and for
// free roam alike.
//
// There is no score here and nothing to draw. The views deliberately carry no severity, trust or total: a reader
// can ask what happened, who saw it and whether someone has answered it, never "how bad" the player is (D-CH-10).

#pragma once

#include "CoreMinimal.h"
#include "WorldState/StoryCoreTypes.h"
#include "WorldState/StoryProjection.h"
#include "WorldState/StoryWorld.h"

/** The identification levels conduct.json's rules read. */
namespace StoryConductNames
{
	TNWKSTORY_API extern const FName IdentifiedNone;
	TNWKSTORY_API extern const FName IdentifiedDescription;
	TNWKSTORY_API extern const FName IdentifiedNamed;

	/** conduct.json restart rules. */
	TNWKSTORY_API extern const FName RestartCheckpoint;
	TNWKSTORY_API extern const FName RestartLastSafe;
}

/** One person near an act. US-AI-02's perception fills this in when the act happens, never afterwards. */
struct TNWKSTORY_API FStoryConductObserver
{
	/** A person id from world.json ("nell"), or a role id for someone without a name there ("coach_guard"). */
	FName Id;
	/** True if the sight or sound of it reached them. Someone who was near but noticed nothing is not a witness. */
	bool bReached = false;
	/** How well this person could say who did it: none, description or named. */
	FName Identified;
};

/** One act against one victim, as gameplay saw it. One report per act per victim. */
struct TNWKSTORY_API FStoryConductReport
{
	FName Act;
	/** A known person, or None. */
	FName VictimId;
	/** hostile, security, lawman, civilian, worker or surrendered. Optional when VictimId names a protected person. */
	FName VictimClass;
	FName Zone;
	TArray<FStoryConductObserver> Observers;

	/**
	 * The reference build's input: only observers the act reached become witnesses, and the act is identified as
	 * well as the best of them could manage. With no witness it is not identified at all.
	 */
	FStoryConductInput ToInput() const;
};

enum class EStoryConductOutcome : uint8
{
	/** In the journal. */
	Recorded,
	/** The victim is protected: nothing is recorded; follow Restart. */
	ProtectedHarmed,
	/** The report was malformed; nothing is recorded. */
	Refused
};

enum class EStoryConductRefusal : uint8
{
	None,
	UnknownAct,
	UnknownVictimClass,
	UnknownZone,
	UnknownIdentification,
	BadWitness
};

struct TNWKSTORY_API FStoryConductResult
{
	EStoryConductOutcome Outcome = EStoryConductOutcome::Refused;
	EStoryConductRefusal Refusal = EStoryConductRefusal::None;
	FString Message;
	FName ConductId;
	/** ProtectedHarmed: "checkpoint" in a mission (US-GPL-01 restarts it), "lastSafe" in free roam. */
	FName Restart;
	/** The rulebook's answer, for the mission runtime and tests. Never shown to the player. */
	FStoryConductAssessment Assess;

	bool WasRecorded() const { return Outcome == EStoryConductOutcome::Recorded; }
	static const TCHAR* RefusalName(EStoryConductRefusal Refusal);
};

/** A recorded act, for dialogue conditions, residents and lawmen. */
struct TNWKSTORY_API FStoryConductView
{
	FName Id;
	FName Act;
	FName VictimId;
	FName VictimClass;
	FName Zone;
	/** The mission it happened in; None in free roam. Context only: the rules never read it. */
	FName Mission;
	TArray<FName> Witnesses;
	FName Identified;
	/** Story day (FStoryDay). */
	int32 Date = FStoryDay::None;
	/** The county has a description of it. */
	bool bWarrant = false;
	/** Someone has to answer it. */
	bool bNeedsAnswer = false;
	/** Someone has, in a scene of its own mission or in an authored acknowledgement. */
	bool bAnswered = false;
	/** The reaction that answered it; None when its own mission's scenes did, or nobody has yet. */
	FName AnsweredBy;
};

/** What a person knows about one act. */
enum class EStoryConductAwareness : uint8
{
	Unaware,
	/** Word reached them: serious enough to travel, and someone could say who did it. */
	Heard,
	/** They were there. */
	Saw
};

/** An authored acknowledgement that a trigger would play now. */
struct TNWKSTORY_API FStoryExpectedAcknowledgement
{
	FName ReactionId;
	/** "zone:mercy" or "missionStart". */
	FName Trigger;
	/** The person who speaks or acts; None for a group (residents, whichever companion is riding along). */
	FName Speaker;
	TArray<FName> Items;
};

/** One act nobody has answered yet, and who would answer it at each trigger as things stand. */
struct TNWKSTORY_API FStoryOwedAcknowledgement
{
	FName ConductId;
	/** At most one per trigger. */
	TArray<FStoryExpectedAcknowledgement> Expected;
};

/** An acknowledgement the core has just played into the journal: a scene has to show it now. */
struct TNWKSTORY_API FStoryAcknowledgementDue
{
	FName ReactionId;
	FName Trigger;
	FName Speaker;
	/** The zone of the arrival; None at a mission start. */
	FName Zone;
	TArray<FName> Items;
	/** The writers' direction from reactions.json, for logs and scene lookup. Not a line to show or speak. */
	FString Scene;
	/** Journal position (seq), stable across save and load; matches FStoryAcknowledgement::Ordinal. */
	int32 Ordinal = 0;
	int32 Date = FStoryDay::None;
};

/** An attack on a protected person. */
struct TNWKSTORY_API FStoryProtectedHarm
{
	FName VictimId;
	FName VictimClass;
	/** "checkpoint": the mission director is already restarting. "lastSafe": free roam returns to the last-safe save. */
	FName Restart;
};
