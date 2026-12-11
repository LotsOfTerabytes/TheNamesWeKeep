// The Names We Keep: unofficial fan concept. World-state core (US-NAR-02).
// FStoryWorld: the port of world.js:World. The only way story state changes is a call here, and every
// call appends journal events. There is deliberately no method that sets a fact (D-WS-02).
//
// Errors: where Node throws a WorldError, these calls return a result with bOk false and Node's message,
// and append nothing (every check runs before the first append, as in Node).
//
// Threading: not thread-safe. Use from the game thread; US-NAR-01's backend publishes immutable views.

#pragma once

#include "CoreMinimal.h"
#include "WorldState/StoryCoreTypes.h"
#include "WorldState/StoryCondition.h"
#include "WorldState/StoryContent.h"
#include "WorldState/StoryJournal.h"
#include "WorldState/StoryProjection.h"

/** What a write call reports. Only the fields the call fills are meaningful. */
struct TNWKSTORY_API FStoryCallResult
{
	bool bOk = true;
	FString Error;

	/** StartMission: the start date. AdvanceDays: the date afterwards. */
	int32 Date = FStoryDay::None;

	/** StartMission and EnterZone: the acknowledgement reactions played, in order. */
	TArray<FName> Reactions;

	/** FailMission: mission and checkpoint stage to restart at, and the reason given. AbandonMission: the mission. */
	FName Mission;
	FName RestartStage;
	FString Reason;

	/** RecordConduct: the item id and its assessment; or, against a protected person, bConductFail and the restart rule. */
	FName ConductId;
	FStoryConductAssessment Assess;
	bool bConductFail = false;
	FName Restart;

	static FStoryCallResult Fail(const FString& Message)
	{
		FStoryCallResult R;
		R.bOk = false;
		R.Error = Message;
		return R;
	}
};

/** recordConduct's input: the same call from a mission or from free roam (D-WS-05). */
struct TNWKSTORY_API FStoryConductInput
{
	FName Act;
	FName VictimId;    // optional: a known person
	FName VictimClass; // optional when VictimId names a protected person
	FName Zone;
	TArray<FName> Witnesses;
	FName Identified;  // None means "none"
};

class TNWKSTORY_API FStoryWorld
{
public:
	/** A world over an existing journal (a loaded save). Events are taken as they are; nothing is validated. */
	FStoryWorld(TSharedRef<const FStoryContent> InContent, TArray<FStoryEvent> InJournal = TArray<FStoryEvent>());

	/** world.js:World.newGame: a journal holding only GameStarted. */
	static FStoryWorld NewGame(TSharedRef<const FStoryContent> InContent);

	// ---- reading ----

	const FStoryContent& Content() const { return *ContentRef; }
	TSharedRef<const FStoryContent> ContentShared() const { return ContentRef; }
	const TArray<FStoryEvent>& Journal() const { return Events; }

	/** Bumped by every append and every truncation, so a reader can tell when to re-read. */
	uint64 Revision() const { return RevisionCounter; }

	/** The current projection (world.js:state). */
	const FStoryProjection& State() const { return Current; }

	/** world.js:stateAt: the projection of events with seq <= Seq. */
	void StateAt(int32 Seq, FStoryProjection& Out) const;

	int32 Date() const { return Current.Date; }
	FName Chapter() const;
	FName Season() const;
	FName Protagonist() const;

	/** Every fact that holds, in content order (world.js:facts). */
	TArray<TPair<FName, FStoryCoreValue>> Facts() const;
	bool HasFact(FName FactId) const;
	FStoryCoreValue Fact(FName FactId) const;
	bool Knows(FName Knower, FName FactId) const;

	/** A flag (outcome or choice); unset when the journal never recorded it. */
	FStoryCoreValue Flag(FName FlagId) const;

	EStoryMissionStatus Status(FName MissionId) const;
	EStoryCoreBand Band(FName Track, FName Person = NAME_None) const;
	int32 Score(FName Track, FName Person = NAME_None) const;
	int32 Value(EStoryValueName ValueName) const;
	/** By name ("fund.balance" ...); false for an unknown name. */
	bool Value(FName Name, int32& Out) const;
	bool Check(const FTNWKConditionTree& Condition) const;

	/** Conduct ids still owed an acknowledgement, worst first (world.js:pendingAcks). */
	TArray<FName> PendingAcks() const;

	/** Which variant of a world object shows now; nullptr for an unknown object. `nextEntry` objects show the state as of the player's last arrival in their zone (D-WS-04). */
	const FStoryVariantDef* Resolve(FName ObjectId) const;

	// ---- calendar and availability ----

	int32 Ceiling(FName Exclude = NAME_None) const;
	TArray<FString> WhyNotStart(FName MissionId) const;
	TArray<FName> Available() const;
	TArray<const FStoryArcDef*> ExpiringArcs(FName BeforeMission) const;

	/** Free-roam time. The date stops at the ceiling. */
	FStoryCallResult AdvanceDays(int32 Days);

	// ---- missions (US-NAR-04 wraps these as the engine's write API) ----

	FStoryCallResult StartMission(FName MissionId);
	FStoryCallResult ReachStage(FName Stage);
	FStoryCallResult Choose(FName FlagId, const FStoryCoreValue& Choice);
	FStoryCallResult ChooseApproach(FName Approach);
	FStoryCallResult CompleteMission();
	/** Restart from the latest checkpoint: everything after it never happened. */
	FStoryCallResult FailMission(const FString& Reason);
	/** Leave a running companion mission: everything since it started never happened. */
	FStoryCallResult AbandonMission();

	// ---- ledgers reported by gameplay ----

	FStoryCallResult AddLedger(const FStoryLedgerSpec& Entry, FName Source = NAME_None);
	FStoryCallResult AddFund(const FStoryFundSpec& Entry, FName Source = NAME_None);

	// ---- conduct and arrival ----

	FStoryCallResult RecordConduct(const FStoryConductInput& Input);
	FStoryCallResult EnterZone(FName Zone);

private:
	struct FZoneView
	{
		int32 Seq = 0;
		TSharedPtr<FStoryProjection> View;
	};

	void Append(FStoryEvent&& Event, int32 EventDate = FStoryDay::None);
	void TruncateTo(int32 Length);
	TArray<FName> Trigger(FName Name);
	void SetFlag(EStoryEventType Type, FName FlagId, const FStoryCoreValue& NewValue, FName By);
	void ApplyEffects(const FStoryMissionDef& Mission, EStoryEffectTrigger On);
	void Emit(FName Source, const FStoryEffect& Effect);
	void Freeze(FName MissionId, bool bOnComplete);

	TSharedRef<const FStoryContent> ContentRef;
	TArray<FStoryEvent> Events;
	FStoryProjection Current;
	uint64 RevisionCounter = 0;
	mutable TMap<FName, FZoneView> ZoneViews;
};
