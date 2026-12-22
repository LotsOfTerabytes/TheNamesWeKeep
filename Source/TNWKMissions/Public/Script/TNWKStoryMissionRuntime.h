// The Names We Keep: unofficial fan concept. Mission scripting toolkit (US-GPL-01) over the story core (US-NAR-02).
// ITNWKMissionRuntime answered by FStoryJournalState: the one adapter through which missions change story state
// (US-NAR-04). Every rule (order, refusals, checkpoints) is FStoryWorld's own; this adds a reason code beside each
// of Node's messages, the failure-condition check, and the writes that do not belong to one mission: arriving in a
// zone, free-roam days, ledgers and the fund.

#pragma once

#include "CoreMinimal.h"
#include "Delegates/Delegate.h"
#include "Script/TNWKMissionServices.h"

class FStoryConductService;
class FStoryJournalState;
struct FStoryCallResult;
struct FStoryFundSpec;
struct FStoryLedgerSpec;
class FStoryWorld;

/** Reason codes on FTNWKRuntimeResult::Code. The message beside them is the reference build's. */
namespace TNWKRuntimeCodes
{
	TNWKMISSIONS_API extern const FName UnknownMission;
	TNWKMISSIONS_API extern const FName AlreadyComplete;
	TNWKMISSIONS_API extern const FName Expired;
	TNWKMISSIONS_API extern const FName MissionRunning;
	TNWKMISSIONS_API extern const FName NeedsPrerequisites;
	TNWKMISSIONS_API extern const FName FreeRoamClosed;
	TNWKMISSIONS_API extern const FName WindowClosed;
	TNWKMISSIONS_API extern const FName WouldPassCeiling;

	TNWKMISSIONS_API extern const FName NoMission;
	TNWKMISSIONS_API extern const FName UnknownStage;
	TNWKMISSIONS_API extern const FName NotAChoice;
	TNWKMISSIONS_API extern const FName WrongMission;
	TNWKMISSIONS_API extern const FName AlreadyChosen;
	TNWKMISSIONS_API extern const FName NotAnOption;
	TNWKMISSIONS_API extern const FName TooMany;
	TNWKMISSIONS_API extern const FName ChoiceMissing;
	TNWKMISSIONS_API extern const FName BadReason;
	TNWKMISSIONS_API extern const FName NoCheckpoint;
	TNWKMISSIONS_API extern const FName CannotAbandon;
	TNWKMISSIONS_API extern const FName UnknownZone;
	TNWKMISSIONS_API extern const FName BadEntry;
	TNWKMISSIONS_API extern const FName BadReport;
}

/** One reason a mission cannot start now, for the map and journals (US-UI-03) to word in their own way. */
struct TNWKMISSIONS_API FTNWKStartRefusal
{
	FName Code;
	/** whyNotStart's line. */
	FString Message;
	/** MissionRunning: the running mission. NeedsPrerequisites: the missing ones. */
	TArray<FName> Missions;
	/** WindowClosed: the window's last day. WouldPassCeiling: the ceiling. A story day (FStoryDay); 0 otherwise. */
	int32 Date = 0;
};

/** The journal went back: a restart (Stage is the checkpoint) or an abandoned companion mission (Stage is None). Re-read state. */
DECLARE_MULTICAST_DELEGATE_TwoParams(FTNWKOnStoryStateReplaced, FName /*Mission*/, FName /*Stage*/);

class TNWKMISSIONS_API FTNWKStoryMissionRuntime final : public ITNWKMissionRuntime
{
public:
	/**
	 * State must outlive this runtime; the game instance owns both. So must Conduct (UTNWKConductSubsystem::GetConduct):
	 * with it, conduct reports are checked in full and acknowledgements played by a mission's start or an arrival are
	 * raised for scenes to show. Without it both still reach the journal.
	 */
	explicit FTNWKStoryMissionRuntime(FStoryJournalState& InState, FStoryConductService* InConduct = nullptr);

	virtual FTNWKRuntimeResult StartMission(FName MissionId) override;
	virtual FTNWKRuntimeResult ReachStage(FName StageId) override;
	virtual FTNWKRuntimeResult Choose(FName Flag, const FTNWKChoiceValue& Value) override;
	virtual FTNWKRuntimeResult ChooseApproach(FName ApproachId) override;
	virtual FTNWKRuntimeResult CompleteMission() override;
	/** Refuses a reason that is not one of the record's failure conditions. protected_harmed always counts (D-WS-05). */
	virtual FTNWKRestartResult FailMission(FName Reason) override;
	virtual FTNWKRestartResult ReturnToCheckpoint() override;
	virtual FTNWKRuntimeResult AbandonMission() override;
	virtual FTNWKConductResult RecordConduct(const FTNWKConductReport& Report) override;

	// ---- writes that belong to no mission script; each opens its own write scope ----

	/** The player has arrived in a zone. For world-streaming's zone volumes. */
	FTNWKRuntimeResult EnterZone(FName ZoneId);
	/** Free-roam days. The date stops at the ceiling; read it back from IStoryState::StoryDate. */
	FTNWKRuntimeResult AdvanceDays(int32 Days);
	FTNWKRuntimeResult AddLedger(const FStoryLedgerSpec& Entry);
	FTNWKRuntimeResult AddFund(const FStoryFundSpec& Entry);

	/** whyNotStart with a code, ids and a date beside each line, in the same order. Empty when the mission may start. */
	TArray<FTNWKStartRefusal> ExplainStart(FName MissionId) const;

	FTNWKOnStoryStateReplaced OnStateReplaced;

private:
	FTNWKRestartResult Truncate(const FString& Why);
	FStoryCallResult Write(TFunctionRef<FStoryCallResult(FStoryWorld&)> Call);
	FName ChoiceCode(FName Flag, const FTNWKChoiceValue& Value) const;

	FStoryJournalState& State;
	FStoryConductService* Conduct = nullptr;
};
