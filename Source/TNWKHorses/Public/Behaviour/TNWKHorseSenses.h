#pragma once

#include "CoreMinimal.h"
#include "Behaviour/TNWKHorseTemper.h"
#include "Components/SceneComponent.h"
#include "Subsystems/WorldSubsystem.h"
#include "TNWKHorseSenses.generated.h"

class ATNWKHorse;
class UTNWKHorseBehaviourComponent;

/**
 * Something lasting that horses mind: a fire, a predator, a knot of people. Put it on the thing itself. The Fire
 * System (US-GPL-04) sets Strength from its zone's intensity; until then any actor can carry one as a test fire.
 */
UCLASS(ClassGroup = (TNWK), meta = (BlueprintSpawnableComponent))
class TNWKHORSES_API UTNWKHorseStimulusSource : public USceneComponent
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horses")
    ETNWKHorseStimulus Kind = ETNWKHorseStimulus::Fire;

    /** 0 to 1. A burning building is 1, a cook fire about 0.1. Zero is out: horses ignore it. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horses", meta = (ClampMin = "0", ClampMax = "1"))
    float Strength = 1.0f;

    /** Out to where horses notice it. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horses", meta = (ClampMin = "0", ClampMax = "300"))
    float RangeMetres = 60.0f;

protected:
    virtual void OnRegister() override;
    virtual void OnUnregister() override;
};

/** What came of a whistle. For the whistler's own reaction; no line of text explains it. */
UENUM(BlueprintType)
enum class ETNWKWhistleResult : uint8
{
    Coming,
    /** It heard nothing, or chose not to. */
    NoAnswer,
    /** Tied, ridden, led or frightened. */
    CannotCome,
    NoHorse
};

/**
 * Carries what happens in the world to the horses in it. Sudden things (a shot, a crash) are pushed to each horse once;
 * lasting ones are kept in a short list the horses read when they think. Nothing here ticks.
 *
 * Wiring: gameplay calls ReportSudden for shots (US-GPL-02's noise events) and Whistle for the player's whistle.
 */
UCLASS()
class TNWKHORSES_API UTNWKHorseSenseSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    static constexpr int32 MaxSources = 64;

    static UTNWKHorseSenseSubsystem* Get(const UObject* WorldContext);

    /** A shot, a crash, thunder. Strength 0 to 1 at the source: a pistol is 0.8 over 60 m. */
    UFUNCTION(BlueprintCallable, Category = "Horses")
    void ReportSudden(ETNWKHorseStimulus Kind, const FVector& Location, float Strength = 0.8f, float RangeMetres = 60.0f);

    /**
     * The whistler calls their horse: the named one, or when HorseId is None the one they last rode. It comes round
     * obstacles and stops beside them. A horse that does not answer simply does not come.
     */
    UFUNCTION(BlueprintCallable, Category = "Horses")
    ETNWKWhistleResult Whistle(AActor* Whistler, FName HorseId = NAME_None);

    /** The horse this person last rode, if it is still in the world. */
    UFUNCTION(BlueprintPure, Category = "Horses")
    ATNWKHorse* FindLastRidden(const AActor* Rider) const;

    // --- For horses and sources ---
    void AddHorse(UTNWKHorseBehaviourComponent& Horse);
    void RemoveHorse(UTNWKHorseBehaviourComponent& Horse);
    void AddSource(UTNWKHorseStimulusSource& Source);
    void RemoveSource(UTNWKHorseStimulusSource& Source);
    TConstArrayView<TWeakObjectPtr<UTNWKHorseStimulusSource>> GetSources() const { return Sources; }

protected:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
    TArray<TWeakObjectPtr<UTNWKHorseBehaviourComponent>> Horses;
    TArray<TWeakObjectPtr<UTNWKHorseStimulusSource>> Sources;
};
