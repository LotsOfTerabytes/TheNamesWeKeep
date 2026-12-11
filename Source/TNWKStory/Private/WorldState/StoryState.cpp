// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-01 contract).

#include "WorldState/StoryState.h"

FString FStoryBeat::ToString() const
{
	switch (Phase)
	{
	case EStoryBeatPhase::Running:
		return FString::Printf(TEXT("Running(%s)"), *Mission.ToString());
	case EStoryBeatPhase::After:
		return FString::Printf(TEXT("After(%s)"), *Mission.ToString());
	case EStoryBeatPhase::NewGame:
	default:
		return TEXT("NewGame");
	}
}
