#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"
#include "Subsystems/WorldSubsystem.h"
#include "Weather/TNWKWeatherSimulation.h"
#include "Weather/TNWKWeatherTypes.h"
#include "TNWKWeatherController.generated.h"

class ULevel;
class ATNWKPrecipitation;
class ATNWKWeatherRegionVolume;
class FTNWKAtmosphereWeatherAdapter;
class UTNWKAtmosphereDirector;

DECLARE_MULTICAST_DELEGATE_OneParam(FTNWKOnWeatherChanged, const FTNWKWeatherNow& /*Weather*/);
/** Lightning struck. Thunder follows after the distance at the speed of sound; rendering's Flash Governor owns any light. */
DECLARE_MULTICAST_DELEGATE_TwoParams(FTNWKOnLightning, float /*DistanceMeters*/, float /*BearingDeg*/);

/**
 * The Weather Controller (US-WLD-06). Runs the seeded forecast within what the season, the region and the chapter in
 * calendar.json allow, keeps `Wetness` and `SnowAmount`, and hands both to the Atmosphere Director, which alone lights
 * the scene and writes `MPC_World`. Draws falling rain and snow around the camera. Needs no assets and no wiring.
 *
 * A mission says what it wants in one line, and lets go when it is done:
 *   Weather->SetNow(ETNWKWeather::Clear, ETNWKWindForce::Light);      // behind a cover
 *   Weather->Approach(ETNWKWeather::Rain, 10.f);                      // rain on the way, ten game minutes off
 *   Weather->ReleaseToForecast();
 * An atmosphere mission lock that locks the weather outranks all of this, and the controller follows it.
 */
UCLASS()
class TNWKWORLD_API UTNWKWeatherController final : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    static UTNWKWeatherController* Get(const UWorld* World);

    //~ UTickableWorldSubsystem
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;

    //~ Read
    const FTNWKWeatherNow& GetNow() const { return Now; }

    /** The wind at a place, gusts included. Gusts travel with the wind, so grass bends before the hat goes. */
    FTNWKWind GetWind(const FVector& Location) const;

    /** What the weather will be, if no mission changes it. */
    FTNWKWeatherNow GetForecast(float GameMinutesAhead) const;

    /** Game minutes until rain or snow falls; 0 if it is falling, negative if none comes within the horizon. */
    float GetMinutesUntilWet(float HorizonGameMinutes = 720.0f) const;

    ETNWKWeatherRegion GetRegion() const { return Region; }

    //~ Direct
    /** Cuts to a weather and holds it. For use behind a cover: the sky changes at once. */
    void SetNow(ETNWKWeather Weather, ETNWKWindForce Wind = ETNWKWindForce::Forecast);

    /** Brings a weather in, in view: it starts to turn after InGameMinutes, takes ChangeGameMinutes, then holds. */
    void Approach(ETNWKWeather Weather, float InGameMinutes = 0.0f, float ChangeGameMinutes = 25.0f, ETNWKWindForce Wind = ETNWKWindForce::Forecast);

    /** Hands the weather back to the forecast. It goes on from what it is now; an approach already asked for still comes. */
    void ReleaseToForecast();

    /** Time that passed behind a cover (sleep, "time passes"): the weather, the wet and the snow move on with it. */
    void AdvanceGameMinutes(double GameMinutes);

    /** A new game's own forecast. */
    void SetSeed(int32 Seed);

    /** Used while the player is outside every region volume. */
    void SetDefaultRegion(ETNWKWeatherRegion InRegion) { DefaultRegion = InRegion; }

    /** Under a roof the game can't trace (grey-box roofs without collision): nothing falls near the camera. */
    void SetSheltered(bool bInSheltered) { bSheltered = bInSheltered; }

    /** An active Fire System zone takes most of the effects budget; rain and snow thin out to fit what is left. */
    void SetFireSystemActive(bool bInActive) { bFireActive = bInActive; }

    /** Something with a roof appeared or went: look for shelter again. */
    void InvalidateShelter();

    //~ Save (`world.weather`, `world.surface`)
    FTNWKWeatherSave GetSaveState() const { return Simulation.Save(); }
    void RestoreSaveState(const FTNWKWeatherSave& Saved);

    //~ Region volumes
    void RegisterRegionVolume(ATNWKWeatherRegionVolume* Volume);
    void UnregisterRegionVolume(ATNWKWeatherRegionVolume* Volume);

    /** Broadcast when the state or the coming state changes. */
    FTNWKOnWeatherChanged OnWeatherChanged;
    FTNWKOnLightning OnLightning;

protected:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
    FTNWKWeatherContext MakeContext();
    /** Follows a mission lock's weather. Returns true while there is one. */
    bool FollowMissionLock();
    void Refresh(float DeltaTime);
    void HandleLevelChanged(ULevel* Level, UWorld* InWorld);
    void UpdateRegion(const FVector& ViewLocation);
    void UpdatePrecipitation(float DeltaTime, const FVector& ViewLocation);
    void UpdateLightning(float DeltaTime);
    void WarnIfLocked() const;
    void EnsureStarted();

    FTNWKWeatherSimulation Simulation;
    FTNWKWeatherNow Now;
    bool bStarted = false;
    bool bDirected = false;
    bool bFollowingLock = false;
    /** What a mission asked for while a lock held the weather; it takes over when the lock goes. */
    TOptional<ETNWKWeather> WaitingForLock;
    /** Read each frame, so found once per chapter and running mission. */
    FTNWKWeatherContext Context;
    FName ContextChapter;

    /** Negative while the weather's own wind blows. */
    float WindOverride = -1.0f;
    /** The wind shown eases toward the wind wanted, so a lock that comes or goes in view never snaps it. */
    float WindShown = 0.15f;
    float WindShownDeg = 90.0f;
    bool bCutWind = true;

    ETNWKWeatherRegion DefaultRegion = ETNWKWeatherRegion::ValleyFloor;
    ETNWKWeatherRegion Region = ETNWKWeatherRegion::ValleyFloor;
    float SinceRegionCheck = 0.0f;
    bool bRoofOverhead = false;
    bool bSheltered = false;
    bool bFireActive = false;

    FRandomStream LightningStream;
    float UntilLightning = 10.0f;
    FDelegateHandle LevelAddedHandle;
    FDelegateHandle LevelRemovedHandle;

    TSharedPtr<FTNWKAtmosphereWeatherAdapter> AtmosphereSource;

    TWeakObjectPtr<UTNWKAtmosphereDirector> Atmosphere;

    UPROPERTY(Transient)
    TObjectPtr<ATNWKPrecipitation> Precipitation;

    UPROPERTY(Transient)
    TArray<TObjectPtr<ATNWKWeatherRegionVolume>> RegionVolumes;
};
