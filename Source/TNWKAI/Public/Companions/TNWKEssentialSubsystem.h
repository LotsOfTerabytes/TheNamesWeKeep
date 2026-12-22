// The Names We Keep: an unofficial fan concept. Original work.
// US-AI-03: the world subsystem that keeps the fixed survivors alive by believable means, and Archie out of every
// combat space (D-CH-14, D-CH-15). Part of the AI behaviour API (backlog contracts table).
//
// Wiring:
//   Essential->SetChild(ArchieActor); Essential->AddGuardian(JuneActor); Essential->GetSpaces().AddShelter(...);
//   Essential->OnRestart -> the mission director's fail (RestartCheckpoint) or the last safe place (RestartLastSafe).
//   Anything that hurts a person calls ReportHarm before it plays a fall; anything that spawns calls MayPlace.

#pragma once

#include "CoreMinimal.h"
#include "Companions/TNWKCombatSpaces.h"
#include "Companions/TNWKEssentialRules.h"
#include "Subsystems/WorldSubsystem.h"
#include "TNWKEssentialSubsystem.generated.h"

class ITNWKDailyLifeStoryView;

DECLARE_MULTICAST_DELEGATE_TwoParams(FTNWKOnEssentialEscape, FName /*PersonId*/, const FTNWKEscapeRoute& /*Route*/);
/** RestartCheckpoint or RestartLastSafe: bring the cover up at once; show no death; journal nothing. */
DECLARE_MULTICAST_DELEGATE_TwoParams(FTNWKOnEssentialRestart, ETNWKHarmOutcome /*Restart*/, FName /*PersonId*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FTNWKOnChildEvacuated, const FTNWKEvacuation& /*Plan*/);

UCLASS()
class TNWKAI_API UTNWKEssentialSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    static UTNWKEssentialSubsystem* Get(const UObject* WorldContext);

    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void Deinitialize() override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;

    /** Before any hurt or fall is shown. Broadcasts OnEscape or OnRestart itself, and sends a companion on their way. */
    ETNWKHarmOutcome ReportHarm(const FTNWKHarm& Harm);

    /** Refused, and logged, for Archie inside or within 40 m of a combat space. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Essential")
    bool MayPlace(FName PersonId, FVector Location) const;

    /** For the free-roam spawner: never within 150 m of Archie, never in a shelter. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Essential")
    bool CanStartCombatAt(FVector Location) const;

    /** Archie, whenever he is in the world; null when he is not. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Essential")
    void SetChild(AActor* Child);

    /** The adults who would take him out of the way. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Essential")
    void AddGuardian(AActor* Guardian);

    /** After a restart or a change of place, under cover. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Essential")
    void ResetCombat();

    FTNWKCombatSpaces& GetSpaces() { return Spaces; }
    const FTNWKCombatSpaces& GetSpaces() const { return Spaces; }
    FTNWKEssentialRules& GetRules() { return Rules; }

    FTNWKOnEssentialEscape OnEscape;
    FTNWKOnEssentialRestart OnRestart;
    FTNWKOnChildEvacuated OnChildEvacuated;

protected:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
    void WatchChild();
    void EndEvacuation();
    bool IsHidden(const FVector& Point) const;

    FTNWKCombatSpaces Spaces;
    FTNWKEssentialRules Rules;
    TSharedPtr<ITNWKDailyLifeStoryView> Story;
    TWeakObjectPtr<AActor> TheChild;
    TArray<TWeakObjectPtr<AActor>> TheGuardians;
    TWeakObjectPtr<AActor> TheAdult;
    FVector EvacuateTo = FVector::ZeroVector;
    float WatchIn = 0.0f;
    float StoryIn = 0.0f;
    bool bEvacuating = false;
    bool bRestartAsked = false;
};
