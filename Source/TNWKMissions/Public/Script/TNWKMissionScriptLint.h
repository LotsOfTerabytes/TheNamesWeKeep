// The Names We Keep: unofficial fan concept. Mission scripting toolkit (US-GPL-01).
// Coverage and lint for a mission script against its record. Each issue carries a stable rule name and the
// mission and stage IDs, so TNWK.Missions.Coverage and the content lint (US-TLS) can fail a change with them.

#pragma once

#include "CoreMinimal.h"
#include "Script/TNWKMissionTypes.h"

class UTNWKMissionScriptAsset;
class ITNWKMissionStoryReader;

/** Stable rule names. Never rename; retire by leaving unused. */
namespace TNWKMissionLintRules
{
	TNWKMISSIONS_API extern const FName MissionIdMismatch;
	TNWKMISSIONS_API extern const FName UnboundStage;
	TNWKMISSIONS_API extern const FName UnknownStage;
	TNWKMISSIONS_API extern const FName StageOrder;
	TNWKMISSIONS_API extern const FName StageWithoutObjective;
	TNWKMISSIONS_API extern const FName UnboundApproach;
	TNWKMISSIONS_API extern const FName UnknownApproach;
	TNWKMISSIONS_API extern const FName UnboundChoice;
	TNWKMISSIONS_API extern const FName UnknownChoice;
	TNWKMISSIONS_API extern const FName UnboundFailureCondition;
	TNWKMISSIONS_API extern const FName UnknownFailureCondition;
	TNWKMISSIONS_API extern const FName UnboundRestartFrom;
	TNWKMISSIONS_API extern const FName MissingTrigger;
	TNWKMISSIONS_API extern const FName ArchieInCombatEncounter;
	TNWKMISSIONS_API extern const FName EncounterOverCap;
	TNWKMISSIONS_API extern const FName TimerNotAllowed;
	TNWKMISSIONS_API extern const FName TimerInProtectedMission;
	TNWKMISSIONS_API extern const FName TimedFailInRescue;
	TNWKMISSIONS_API extern const FName TimedChoice;
	TNWKMISSIONS_API extern const FName AnchorOutsideCheckpointStage;
	/** Lint warns where a stage holds both anchors and a bound choice; the director refuses at runtime. */
	TNWKMISSIONS_API extern const FName AnchorAfterWrite;
	TNWKMISSIONS_API extern const FName ContinuesIntoInvalid;
	/** A story-condition trigger that is empty or does not compile against the content (IStoryState::CompileCondition). */
	TNWKMISSIONS_API extern const FName ConditionCompileError;
}

enum class ETNWKLintSeverity : uint8
{
	Warning,
	Error
};

struct TNWKMISSIONS_API FTNWKScriptIssue
{
	FName Rule;
	ETNWKLintSeverity Severity = ETNWKLintSeverity::Error;
	FName MissionId;
	FName StageId;
	FString Message;

	FString ToString() const;
};

struct TNWKMISSIONS_API FTNWKMissionScriptLint
{
	/**
	 * Checks coverage (every stage, approach, choice, failure condition and restartFrom bound) and the
	 * accessibility and safety rules (Archie, timers, timed choices, anchors). With a reader, every story
	 * condition is also compiled and its errors reported. Returns true when no error.
	 */
	static bool Run(const UTNWKMissionScriptAsset& Script, const FTNWKMissionRecordView& Record, TArray<FTNWKScriptIssue>& OutIssues,
		const ITNWKMissionStoryReader* Reader = nullptr);

	/** True when the issue list holds this rule. */
	static bool HasRule(const TArray<FTNWKScriptIssue>& Issues, FName Rule);
};
