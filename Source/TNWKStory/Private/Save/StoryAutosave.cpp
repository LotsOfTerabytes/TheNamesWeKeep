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

void FStoryAutosaveRotation::Reset(const TArray<FDateTime>& InTimes)
{
	Times = InTimes;
	Good = INDEX_NONE;
	for (int32 I = 0; I < Times.Num(); ++I)
	{
		if (Times[I] > FDateTime::MinValue() && (Good == INDEX_NONE || Times[I] > Times[Good]))
		{
			Good = I;
		}
	}
}

int32 FStoryAutosaveRotation::Next() const
{
	int32 Oldest = INDEX_NONE;
	for (int32 I = 0; I < Times.Num(); ++I)
	{
		if (I != Good && (Oldest == INDEX_NONE || Times[I] < Times[Oldest]))
		{
			Oldest = I;
		}
	}
	return FMath::Max(0, Oldest);
}

void FStoryAutosaveRotation::NoteStarted(int32 Slot, const FDateTime& When)
{
	if (Times.IsValidIndex(Slot))
	{
		Times[Slot] = When;
	}
}

void FStoryAutosaveRotation::NoteFinished(int32 Slot, bool bOk)
{
	if (bOk && Times.IsValidIndex(Slot))
	{
		Good = Slot;
	}
	else if (!bOk)
	{
		NoteDamaged(Slot);
	}
}

void FStoryAutosaveRotation::NoteLoaded(int32 Slot, const FDateTime& When)
{
	if (Times.IsValidIndex(Slot))
	{
		Times[Slot] = FMath::Max(Times[Slot], When);
		Good = Slot;
	}
}

void FStoryAutosaveRotation::NoteDamaged(int32 Slot)
{
	if (Times.IsValidIndex(Slot))
	{
		Times[Slot] = FDateTime::MinValue();
		if (Good == Slot)
		{
			Good = INDEX_NONE;
		}
	}
}
