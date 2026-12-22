#include "Weather/TNWKWeatherController.h"

#include "Atmosphere/TNWKAtmosphereDirector.h"
#include "Atmosphere/TNWKAtmosphereSources.h"
#include "CollisionQueryParams.h"
#include "Engine/GameInstance.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Seasons/TNWKSeasonController.h"
#include "TNWKLog.h"
#include "TNWKPresetSubsystem.h"
#include "Weather/TNWKPrecipitation.h"
#include "Weather/TNWKWeatherRegionVolume.h"
#include "WorldState/TNWKWorldStateLog.h"

DECLARE_CYCLE_STAT(TEXT("TNWK Weather Controller"), STAT_TNWKWeatherController, STATGROUP_TNWK);

/** The weather in the Atmosphere Director's own terms. It reads this each frame and applies locks and overrides on top. */
class FTNWKAtmosphereWeatherAdapter final : public ITNWKWeatherSource
{
public:
    virtual bool GetWeather(FTNWKWeatherInput& OutWeather) const override
    {
        OutWeather = Weather;
        return bReady;
    }

    virtual bool GetSurfaceAccumulation(FTNWKSurfaceAccumulation& OutSurface) const override
    {
        OutSurface = Surface;
        return bReady;
    }

    FTNWKWeatherInput Weather;
    FTNWKSurfaceAccumulation Surface;
    bool bReady = false;
};

namespace TNWKWeatherControl
{
    constexpr int32 DefaultSeed = 19030418;
    constexpr double DefaultGameMinutesPerSecond = 0.5;
    constexpr float RegionCheckSeconds = 0.5f;
    /** A full gale, in metres a second. */
    constexpr float GaleMetersPerSecond = 16.0f;
    constexpr float WindStrengthPerSecond = 0.12f;
    constexpr float WindDegreesPerSecond = 15.0f;
    /** The direction a locked weather blows: FTNWKWeatherInput's own default. */
    constexpr float LockedWindDeg = 90.0f;

    float GetStrength(ETNWKWindForce Force)
    {
        switch (Force)
        {
        case ETNWKWindForce::Calm: return 0.05f;
        case ETNWKWindForce::Light: return 0.18f;
        case ETNWKWindForce::Fresh: return 0.45f;
        case ETNWKWindForce::Strong: return 0.8f;
        default: return -1.0f;
        }
    }

    float GetParticleShare(const UWorld& World)
    {
        const UGameInstance* GameInstance = World.GetGameInstance();
        const UTNWKPresetSubsystem* Presets = GameInstance ? GameInstance->GetSubsystem<UTNWKPresetSubsystem>() : nullptr;
        switch (Presets ? Presets->GetCurrentPreset() : ETNWKPreset::Laptop)
        {
        case ETNWKPreset::Lowest: return 0.35f;
        case ETNWKPreset::High: return 1.0f;
        default: return 0.6f;
        }
    }

    /** Runs a copy of the weather ahead. */
    void RunAhead(FTNWKWeatherSimulation& Simulation, FTNWKWeatherContext& Context, double Minutes)
    {
        Simulation.Advance(Minutes, Context);
        if (Context.bClockRuns)
        {
            Context.ClockMinutes = FMath::Fmod(Context.ClockMinutes + Minutes, 1440.0);
        }
    }
}

UTNWKWeatherController* UTNWKWeatherController::Get(const UWorld* World)
{
    return World ? World->GetSubsystem<UTNWKWeatherController>() : nullptr;
}

bool UTNWKWeatherController::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UTNWKWeatherController::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UTNWKWeatherController, STATGROUP_Tickables);
}

void UTNWKWeatherController::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Collection.InitializeDependency<UTNWKSeasonController>();
    LightningStream.Initialize(TNWKWeatherControl::DefaultSeed);
    LevelAddedHandle = FWorldDelegates::LevelAddedToWorld.AddUObject(this, &UTNWKWeatherController::HandleLevelChanged);
    LevelRemovedHandle = FWorldDelegates::LevelRemovedFromWorld.AddUObject(this, &UTNWKWeatherController::HandleLevelChanged);
}

void UTNWKWeatherController::Deinitialize()
{
    FWorldDelegates::LevelAddedToWorld.Remove(LevelAddedHandle);
    FWorldDelegates::LevelRemovedFromWorld.Remove(LevelRemovedHandle);
    if (UTNWKAtmosphereDirector* Director = Atmosphere.Get())
    {
        Director->SetWeatherSource(nullptr);
    }
    Atmosphere.Reset();
    AtmosphereSource.Reset();
    Precipitation = nullptr;
    RegionVolumes.Reset();
    Super::Deinitialize();
}

void UTNWKWeatherController::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);
    EnsureStarted();
    Atmosphere = InWorld.GetSubsystem<UTNWKAtmosphereDirector>();
    Refresh(0.0f);
    if (UTNWKAtmosphereDirector* Director = Atmosphere.Get())
    {
        Director->SetWeatherSource(AtmosphereSource.Get(), this);
    }
}

void UTNWKWeatherController::HandleLevelChanged(ULevel* Level, UWorld* InWorld)
{
    if (InWorld == GetWorld())
    {
        InvalidateShelter();
    }
}

void UTNWKWeatherController::InvalidateShelter()
{
    if (Precipitation)
    {
        Precipitation->InvalidateShelter();
    }
}

void UTNWKWeatherController::EnsureStarted()
{
    if (!bStarted)
    {
        SetSeed(TNWKWeatherControl::DefaultSeed);
    }
}

void UTNWKWeatherController::SetSeed(int32 Seed)
{
    bStarted = true;
    bDirected = false;
    WaitingForLock.Reset();
    Simulation.SetHeld(false);
    Simulation.Start(Seed, MakeContext());
    Simulation.SetSurface(0.0f, 0.0f);
    bCutWind = true;
}

void UTNWKWeatherController::RestoreSaveState(const FTNWKWeatherSave& Saved)
{
    bStarted = true;
    bDirected = false;
    bFollowingLock = false;
    WindOverride = -1.0f;
    WaitingForLock.Reset();
    Simulation.Restore(Saved);
    bCutWind = true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Direction
// ---------------------------------------------------------------------------------------------------------------------

void UTNWKWeatherController::WarnIfLocked() const
{
    if (bFollowingLock)
    {
        UE_LOG(LogTNWKWorldState, Warning, TEXT("The weather was directed while an atmosphere mission lock holds it; it takes over when the lock is released."));
    }
}

void UTNWKWeatherController::SetNow(ETNWKWeather Weather, ETNWKWindForce Wind)
{
    EnsureStarted();
    WarnIfLocked();
    bDirected = true;
    bCutWind = true;
    WindOverride = TNWKWeatherControl::GetStrength(Wind);
    if (bFollowingLock)
    {
        WaitingForLock = Weather;
        return;
    }
    Simulation.SetNow(Weather);
    Simulation.SetHeld(true);
}

void UTNWKWeatherController::Approach(ETNWKWeather Weather, float InGameMinutes, float ChangeGameMinutes, ETNWKWindForce Wind)
{
    EnsureStarted();
    WarnIfLocked();
    bDirected = true;
    WindOverride = TNWKWeatherControl::GetStrength(Wind);
    if (bFollowingLock)
    {
        WaitingForLock = Weather;
        return;
    }
    Simulation.SetHeld(true);
    Simulation.Approach(Weather, InGameMinutes, ChangeGameMinutes);
}

void UTNWKWeatherController::ReleaseToForecast()
{
    bDirected = false;
    WindOverride = -1.0f;
    WaitingForLock.Reset();
    if (!bFollowingLock)
    {
        Simulation.SetHeld(false);
    }
}

void UTNWKWeatherController::AdvanceGameMinutes(double GameMinutes)
{
    EnsureStarted();
    Simulation.Advance(GameMinutes, MakeContext());
    bCutWind = true;
}

bool UTNWKWeatherController::FollowMissionLock()
{
    const UTNWKAtmosphereDirector* Director = Atmosphere.Get();
    const FTNWKMissionLockSpec* Lock = Director ? Director->GetMissionLock() : nullptr;
    const bool bLocked = Lock && Lock->bLockWeather;
    if (bLocked)
    {
        const ETNWKWeather Wanted = static_cast<ETNWKWeather>(Lock->GetWeatherAt(Director->GetClockMinutes()));
        if (Simulation.GetState() != Wanted || Simulation.IsChanging())
        {
            Simulation.SetNow(Wanted);
        }
        Simulation.SetHeld(true);
    }
    else if (bFollowingLock)
    {
        if (bDirected && WaitingForLock.IsSet())
        {
            Simulation.SetNow(WaitingForLock.GetValue());
        }
        WaitingForLock.Reset();
        Simulation.SetHeld(bDirected);
    }
    bFollowingLock = bLocked;
    return bLocked;
}

// ---------------------------------------------------------------------------------------------------------------------
// Frame
// ---------------------------------------------------------------------------------------------------------------------

FTNWKWeatherContext UTNWKWeatherController::MakeContext()
{
    FDateTime Date = FTNWKStoryCalendar::Get().GetStartDate();
    if (const UTNWKSeasonController* Seasons = GetWorld()->GetSubsystem<UTNWKSeasonController>())
    {
        // The season on screen: no snow before the cover that brings winter.
        Context.Season = Seasons->GetSeason().Season;
        Date = Seasons->GetStoryDate();
    }
    const FTNWKStoryChapter* Chapter = FTNWKStoryCalendar::Get().FindChapter(Date);
    const FName ChapterId = Chapter ? Chapter->Id : NAME_None;
    if (ChapterId != ContextChapter)
    {
        ContextChapter = ChapterId;
        Context.Allowed = TNWKClimate::GetAllowedStates(Chapter);
    }
    Context.Region = Region;
    if (const UTNWKAtmosphereDirector* Director = Atmosphere.Get())
    {
        Context.ClockMinutes = Director->GetClockMinutes();
        Context.bClockRuns = Director->GetClock().GetMode() != ETNWKAtmosphereClockMode::Fixed;
    }
    return Context;
}

void UTNWKWeatherController::Tick(float DeltaTime)
{
    SCOPE_CYCLE_COUNTER(STAT_TNWKWeatherController);
    EnsureStarted();
    const UTNWKAtmosphereDirector* Director = Atmosphere.Get();
    FollowMissionLock();
    const double Rate = Director ? Director->GetClock().GetRate() : TNWKWeatherControl::DefaultGameMinutesPerSecond;
    Simulation.Advance(DeltaTime * Rate, MakeContext());
    Refresh(DeltaTime);

    const APlayerController* Player = GetWorld()->GetFirstPlayerController();
    if (!Player || !Player->IsLocalController())
    {
        return;
    }
    FVector ViewLocation;
    FRotator ViewRotation;
    Player->GetPlayerViewPoint(ViewLocation, ViewRotation);
    SinceRegionCheck += DeltaTime;
    if (SinceRegionCheck >= TNWKWeatherControl::RegionCheckSeconds)
    {
        SinceRegionCheck = 0.0f;
        UpdateRegion(ViewLocation);
    }
    UpdatePrecipitation(DeltaTime, ViewLocation);
    UpdateLightning(DeltaTime);
}

void UTNWKWeatherController::Refresh(float DeltaTime)
{
    using namespace TNWKWeatherControl;
    const ETNWKWeather StateBefore = Now.State;
    const ETNWKWeather TargetBefore = Now.Target;
    const UTNWKAtmosphereDirector* Director = Atmosphere.Get();
    Now = Simulation.GetNow(MakeContext());

    if (!AtmosphereSource.IsValid())
    {
        AtmosphereSource = MakeShared<FTNWKAtmosphereWeatherAdapter>();
    }
    // The director holds one state and one LUT: they swap half-way, where the LUT's weight passes through zero.
    const ETNWKWeather Shown = Now.Transition < 0.5f ? Now.State : Now.Target;
    FTNWKWeatherInput Input = FTNWKWeatherInput::MakeDefault(static_cast<ETNWKAtmosphereWeather>(Shown));
    Input.CloudCover = Now.CloudCover;
    Input.PrecipitationRate = FMath::Max(Now.RainRate, Now.SnowRate);
    Input.FogDensity = Now.FogDensity;
    Input.TemperatureC = Now.TemperatureC;
    Input.DustAmount = Now.DustAmount;
    if (Now.IsChanging())
    {
        Input.LUTWeight = FMath::Abs(1.0f - 2.0f * Now.Transition);
    }

    // What the director will show once its lock and look override are applied, so rain, sound and light agree.
    float WantedDeg = Now.WindDirectionDeg;
    if (WindOverride >= 0.0f)
    {
        Now.WindStrength = WindOverride;
    }
    if (const FTNWKMissionLockSpec* Lock = Director ? Director->GetMissionLock() : nullptr)
    {
        if (Lock->bLockWeather)
        {
            Now.WindStrength = TNWKClimate::GetValues(Now.State).WindStrength;
            WantedDeg = LockedWindDeg;
        }
        if (Lock->bOverrideCloudCover)
        {
            Now.CloudCover = Lock->CloudCover;
        }
        if (Lock->bOverrideDustAmount)
        {
            Now.DustAmount = Lock->DustAmount;
        }
        if (Lock->bOverrideFogDensity)
        {
            Now.FogDensity = Lock->FogDensity;
        }
        if (Lock->bOverrideWindStrength)
        {
            Now.WindStrength = Lock->WindStrength;
        }
    }
    if (Director && Director->HasLookOverride())
    {
        const ETNWKWeather Effective = static_cast<ETNWKWeather>(Director->GetEffectiveWeather());
        if (Effective != Shown)
        {
            const FTNWKWeatherValues& Values = TNWKClimate::GetValues(Effective);
            Now.State = Effective;
            Now.Target = Effective;
            Now.Transition = 0.0f;
            Now.CloudCover = Values.CloudCover;
            Now.FogDensity = Values.FogDensity;
            Now.DustAmount = Values.DustAmount;
            Now.RainRate = Values.RainRate;
            Now.SnowRate = Values.SnowRate;
            Now.WindStrength = Values.WindStrength;
            WantedDeg = LockedWindDeg;
        }
    }

    if (bCutWind)
    {
        bCutWind = false;
        WindShown = Now.WindStrength;
        WindShownDeg = WantedDeg;
    }
    else
    {
        WindShown = FMath::FInterpConstantTo(WindShown, Now.WindStrength, DeltaTime, WindStrengthPerSecond);
        const float Turn = FMath::FindDeltaAngleDegrees(WindShownDeg, WantedDeg);
        const float MostTurn = WindDegreesPerSecond * DeltaTime;
        WindShownDeg = FRotator3f::ClampAxis(WindShownDeg + FMath::Clamp(Turn, -MostTurn, MostTurn));
    }
    Now.WindStrength = WindShown;
    Now.WindDirectionDeg = WindShownDeg;

    Input.WindStrength = WindShown;
    Input.WindDirectionDeg = WindShownDeg;
    AtmosphereSource->Weather = Input;
    AtmosphereSource->Surface.Wetness = Now.Wetness;
    AtmosphereSource->Surface.SnowAmount = Now.SnowAmount;
    AtmosphereSource->bReady = true;

    if (Now.State != StateBefore || Now.Target != TargetBefore)
    {
        if (Now.IsChanging())
        {
            UE_LOG(LogTNWKWorldState, Log, TEXT("Weather: %s, turning to %s."), LexToString(Now.State), LexToString(Now.Target));
        }
        else
        {
            UE_LOG(LogTNWKWorldState, Log, TEXT("Weather: %s."), LexToString(Now.State));
        }
        OnWeatherChanged.Broadcast(Now);
    }
}

void UTNWKWeatherController::UpdatePrecipitation(float DeltaTime, const FVector& ViewLocation)
{
    UWorld* World = GetWorld();
    if (!Now.IsRaining() && !Now.IsSnowing() && !Precipitation)
    {
        return;
    }
    if (!Precipitation)
    {
        if (World->bIsTearingDown || World->GetNetMode() == NM_DedicatedServer)
        {
            return;
        }
        FActorSpawnParameters Parameters;
        Parameters.ObjectFlags |= RF_Transient;
        Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        Precipitation = World->SpawnActor<ATNWKPrecipitation>(ATNWKPrecipitation::StaticClass(), FTransform::Identity, Parameters);
        if (!Precipitation)
        {
            return;
        }
    }

    const UTNWKAtmosphereDirector* Director = Atmosphere.Get();
    const bool bInterior = Director && Director->GetLocationType() == ETNWKAtmosphereLocation::MercyInterior;
    ATNWKPrecipitation::FView View;
    View.Location = ViewLocation;
    View.RainRate = Now.RainRate;
    View.SnowRate = Now.SnowRate;
    View.Wind = GetWind(ViewLocation);
    View.Density = TNWKWeatherControl::GetParticleShare(*World) * (bFireActive ? 0.5f : 1.0f);
    // A room whose roof can be traced keeps its rain beyond the windows; one whose roof can't gets none at all.
    View.bSuppressed = bSheltered || (bInterior && !bRoofOverhead);
    Precipitation->Advance(DeltaTime, View);
}

void UTNWKWeatherController::UpdateLightning(float DeltaTime)
{
    if (Now.State != ETNWKWeather::Thunderstorm || Now.RainRate < 0.6f)
    {
        return;
    }
    UntilLightning -= DeltaTime;
    if (UntilLightning > 0.0f)
    {
        return;
    }
    UntilLightning = 8.0f + 32.0f * LightningStream.GetFraction();
    const float Distance = 800.0f + 5200.0f * LightningStream.GetFraction();
    const float Bearing = 360.0f * LightningStream.GetFraction();
    OnLightning.Broadcast(Distance, Bearing);
}

// ---------------------------------------------------------------------------------------------------------------------
// Reads
// ---------------------------------------------------------------------------------------------------------------------

FTNWKWind UTNWKWeatherController::GetWind(const FVector& Location) const
{
    const double Radians = FMath::DegreesToRadians(static_cast<double>(Now.WindDirectionDeg));
    FTNWKWind Wind;
    Wind.Direction = FVector(FMath::Cos(Radians), FMath::Sin(Radians), 0.0);

    // Gusts are waves some 40 m apart that travel down the wind, a little faster than it blows.
    const double Speed = FMath::Max(1.5, 1.2 * Now.WindStrength * TNWKWeatherControl::GaleMetersPerSecond);
    const double Time = GetWorld()->GetTimeSeconds();
    const double Along = FVector::DotProduct(Location, Wind.Direction) / 100.0;
    const double Across = (Location.X * Wind.Direction.Y - Location.Y * Wind.Direction.X) / 100.0;
    const double Wave = (Along - Speed * Time) / 40.0 * UE_DOUBLE_TWO_PI + Across * 0.02;
    const double Gust = 0.55 * FMath::Sin(Wave) + 0.3 * FMath::Sin(Wave * 2.3 + 1.3) + 0.15 * FMath::Sin(Time * 0.21);
    Wind.Strength = static_cast<float>(FMath::Clamp(Now.WindStrength * (1.0 + 0.45 * Gust), 0.0, 1.0));
    Wind.SpeedMetersPerSecond = Wind.Strength * TNWKWeatherControl::GaleMetersPerSecond;
    return Wind;
}

FTNWKWeatherNow UTNWKWeatherController::GetForecast(float GameMinutesAhead) const
{
    FTNWKWeatherSimulation Ahead = Simulation;
    FTNWKWeatherContext AheadContext = Context;
    TNWKWeatherControl::RunAhead(Ahead, AheadContext, FMath::Max(GameMinutesAhead, 0.0f));
    return Ahead.GetNow(AheadContext);
}

float UTNWKWeatherController::GetMinutesUntilWet(float HorizonGameMinutes) const
{
    constexpr float StepMinutes = 5.0f;
    FTNWKWeatherSimulation Ahead = Simulation;
    FTNWKWeatherContext AheadContext = Context;
    for (float Minutes = 0.0f; Minutes <= HorizonGameMinutes; Minutes += StepMinutes)
    {
        const FTNWKWeatherNow Then = Ahead.GetNow(AheadContext);
        if (Then.IsRaining() || Then.IsSnowing())
        {
            return Minutes;
        }
        TNWKWeatherControl::RunAhead(Ahead, AheadContext, StepMinutes);
    }
    return -1.0f;
}

// ---------------------------------------------------------------------------------------------------------------------
// Regions
// ---------------------------------------------------------------------------------------------------------------------

void UTNWKWeatherController::RegisterRegionVolume(ATNWKWeatherRegionVolume* Volume)
{
    if (Volume)
    {
        RegionVolumes.AddUnique(Volume);
    }
}

void UTNWKWeatherController::UnregisterRegionVolume(ATNWKWeatherRegionVolume* Volume)
{
    RegionVolumes.Remove(Volume);
}

void UTNWKWeatherController::UpdateRegion(const FVector& ViewLocation)
{
    Region = DefaultRegion;
    int32 Highest = MIN_int32;
    for (const TObjectPtr<ATNWKWeatherRegionVolume>& Volume : RegionVolumes)
    {
        if (Volume && Volume->Priority > Highest && Volume->EncompassesPoint(ViewLocation))
        {
            Highest = Volume->Priority;
            Region = Volume->Region;
        }
    }

    bRoofOverhead = false;
    if (Now.IsRaining() || Now.IsSnowing())
    {
        FHitResult Hit;
        const FCollisionQueryParams Params(SCENE_QUERY_STAT(TNWKWeatherRoof), false);
        bRoofOverhead = GetWorld()->LineTraceSingleByObjectType(Hit, ViewLocation, ViewLocation + FVector(0.0, 0.0, 2000.0),
            FCollisionObjectQueryParams(ECC_WorldStatic), Params);
    }
}

#if !UE_BUILD_SHIPPING
namespace TNWKWeatherControl
{
    void WeatherCommand(const TArray<FString>& Args, UWorld* InWorld)
    {
        UTNWKWeatherController* Weather = UTNWKWeatherController::Get(InWorld);
        if (!Weather)
        {
            return;
        }
        ETNWKWeather Wanted = ETNWKWeather::Clear;
        if (!Args.IsEmpty() && Args[0].Equals(TEXT("auto"), ESearchCase::IgnoreCase))
        {
            Weather->ReleaseToForecast();
        }
        else if (!Args.IsEmpty() && LexTryParseString(Wanted, *Args[0]))
        {
            if (Args.Num() > 1)
            {
                Weather->Approach(Wanted, FCString::Atof(*Args[1]));
            }
            else
            {
                Weather->SetNow(Wanted);
            }
        }
        const FTNWKWeatherNow& Current = Weather->GetNow();
        UE_LOG(LogTNWKWorldState, Display, TEXT("Weather %s to %s (%.0f%%), %.0f C, wind %.2f toward %.0f, wet %.2f, snow %.2f; rain or snow in %.0f game minutes. Usage: tnwk.World.Weather <state> [in minutes] | auto."),
            LexToString(Current.State), LexToString(Current.Target), Current.Transition * 100.0f, Current.TemperatureC, Current.WindStrength,
            Current.WindDirectionDeg, Current.Wetness, Current.SnowAmount, Weather->GetMinutesUntilWet());
    }

    FAutoConsoleCommandWithWorldAndArgs GWeatherCommand(
        TEXT("tnwk.World.Weather"),
        TEXT("Shows or directs the weather: tnwk.World.Weather Rain, tnwk.World.Weather Rain 10 (on the way), tnwk.World.Weather auto."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&WeatherCommand));
}
#endif
