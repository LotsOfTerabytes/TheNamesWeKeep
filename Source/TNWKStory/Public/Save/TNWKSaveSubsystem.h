// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-03).
// UTNWKSaveSubsystem: save slots as .tnwksave files (UTF-8 JSON, save format 1) in the project's saved-games
// folder, each with a .bak. Slots: manual_01 .. manual_12, auto_1 .. auto_3 (rotating), quick and lastsafe.
// Writes go to <slot>.tmp, the old file becomes <slot>.bak, then the .tmp is renamed into place.
// Autosave on the Cover API (US-UI-04) and the off-thread writer are still to come (see the story).

#pragma once

#include "CoreMinimal.h"
#include "Save/StorySaveService.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "TNWKSaveSubsystem.generated.h"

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

	static FString ManualSlot(int32 Index);   // 1-based: manual_01
	static FString AutosaveSlot(int32 Index); // 1-based: auto_1
	static FString QuickSlot() { return TEXT("quick"); }
	static FString LastSafeSlot() { return TEXT("lastsafe"); }
	static bool IsValidSlot(const FString& Slot);

	/** <saved>/SaveGames/<slot>.tnwksave, or .bak. */
	static FString GetSlotPath(const FString& Slot, bool bBackup = false);
	bool DoesSlotExist(const FString& Slot) const;

	bool SaveToSlot(const FString& Slot, FString& OutError);

	/** Loads a slot (or its backup). On failure nothing changes; Message is Node's plain wording. */
	FStorySaveLoadResult LoadFromSlot(const FString& Slot, bool bFromBackup = false);

	/** Rotating autosave. Skipped (true, nothing written) inside the throttle unless forced. */
	bool Autosave(bool bForce, FString& OutError);

	/** Refreshes the last-safe save US-NAR-05 restarts free roam from. */
	bool SaveLastSafe(FString& OutError) { return SaveToSlot(LastSafeSlot(), OutError); }

	/** Migrations and upcasters shipped with this build (empty while format 1 is current). */
	FStorySaveLoadOptions LoadOptions;

	FStorySaveService& GetService() { return Service; }

private:
	int32 PlaySecondsNow() const;

	FStorySaveService Service;
	int32 NextAutosave = 1;
	double LastAutosaveTime = -1.0e9;
	int32 PlaySecondsBase = 0;
	double SessionStart = 0.0;
};
