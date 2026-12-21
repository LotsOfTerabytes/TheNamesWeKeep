#include "Streaming/TNWKStreamingSourceComponent.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Streaming/TNWKStreamingPrediction.h"
#include "Streaming/TNWKStreamingSettings.h"
#include "TNWKPresetSubsystem.h"
#include "WorldPartition/WorldPartitionSubsystem.h"

UTNWKStreamingSourceComponent::UTNWKStreamingSourceComponent()
    : Prediction(MakePimpl<FTNWKStreamingPrediction>())
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
    PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

UTNWKStreamingSourceComponent::~UTNWKStreamingSourceComponent() = default;

void UTNWKStreamingSourceComponent::BeginPlay()
{
    Super::BeginPlay();
    const APlayerController* Controller = Cast<APlayerController>(GetOwner());
    UWorld* World = GetWorld();
    if (!Controller || !Controller->IsLocalController() || !World || !World->IsPartitionedWorld())
    {
        return;
    }

    if (UWorldPartitionSubsystem* Partition = World->GetSubsystem<UWorldPartitionSubsystem>())
    {
        PrimarySourceName = FName(*(Controller->GetName() + TEXT("_TNWKPlayer")));
        PredictiveSourceName = FName(*(Controller->GetName() + TEXT("_TNWKLead")));
        Partition->RegisterStreamingSourceProvider(this);
        RegisteredSubsystem = Partition;
#if UE_BUILD_DEVELOPMENT
        FString Profile;
        if (FParse::Value(FCommandLine::Get(), TEXT("TNWKStreamingRange="), Profile))
        {
            if (Profile.Equals(TEXT("Lowest"), ESearchCase::IgnoreCase))
            {
                DevelopmentRangeOverride = ETNWKPreset::Lowest;
            }
            else if (Profile.Equals(TEXT("Laptop"), ESearchCase::IgnoreCase))
            {
                DevelopmentRangeOverride = ETNWKPreset::Laptop;
            }
            else if (Profile.Equals(TEXT("High"), ESearchCase::IgnoreCase))
            {
                DevelopmentRangeOverride = ETNWKPreset::High;
            }
        }
#endif
        SetComponentTickEnabled(true);
    }
}

void UTNWKStreamingSourceComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (UWorldPartitionSubsystem* Partition = RegisteredSubsystem.Get())
    {
        Partition->UnregisterStreamingSourceProvider(this);
        RegisteredSubsystem.Reset();
    }
    SetComponentTickEnabled(false);
    TrackedPawn.Reset();
    *Prediction = {};
    Super::EndPlay(EndPlayReason);
}

void UTNWKStreamingSourceComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    const APawn* Pawn = GetLocalPawn();
    if (Pawn != TrackedPawn.Get())
    {
        *Prediction = {};
        TrackedPawn = Pawn;
    }
    if (Pawn)
    {
        Prediction->Advance(Pawn->GetVelocity(), DeltaTime);
    }
}

const APawn* UTNWKStreamingSourceComponent::GetLocalPawn() const
{
    const APlayerController* Controller = Cast<APlayerController>(GetOwner());
    return Controller && Controller->IsLocalController() ? Controller->GetPawn() : nullptr;
}

float UTNWKStreamingSourceComponent::GetEffectiveRangeScale() const
{
    ETNWKPreset Preset = ETNWKPreset::Laptop;
    if (const UGameInstance* Instance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr)
    {
        if (const UTNWKPresetSubsystem* Presets = Instance->GetSubsystem<UTNWKPresetSubsystem>())
        {
            Preset = Presets->GetCurrentPreset();
        }
    }

#if UE_BUILD_DEVELOPMENT
    // QA can change only the world radius while Iris Xe keeps Laptop rendering.
    Preset = DevelopmentRangeOverride.Get(Preset);
#endif
    return Settings ? Settings->GetRangeScale(Preset) : UTNWKStreamingSettings::DefaultRangeScale(Preset);
}

void UTNWKStreamingSourceComponent::SetStreamingSettings(UTNWKStreamingSettings* InSettings)
{
    Settings = InSettings;
}

float UTNWKStreamingSourceComponent::GetEffectiveRangeMeters() const
{
    return GetEffectiveRangeScale() * UTNWKStreamingSettings::MainGridRangeMeters;
}

bool UTNWKStreamingSourceComponent::GetStreamingSources(TArray<FWorldPartitionStreamingSource>& Sources) const
{
    const APlayerController* Controller = Cast<APlayerController>(GetOwner());
    if (!Controller || !RegisteredSubsystem.IsValid())
    {
        return false;
    }

    FVector ViewLocation;
    FRotator ViewRotation;
    Controller->GetPlayerViewPoint(ViewLocation, ViewRotation);
    const APawn* Pawn = GetLocalPawn();
    const FVector Anchor = Pawn ? Pawn->GetActorLocation() : ViewLocation;

    const float Scale = GetEffectiveRangeScale();
    FWorldPartitionStreamingSource& Player = Sources.Emplace_GetRef(
        PrimarySourceName, Anchor, ViewRotation, EStreamingSourceTargetState::Activated,
        false, EStreamingSourcePriority::Default, false);
    Player.Shapes.AddDefaulted_GetRef().LoadingRangeScale = Scale;

    if (Pawn && Pawn == TrackedPawn.Get() && Prediction->bActive)
    {
        FWorldPartitionStreamingSource& Lead = Sources.Emplace_GetRef(
            PredictiveSourceName, Anchor + Prediction->LeadOffset(), Prediction->SmoothedVelocity.Rotation(),
            EStreamingSourceTargetState::Loaded, false, EStreamingSourcePriority::High, false);
        Lead.Shapes.AddDefaulted_GetRef().LoadingRangeScale = Scale;
    }
    return true;
}

const UObject* UTNWKStreamingSourceComponent::GetStreamingSourceOwner() const
{
    return GetOwner();
}
