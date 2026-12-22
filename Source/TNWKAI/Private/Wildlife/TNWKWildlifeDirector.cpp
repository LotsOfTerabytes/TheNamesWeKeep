// The Names We Keep: an unofficial fan concept. Original work.

#include "Wildlife/TNWKWildlifeDirector.h"

#include "Atmosphere/TNWKAtmosphereDirector.h"
#include "Camera/PlayerCameraManager.h"
#include "DailyLife/TNWKDailyLifeAdapters.h"
#include "DailyLife/TNWKScheduleResolver.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Wildlife/TNWKWildlifeLog.h"
#include "Wildlife/TNWKWildlifePresenter.h"
#include "Wildlife/TNWKWildlifeTable.h"
#include "WorldState/TNWKStorySubsystem.h"

DEFINE_LOG_CATEGORY(LogTNWKWildlife);
DEFINE_STAT(STAT_TNWKWildlifeSimulate);
DEFINE_STAT(STAT_TNWKWildlifeDraw);

/** Traces static ground. */
class FTNWKWildlifeTraceGround final : public ITNWKWildlifeGround
{
public:
    explicit FTNWKWildlifeTraceGround(UWorld* InWorld) : World(InWorld), Params(SCENE_QUERY_STAT(TNWKWildlifeGround), false) {}

    virtual bool FindGround(const FVector& At, double Up, double Down, FVector& OutGround) const override
    {
        if (Height)
        {
            if (const TOptional<double> Z = Height(At.X, At.Y); Z.IsSet())
            {
                // Steeper than a trace would accept, by the fall over a metre each way.
                const double East = Height(At.X + 100.0, At.Y).Get(Z.GetValue()) - Z.GetValue();
                const double North = Height(At.X, At.Y + 100.0).Get(Z.GetValue()) - Z.GetValue();
                OutGround = FVector(At.X, At.Y, Z.GetValue());
                return Z.GetValue() <= At.Z + Up && Z.GetValue() >= At.Z - Down && 100.0 / FMath::Sqrt(10000.0 + East * East + North * North) > 0.7;
            }
        }
        const UWorld* Here = World.Get();
        if (Here == nullptr)
        {
            return false;
        }
        FHitResult Hit;
        if (Here->LineTraceSingleByObjectType(Hit, At + FVector(0.0, 0.0, Up), At - FVector(0.0, 0.0, Down), FCollisionObjectQueryParams(ECC_WorldStatic), Params))
        {
            OutGround = Hit.ImpactPoint;
            return !Hit.bStartPenetrating && Hit.ImpactNormal.Z > 0.7;
        }
        if (Flat.IsSet())
        {
            OutGround = FVector(At.X, At.Y, Flat.GetValue());
            return true;
        }
        return false;
    }

    TOptional<double> Flat;
    TFunction<TOptional<double>(double, double)> Height;

private:
    TWeakObjectPtr<UWorld> World;
    FCollisionQueryParams Params;
};

namespace
{
    float WildWeatherActivity(ETNWKAtmosphereWeather Weather)
    {
        switch (Weather)
        {
        case ETNWKAtmosphereWeather::Clear:
        case ETNWKAtmosphereWeather::FairCumulus:
        case ETNWKAtmosphereWeather::Overcast:
            return 1.0f;
        case ETNWKAtmosphereWeather::Mist:
            return 0.9f;
        case ETNWKAtmosphereWeather::HazyDust:
        case ETNWKAtmosphereWeather::Drizzle:
        case ETNWKAtmosphereWeather::LightSnow:
            return 0.7f;
        case ETNWKAtmosphereWeather::Rain:
            return 0.45f;
        default:
            return 0.2f;
        }
    }
}

UTNWKWildlifeDirector::UTNWKWildlifeDirector() = default;

UTNWKWildlifeDirector* UTNWKWildlifeDirector::Get(const UObject* WorldContext)
{
    const UWorld* World = GEngine != nullptr ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
    return World != nullptr ? World->GetSubsystem<UTNWKWildlifeDirector>() : nullptr;
}

bool UTNWKWildlifeDirector::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UTNWKWildlifeDirector::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Ground = MakeShared<FTNWKWildlifeTraceGround>(GetWorld());
    Simulation.SetGround(Ground.Get());
}

void UTNWKWildlifeDirector::Deinitialize()
{
    bRunning = false;
    Simulation.Clear();
    Simulation.SetGround(nullptr);
    Ground.Reset();
    Clock.Reset();
    Presenter = nullptr;
    Super::Deinitialize();
}

TStatId UTNWKWildlifeDirector::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UTNWKWildlifeDirector, STATGROUP_TNWK);
}

void UTNWKWildlifeDirector::Start(const FTNWKWildlifeSettings& InSettings)
{
    UWorld* World = GetWorld();
    if (World == nullptr)
    {
        return;
    }
    Simulation.SetSettings(InSettings);
    if (!Clock.IsValid())
    {
        UTNWKStorySubsystem* Story = nullptr;
        if (const UGameInstance* GameInstance = World->GetGameInstance())
        {
            Story = GameInstance->GetSubsystem<UTNWKStorySubsystem>();
        }
        Clock = MakeShared<FTNWKAtmosphereClockAdapter>(World, Story);
    }
    if (Presenter == nullptr)
    {
        FActorSpawnParameters Always;
        Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        Always.ObjectFlags |= RF_Transient;
        Presenter = World->SpawnActor<ATNWKWildlifePresenter>(FVector::ZeroVector, FRotator::ZeroRotator, Always);
    }
    bRunning = true;
    bHasLast = false; // The first step with a player fills the country.
    ReadTimeIn = 0.0f;
    UE_LOG(LogTNWKWildlife, Log, TEXT("Wildlife started: %d species, up to %d animals in %d groups."), Simulation.GetSpecies().Num(),
        Simulation.GetSettings().MaxAgents, Simulation.GetSettings().MaxGroups);
}

void UTNWKWildlifeDirector::Stop()
{
    bRunning = false;
    Simulation.Clear();
    if (Presenter != nullptr)
    {
        Presenter->Draw(Simulation, Context.ViewLocation);
    }
}

void UTNWKWildlifeDirector::SetTable(const UTNWKWildlifeTable* Table)
{
    if (Table != nullptr && Table->Species.Num() > 0)
    {
        Simulation.SetSpecies(Table->Species);
    }
    else
    {
        Simulation.SetSpecies(TNWK::Wildlife::DefaultSpecies());
    }
    bHasLast = false;
}

void UTNWKWildlifeDirector::AddArea(ETNWKWildlifeHabitat Kind, FVector Centre, double Radius)
{
    FTNWKWildlifeArea Area;
    Area.Kind = Kind;
    Area.Centre = Centre;
    Area.Radius = Radius;
    Simulation.AddArea(Area);
}

void UTNWKWildlifeDirector::SetExclusion(FName Id, FVector Centre, double Radius)
{
    FTNWKWildlifeExclusion Exclusion;
    Exclusion.Id = Id;
    Exclusion.Centre = Centre;
    Exclusion.Radius = Radius;
    Simulation.SetExclusion(Exclusion);
}

bool UTNWKWildlifeDirector::RemoveExclusion(FName Id)
{
    return Simulation.RemoveExclusion(Id);
}

void UTNWKWildlifeDirector::SetFlatGround(TOptional<double> Height)
{
    if (Ground.IsValid())
    {
        Ground->Flat = Height;
    }
}

void UTNWKWildlifeDirector::SetGroundHeight(TFunction<TOptional<double>(double, double)> Height)
{
    if (Ground.IsValid())
    {
        Ground->Height = MoveTemp(Height);
    }
}

void UTNWKWildlifeDirector::AddCreek(TConstArrayView<FVector> Line, double HalfWidth)
{
    // The banks reach 25 m from each piece of water, so one every 40 m leaves no gap along the line.
    constexpr double Spacing = 4000.0;
    double Next = 0.0;
    for (int32 Index = 1; Index < Line.Num(); ++Index)
    {
        const double Length = FVector::Dist2D(Line[Index - 1], Line[Index]);
        for (; Next < Length; Next += Spacing)
        {
            AddArea(ETNWKWildlifeHabitat::Creek, FMath::Lerp(Line[Index - 1], Line[Index], Next / Length), HalfWidth);
        }
        Next -= Length;
    }
}

void UTNWKWildlifeDirector::SetCombat(bool bActive, FVector Location)
{
    Context.bCombat = bActive;
    Context.CombatLocation = Location;
}

void UTNWKWildlifeDirector::SetPlayerHorse(AActor* Horse)
{
    PlayerHorse = Horse;
}

void UTNWKWildlifeDirector::Refill()
{
    bHasLast = false;
}

FName UTNWKWildlifeDirector::Shoot(const FVector& Start, const FVector& End)
{
    const int32 AgentId = Simulation.FindOnLine(Start, End);
    const FTNWKWildlifeAgent* Agent = Simulation.GetAgents().FindByPredicate([AgentId](const FTNWKWildlifeAgent& Each) { return Each.Id == AgentId; });
    if (Agent == nullptr || !Simulation.GetSpecies()[Agent->Species].bHuntable)
    {
        return NAME_None;
    }
    const FName Hit = Simulation.GetSpecies()[Agent->Species].SpeciesId;
    return Simulation.Down(AgentId) ? Hit : FName(NAME_None);
}

bool UTNWKWildlifeDirector::ReadContext(float DeltaTime)
{
    const APlayerController* Controller = GetWorld()->GetFirstPlayerController();
    const APlayerCameraManager* Camera = Controller != nullptr ? Controller->PlayerCameraManager.Get() : nullptr;
    const APawn* Pawn = Controller != nullptr ? Controller->GetPawn() : nullptr;
    if (Camera == nullptr || Pawn == nullptr)
    {
        return false;
    }

    Context.ViewLocation = Camera->GetCameraLocation();
    Context.ViewForward = Camera->GetCameraRotation().Vector();
    // Horizontal field of view plus a margin that covers the frame's corners.
    Context.ViewConeCos = FMath::Cos(FMath::DegreesToRadians(FMath::Min(Camera->GetFOVAngle() * 0.5f + 9.0f, 89.0f)));

    const FVector Location = Pawn->GetActorLocation();
    const FVector Moved = Location - Context.PlayerLocation;
    if (bHasLast && Moved.SizeSquared() > FMath::Square(6000.0))
    {
        bHasLast = false; // Only a cut or a load moves anyone this far, and both are covered (D-WS-04).
    }
    Context.PlayerVelocity = bHasLast && DeltaTime > UE_KINDA_SMALL_NUMBER
        ? FMath::VInterpTo(Context.PlayerVelocity, Moved / DeltaTime, DeltaTime, 6.0f)
        : FVector::ZeroVector;
    Context.PlayerLocation = Location;
    Context.bPlayerCrouched = bPlayerCrouched;

    const AActor* Mount = Pawn->GetAttachParentActor();
    Context.bPlayerMounted = Mount != nullptr;
    const AActor* Horse = PlayerHorse.Get();
    Context.bHorse = Horse != nullptr || Mount != nullptr;
    Context.HorseLocation = Horse != nullptr ? Horse->GetActorLocation() : Location;

    ReadTimeIn -= DeltaTime;
    if (ReadTimeIn <= 0.0f && Clock.IsValid())
    {
        ReadTimeIn = 0.5f;
        Context.Season = TNWK::DailyLife::SeasonForMonth(Clock->GetStoryDate().Month);
        Context.MinuteOfDay = Clock->GetMinuteOfDay();
        if (!Atmosphere.IsValid())
        {
            Atmosphere = UTNWKAtmosphereDirector::Get(this);
        }
        if (const UTNWKAtmosphereDirector* Sky = Atmosphere.Get())
        {
            Context.SnowCover = Sky->GetState().SnowAmount;
            Context.WeatherActivity = WildWeatherActivity(Sky->GetEffectiveWeather());
        }
    }
    return true;
}

void UTNWKWildlifeDirector::Tick(float DeltaTime)
{
    if (!bRunning)
    {
        return;
    }
    {
        SCOPE_CYCLE_COUNTER(STAT_TNWKWildlifeSimulate);
        if (!ReadContext(DeltaTime))
        {
            return;
        }
        if (!bHasLast)
        {
            bHasLast = true;
            Simulation.Refill(Context);
        }
        Simulation.Step(DeltaTime, Context);
    }
    if (Presenter != nullptr)
    {
        SCOPE_CYCLE_COUNTER(STAT_TNWKWildlifeDraw);
        Presenter->Draw(Simulation, Context.ViewLocation);
    }
    for (const FTNWKWildlifeEvent& Event : Simulation.GetEvents())
    {
        OnWildlifeEvent.Broadcast(Event);
    }
}
