// The Names We Keep: an unofficial fan concept. Original work.

#include "DailyLife/TNWKDailyLifeSubsystem.h"

#include "Camera/PlayerCameraManager.h"
#include "DailyLife/TNWKDailyLifeAdapters.h"
#include "DailyLife/TNWKDailyLifeLog.h"
#include "DailyLife/TNWKResidentComponent.h"
#include "DailyLife/TNWKRoutinePlaceComponent.h"
#include "DailyLife/TNWKStoryReactionTable.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "WorldState/TNWKStorySubsystem.h"


UTNWKDailyLifeSubsystem::UTNWKDailyLifeSubsystem() = default;

UTNWKDailyLifeSubsystem* UTNWKDailyLifeSubsystem::Get(const UObject* WorldContext)
{
    const UWorld* World = GEngine != nullptr ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
    return World != nullptr ? World->GetSubsystem<UTNWKDailyLifeSubsystem>() : nullptr;
}

bool UTNWKDailyLifeSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UTNWKDailyLifeSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    PlaceRegistry = MakeShared<FTNWKPlaceRegistry>();
}

void UTNWKDailyLifeSubsystem::Deinitialize()
{
    Director.SetClock(nullptr);
    Director.SetStoryView(nullptr);
    Director.SetObjectProvider(nullptr);
    Director.SetReactionRules(TConstArrayView<FTNWKStoryReactionRule>());
    PlaceRegistry.Reset();
    ReactionTable = nullptr;
    Super::Deinitialize();
}

void UTNWKDailyLifeSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);

    // Default sources from the published contracts, unless gameplay or a test set its own first.
    UTNWKStorySubsystem* StorySubsystem = nullptr;
    if (const UGameInstance* GameInstance = InWorld.GetGameInstance())
    {
        StorySubsystem = GameInstance->GetSubsystem<UTNWKStorySubsystem>();
    }
    if (!bStorySet && StorySubsystem != nullptr)
    {
        Director.SetStoryView(MakeShared<FTNWKStoryStateAdapter>(StorySubsystem));
    }
    if (!bClockSet)
    {
        Director.SetClock(MakeShared<FTNWKAtmosphereClockAdapter>(&InWorld, StorySubsystem));
    }
    if (!bObjectsSet && PlaceRegistry.IsValid())
    {
        Director.SetObjectProvider(PlaceRegistry);
    }
    if (StorySubsystem == nullptr)
    {
        UE_LOG(LogTNWKDailyLife, Warning, TEXT("No story subsystem: residents follow their unconditional blocks only."));
    }
}

TStatId UTNWKDailyLifeSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UTNWKDailyLifeSubsystem, STATGROUP_TNWK);
}

void UTNWKDailyLifeSubsystem::Tick(float DeltaTime)
{
    SCOPE_CYCLE_COUNTER(STAT_TNWKDailyLifeTick);
    UpdateViewer();
    Director.Tick(DeltaTime);
}

void UTNWKDailyLifeSubsystem::UpdateViewer()
{
    FTNWKDailyLifeViewer Viewer;
    const UWorld* World = GetWorld();
    const APlayerController* Controller = World != nullptr ? World->GetFirstPlayerController() : nullptr;
    const APlayerCameraManager* Camera = Controller != nullptr ? Controller->PlayerCameraManager.Get() : nullptr;
    if (Camera != nullptr)
    {
        const FTNWKSignificanceSettings& Settings = Director.GetSignificanceSettings();
        Viewer.ViewLocation = Camera->GetCameraLocation();
        Viewer.ViewForward = Camera->GetCameraRotation().Vector();
        // Horizontal field of view: a cone at least as wide as the frame, so nobody on screen counts as unseen.
        const float HalfAngle = FMath::Min(Camera->GetFOVAngle() * 0.5f + Settings.ViewConeMarginDegrees, 89.0f);
        Viewer.ViewConeCos = FMath::Cos(FMath::DegreesToRadians(HalfAngle));
        const APawn* Pawn = Controller->GetPawn();
        Viewer.PlayerLocation = Pawn != nullptr ? Pawn->GetActorLocation() : Viewer.ViewLocation;
        Viewer.bValid = true;
    }
    Director.SetViewer(Viewer);
}

void UTNWKDailyLifeSubsystem::SetClock(TSharedPtr<ITNWKDailyLifeClock> InClock)
{
    bClockSet = true;
    Director.SetClock(MoveTemp(InClock));
}

void UTNWKDailyLifeSubsystem::SetStoryView(TSharedPtr<ITNWKDailyLifeStoryView> InStory)
{
    bStorySet = true;
    Director.SetStoryView(MoveTemp(InStory));
}

void UTNWKDailyLifeSubsystem::SetObjectProvider(TSharedPtr<ITNWKRoutineObjectProvider> InObjects)
{
    bObjectsSet = true;
    Director.SetObjectProvider(MoveTemp(InObjects));
}

void UTNWKDailyLifeSubsystem::SetReactionTable(UTNWKStoryReactionTable* InTable)
{
    ReactionTable = InTable;
    Director.SetReactionRules(InTable != nullptr ? TConstArrayView<FTNWKStoryReactionRule>(InTable->Rules) : TConstArrayView<FTNWKStoryReactionRule>());
}

void UTNWKDailyLifeSubsystem::SetSignificanceSettings(const FTNWKSignificanceSettings& InSettings)
{
    Director.SetSignificanceSettings(InSettings);
}

bool UTNWKDailyLifeSubsystem::RegisterResident(UTNWKResidentComponent* Resident)
{
    return Resident != nullptr && Director.RegisterAgent(Resident);
}

void UTNWKDailyLifeSubsystem::UnregisterResident(UTNWKResidentComponent* Resident)
{
    if (Resident != nullptr)
    {
        Director.UnregisterAgent(Resident);
    }
}

void UTNWKDailyLifeSubsystem::RegisterPlace(UTNWKRoutinePlaceComponent* Place)
{
    if (PlaceRegistry.IsValid())
    {
        PlaceRegistry->Add(Place);
    }
}

void UTNWKDailyLifeSubsystem::UnregisterPlace(UTNWKRoutinePlaceComponent* Place)
{
    if (PlaceRegistry.IsValid())
    {
        PlaceRegistry->Remove(Place);
    }
}

int32 UTNWKDailyLifeSubsystem::PushYield(FName ResidentId, ETNWKYieldReason Reason)
{
    return Director.PushYield(ResidentId, Reason);
}

bool UTNWKDailyLifeSubsystem::PopYield(int32 Token)
{
    return Director.PopYield(Token);
}

void UTNWKDailyLifeSubsystem::SetCoverActive(bool bActive)
{
    Director.SetCoverActive(bActive);
}

void UTNWKDailyLifeSubsystem::FlushStoryChanges()
{
    Director.FlushStoryChanges();
}

bool UTNWKDailyLifeSubsystem::IsOnRoster(FName ResidentId) const
{
    return Director.IsOnRoster(ResidentId);
}

bool UTNWKDailyLifeSubsystem::ShouldPauseAmbientTalk(FName ResidentId) const
{
    return Director.ShouldPauseAmbientTalk(ResidentId);
}

bool UTNWKDailyLifeSubsystem::GetCurrentActivity(FName ResidentId, FTNWKActivityOrder& OutOrder) const
{
    if (const FTNWKActivityOrder* Order = Director.FindCurrentOrder(ResidentId))
    {
        OutOrder = *Order;
        return true;
    }
    return false;
}

ETNWKSignificanceTier UTNWKDailyLifeSubsystem::GetTier(FName ResidentId) const
{
    return Director.GetTier(ResidentId);
}
