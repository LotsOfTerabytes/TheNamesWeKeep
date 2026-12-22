// The Names We Keep: unofficial fan concept. Mission scripting toolkit (US-GPL-01).
// The mission director: binds a script asset to its runtime record and owns the active mission.
//
// It holds no story state. It reads through ITNWKMissionStoryReader and writes only through
// ITNWKMissionRuntime, inside an FTNWKMissionWriteScope, so facts stay computed (D-WS-02). Restarts,
// starts and chained continuous missions happen behind the Cover API, so nothing changes in view (D-WS-04).
// Essential people raise their failure condition and restart, never visible invulnerability (D-CH-14).
// No failure by timing in rescues, and no timers at all in C2_05, C5_04, C6_01 or C6_05 (INT-13, DLG-11).

#pragma once

#include "CoreMinimal.h"
#include "Tickable.h"
#include "UObject/ObjectKey.h"
#include "TNWKGameInstanceSubsystem.h"
#include "Script/TNWKMissionTypes.h"
#include "Script/TNWKMissionServices.h"
#include "TNWKMissionDirector.generated.h"

class UTNWKMissionScriptAsset;
class UTNWKMissionTrigger;
struct FTNWKTriggerPollContext;
struct FTNWKObjectiveScript;

UENUM(BlueprintType)
enum class ETNWKStartRequestResult : uint8
{
	/** Started, or starting behind a cover that is still rising. */
	Started,
	/** A warnBefore mission: waiting for ConfirmPendingStart or DeclinePendingStart from US-UI-04's warning. */
	NeedsConfirmation,
	Refused
};

UENUM(BlueprintType)
enum class ETNWKFailureSource : uint8
{
	Detector,
	/** A timer node. Refused in rescues and in the no-timer missions. */
	Timer,
	EssentialRole,
	Conduct,
	Script
};

UCLASS()
class TNWKMISSIONS_API UTNWKMissionDirector : public UTNWKGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	virtual void Deinitialize() override;

	// ---- binding ----

	/** Binds the runtime, reader, cover and world adapters. Runtime and reader are required. */
	void BindServices(const FTNWKMissionServices& InServices);
	bool HasServices() const;

	/** Registers a mission's script. US-TLS-01's import can also load them through the asset manager. */
	void RegisterScript(UTNWKMissionScriptAsset* Script);
	UTNWKMissionScriptAsset* FindScript(FName MissionId) const;

	// ---- starting ----

	/**
	 * Asks to start a mission. Nothing is written when it is refused or needs confirmation. For a warnBefore
	 * record (C5_04) the director raises StartNeedsConfirmation with the expiring arcs and waits.
	 */
	UFUNCTION(BlueprintCallable, Category = "Mission")
	ETNWKStartRequestResult RequestStart(FName MissionId);

	/** The player confirmed the continuous-sequence warning. Starts the pending mission behind a cover. */
	UFUNCTION(BlueprintCallable, Category = "Mission")
	bool ConfirmPendingStart();

	/** The player declined. Free roam, the journal and the clock are left unchanged. */
	UFUNCTION(BlueprintCallable, Category = "Mission")
	void DeclinePendingStart();

	UFUNCTION(BlueprintPure, Category = "Mission")
	FName GetPendingStart() const { return PendingStart; }

	/**
	 * Picks up the mission a loaded save says is running, behind a cover: the journal goes back to its latest
	 * checkpoint, Resumed is raised, then the stage is entered as it is after a restart. False, and nothing changed, if
	 * the story state isn't inside MissionId, it has no script, or another mission or transition is running.
	 */
	bool ResumeMission(FName MissionId);

	/** Lets go of whatever is running without a word to the story: a save is being loaded, or a new game begun. */
	void Forget();

	// ---- signals ----

	/** The single entry for triggers: volumes, interactables, conversations, scenes and actor states. */
	UFUNCTION(BlueprintCallable, Category = "Mission")
	void NotifySignal(const FTNWKMissionSignal& Signal);

	/** Blueprint glue: fires a named trigger. */
	UFUNCTION(BlueprintCallable, Category = "Mission")
	void FireNamedTrigger(FName TriggerName);

	/** Advances stage time and evaluates polled triggers. Called from Tick; tests call it directly. */
	void AdvanceMissionTime(float DeltaSeconds, bool bForcePoll = false);

	// ---- writes, each routed through the mission runtime ----

	/** An allocation surface or a conversation choice commits a record choice. */
	UFUNCTION(BlueprintCallable, Category = "Mission")
	bool CommitChoice(FName Flag, const FTNWKChoiceValue& Value);

	UFUNCTION(BlueprintCallable, Category = "Mission")
	bool ChooseApproach(FName ApproachId);

	/** Passes conduct to the runtime; an attack on a protected person restarts the mission (D-WS-05). */
	FTNWKConductResult ReportConduct(const FTNWKConductReport& Report);

	/** Leaves a running companion mission behind a cover. Required missions are refused. */
	UFUNCTION(BlueprintCallable, Category = "Mission")
	bool AbandonActiveMission();

	// ---- failure and restart ----

	/**
	 * Raises one of the record's failure conditions. Behind a cover: failMission, the physical snapshot at the
	 * returned checkpoint, the player at the latest valid anchor, encounters respawned. Returns false when
	 * refused (not a condition of this record, a timed failure in a rescue, or a restart already running).
	 */
	bool RaiseFailure(FName Condition, ETNWKFailureSource Source = ETNWKFailureSource::Detector);

	/**
	 * A level anchor offers a physical-only respawn point. Accepted only in a checkpoint stage that declares
	 * it, and only before any runtime write since that checkpoint (anchors expire at the next write).
	 */
	bool RegisterRestartAnchor(FName AnchorId, const FTransform& Transform);

	// ---- queries ----

	UFUNCTION(BlueprintPure, Category = "Mission")
	FName GetActiveMission() const;

	UFUNCTION(BlueprintPure, Category = "Mission")
	FName GetCurrentStage() const;

	UFUNCTION(BlueprintPure, Category = "Mission")
	FName GetChosenApproach() const { return ChosenApproach; }

	UFUNCTION(BlueprintPure, Category = "Mission")
	bool IsRestarting() const { return bRestarting; }

	UFUNCTION(BlueprintPure, Category = "Mission")
	bool IsInContinuousSequence() const { return bInContinuousSequence; }

	bool IsAwaitingStageEntry() const { return bAwaitingStageEntry; }
	bool IsObjectiveComplete(FName ObjectiveId) const { return CompletedObjectives.Contains(ObjectiveId); }

	/** Every call made to the runtime, successful or not. The write guard test counts these. */
	int32 GetRuntimeCallCount() const { return RuntimeCallCount; }

	/** Native event for the interface, cinematics and AI. */
	FTNWKOnMissionEvent OnMissionEvent;

	UPROPERTY(BlueprintAssignable, Category = "Mission")
	FTNWKOnMissionEventDynamic OnMissionEventBP;

	// ---- FTickableGameObject ----
	virtual void Tick(float DeltaTime) override;
	virtual ETickableTickType GetTickableTickType() const override;
	virtual bool IsTickable() const override;
	virtual bool IsTickableWhenPaused() const override { return false; }
	virtual TStatId GetStatId() const override;
	virtual UWorld* GetTickableGameObjectWorld() const override;

private:
	struct FAnchorRecord
	{
		FName AnchorId;
		FName StageId;
		FTransform Transform;
		int32 Serial = 0;
	};

	struct FSpawnedEncounter
	{
		int32 StageIndex = INDEX_NONE;
		int32 EncounterIndex = INDEX_NONE;
	};

	struct FActiveSet
	{
		FName SetId;
		/** INDEX_NONE for mission-wide sets. */
		int32 StageIndex = INDEX_NONE;
	};

	// Flow
	ETNWKStartRequestResult Refuse(FName MissionId, const TArray<FString>& Reasons);
	ETNWKStartRequestResult BeginStart(FName MissionId);
	bool DoStart(FName MissionId);
	void BeginStage(int32 StageIndex);
	void EnterStage(int32 StageIndex);
	void TryCompleteStage();
	void FinishMission();
	void DoComplete();
	void DoRestart(FName Condition);
	void DoResume(FName MissionId);
	/** The part a restart and a resume share: bookkeeping, the physical restore, the event, and the stage again. */
	void EnterCheckpoint(FName RestartStage, FName Detail, ETNWKMissionEventType Announce);
	void DoAbandon();

	// Triggers
	void Evaluate(const FTNWKMissionSignal* Signal, const FTNWKTriggerPollContext* Poll);
	bool Fires(const UTNWKMissionTrigger* Trigger, const FTNWKMissionSignal* Signal, const FTNWKTriggerPollContext* Poll) const;
	bool TimersLive() const;
	bool IsFailRuleLive(int32 RuleIndex) const;
	bool HandleEssentialLoss(const FTNWKMissionSignal& Signal);

	// Physical lifecycle
	void SpawnStageContent(int32 StageIndex);
	void ActivateSet(FName SetId, int32 StageIndex);
	/** Releases sets from stages after StageIndex and encounters after it (or every encounter). */
	void ReleaseContentAfter(int32 StageIndex, bool bAllEncounters);
	void TearDownPhysical();
	void ClearActive();
	void RunCovered(FName Reason, TFunction<void()> Work);
	FName MakeWorkToken(const TCHAR* Kind);

	// Reads
	/** Compiles each story-condition trigger of a script once against the bound story state. */
	void CompileConditions(const UTNWKMissionScriptAsset& Script);
	void RereadChoices();
	bool IsObjectiveApplicable(const FTNWKObjectiveScript& Objective) const;
	bool IsCurrentStageRescue() const;
	void BroadcastStage(int32 StageIndex);
	void Broadcast(const FTNWKMissionEvent& Event);
	FTNWKMissionEvent MakeEvent(ETNWKMissionEventType Type) const;

	// Writes: the only places the runtime is called.
	FTNWKRuntimeResult WriteStart(FName MissionId);
	FTNWKRuntimeResult WriteReachStage(FName StageId);
	FTNWKRuntimeResult WriteChoose(FName Flag, const FTNWKChoiceValue& Value);
	FTNWKRuntimeResult WriteChooseApproach(FName ApproachId);
	FTNWKRuntimeResult WriteComplete();
	FTNWKRestartResult WriteFail(FName Reason);
	FTNWKRestartResult WriteReturnToCheckpoint();
	FTNWKRuntimeResult WriteAbandon();
	FTNWKConductResult WriteConduct(const FTNWKConductReport& Report);

	FTNWKMissionServices Services;

	/** Compiled story conditions by trigger; cleared when the story state is rebound. */
	TMap<FObjectKey, FTNWKConditionId> CompiledConditions;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UTNWKMissionScriptAsset>> Scripts;

	UPROPERTY(Transient)
	TObjectPtr<UTNWKMissionScriptAsset> ActiveScript;

	FTNWKMissionRecordView ActiveRecord;
	int32 CurrentStageIndex = INDEX_NONE;
	int32 PendingStageIndex = INDEX_NONE;
	bool bAwaitingStageEntry = false;
	TSet<FName> CompletedObjectives;
	FName ChosenApproach;
	TSet<FName> MadeChoices;
	bool bHasPolledTriggers = false;

	/** Successful runtime writes in this mission; restored to the checkpoint's value on restart. */
	int32 WriteSerial = 0;
	int32 RuntimeCallCount = 0;
	TMap<FName, int32> CheckpointSerials;
	TArray<FAnchorRecord> Anchors;
	TArray<FSpawnedEncounter> SpawnedEncounters;
	TArray<FActiveSet> ActiveSets;
	bool bClockLocked = false;

	bool bRestarting = false;
	bool bCompleting = false;
	FName PendingStart;
	TArray<FTNWKExpiringArcView> PendingArcs;
	bool bInContinuousSequence = false;
	FName ContinuousNext;

	float StageSeconds = 0.f;
	float PollAccumulator = 0.f;
	int32 WorkCounter = 0;
};
