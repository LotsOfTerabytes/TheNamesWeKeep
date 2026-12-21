#pragma once

#include "Components/ActorComponent.h"
#include "Templates/PimplPtr.h"
#include "WorldPartition/WorldPartitionStreamingSource.h"
#include "TNWKStreamingSourceComponent.generated.h"

class APawn;
class UTNWKStreamingSettings;
enum class ETNWKPreset : uint8;
class UWorldPartitionSubsystem;
struct FTNWKStreamingPrediction;

UCLASS(ClassGroup = World)
class TNWKWORLD_API UTNWKStreamingSourceComponent final : public UActorComponent, public IWorldPartitionStreamingSourceProvider
{
    GENERATED_BODY()

public:
    UTNWKStreamingSourceComponent();
    virtual ~UTNWKStreamingSourceComponent() override;

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
    virtual bool GetStreamingSources(TArray<FWorldPartitionStreamingSource>& Sources) const override;
    virtual const UObject* GetStreamingSourceOwner() const override;

    float GetEffectiveRangeMeters() const;
    void SetStreamingSettings(UTNWKStreamingSettings* InSettings);

#if UE_BUILD_DEVELOPMENT
private:
    TOptional<ETNWKPreset> DevelopmentRangeOverride;
#endif

private:
    const APawn* GetLocalPawn() const;
    float GetEffectiveRangeScale() const;

    UPROPERTY(EditDefaultsOnly, Category = "Streaming")
    TObjectPtr<UTNWKStreamingSettings> Settings;

    TWeakObjectPtr<UWorldPartitionSubsystem> RegisteredSubsystem;
    TWeakObjectPtr<const APawn> TrackedPawn;
    TPimplPtr<FTNWKStreamingPrediction> Prediction;
    FName PrimarySourceName;
    FName PredictiveSourceName;
};
