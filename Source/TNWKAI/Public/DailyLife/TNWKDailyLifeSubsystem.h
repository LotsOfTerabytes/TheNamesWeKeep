// The Names We Keep: an unofficial fan concept. Original work.
// US-AI-01 Mercy daily life: the world subsystem that assigns activities from the clock and story state.
//
// Sources by default (set at world begin play unless something else was set first):
//   clock       - the Atmosphere Director's game clock (TNWKRender) and the story date from IStoryState;
//   story state - IStoryState from UTNWKStorySubsystem (TNWKStory), polled through a revision counter;
//   objects     - UTNWKRoutinePlaceComponent markers in the level, until character-animation's interactable
//                 subsystem can list resident slots by interactable ID (then an adapter replaces it).
// Part of the AI behaviour API (backlog contracts table): gameplay and cinematics push yields here.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DailyLife/TNWKDailyLifeDirector.h"
#include "DailyLife/TNWKDailyLifeTypes.h"
#include "TNWKDailyLifeSubsystem.generated.h"

class UTNWKResidentComponent;
class UTNWKRoutinePlaceComponent;
class UTNWKStoryReactionTable;
class FTNWKPlaceRegistry;

UCLASS()
class TNWKAI_API UTNWKDailyLifeSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    UTNWKDailyLifeSubsystem();

    /** The subsystem of WorldContext's world; nullptr outside a game world. */
    static UTNWKDailyLifeSubsystem* Get(const UObject* WorldContext);

    // USubsystem / UWorldSubsystem / FTickableGameObject
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;

    // ---- Sources (adapters or test fakes) --------------------------------------------------------

    void SetClock(TSharedPtr<ITNWKDailyLifeClock> InClock);
    void SetStoryView(TSharedPtr<ITNWKDailyLifeStoryView> InStory);
    void SetObjectProvider(TSharedPtr<ITNWKRoutineObjectProvider> InObjects);

    UFUNCTION(BlueprintCallable, Category = "TNWK|Daily Life")
    void SetReactionTable(UTNWKStoryReactionTable* InTable);

    UFUNCTION(BlueprintCallable, Category = "TNWK|Daily Life")
    void SetSignificanceSettings(const FTNWKSignificanceSettings& InSettings);

    // ---- Residents and places --------------------------------------------------------------------

    bool RegisterResident(UTNWKResidentComponent* Resident);
    void UnregisterResident(UTNWKResidentComponent* Resident);
    void RegisterPlace(UTNWKRoutinePlaceComponent* Place);
    void UnregisterPlace(UTNWKRoutinePlaceComponent* Place);

    // ---- AI behaviour API: yields, cover, queries --------------------------------------------------

    /** The resident leaves its routine until the token is popped (a mission, scene or conversation takes them). */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Daily Life")
    int32 PushYield(FName ResidentId, ETNWKYieldReason Reason);

    UFUNCTION(BlueprintCallable, Category = "TNWK|Daily Life")
    bool PopYield(int32 Token);

    /** Cover up (chapter card, fade, sleep): story changes may show on everyone (D-WS-04). */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Daily Life")
    void SetCoverActive(bool bActive);

    /** Applies pending story changes to every resident at once; call under cover or after a load. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Daily Life")
    void FlushStoryChanges();

    UFUNCTION(BlueprintPure, Category = "TNWK|Daily Life")
    bool IsOnRoster(FName ResidentId) const;

    UFUNCTION(BlueprintPure, Category = "TNWK|Daily Life")
    bool ShouldPauseAmbientTalk(FName ResidentId) const;

    UFUNCTION(BlueprintPure, Category = "TNWK|Daily Life")
    bool GetCurrentActivity(FName ResidentId, FTNWKActivityOrder& OutOrder) const;

    UFUNCTION(BlueprintPure, Category = "TNWK|Daily Life")
    ETNWKSignificanceTier GetTier(FName ResidentId) const;

    FTNWKDailyLifeDirector& GetDirector() { return Director; }
    const FTNWKDailyLifeDirector& GetDirector() const { return Director; }

protected:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
    void UpdateViewer();

    FTNWKDailyLifeDirector Director;
    TSharedPtr<FTNWKPlaceRegistry> PlaceRegistry;
    bool bClockSet = false;
    bool bStorySet = false;
    bool bObjectsSet = false;

    UPROPERTY(Transient)
    TObjectPtr<UTNWKStoryReactionTable> ReactionTable;
};
