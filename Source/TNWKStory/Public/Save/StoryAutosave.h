// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-03).
// FStoryAutosaveGate: decides when a requested autosave may happen. A request waits while any ISaveBlocker objects
// (combat, a carry, a fall) and while the last autosave is too recent, then fires once. Requests made while one is
// waiting join it: only the latest state matters. Plain logic with the time passed in; UTNWKSaveSubsystem drives it.

#pragma once

#include "CoreMinimal.h"
#include "Containers/Array.h"

/** Why an autosave was asked for. */
enum class EStoryAutosaveReason : uint8
{
	MissionStart,
	Checkpoint,
	Sleep,
	/** A quiet moment in free roam. */
	SafePoint,
	/** The next two are never held back by the time since the last autosave. */
	MissionComplete,
	ChapterCard
};

/** Something that makes this a bad moment to save. Register with UTNWKSaveSubsystem; unregister before destruction. */
class TNWKSTORY_API ISaveBlocker
{
public:
	virtual ~ISaveBlocker() = default;

	/** For logs, for example "combat". */
	virtual FString GetSaveBlockerName() const = 0;
	/** Polled four times a second while a save waits, never otherwise. */
	virtual bool IsSaveBlocked() const = 0;
};

class TNWKSTORY_API FStoryAutosaveGate
{
public:
	/** Real seconds between autosaves, except at mission completion and chapter cards. */
	explicit FStoryAutosaveGate(double InThrottleSeconds = 60.0) : ThrottleSeconds(InThrottleSeconds) {}

	void AddBlocker(ISaveBlocker* Blocker);
	void RemoveBlocker(ISaveBlocker* Blocker);
	/** The first blocker that objects now, or null. */
	const ISaveBlocker* FindActiveBlocker() const;

	void Request(EStoryAutosaveReason Reason);
	bool IsWaiting() const { return bWaiting; }
	/** Drops a waiting request (a load or a new game replaced what it was for). */
	void Cancel();

	/** True once when the waiting request may be served. The caller then saves and calls NoteSaved. */
	bool TryTake(double Now);
	void NoteSaved(double Now) { LastSaved = Now; }
	bool IsThrottled(double Now) const { return Now - LastSaved < ThrottleSeconds; }

	static bool IgnoresThrottle(EStoryAutosaveReason Reason)
	{
		return Reason == EStoryAutosaveReason::MissionComplete || Reason == EStoryAutosaveReason::ChapterCard;
	}

private:
	TArray<ISaveBlocker*> Blockers;
	double ThrottleSeconds = 60.0;
	double LastSaved = -1.0e9;
	bool bWaiting = false;
	bool bWaitingIgnoresThrottle = false;
};
