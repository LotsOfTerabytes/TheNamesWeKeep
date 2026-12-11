// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-01 / US-NAR-02).
// UTNWKStorySubsystem: owns the story world for the game instance's lifetime and exposes IStoryState.
// Content comes from world-state/data JSON until US-TLS-01's imported data assets replace the loader.
// Consumers read through GetStoryState(); the mission runtime (US-NAR-04) writes through GetJournalState().

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Templates/UniquePtr.h"
#include "WorldState/StoryJournalState.h"
#include "WorldState/StoryState.h"
#include "TNWKStorySubsystem.generated.h"

class FStoryContent;

UCLASS()
class TNWKSTORY_API UTNWKStorySubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** The subsystem of the game instance that owns WorldContext; nullptr outside a game. */
	static UTNWKStorySubsystem* Get(const UObject* WorldContext);

	/** Read-only story state; nullptr when content failed to load (see GetLoadErrors). */
	IStoryState* GetStoryState() const { return State.Get(); }

	/** The write path for the mission runtime (US-NAR-04) and save loading (US-NAR-03). Never for readers. */
	FStoryJournalState* GetJournalState() const { return State.Get(); }

	bool IsReady() const { return State.IsValid(); }
	const TArray<FString>& GetLoadErrors() const { return LoadErrors; }

	/** The story date as a civil date, for ITNWKStoryDateSource adapters. False when not ready. */
	bool GetStoryDateCivil(int32& OutYear, int32& OutMonth, int32& OutDay) const;

	/** The running required mission's ID, or NAME_None between missions (ITNWKStoryDateSource::GetCurrentMissionId). */
	FName GetRunningMissionId() const;

#if !UE_BUILD_SHIPPING
	/** Debug beat picker. Uses DebugProfile and DebugChoiceOverrides. */
	bool DebugSetBeat(FName Mission, EStoryBeatPhase Phase, FString& OutError);

	/** Parses "true", "false", numbers, "a,b" for multi choices, else a string, for the choice's flag. */
	bool DebugParseChoice(FName Flag, const FString& Text, FStoryCoreValue& OutValue, FString& OutError) const;

	/** Beat, date, chapter, protagonist, facts, outcomes and every object's variant, one per line. */
	FString DebugDump() const;

	/** Opens the beat-picker window (Slate). */
	void DebugOpenBeatPicker();

	FString DebugProfile = TEXT("generous");
	TMap<FName, FStoryCoreValue> DebugChoiceOverrides;
#endif

private:
	TSharedPtr<const FStoryContent> Content;
	TUniquePtr<FStoryJournalState> State;
	TArray<FString> LoadErrors;
};
