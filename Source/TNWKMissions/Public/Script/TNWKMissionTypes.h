// The Names We Keep: unofficial fan concept. Mission scripting toolkit (US-GPL-01).
// Plain types shared by the mission director, script assets, the narrow service interfaces and tests.
// Nothing here holds story state: records and results are views handed over by the mission runtime.

#pragma once

#include "CoreMinimal.h"
#include "TNWKMissionTypes.generated.h"

TNWKMISSIONS_API DECLARE_LOG_CATEGORY_EXTERN(LogTNWKMissions, Log, All);

/** Well-known names used by the toolkit. Mission, stage, approach and failure IDs are always the record's. */
namespace TNWKMissionNames
{
	/** The pseudo stage the runtime writes as a checkpoint on every start (world.js startMission). */
	TNWKMISSIONS_API extern const FName MissionStart;

	/** Failure conditions from mission.schema.json; new conditions are data plus one detector. */
	TNWKMISSIONS_API extern const FName ProtectedHarmed;
	TNWKMISSIONS_API extern const FName AmosIncapacitated;
	TNWKMISSIONS_API extern const FName NellIncapacitated;
	TNWKMISSIONS_API extern const FName WitnessLost;
	TNWKMISSIONS_API extern const FName CoachEscapes;

	/** The character excluded from combat spaces (D-CH-15). */
	TNWKMISSIONS_API extern const FName Archie;

	/** Missions where no timer node may run at all (INT-13, DLG-11). */
	TNWKMISSIONS_API bool IsNoTimerMission(FName MissionId);

	/** Missions where no choice may be timed: C2_05, C6_01 and C6_05. */
	TNWKMISSIONS_API bool IsUntimedChoiceMission(FName MissionId);

	/** The approach flag for a mission, as world.js chooseApproach builds it: "<mission lower>.approach". */
	TNWKMISSIONS_API FString ApproachFlag(FName MissionId);
}

/** One stage of a mission record, in record order. */
struct TNWKMISSIONS_API FTNWKMissionStageRecord
{
	FName Id;
	FString Objective;
	bool bCheckpoint = false;
};

/** One irreversible choice of a mission record. Options are kept as their JSON text ("returned", "true"). */
struct TNWKMISSIONS_API FTNWKMissionChoiceRecord
{
	FName Flag;
	TArray<FString> Options;
	bool bMulti = false;
	FName MaxFromFlag;
	FName Presentation;
};

/**
 * Read-only view of one record in world-state/data/missions.json, supplied by the mission runtime.
 * The director never edits it and never derives story state from it; it uses it to bind and order the script.
 */
struct TNWKMISSIONS_API FTNWKMissionRecordView
{
	FName Id;
	FString Title;
	FName Chapter;
	bool bRequired = true;
	TArray<FName> Prerequisites;
	TArray<FTNWKMissionStageRecord> Stages;
	TArray<FName> Approaches;
	TArray<FTNWKMissionChoiceRecord> Choices;
	TArray<FName> FailureConditions;
	FName RestartFrom;
	bool bContinuous = false;
	bool bWarnBefore = false;
	FName FreeRoamAfter;

	int32 FindStageIndex(FName StageId) const;
	bool IsCheckpointStage(FName StageId) const;
	bool HasFailureCondition(FName Condition) const;
	bool HasApproach(FName ApproachId) const;
	const FTNWKMissionChoiceRecord* FindChoice(FName Flag) const;
};

/**
 * A compiled IStoryState condition (FStoryConditionHandle's index), valid for the life of the bound story state.
 * Compiled once, evaluated every poll.
 */
struct TNWKMISSIONS_API FTNWKConditionId
{
	int32 Index = INDEX_NONE;

	bool IsValid() const { return Index != INDEX_NONE; }
	bool operator==(const FTNWKConditionId& Other) const { return Index == Other.Index; }
};

/** rules.js missionStatus, as IStoryState::GetMission reports it. */
enum class ETNWKMissionStatus : uint8
{
	Locked,
	Available,
	Active,
	Complete,
	Expired
};

/** A companion arc that expires when a warnBefore mission starts (arcs.json). */
USTRUCT(BlueprintType)
struct TNWKMISSIONS_API FTNWKExpiringArcView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Mission")
	FName ArcId;

	/** The arc's title from arcs.json; US-UI-04's warning names each arc by it. */
	UPROPERTY(BlueprintReadOnly, Category = "Mission")
	FString Title;
};

/** Result of a mission runtime write: success, or an error code with the reference build's message. */
struct TNWKMISSIONS_API FTNWKRuntimeResult
{
	bool bOk = false;
	FName Code;
	FString Message;

	static FTNWKRuntimeResult Ok() { FTNWKRuntimeResult R; R.bOk = true; return R; }
	static FTNWKRuntimeResult Error(FName InCode, const FString& InMessage)
	{
		FTNWKRuntimeResult R;
		R.Code = InCode;
		R.Message = InMessage;
		return R;
	}
};

/** Result of failMission: the checkpoint the journal was truncated to. */
struct TNWKMISSIONS_API FTNWKRestartResult
{
	FTNWKRuntimeResult Result;
	FName Mission;
	FName RestartStage;
};

UENUM(BlueprintType)
enum class ETNWKChoiceValueType : uint8
{
	String,
	Bool,
	List
};

/** A value for an irreversible choice: a string option, a boolean option, or a list for multi choices. */
USTRUCT(BlueprintType)
struct TNWKMISSIONS_API FTNWKChoiceValue
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Choice")
	ETNWKChoiceValueType Type = ETNWKChoiceValueType::String;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Choice", meta = (EditCondition = "Type == ETNWKChoiceValueType::String", EditConditionHides))
	FString String;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Choice", meta = (EditCondition = "Type == ETNWKChoiceValueType::Bool", EditConditionHides))
	bool bBool = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Choice", meta = (EditCondition = "Type == ETNWKChoiceValueType::List", EditConditionHides))
	TArray<FString> List;

	static FTNWKChoiceValue MakeString(const FString& In);
	static FTNWKChoiceValue MakeBool(bool bIn);
	static FTNWKChoiceValue MakeList(const TArray<FString>& In);

	/** The option text as missions.json writes it: "returned", "true", or "tools,provisions". */
	FString ToRecordString() const;

	bool operator==(const FTNWKChoiceValue& Other) const;
	bool operator!=(const FTNWKChoiceValue& Other) const { return !(*this == Other); }
};

/** One mission as the story state reports it: status, running stage and recorded outcomes. */
struct TNWKMISSIONS_API FTNWKMissionStateView
{
	FName Mission;
	ETNWKMissionStatus Status = ETNWKMissionStatus::Locked;
	/** While running: the stage last reached ("missionStart" right after it starts). None otherwise. */
	FName Stage;
	/** Choices, approach, freeze points and promises this mission recorded, in content order. */
	TArray<TPair<FName, FTNWKChoiceValue>> Outcomes;

	bool IsRunning() const { return Status == ETNWKMissionStatus::Active; }
	bool IsComplete() const { return Status == ETNWKMissionStatus::Complete; }
	const FTNWKChoiceValue* FindOutcome(FName Flag) const;
};

/** Input to recordConduct (conduct.json). The director passes it through; it never assesses conduct itself. */
USTRUCT(BlueprintType)
struct TNWKMISSIONS_API FTNWKConductReport
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Conduct")
	FName Act;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Conduct")
	FName VictimId;

	/** hostile, security, lawman, civilian, worker, surrendered; or the protected player, principal, resident. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Conduct")
	FName VictimClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Conduct")
	FName Zone;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Conduct")
	TArray<FName> Witnesses;

	/** none, description or named. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Conduct")
	FName Identified;
};

/** Result of recordConduct. bFail marks an attack on a protected person: nothing was recorded, restart instead. */
struct TNWKMISSIONS_API FTNWKConductResult
{
	FTNWKRuntimeResult Result;
	bool bFail = false;
	/** conduct.json restart rule: "checkpoint" in a mission, "lastSafe" in free roam. */
	FName Restart;
	FString ConductId;
	int32 Severity = 0;
};

UENUM(BlueprintType)
enum class ETNWKSignalKind : uint8
{
	/** A named trigger fired from Blueprint level wiring. */
	Named,
	VolumeEntered,
	VolumeExited,
	InteractableState,
	ConversationEvent,
	SceneEvent,
	ActorState
};

UENUM(BlueprintType)
enum class ETNWKActorState : uint8
{
	None,
	Surrendered,
	Restrained,
	Incapacitated,
	Seated,
	/** An escorted or essential person is out of reach (fled, taken, left behind). */
	Lost,
	/** Only ever the end of an authored death (D-CH-13); essential roles raise their failure condition instead. */
	Dead
};

/**
 * One gameplay event offered to the director. Triggers match against signals; game systems (volumes,
 * interactables, the conversation director, the scene API, AI) send them through NotifySignal.
 */
USTRUCT(BlueprintType)
struct TNWKMISSIONS_API FTNWKMissionSignal
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Signal")
	ETNWKSignalKind Kind = ETNWKSignalKind::Named;

	/** Trigger name, volume, interactable, conversation, scene or role ID, by kind. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Signal")
	FName Id;

	/** Interactable state, conversation event or scene event name. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Signal")
	FName State;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Signal")
	ETNWKActorState ActorState = ETNWKActorState::None;

	/** Who caused it: for volumes, the role that entered ("player", "clerk"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Signal")
	FName Instigator;

	static FTNWKMissionSignal Named(FName InName);
	static FTNWKMissionSignal Volume(FName VolumeId, FName Who, bool bExited = false);
	static FTNWKMissionSignal Interactable(FName InteractableId, FName InState);
	static FTNWKMissionSignal Conversation(FName ConversationId, FName EventName);
	static FTNWKMissionSignal Scene(FName SceneId, FName EventName);
	static FTNWKMissionSignal Actor(FName RoleId, ETNWKActorState InState);
};

UENUM(BlueprintType)
enum class ETNWKMissionEventType : uint8
{
	StartRefused,
	/** A warnBefore mission waits for US-UI-04's warning; Arcs lists what expires. */
	StartNeedsConfirmation,
	StartDeclined,
	MissionStarted,
	StageReached,
	ObjectiveShown,
	ObjectiveCompleted,
	ApproachChosen,
	ChoiceMade,
	Restarting,
	Restarted,
	MissionCompleted,
	MissionAbandoned,
	ContinuousSequenceEntered,
	ContinuousSequenceEnded,
	/** A loaded save's running mission is about to go on from the checkpoint in StageId. Its StageReached follows. */
	Resumed
};

/** Event raised for the interface (journal and objective line, US-UI-03), cinematics and AI. */
USTRUCT(BlueprintType)
struct TNWKMISSIONS_API FTNWKMissionEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Mission")
	ETNWKMissionEventType Type = ETNWKMissionEventType::MissionStarted;

	UPROPERTY(BlueprintReadOnly, Category = "Mission")
	FName MissionId;

	UPROPERTY(BlueprintReadOnly, Category = "Mission")
	FName StageId;

	UPROPERTY(BlueprintReadOnly, Category = "Mission")
	FName ObjectiveId;

	/** Journal text key for US-UI-03; never the text itself. */
	UPROPERTY(BlueprintReadOnly, Category = "Mission")
	FName TextKey;

	/** Failure condition for Restarting and Restarted; approach or choice flag for those events. */
	UPROPERTY(BlueprintReadOnly, Category = "Mission")
	FName Detail;

	UPROPERTY(BlueprintReadOnly, Category = "Mission")
	TArray<FTNWKExpiringArcView> Arcs;

	UPROPERTY(BlueprintReadOnly, Category = "Mission")
	TArray<FString> Reasons;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FTNWKOnMissionEvent, const FTNWKMissionEvent&);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTNWKOnMissionEventDynamic, const FTNWKMissionEvent&, Event);

/**
 * Write guard (D-WS-02). The director opens one scope around every mission runtime call. Runtime
 * implementations and test fakes check IsActive() in Development builds and report any write made outside it.
 */
class TNWKMISSIONS_API FTNWKMissionWriteScope
{
public:
	explicit FTNWKMissionWriteScope(const TCHAR* InCall);
	~FTNWKMissionWriteScope();

	FTNWKMissionWriteScope(const FTNWKMissionWriteScope&) = delete;
	FTNWKMissionWriteScope& operator=(const FTNWKMissionWriteScope&) = delete;

	static bool IsActive();
	static const TCHAR* CurrentCall();

private:
	const TCHAR* PreviousCall;
};
