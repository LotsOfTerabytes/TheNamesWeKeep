#pragma once

#include "GameFramework/Actor.h"
#include "TNWKDataLayerToggleProbe.generated.h"

class FJsonObject;
class FJsonValue;
class UDataLayerAsset;
class UDataLayerInstance;
class UDataLayerManager;
class UWorldPartitionSubsystem;

/** Standalone test actor for the runtime Data Layer in the partitioned valley proxy. */
UCLASS()
class TNWKWORLD_API ATNWKDataLayerToggleProbe final : public AActor
{
    GENERATED_BODY()

public:
    ATNWKDataLayerToggleProbe();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

private:
#if !UE_BUILD_SHIPPING
    bool LoadReference(const FString& Path);
    void RequestNextTransition();
    bool GatherActorIds(TArray<FString>& Ids) const;
    void Finish(const FString& Failure = FString());

    TWeakObjectPtr<UDataLayerManager> Manager;
    TWeakObjectPtr<const UDataLayerInstance> Layer;
    TWeakObjectPtr<UWorldPartitionSubsystem> Partition;
    TArray<TSharedPtr<FJsonValue>> Samples;
    TArray<TSharedPtr<FJsonValue>> Reference;
    TArray<FString> ActivatedIds;
    FString ReportPath;
    int32 WaitedFrames = 0;
    double DeadlineSeconds = 0.0;
    bool bActivating = false;
#endif

    UPROPERTY(EditInstanceOnly, Category = "Streaming Probe")
    TSoftObjectPtr<UDataLayerAsset> DataLayer;
};
