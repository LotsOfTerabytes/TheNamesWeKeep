// The Names We Keep: unofficial fan concept. Mission scripting toolkit (US-GPL-01).
// Triggers are C++ classes with data parameters (D-CH-04). Blueprint only fires named triggers.
// New triggers are subclasses; designers place them inline in a mission script asset.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "UObject/ObjectKey.h"
#include "Script/TNWKMissionTypes.h"
#include "TNWKMissionTriggers.generated.h"

class ITNWKMissionStoryReader;

/** What polled triggers can read. Nothing here can write story state. */
struct TNWKMISSIONS_API FTNWKTriggerPollContext
{
	const ITNWKMissionStoryReader* Reader = nullptr;
	/** Story conditions compiled once by the director, keyed by their trigger. */
	const TMap<FObjectKey, FTNWKConditionId>* Conditions = nullptr;
	/** Game clock hour [0, 24), or a negative value when no clock is bound. */
	float ClockHour = -1.f;
	/** Seconds since the current stage was entered or restarted. */
	float StageSeconds = 0.f;
};

UCLASS(Abstract, EditInlineNew, DefaultToInstanced, CollapseCategories)
class TNWKMISSIONS_API UTNWKMissionTrigger : public UObject
{
	GENERATED_BODY()

public:
	/** Event triggers: true when this signal satisfies the trigger. */
	virtual bool MatchesSignal(const FTNWKMissionSignal& Signal) const { return false; }

	/** Polled triggers are evaluated a few times a second while their stage runs. */
	virtual bool IsPolled() const { return false; }
	virtual bool EvaluatePoll(const FTNWKTriggerPollContext& Context) const { return false; }

	/** A timer node. Lint keeps timers off the allow list for C2_05, C5_04, C6_01 and C6_05 (INT-13, DLG-11). */
	virtual bool IsTimed() const { return false; }

	/** Short text for lint, coverage and the debug overlay. */
	virtual FString Describe() const { return GetClass()->GetName(); }
};

/** Fired by name from Blueprint level wiring through UTNWKMissionDirector::FireNamedTrigger. */
UCLASS(meta = (DisplayName = "Named trigger"))
class TNWKMISSIONS_API UTNWKTrigger_Named : public UTNWKMissionTrigger
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Trigger")
	FName TriggerName;

	virtual bool MatchesSignal(const FTNWKMissionSignal& Signal) const override;
	virtual FString Describe() const override;
};

UCLASS(meta = (DisplayName = "Volume"))
class TNWKMISSIONS_API UTNWKTrigger_Volume : public UTNWKMissionTrigger
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Trigger")
	FName VolumeId;

	/** The role that must enter or leave; "player" by default. None matches anyone. */
	UPROPERTY(EditAnywhere, Category = "Trigger")
	FName Who = TEXT("player");

	UPROPERTY(EditAnywhere, Category = "Trigger")
	bool bOnExit = false;

	virtual bool MatchesSignal(const FTNWKMissionSignal& Signal) const override;
	virtual FString Describe() const override;
};

/** An interactable reaching a state, from character-animation's interactable data (US-ANI-02). */
UCLASS(meta = (DisplayName = "Interactable state"))
class TNWKMISSIONS_API UTNWKTrigger_InteractableState : public UTNWKMissionTrigger
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Trigger")
	FName InteractableId;

	UPROPERTY(EditAnywhere, Category = "Trigger")
	FName State;

	virtual bool MatchesSignal(const FTNWKMissionSignal& Signal) const override;
	virtual FString Describe() const override;
};

/** A conversation director event (line played, conversation ended, choice taken). */
UCLASS(meta = (DisplayName = "Conversation event"))
class TNWKMISSIONS_API UTNWKTrigger_ConversationEvent : public UTNWKMissionTrigger
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Trigger")
	FName ConversationId;

	UPROPERTY(EditAnywhere, Category = "Trigger")
	FName EventName;

	virtual bool MatchesSignal(const FTNWKMissionSignal& Signal) const override;
	virtual FString Describe() const override;
};

/** A Scene API event (scene ended, handoff complete, playable verb done). */
UCLASS(meta = (DisplayName = "Scene event"))
class TNWKMISSIONS_API UTNWKTrigger_SceneEvent : public UTNWKMissionTrigger
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Trigger")
	FName SceneId;

	UPROPERTY(EditAnywhere, Category = "Trigger")
	FName EventName;

	virtual bool MatchesSignal(const FTNWKMissionSignal& Signal) const override;
	virtual FString Describe() const override;
};

/** A role reaching an actor state: surrendered, restrained, incapacitated, seated, lost. */
UCLASS(meta = (DisplayName = "Actor state"))
class TNWKMISSIONS_API UTNWKTrigger_ActorState : public UTNWKMissionTrigger
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Trigger")
	FName RoleId;

	UPROPERTY(EditAnywhere, Category = "Trigger")
	ETNWKActorState State = ETNWKActorState::Surrendered;

	virtual bool MatchesSignal(const FTNWKMissionSignal& Signal) const override;
	virtual FString Describe() const override;
};

/**
 * An IStoryState condition. The director compiles it once through IStoryState::CompileCondition and evaluates
 * the handle on each poll; lint reports compile errors. Reads only.
 */
UCLASS(meta = (DisplayName = "Story condition"))
class TNWKMISSIONS_API UTNWKTrigger_StoryCondition : public UTNWKMissionTrigger
{
	GENERATED_BODY()

public:
	/** A world-state condition in its JSON form, as in objects.json or missions.json, e.g. {"fact":"nell.found_roster"}. */
	UPROPERTY(EditAnywhere, Category = "Trigger", meta = (MultiLine = "true"))
	FString ConditionJson;

	virtual bool IsPolled() const override { return true; }
	virtual bool EvaluatePoll(const FTNWKTriggerPollContext& Context) const override;
	virtual FString Describe() const override;
};

/** A clock window [FromHour, ToHour), wrapping midnight when ToHour < FromHour. */
UCLASS(meta = (DisplayName = "Clock window"))
class TNWKMISSIONS_API UTNWKTrigger_ClockWindow : public UTNWKMissionTrigger
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Trigger", meta = (ClampMin = "0", ClampMax = "24"))
	float FromHour = 20.f;

	UPROPERTY(EditAnywhere, Category = "Trigger", meta = (ClampMin = "0", ClampMax = "24"))
	float ToHour = 4.f;

	virtual bool IsPolled() const override { return true; }
	virtual bool EvaluatePoll(const FTNWKTriggerPollContext& Context) const override;
	virtual FString Describe() const override;
};

/**
 * Seconds since the stage began. A timer node: allowed only where the script sets bTimersAllowed, never in
 * C2_05, C5_04, C6_01 or C6_05, and never as a fail rule in a rescue stage (lint and director both refuse).
 */
UCLASS(meta = (DisplayName = "Timer"))
class TNWKMISSIONS_API UTNWKTrigger_Timer : public UTNWKMissionTrigger
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Trigger", meta = (ClampMin = "0"))
	float Seconds = 30.f;

	virtual bool IsPolled() const override { return true; }
	virtual bool EvaluatePoll(const FTNWKTriggerPollContext& Context) const override;
	virtual bool IsTimed() const override { return true; }
	virtual FString Describe() const override;
};
