// The Names We Keep: unofficial fan concept. Mission scripting toolkit (US-GPL-01).

#include "Script/TNWKMissionTriggers.h"
#include "Script/TNWKMissionServices.h"
#include "UObject/Class.h"

bool UTNWKTrigger_Named::MatchesSignal(const FTNWKMissionSignal& Signal) const
{
	return Signal.Kind == ETNWKSignalKind::Named && Signal.Id == TriggerName;
}

FString UTNWKTrigger_Named::Describe() const
{
	return FString::Printf(TEXT("named '%s'"), *TriggerName.ToString());
}

bool UTNWKTrigger_Volume::MatchesSignal(const FTNWKMissionSignal& Signal) const
{
	const ETNWKSignalKind Wanted = bOnExit ? ETNWKSignalKind::VolumeExited : ETNWKSignalKind::VolumeEntered;
	return Signal.Kind == Wanted && Signal.Id == VolumeId && (Who.IsNone() || Signal.Instigator == Who);
}

FString UTNWKTrigger_Volume::Describe() const
{
	return FString::Printf(TEXT("%s %s volume '%s'"), *Who.ToString(), bOnExit ? TEXT("leaves") : TEXT("enters"), *VolumeId.ToString());
}

bool UTNWKTrigger_InteractableState::MatchesSignal(const FTNWKMissionSignal& Signal) const
{
	return Signal.Kind == ETNWKSignalKind::InteractableState && Signal.Id == InteractableId && Signal.State == State;
}

FString UTNWKTrigger_InteractableState::Describe() const
{
	return FString::Printf(TEXT("interactable '%s' is '%s'"), *InteractableId.ToString(), *State.ToString());
}

bool UTNWKTrigger_ConversationEvent::MatchesSignal(const FTNWKMissionSignal& Signal) const
{
	return Signal.Kind == ETNWKSignalKind::ConversationEvent && Signal.Id == ConversationId && Signal.State == EventName;
}

FString UTNWKTrigger_ConversationEvent::Describe() const
{
	return FString::Printf(TEXT("conversation '%s' event '%s'"), *ConversationId.ToString(), *EventName.ToString());
}

bool UTNWKTrigger_SceneEvent::MatchesSignal(const FTNWKMissionSignal& Signal) const
{
	return Signal.Kind == ETNWKSignalKind::SceneEvent && Signal.Id == SceneId && Signal.State == EventName;
}

FString UTNWKTrigger_SceneEvent::Describe() const
{
	return FString::Printf(TEXT("scene '%s' event '%s'"), *SceneId.ToString(), *EventName.ToString());
}

bool UTNWKTrigger_ActorState::MatchesSignal(const FTNWKMissionSignal& Signal) const
{
	return Signal.Kind == ETNWKSignalKind::ActorState && Signal.Id == RoleId && Signal.ActorState == State;
}

FString UTNWKTrigger_ActorState::Describe() const
{
	return FString::Printf(TEXT("role '%s' state %s"), *RoleId.ToString(), *UEnum::GetValueAsString(State));
}

bool UTNWKTrigger_StoryCondition::EvaluatePoll(const FTNWKTriggerPollContext& Context) const
{
	if (Context.Reader == nullptr || Context.Conditions == nullptr)
	{
		return false;
	}
	const FTNWKConditionId* Compiled = Context.Conditions->Find(FObjectKey(this));
	return Compiled != nullptr && Compiled->IsValid() && Context.Reader->EvaluateCondition(*Compiled);
}

FString UTNWKTrigger_StoryCondition::Describe() const
{
	return FString::Printf(TEXT("story condition %s"), *ConditionJson);
}

bool UTNWKTrigger_ClockWindow::EvaluatePoll(const FTNWKTriggerPollContext& Context) const
{
	const float Hour = Context.ClockHour;
	if (Hour < 0.f)
	{
		return false;
	}
	if (FromHour <= ToHour)
	{
		return Hour >= FromHour && Hour < ToHour;
	}
	return Hour >= FromHour || Hour < ToHour;
}

FString UTNWKTrigger_ClockWindow::Describe() const
{
	return FString::Printf(TEXT("clock in [%.2f, %.2f)"), FromHour, ToHour);
}

bool UTNWKTrigger_Timer::EvaluatePoll(const FTNWKTriggerPollContext& Context) const
{
	return Context.StageSeconds >= Seconds;
}

FString UTNWKTrigger_Timer::Describe() const
{
	return FString::Printf(TEXT("timer %.1f s"), Seconds);
}
