// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-03).
// FStorySaveService: makes and loads saves of one story state plus every registered contributor's physical
// state. Plain C++ (tests and tools use it directly); UTNWKSaveSubsystem adds slots and files on top.
// An entity no contributor claims is carried untouched into the next save, so a newer build's data survives.

#pragma once

#include "CoreMinimal.h"
#include "Save/StorySaveCodec.h"
#include "Save/StorySaveTypes.h"

class FStoryJournalState;

class TNWKSTORY_API FStorySaveService
{
public:
	/** Contributors must unregister before they are destroyed. Saved and loaded in registration order. */
	void RegisterContributor(ISaveContributor* Contributor);
	void UnregisterContributor(ISaveContributor* Contributor);
	int32 NumContributors() const { return Contributors.Num(); }

	/** The save text for the state now: the journal, then the carried physical state overwritten by each contributor. */
	FString Save(const FStoryJournalState& State, FStorySaveWriteOptions Options);

	/**
	 * Loads save text. On success the state's world is replaced (its date, outcome and beat events fire) and then
	 * each contributor's LoadFrom runs. On failure nothing changes and the result carries Node's message.
	 */
	FStorySaveLoadResult Load(FStoryJournalState& State, const FString& Text, const FStorySaveLoadOptions& Options = FStorySaveLoadOptions());

	/** Physical state from the last load (or empty), the base every save starts from. */
	const FStorySavePhysical& GetCarried() const { return Carried; }

	/** Forget carried state, for a new game. */
	void ResetCarried();

private:
	TArray<ISaveContributor*> Contributors;
	FStorySavePhysical Carried;
	TSharedRef<FJsonObject> CarriedExt = MakeShared<FJsonObject>();
};
