// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-03).
// FStorySaveService: makes and loads saves of one story state plus every registered contributor's physical
// state. Plain C++ (tests and tools use it directly); UTNWKSaveSubsystem adds slots and files on top.
// An entity no contributor claims is carried untouched into the next save, so a newer build's data survives.

#pragma once

#include "CoreMinimal.h"
#include "Save/StorySaveCodec.h"
#include "Save/StorySaveTypes.h"
#include "WorldState/StoryJournal.h"

class FStoryContent;
class FStoryJournalState;

/**
 * Everything one save needs, copied on the game thread, so the JSON, the hash and the file can be made on a worker
 * while play goes on. Contributors must not change a JSON object after handing it to a save (ISaveContributor).
 */
struct TNWKSTORY_API FStorySaveSnapshot
{
	TSharedPtr<const FStoryContent> Content;
	/** The story is its journal (D-WS-01): the rest is projected again where the text is made, not copied here. */
	TArray<FStoryEvent> Journal;
	FStorySavePhysical Physical;
	FStorySaveWriteOptions Options;

	/** The save text. Any thread, once. */
	FString ToText() const;
};

class TNWKSTORY_API FStorySaveService
{
public:
	/** Contributors must unregister before they are destroyed. Saved and loaded in registration order. */
	void RegisterContributor(ISaveContributor* Contributor);
	void UnregisterContributor(ISaveContributor* Contributor);
	int32 NumContributors() const { return Contributors.Num(); }

	/** Copies the state now, with every contributor's physical state, for writing on another thread. */
	FStorySaveSnapshot Snapshot(const FStoryJournalState& State, FStorySaveWriteOptions Options);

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
