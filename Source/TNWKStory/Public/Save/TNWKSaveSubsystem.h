// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-03).
// UTNWKSaveSubsystem: save slots as .tnwksave files (UTF-8 JSON, save format 1) in the project's saved-games
// folder, each with a .bak. Slots: manual_01 .. manual_12, auto_1 .. auto_3 (rotating), quick and lastsafe.
// Writes go to <slot>.tmp, the old file becomes <slot>.bak, then the .tmp is renamed into place (FStorySaveFile).
//
// Autosaves: call RequestAutosave when something worth keeping has happened. It waits until no ISaveBlocker objects
// and the last autosave is a minute old, copies the state on the game thread, and hashes and writes on a worker.
// SaveToSlot is the same save done at once, for the menu. A load waits for writes in flight. The subsystem ticks
// four times a second while a request or a write is outstanding, and not at all otherwise.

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

	/** <saved>/SaveGames/<slot>.tnwksave, or .bak. */
	static FString GetSlotPath(const FString& Slot, bool bBackup = false);
	/** The save or its backup is on disk. */
	bool DoesSlotExist(const FString& Slot) const;

	/** Saves at once, on the calling (game) thread, blockers or not: the player asked. */
	bool SaveToSlot(const FString& Slot, FString& OutError);

	/** Copies the state now and writes it on a worker; OnSaveFinished reports. False if it could not start. */
	bool SaveToSlotAsync(const FString& Slot, FString& OutError);

	/** Asks for a rotating autosave at the next safe moment. False while a mission runs and those saves are off. */
	bool RequestAutosave(EStoryAutosaveReason Reason);
	bool IsAutosaveWaiting() const { return Gate.IsWaiting(); }

	/** Waits for every write in flight. Loads and shutdown do this themselves. */
	void FlushWrites();

	FOnStorySaveFinished OnSaveFinished;

	/**
	 * Off until the mission director can pick up a running mission from a save (US-GPL-01): a save made inside one
	 * would load its journal and leave nobody to play it. The journal side already works.
	 */
	bool bAutosaveDuringMissions = false;

	/** Forgets the last game's physical state and play time. Call with the journal's new game. */
	void BeginNewGame();

	/** Loads a slot (or its backup). On failure nothing changes; Message is Node's plain wording. */
	FStorySaveLoadResult LoadFromSlot(const FString& Slot, bool bFromBackup = false);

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
	};
	using FFinishedQueue = TQueue<FFinishedWrite, EQueueMode::Mpsc>;

	int32 PlaySecondsNow() const;
	const FStoryJournalState* FindState(FString& OutError) const;
	bool IsMissionRunning() const;
	bool TakeSnapshot(const FString& Slot, FStorySaveSnapshot& Out, FString& OutError);
	FString TakeAutosaveSlot();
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
	int32 NextAutosave = 1;
	int32 PlaySecondsBase = 0;
	double SessionStart = 0.0;
};
