// The Names We Keep: unofficial fan concept. Mission scripting toolkit (US-GPL-01).
// Narrow interfaces the mission director uses instead of other departments' in-progress types.
//
// Each is a plain C++ interface owned by TNWKMissions. Other modules never implement them directly
// (that would make them depend on TNWKMissions); instead, once their types land, small adapters in
// TNWKMissions forward to them:
//   ITNWKMissionRuntime      -> narrative-systems' IMissionRuntime on UTNWKMissionRuntimeSubsystem (US-NAR-04)
//   ITNWKMissionStoryReader  -> implemented now by FTNWKStoryStateReader over IStoryState and FStoryContent
//   ITNWKCoverService        -> ui-ux's Cover API (US-UI-04)
//   ITNWKMissionWorldBridge  -> world-streaming's resolver (US-WLD-04), ai-behaviour's encounter spawner
//                               (US-AI-02), the player pawn (US-GPL-07) and the clock (US-WLD)

#pragma once

#include "CoreMinimal.h"
#include "Script/TNWKMissionTypes.h"

class UTNWKEncounterAsset;

/**
 * The mission runtime API writes (contracts table): the only path by which the toolkit changes story state.
 * There is deliberately no call that sets a fact (D-WS-02). Implementations should check
 * FTNWKMissionWriteScope::IsActive() in Development builds.
 */
class TNWKMISSIONS_API ITNWKMissionRuntime
{
public:
	virtual ~ITNWKMissionRuntime() = default;

	virtual FTNWKRuntimeResult StartMission(FName MissionId) = 0;
	virtual FTNWKRuntimeResult ReachStage(FName StageId) = 0;
	virtual FTNWKRuntimeResult Choose(FName Flag, const FTNWKChoiceValue& Value) = 0;
	virtual FTNWKRuntimeResult ChooseApproach(FName ApproachId) = 0;
	virtual FTNWKRuntimeResult CompleteMission() = 0;
	/** Truncates the journal to the latest checkpoint and returns it (world.js failMission). */
	virtual FTNWKRestartResult FailMission(FName Reason) = 0;
	/**
	 * The same truncation for a mission picked up from a save: nothing failed, so there is no reason to check. Whatever
	 * the save holds past its checkpoint is played again, so nobody lands in the middle of a scene.
	 */
	virtual FTNWKRestartResult ReturnToCheckpoint()
	{
		FTNWKRestartResult None;
		None.Result = FTNWKRuntimeResult::Error(TEXT("NoCheckpoint"), TEXT("this runtime cannot pick up a saved mission"));
		return None;
	}
	/** Companion missions only; required missions are refused (world.js abandonMission). */
	virtual FTNWKRuntimeResult AbandonMission() = 0;
	virtual FTNWKConductResult RecordConduct(const FTNWKConductReport& Report) = 0;
};

/** The few IStoryState reads the director needs. Const: nothing here can change story state. */
class TNWKMISSIONS_API ITNWKMissionStoryReader
{
public:
	virtual ~ITNWKMissionStoryReader() = default;

	virtual bool GetMissionRecord(FName MissionId, FTNWKMissionRecordView& OutRecord) const = 0;
	/** IStoryState::GetMission: status, running stage and recorded outcomes. False for an unknown mission. */
	virtual bool GetMissionState(FName MissionId, FTNWKMissionStateView& OutState) const = 0;
	/** world.js whyNotStart: empty when the mission may start. */
	virtual TArray<FString> WhyNotStart(FName MissionId) const = 0;
	/** world.js expiringArcs(beforeMission). */
	virtual TArray<FTNWKExpiringArcView> GetExpiringArcs(FName BeforeMission) const = 0;
	/**
	 * IStoryState::CompileCondition: a world-state condition in its JSON form, checked against the content.
	 * Invalid on any problem, with the reasons. Compile once (at script registration or first use).
	 */
	virtual FTNWKConditionId CompileCondition(const FString& ConditionJson, FString* OutError = nullptr) const = 0;
	/** rules.js evalCond against the current state. An invalid ID is false. */
	virtual bool EvaluateCondition(FTNWKConditionId Condition) const = 0;
};

/**
 * The Cover API calls the director needs (contracts table). BeginCover takes a callback fired once the cover
 * is fully up, because physical changes must not happen in view (D-WS-04). If US-UI-04's API exposes only
 * IsCovered, the adapter polls it and fires the callback.
 */
class TNWKMISSIONS_API ITNWKCoverService
{
public:
	virtual ~ITNWKCoverService() = default;

	/** Returns the cover token passed to EndCoverWhenReady. */
	virtual FName BeginCover(FName Reason, TFunction<void()> OnCovered) = 0;
	virtual bool IsCovered() const = 0;
	virtual void AddPendingWork(FName WorkToken) = 0;
	virtual void CompleteWork(FName WorkToken) = 0;
	virtual void EndCoverWhenReady(FName CoverToken) = 0;
};

/** A physical restore request at a checkpoint. */
struct TNWKMISSIONS_API FTNWKRestoreRequest
{
	FName MissionId;
	FName StageId;
	/** The player's placement: the latest valid restart anchor, or unset to use the snapshot's own position. */
	TOptional<FTransform> PlayerAnchor;
};

/**
 * Physical world services: mission sets, encounters, snapshots, the player's placement and the clock lock.
 * Never touches story state. Each asynchronous call reports completion through OnDone so the director can
 * hold the cover until it is finished.
 */
class TNWKMISSIONS_API ITNWKMissionWorldBridge
{
public:
	virtual ~ITNWKMissionWorldBridge() = default;

	/** Mission-only dressing through the resolver's mission-set lifecycle. */
	virtual void ActivateMissionSet(FName SetId, TFunction<void()> OnDone) = 0;
	virtual void ReleaseMissionSet(FName SetId) = 0;

	/** Hands an encounter to ai-behaviour; the director owns only its lifetime. */
	virtual void SpawnEncounter(const UTNWKEncounterAsset* Encounter, FName MissionId, FName StageId) = 0;
	virtual void ReleaseEncounter(const UTNWKEncounterAsset* Encounter) = 0;

	/** Records the physical state of actors carrying these tags (at most 256) when a checkpoint is reached. */
	virtual void CaptureSnapshot(FName MissionId, FName StageId, const TArray<FName>& ActorTags) = 0;
	/** Restores the snapshot taken at the checkpoint and places the player. Called only behind a cover. */
	virtual void RestoreCheckpoint(const FTNWKRestoreRequest& Request, TFunction<void()> OnDone) = 0;

	/** Mission time is authored: missions may lock the clock (CLAUDE.md, Clock). */
	virtual void LockClock(float Hour) = 0;
	virtual void UnlockClock() = 0;
	virtual float GetClockHour() const = 0;
};

/** Everything the director is bound to. Reader and runtime are required; cover and bridge are optional. */
struct TNWKMISSIONS_API FTNWKMissionServices
{
	TSharedPtr<ITNWKMissionRuntime> Runtime;
	TSharedPtr<const ITNWKMissionStoryReader> Reader;
	TSharedPtr<ITNWKCoverService> Cover;
	TSharedPtr<ITNWKMissionWorldBridge> World;
};
