// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-03).
// UTNWKSaveSubsystem: save slots as .tnwksave files (UTF-8 JSON, save format 1) in the project's saved-games
// folder, each with a .bak. Slots: manual_01 .. manual_12, auto_1 .. auto_3 (rotating), quick and lastsafe.
// Automated runs have a folder of their own and are refused this one (FStorySaveFolder).
// Writes go to <slot>.tmp, the old file becomes <slot>.bak, then the .tmp is renamed into place (FStorySaveFile).
//
// Autosaves: call RequestAutosave when something worth keeping has happened. It waits until no ISaveBlocker objects
// and the last autosave is a minute old, copies the state on the game thread, and hashes and writes on a worker.
// SaveToSlot is the same save done at once, for the menu. A load waits for writes in flight. The subsystem ticks
// four times a second while a request or a write is outstanding, and not at all otherwise.
//
// Continue: LoadNewest takes the newest save that loads, whatever its slot, and says which newer ones would not.

#pragma once

#include "CoreMinimal.h"
#include "Containers/Queue.h"
#include "Containers/Ticker.h"
#include "Misc/DateTime.h"
#include "Save/StoryAutosave.h"
#include "Save/StorySaveService.h"
#include "Save/StoryWorldSources.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tasks/Pipe.h"
#include "TNWKSaveSubsystem.generated.h"

/** A save made on the worker has finished. Game thread. */
DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnStorySaveFinished, const FString& /*Slot*/, bool /*bOk*/, const FString& /*Error*/);

/** A save the player can be offered when another will not load. */
struct TNWKSTORY_API FStorySaveCandidate
{
	FString Slot;
	bool bBackup = false;
	/** UTC. */
	FDateTime Modified = FDateTime::MinValue();
};

/** What LoadNewest found on the way to a save that loads. */
struct TNWKSTORY_API FStorySaveRecovery
{
	struct FRefused
	{
		FStorySaveCandidate Save;
		EStorySaveError Error = EStorySaveError::None;
		/** Node's plain wording. */
		FString Message;
	};

	/** The save that loaded. */
	FStorySaveCandidate Loaded;
	/** Newer saves that would not load, newest first. The player should be told if there are any. */
	TArray<FRefused> Refused;
};

UCLASS()
class TNWKSTORY_API UTNWKSaveSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static constexpr int32 ManualSlots = 12;
	static constexpr int32 AutosaveSlots = 3;
	/** Real seconds between autosaves unless forced (chapter cards, mission completion). */
	static constexpr double AutosaveThrottleSeconds = 60.0;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	static UTNWKSaveSubsystem* Get(const UObject* WorldContext);

	/** Physical-state hook (US-HOR-01 horses, US-WLD-06 clock, weather and surface, props). */
	void RegisterContributor(ISaveContributor* Contributor) { Service.RegisterContributor(Contributor); }
	void UnregisterContributor(ISaveContributor* Contributor) { Service.UnregisterContributor(Contributor); }

	/** Where the clock, weather and surface owners plug in (US-WLD-06, the Atmosphere Director's adapter). */
	FStoryWorldSources& GetWorldSources() { return WorldSources; }

	/** Combat, carries and anything else that makes a moment unsafe to save. */
	void RegisterSaveBlocker(ISaveBlocker* Blocker) { Gate.AddBlocker(Blocker); }
	void UnregisterSaveBlocker(ISaveBlocker* Blocker) { Gate.RemoveBlocker(Blocker); }

	static FString ManualSlot(int32 Index);   // 1-based: manual_01
	static FString AutosaveSlot(int32 Index); // 1-based: auto_1
	static FString QuickSlot() { return TEXT("quick"); }
	static FString LastSafeSlot() { return TEXT("lastsafe"); }
	static bool IsValidSlot(const FString& Slot);

	/** <saved>/SaveGames/<slot>.tnwksave, or .bak. In an automated run, the same names in FStorySaveFolder's own folder. */
	static FString GetSlotPath(const FString& Slot, bool bBackup = false);
	/** The save or its backup is on disk. */
	bool DoesSlotExist(const FString& Slot) const;

	/** Saves at once, on the calling (game) thread, blockers or not: the player asked. */
	bool SaveToSlot(const FString& Slot, FString& OutError);

	/** Copies the state now and writes it on a worker; OnSaveFinished reports. False if it could not start. */
	bool SaveToSlotAsync(const FString& Slot, FString& OutError);

	/**
	 * Asks for a rotating autosave at the next safe moment. False while a mission runs and those saves are off. At a
	 * mission's boundaries (a start, a checkpoint, completion, a chapter card) that moment is now if nothing objects, so
	 * the save holds the boundary itself; otherwise, and always for sleep and quiet moments, it is served from the ticker.
	 */
	bool RequestAutosave(EStoryAutosaveReason Reason);
	bool IsAutosaveWaiting() const { return Gate.IsWaiting(); }
	/** What an autosave asked for no longer exists: the level is ending. */
	void CancelAutosave() { Gate.Cancel(); }
	/** For tests: real seconds between autosaves. */
	void SetAutosaveThrottleForTests(double Seconds) { Gate.SetThrottle(Seconds); }

	/** Milliseconds of game thread the last background save took, and the most any has taken in this session. */
	double GetLastSaveMs() const { return LastSaveMs; }
	double GetWorstSaveMs() const { return WorstSaveMs; }
	/** Rotating autosaves begun in this session. */
	int32 GetAutosavesStarted() const { return AutosavesStarted; }

	/** Waits for every write in flight. Loads and shutdown do this themselves. */
	void FlushWrites();

	FOnStorySaveFinished OnSaveFinished;

	/**
	 * Off unless the level in play can pick up a running mission from a save (UTNWKMissionDirector::ResumeMission): a
	 * save made inside one would otherwise load its journal and leave nobody to play it. The level turns it on and off.
	 */
	bool bAutosaveDuringMissions = false;

	/** Forgets the last game's physical state and play time. Call with the journal's new game. */
	void BeginNewGame();

	/** Loads a slot (or its backup). On failure nothing changes; Message is Node's plain wording. */
	FStorySaveLoadResult LoadFromSlot(const FString& Slot, bool bFromBackup = false);

	/** Is there anything LoadNewest could try? */
	bool HasAnySave() const { return GetNewest().Num() > 0; }

	/** Every autosave and its backup, newest first, and the last-safe save after them all. */
	TArray<FStorySaveCandidate> GetNewest() const;

	/** Loads the newest save that loads. On failure nothing changes, and the result is the newest one's. */
	FStorySaveLoadResult LoadNewest(FStorySaveRecovery& OutRecovery);

	/** What to offer when Slot will not load: its backup, then the other autosaves, newest first. */
	TArray<FStorySaveCandidate> GetFallbacks(const FString& Slot) const;

	/** Rotating autosave. Skipped (true, nothing written) inside the throttle unless forced. */
	bool Autosave(bool bForce, FString& OutError);

	/** Refreshes the last-safe save US-NAR-05 restarts free roam from. */
	bool SaveLastSafe(FString& OutError) { return SaveToSlot(LastSafeSlot(), OutError); }

	/**
	 * The same on the worker, at a quiet moment in free roam. False, and nothing written, inside a mission or while
	 * a blocker objects: the last-safe save has to be somewhere worth returning to.
	 */
	bool RefreshLastSafe(FString& OutError);

	/** Loads the last-safe save, or the newest save that loads if it is missing or damaged. Call under cover. */
	FStorySaveLoadResult LoadLastSafe();

	/** Migrations and upcasters shipped with this build (empty while format 1 is current). */
	FStorySaveLoadOptions LoadOptions;

	FStorySaveService& GetService() { return Service; }

private:
	struct FFinishedWrite
	{
		FString Slot;
		FString Error;
		bool bOk = false;
		double WorkerMs = 0.0;
	};
	using FFinishedQueue = TQueue<FFinishedWrite, EQueueMode::Mpsc>;

	int32 PlaySecondsNow() const;
	const FStoryJournalState* FindState(FString& OutError) const;
	bool IsMissionRunning() const;
	bool TakeSnapshot(const FString& Slot, FStorySaveSnapshot& Out, FString& OutError);
	/** The rotation's index for an autosave slot, or INDEX_NONE. */
	static int32 AutosaveIndex(const FString& Slot);
	void ServeAutosave();
	void EnsureTicking();
	bool TickSaves(float DeltaSeconds);
	void ReportFinishedWrites();

	FStorySaveService Service;
	FStoryWorldSources WorldSources;
	FStoryAutosaveGate Gate{ AutosaveThrottleSeconds };
	FTSTicker::FDelegateHandle Ticker;
	/** Writes in the order they were asked for, one at a time. */
	UE::Tasks::FPipe WritePipe{ TEXT("TNWKSaveWrites") };
	TSharedRef<FFinishedQueue> Finished = MakeShared<FFinishedQueue>();
	int32 WritesInFlight = 0;
	FStoryAutosaveRotation Rotation;
	double LastSaveMs = 0.0;
	double WorstSaveMs = 0.0;
	int32 AutosavesStarted = 0;
	int32 PlaySecondsBase = 0;
	double SessionStart = 0.0;
};
