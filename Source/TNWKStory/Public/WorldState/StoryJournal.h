// The Names We Keep: unofficial fan concept. World-state core (US-NAR-02).
// The append-only story journal (D-WS-01): the 13 event types and versions of world.js:EVENT_VERSIONS.
// There is deliberately no event that sets a fact (D-WS-02). A journal read from a save may hold types
// this build does not know; they are kept as Unknown and skipped with a warning by the projection.

#pragma once

#include "CoreMinimal.h"
#include "WorldState/StoryCoreTypes.h"
#include "WorldState/StoryContent.h"

enum class EStoryEventType : uint8
{
	GameStarted,
	MissionStarted,
	StageReached,
	ChoiceMade,
	FlagFrozen,
	LedgerEntry,
	FundEntry,
	MissionCompleted,
	ConductRecorded,
	Acknowledged,
	DateSet,
	ZoneEntered,
	ArcExpired,
	Unknown
};

/** ConductRecorded's data: one act against one victim, with mission context that assess() never reads. */
struct TNWKSTORY_API FStoryConductRecord
{
	FName Id;          // "cd<n>"
	FName Act;
	FName VictimId;    // None when the victim is anonymous
	FName VictimClass; // after classification
	FName Zone;
	TArray<FName> Witnesses;
	FName Identified;  // none | description | named
	FName Mission;     // None when recorded in free roam (null in JSON)
};

/**
 * One journal event. Only the fields its type uses are meaningful:
 *  GameStarted: ContentVersion, NewDate (startDate)      DateSet: NewDate, Cause
 *  MissionStarted / MissionCompleted: Mission            StageReached: Mission, Stage, bCheckpoint
 *  ChoiceMade: Flag, Value                               FlagFrozen: Flag, Value, By
 *  LedgerEntry: Ledger, Source                           FundEntry: Fund, Source
 *  ConductRecorded: Conduct                              Acknowledged: Reaction, Items
 *  ZoneEntered: Zone                                     ArcExpired: Arc
 */
struct TNWKSTORY_API FStoryEvent
{
	int32 Seq = 0;
	EStoryEventType Type = EStoryEventType::Unknown;
	FString UnknownTypeName; // the type as written, for Unknown events
	int32 Version = 1;
	int32 Date = FStoryDay::None;

	FString ContentVersion;
	int32 NewDate = FStoryDay::None;
	FName Cause;
	FName Mission;
	FName Stage;
	bool bCheckpoint = false;
	FName Flag;
	FStoryCoreValue Value;
	FName By;
	FStoryLedgerSpec Ledger;
	FStoryFundSpec Fund;
	FName Source;
	FStoryConductRecord Conduct;
	FName Reaction;
	TArray<FName> Items;
	FName Zone;
	FName Arc;

	/** "GameStarted" ... ; UnknownTypeName for Unknown. */
	FString TypeName() const;

	static const TCHAR* TypeToName(EStoryEventType Type);
	static EStoryEventType NameToType(const FString& Name);

	/** world.js:EVENT_VERSIONS; 0 for Unknown. */
	static int32 CurrentVersion(EStoryEventType Type);
};
