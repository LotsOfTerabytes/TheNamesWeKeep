// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-03).

#include "Save/StoryAutosave.h"

void FStoryAutosaveGate::AddBlocker(ISaveBlocker* Blocker)
{
	if (Blocker)
	{
		Blockers.AddUnique(Blocker);
	}
}

void FStoryAutosaveGate::RemoveBlocker(ISaveBlocker* Blocker)
{
	Blockers.Remove(Blocker);
}

const ISaveBlocker* FStoryAutosaveGate::FindActiveBlocker() const
{
	for (const ISaveBlocker* Blocker : Blockers)
	{
		if (Blocker->IsSaveBlocked())
		{
			return Blocker;
		}
	}
	return nullptr;
}

void FStoryAutosaveGate::Request(EStoryAutosaveReason Reason)
{
	bWaiting = true;
	bWaitingIgnoresThrottle |= IgnoresThrottle(Reason);
}

void FStoryAutosaveGate::Cancel()
{
	bWaiting = false;
	bWaitingIgnoresThrottle = false;
}

bool FStoryAutosaveGate::TryTake(double Now)
{
	if (!bWaiting || (!bWaitingIgnoresThrottle && IsThrottled(Now)) || FindActiveBlocker())
	{
		return false;
	}
	Cancel();
	return true;
}
