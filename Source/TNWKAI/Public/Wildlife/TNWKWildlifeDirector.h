// The Names We Keep: an unofficial fan concept. Original work.
// US-AI-04 Valley wildlife: the world subsystem that runs the animals round the player.
//
// Idle until Start. Then it reads the clock and weather from the Atmosphere Director and the date from the story,
// steps FTNWKWildlifeSimulation, draws it with TEMP figures, and reports take-offs, stampedes and predators near
// the player's horse through OnWildlifeEvent. It reads story time only; it stores and writes no story state.
//
// Wiring, once the level is built:
//     UTNWKWildlifeDirector* Wildlife = UTNWKWildlifeDirector::Get(this);
//     Wildlife->SetExclusion(TEXT("mercy"), YardCentre, YardRadius);
//     Wildlife->AddArea(ETNWKWildlifeHabitat::Creek, CreekPoint, 900.0);
//     Wildlife->Start(FTNWKWildlifeSettings());

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Wildlife/TNWKWildlifeSimulation.h"
#include "Wildlife/TNWKWildlifeTypes.h"
#include "TNWKWildlifeDirector.generated.h"

class ATNWKWildlifePresenter;
class ITNWKDailyLifeClock;
class UTNWKAtmosphereDirector;
class UTNWKWildlifeTable;
class FTNWKWildlifeTraceGround;

DECLARE_MULTICAST_DELEGATE_OneParam(FTNWKOnWildlifeEvent, const FTNWKWildlifeEvent& /*Event*/);

UCLASS()
class TNWKAI_API UTNWKWildlifeDirector : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    UTNWKWildlifeDirector();

    /** The subsystem of WorldContext's world; nullptr outside a game world. */
    static UTNWKWildlifeDirector* Get(const UObject* WorldContext);

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;

    /** Fills the country round the player and keeps it filled. Call at load or under cover. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Wildlife")
    void Start(const FTNWKWildlifeSettings& InSettings);

    /** Removes every animal. Call under cover. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Wildlife")
    void Stop();

    UFUNCTION(BlueprintPure, Category = "TNWK|Wildlife")
    bool IsRunning() const { return bRunning; }

    /** Replaces the built-in species. Null returns to them. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Wildlife")
    void SetTable(const UTNWKWildlifeTable* Table);

    /** Marks ground as creek, pool, tree line, high country ... For water, Centre.Z is the surface. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Wildlife")
    void AddArea(ETNWKWildlifeHabitat Kind, FVector Centre, double Radius);

    /** No animal enters or appears within Radius until it is removed. Any inside go at once: call under cover. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Wildlife")
    void SetExclusion(FName Id, FVector Centre, double Radius);
    UFUNCTION(BlueprintCallable, Category = "TNWK|Wildlife")
    bool RemoveExclusion(FName Id);

    /** Ground height to use where nothing has collision (the grey-box plain). */
    void SetFlatGround(TOptional<double> Height);

    /**
     * The land's own height function, used instead of traces. It returns the ground height at X, Y, or nothing where
     * it does not apply (a set elsewhere), which is traced as before. Null returns to traces everywhere.
     *     Wildlife->SetGroundHeight([](double X, double Y) { return TOptional<double>(Land.HeightAt(X, Y)); });
     */
    void SetGroundHeight(TFunction<TOptional<double>(double, double)> Height);

    /** A creek or river: water areas along Line, each point's Z the surface. Call after AddArea for its pools. */
    void AddCreek(TConstArrayView<FVector> Line, double HalfWidth);

    /** The player's horse, so predators near it can frighten it while it stands. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Wildlife")
    void SetPlayerHorse(AActor* Horse);

    UFUNCTION(BlueprintCallable, Category = "TNWK|Wildlife")
    void SetPlayerCrouched(bool bCrouched) { bPlayerCrouched = bCrouched; }

    /** A fight at Location: animals near it drop to the far tier. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Wildlife")
    void SetCombat(bool bActive, FVector Location);

    /** Gunshots clear 150 m; wagons, trains and fire less. */
    void ReportNoise(ETNWKWildlifeNoise Kind, const FVector& Location) { Simulation.ReportNoise(Kind, Location); }

    /** After a cut or load, if the player moved less than 60 m (further is noticed by itself). */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Wildlife")
    void Refill();

    /** A shot from Start to End: the huntable animal it hits falls (US-GPL-17). None if it hits nothing. */
    FName Shoot(const FVector& Start, const FVector& End);

    FTNWKWildlifeSimulation& GetSimulation() { return Simulation; }
    const FTNWKWildlifeSimulation& GetSimulation() const { return Simulation; }

    /** Wings, hooves and splashes for audio; PredatorNearHorse for the horse's fear (HRS-05). */
    FTNWKOnWildlifeEvent OnWildlifeEvent;

protected:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
    /** False while there is no player to be seen by. */
    bool ReadContext(float DeltaTime);

    FTNWKWildlifeSimulation Simulation;
    FTNWKWildlifeContext Context;
    TSharedPtr<FTNWKWildlifeTraceGround> Ground;
    TSharedPtr<ITNWKDailyLifeClock> Clock;
    TWeakObjectPtr<UTNWKAtmosphereDirector> Atmosphere;
    TWeakObjectPtr<AActor> PlayerHorse;

    UPROPERTY(Transient)
    TObjectPtr<ATNWKWildlifePresenter> Presenter;

    float ReadTimeIn = 0.0f;
    bool bRunning = false;
    bool bPlayerCrouched = false;
    bool bHasLast = false;
};
