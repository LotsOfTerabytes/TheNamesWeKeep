// The Names We Keep: unofficial fan concept. Mission scripting toolkit (US-GPL-01).
// One script asset per mission record, data first: stages in the record's order with objectives, triggers,
// encounters, checkpoint snapshot tags, restart anchors, mission sets, approach and choice bindings, and
// fail rules. New missions need no code.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Script/TNWKMissionTypes.h"
#include "TNWKMissionScriptAsset.generated.h"

class UTNWKMissionTrigger;
class UTNWKEncounterAsset;

USTRUCT(BlueprintType)
struct TNWKMISSIONS_API FTNWKObjectiveScript
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	FName ObjectiveId;

	/** Journal text key for US-UI-03. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	FName TextKey;

	/** Optional objectives never hold up the stage. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	bool bOptional = false;

	/** Only counts once this approach is chosen. None: every approach. Branches are objectives filtered this way. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	FName RequiredApproach;

	UPROPERTY(EditAnywhere, Instanced, BlueprintReadOnly, Category = "Objective")
	TObjectPtr<UTNWKMissionTrigger> CompleteWhen;
};

/** A physical-only respawn point inside a checkpoint stage, valid until the next runtime write. */
USTRUCT(BlueprintType)
struct TNWKMISSIONS_API FTNWKRestartAnchorScript
{
	GENERATED_BODY()

	/** The anchor actor placed in the level registers itself under this ID. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restart")
	FName AnchorId;
};

USTRUCT(BlueprintType)
struct TNWKMISSIONS_API FTNWKStageScript
{
	GENERATED_BODY()

	/** The record's stage ID, exactly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stage")
	FName StageId;

	/** Journal text key for the stage's objective line. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stage")
	FName TextKey;

	/**
	 * Optional: the stage is written as reached only when this fires (for example arriving at the coach road).
	 * Unset: the stage is reached as soon as the previous one completes.
	 */
	UPROPERTY(EditAnywhere, Instanced, BlueprintReadOnly, Category = "Stage")
	TObjectPtr<UTNWKMissionTrigger> EnterWhen;

	/** The stage completes when every required objective for the chosen approach is complete. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stage")
	TArray<FTNWKObjectiveScript> Objectives;

	/** A rescue stage: no failure by timing, ever (INT-13). The whole of C5_04 is treated as one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stage")
	bool bRescue = false;

	/** Encounters spawned on entering the stage; they live until the mission ends or restarts before them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stage")
	TArray<TObjectPtr<UTNWKEncounterAsset>> Encounters;

	/** Mission sets activated on entering the stage, released when the mission ends. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stage")
	TArray<FName> MissionSets;

	/** Actors carrying these tags are snapshotted when this checkpoint stage is reached (at most 256). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stage")
	TArray<FName> SnapshotTags;

	/** Restart anchors allowed in this stage. Lint: checkpoint stages only. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stage")
	TArray<FTNWKRestartAnchorScript> RestartAnchors;
};

/** Binds a record approach to the trigger that chooses it, calling chooseApproach. */
USTRUCT(BlueprintType)
struct TNWKMISSIONS_API FTNWKApproachBinding
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Approach")
	FName ApproachId;

	UPROPERTY(EditAnywhere, Instanced, BlueprintReadOnly, Category = "Approach")
	TObjectPtr<UTNWKMissionTrigger> When;
};

USTRUCT(BlueprintType)
struct TNWKMISSIONS_API FTNWKChoiceOptionBinding
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Choice")
	FTNWKChoiceValue Value;

	/** A physical act or a conversation choice event; never a coloured menu. */
	UPROPERTY(EditAnywhere, Instanced, BlueprintReadOnly, Category = "Choice")
	TObjectPtr<UTNWKMissionTrigger> When;
};

/** Binds a record choice. Multi choices (c5_02.cargo) are committed by their allocation surface in code. */
USTRUCT(BlueprintType)
struct TNWKMISSIONS_API FTNWKChoiceBinding
{
	GENERATED_BODY()

	/** The record's choice ID, such as c1_01.wage_packets. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Choice")
	FName Flag;

	/** The stage in which the choice may be made. None: any stage. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Choice")
	FName StageId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Choice")
	TArray<FTNWKChoiceOptionBinding> Options;

	/** Committed through UTNWKMissionDirector::CommitChoice by an allocation surface (US-GPL-03). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Choice")
	bool bCommittedByCode = false;
};

/** Maps a record failure condition to a detector. protected_harmed is bound by conduct automatically. */
USTRUCT(BlueprintType)
struct TNWKMISSIONS_API FTNWKFailRule
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Failure")
	FName Condition;

	UPROPERTY(EditAnywhere, Instanced, BlueprintReadOnly, Category = "Failure")
	TObjectPtr<UTNWKMissionTrigger> Detector;

	/** Stages in which the rule is live. Empty: every stage. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Failure")
	TArray<FName> ActiveInStages;
};

UCLASS(BlueprintType)
class TNWKMISSIONS_API UTNWKMissionScriptAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** The bible's mission ID, exactly: P01, C1_01 ... E04, A_ROSA_1 ... */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	FName MissionId;

	/** One per record stage, in record order. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	TArray<FTNWKStageScript> Stages;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	TArray<FTNWKApproachBinding> Approaches;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	TArray<FTNWKChoiceBinding> Choices;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	TArray<FTNWKFailRule> FailRules;

	/** Mission sets for the whole mission, activated at start and released at the end. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	TArray<FName> MissionSets;

	/** Snapshot tags captured at missionStart, the runtime's first checkpoint. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	TArray<FName> StartSnapshotTags;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	bool bStartBehindCover = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	bool bEndBehindCover = false;

	/** The timer allow list. Lint fails if set for C2_05, C5_04, C6_01 or C6_05; the director ignores it there. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	bool bTimersAllowed = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	bool bLockClock = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission", meta = (EditCondition = "bLockClock", ClampMin = "0", ClampMax = "24"))
	float LockedHour = 12.f;

	/**
	 * For a continuous record: the mission that follows with no free roam between (C5_04 into C5_05).
	 * The director starts it behind a cover the moment this one completes.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mission")
	FName ContinuesInto;

	int32 FindStageIndex(FName StageId) const;
	const FTNWKStageScript* FindStage(FName StageId) const;

	/** Visits every trigger in the script with the stage it belongs to (None for mission-wide bindings). */
	void ForEachTrigger(TFunctionRef<void(const UTNWKMissionTrigger& Trigger, FName StageId)> Visit) const;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	static const FPrimaryAssetType PrimaryAssetType;
};
