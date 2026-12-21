#pragma once

#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "TNWKValleyTraversal.generated.h"

class UCameraComponent;

UCLASS()
class TNWKWORLD_API ATNWKValleyTraversalPawn final : public APawn
{
    GENERATED_BODY()

public:
    ATNWKValleyTraversalPawn();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual FVector GetVelocity() const override;

private:
    void SampleArrival(const FVector& Sample, double Distance);
    void Finish(bool bCompleted, const FString& Reason = FString());

    FString ReportPath;
    bool bExitWhenFinished = false;
    bool bCurved = false;
    bool bRunning = false;
    float PreparationSeconds = 0.f;
    double DistanceCentimeters = 0.0;
    double NextSampleCentimeters = 0.0;
    int32 FloorSamples = 0;
    int32 MissingFloorSamples = 0;
    int32 DetailArrivalSamples = 0;
    int32 MissingDetailArrivalSamples = 0;
    float StreamingRangeMeters = 0.f;
    double RouteStartSeconds = 0.0;
    double PreviousFrameSeconds = 0.0;
    float WorstFrameMilliseconds = 0.f;
    FVector TravelVelocity = FVector::ZeroVector;
};

UCLASS()
class TNWKWORLD_API ATNWKValleyProxyGameMode final : public AGameModeBase
{
    GENERATED_BODY()

public:
    ATNWKValleyProxyGameMode();
    virtual void PostLogin(APlayerController* NewPlayer) override;
    virtual UClass* GetDefaultPawnClassForController_Implementation(AController* InController) override;
};
