// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-05).
// UTNWKConductSubsystem: owns the game's FStoryConductService, keeps it in step with the story and saves with it.
//
// Reporting an act (combat, AI witnesses):   UTNWKConductSubsystem::GetSink(this)->ReportConduct(Report)
// Asking about it (dialogue, residents):     UTNWKConductSubsystem::GetService(this)->GetActsKnownTo(TEXT("nell"), Acts)
// Playing what is owed (scenes, dialogue):   listen to Service->OnAcknowledgementDue, then Service->MarkDelivered

#pragma once

#include "CoreMinimal.h"
#include "Conduct/StoryConductService.h"
#include "Save/StorySaveCodec.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Templates/UniquePtr.h"
#include "UObject/WeakObjectPtrTemplates.h"
#include "TNWKConductSubsystem.generated.h"

class UTNWKSaveSubsystem;
class UTNWKStorySubsystem;

UCLASS()
class TNWKSTORY_API UTNWKConductSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	static UTNWKConductSubsystem* Get(const UObject* WorldContext);

	/** Null outside a game or when story content did not load. */
	static FStoryConductService* GetService(const UObject* WorldContext);
	static IConductSink* GetSink(const UObject* WorldContext) { return GetService(WorldContext); }

	FStoryConductService* GetConduct() const { return Service.Get(); }

	/**
	 * Free roam's answer to an attack on a protected person: loads the last-safe save. Call it under a cover, from a
	 * listener to OnProtectedHarmed when Harm.Restart is "lastSafe"; the caller then places the player.
	 */
	FStorySaveLoadResult ReturnToLastSafe();

private:
	TUniquePtr<FStoryConductService> Service;
	TWeakObjectPtr<UTNWKStorySubsystem> Story;
	TWeakObjectPtr<UTNWKSaveSubsystem> Saves;
	FDelegateHandle BeatHandle;
};
