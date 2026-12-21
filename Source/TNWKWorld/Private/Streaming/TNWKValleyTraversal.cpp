#include "Streaming/TNWKValleyTraversal.h"

#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Math/UnrealMathUtility.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Preview/TNWKMercyPreviewPawn.h"
#include "Serialization/JsonSerializer.h"
#include "Streaming/TNWKStreamingProbeController.h"
#include "Streaming/TNWKStreamingSettings.h"
#include "Streaming/TNWKStreamingSourceComponent.h"
#include "WorldPartition/WorldPartition.h"
#include "WorldPartition/WorldPartitionRuntimeCell.h"
#include "WorldPartition/WorldPartitionRuntimeHash.h"
#include "WorldPartition/WorldPartitionSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogTNWKValley, Log, All);

namespace
{
    constexpr double SpeedCentimetersPerSecond = 2000.0;
    constexpr double StraightLength = 300000.0;
    constexpr double CurveLength = 250000.0;
    constexpr double CurveRadius = 100000.0;
    constexpr double SampleSpacing = 3200.0;
    constexpr float DetailRadiusMeters = 150.f;
    constexpr float MaximumInitialWait = 15.f;

    FString RouteArgument()
    {
        FString Route;
#if !UE_BUILD_SHIPPING
        FParse::Value(FCommandLine::Get(), TEXT("TNWKValleyRoute="), Route);
#endif
        return Route;
    }

    FVector RouteLocation(bool bCurved, double Distance, FVector& Direction)
    {
        if (!bCurved)
        {
            Direction = FVector::ForwardVector;
            return FVector(-150000.0 + Distance, -60000.0, 200.0);
        }

        // Distance along a circle is radius times angle, so the curve runs at the same speed as the straight.
        const double Angle = Distance / CurveRadius - 1.25;
        Direction = FVector(FMath::Cos(Angle), -FMath::Sin(Angle), 0.0);
        return FVector(CurveRadius * FMath::Sin(Angle), 10000.0 + CurveRadius * FMath::Cos(Angle), 200.0);
    }
}

ATNWKValleyTraversalPawn::ATNWKValleyTraversalPawn()
{
    PrimaryActorTick.bCanEverTick = true;
    USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("RouteRoot"));
    SetRootComponent(Root);
    UCameraComponent* Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("RouteCamera"));
    Camera->SetupAttachment(Root);
    Camera->SetRelativeRotation(FRotator(-5.f, 0.f, 0.f));
}

void ATNWKValleyTraversalPawn::BeginPlay()
{
    Super::BeginPlay();
    bCurved = RouteArgument().Equals(TEXT("Curve"), ESearchCase::IgnoreCase);
#if !UE_BUILD_SHIPPING
    FParse::Value(FCommandLine::Get(), TEXT("TNWKValleyRouteReport="), ReportPath);
    bExitWhenFinished = FParse::Param(FCommandLine::Get(), TEXT("TNWKValleyRouteExit"));
    if (ReportPath.IsEmpty())
    {
        ReportPath = FPaths::Combine(FPaths::ProjectSavedDir(), FString::Printf(TEXT("TNWKValley_%s.json"), bCurved ? TEXT("Curve") : TEXT("Straight")));
    }
    else
    {
        ReportPath = FPaths::ConvertRelativePathToFull(ReportPath);
    }
#endif
    FVector Direction;
    const FVector Start = RouteLocation(bCurved, 0.0, Direction);
    SetActorLocationAndRotation(Start, Direction.Rotation(), false, nullptr, ETeleportType::TeleportPhysics);
    UE_LOG(LogTNWKValley, Display, TEXT("Valley route %s staged at 20 m/s"), bCurved ? TEXT("Curve") : TEXT("Straight"));
}

void ATNWKValleyTraversalPawn::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!bRunning)
    {
        PreparationSeconds += DeltaSeconds;
        const UWorldPartitionSubsystem* Partition = GetWorld()->GetSubsystem<UWorldPartitionSubsystem>();
        const AController* RouteController = GetController();
        const UTNWKStreamingSourceComponent* Source = RouteController
            ? RouteController->FindComponentByClass<UTNWKStreamingSourceComponent>() : nullptr;
        if (Source)
        {
            StreamingRangeMeters = Source->GetEffectiveRangeMeters();
        }
        if (!Partition || !GetWorld()->IsPartitionedWorld() || !Source || !Partition->IsStreamingCompleted(Source))
        {
            if (PreparationSeconds >= MaximumInitialWait)
            {
                Finish(false, FString::Printf(TEXT("Starting cells not ready after %.1f seconds."), PreparationSeconds));
            }
            return;
        }

        bRunning = true;
        RouteStartSeconds = FPlatformTime::Seconds();
        PreviousFrameSeconds = RouteStartSeconds;
        UE_LOG(LogTNWKValley, Display, TEXT("Valley route started; base range %.0f m"), StreamingRangeMeters);
        return;
    }

    const double Length = bCurved ? CurveLength : StraightLength;
    DistanceCentimeters = FMath::Min(Length, DistanceCentimeters + SpeedCentimetersPerSecond * DeltaSeconds);
    const double Now = FPlatformTime::Seconds();
    WorstFrameMilliseconds = FMath::Max(WorstFrameMilliseconds, static_cast<float>((Now - PreviousFrameSeconds) * 1000.0));
    PreviousFrameSeconds = Now;

    FVector Direction;
    const FVector Position = RouteLocation(bCurved, DistanceCentimeters, Direction);
    TravelVelocity = Direction * SpeedCentimetersPerSecond;
    SetActorLocationAndRotation(Position, Direction.Rotation(), false, nullptr, ETeleportType::TeleportPhysics);

    // Check each route station on the first game-thread tick that reaches it.
    while (NextSampleCentimeters <= DistanceCentimeters)
    {
        FVector SampleDirection;
        const FVector Sample = RouteLocation(bCurved, NextSampleCentimeters, SampleDirection);
        SampleArrival(Sample, NextSampleCentimeters);
        NextSampleCentimeters += SampleSpacing;
    }

    if (DistanceCentimeters >= Length)
    {
        if (!FMath::IsNearlyEqual(NextSampleCentimeters - SampleSpacing, Length))
        {
            SampleArrival(Position, Length);
        }
        Finish(true);
    }
}

void ATNWKValleyTraversalPawn::SampleArrival(const FVector& Sample, double Distance)
{
    FHitResult Hit;
    const FCollisionQueryParams Params(SCENE_QUERY_STAT(TNWKValleyRouteFloor), false, this);
    const bool bFloorPresent = GetWorld()->LineTraceSingleByChannel(
        Hit, Sample, Sample - FVector(0.0, 0.0, 600.0), ECC_Visibility, Params);
    ++FloorSamples;
    if (!bFloorPresent)
    {
        ++MissingFloorSamples;
        UE_LOG(LogTNWKValley, Warning, TEXT("Valley route floor missing at %.0f m"), Distance / 100.0);
    }

    // Count real cooked detail cells so an empty result cannot qualify as activated.
    // Floor collision is sampled separately to catch a gap within otherwise present cells.
    const UWorldPartition* Partition = GetWorld()->GetWorldPartition();
    bool bFoundDetail = false;
    bool bAllDetailActivated = true;
    if (Partition && Partition->RuntimeHash)
    {
        FWorldPartitionStreamingQuerySource Query(Partition->GetInstanceTransform().InverseTransformPosition(Sample));
        Query.bUseGridLoadingRange = false;
        Query.Radius = DetailRadiusMeters * 100.f;
        Query.TargetGrids.Add(FName(TEXT("Grid_Main")));
        Partition->RuntimeHash->ForEachStreamingCellsQuery(Query,
            [&bFoundDetail, &bAllDetailActivated](const UWorldPartitionRuntimeCell* Cell)
            {
                if (Cell->IsSpatiallyLoaded() && !Cell->GetIsHLOD())
                {
                    bFoundDetail = true;
                    bAllDetailActivated &= Cell->GetCurrentState() == EWorldPartitionRuntimeCellState::Activated;
                }
                return true;
            });
    }
    ++DetailArrivalSamples;
    if (!bFoundDetail || !bAllDetailActivated)
    {
        ++MissingDetailArrivalSamples;
        UE_LOG(LogTNWKValley, Warning, TEXT("Valley detail not activated at %.0f m"), Distance / 100.0);
    }
}

void ATNWKValleyTraversalPawn::Finish(bool bCompleted, const FString& Reason)
{
    TravelVelocity = FVector::ZeroVector;
    SetActorTickEnabled(false);
    const TCHAR* Route = bCurved ? TEXT("Curve") : TEXT("Straight");
    const double Length = bCurved ? CurveLength : StraightLength;
    if (bCompleted)
    {
        UE_LOG(LogTNWKValley, Display,
            TEXT("Valley route complete: route=%s distance_m=%.0f floor_samples=%d missing_floor=%d detail_samples=%d missing_detail=%d worst_game_frame_ms=%.3f"),
            Route, DistanceCentimeters / 100.0, FloorSamples, MissingFloorSamples, DetailArrivalSamples,
            MissingDetailArrivalSamples, WorstFrameMilliseconds);
    }
    else
    {
        UE_LOG(LogTNWKValley, Error, TEXT("Valley route failed: %s"), *Reason);
    }

    bool bSaved = true;
    if (!ReportPath.IsEmpty())
    {
        TSharedRef<FJsonObject> Report = MakeShared<FJsonObject>();
        Report->SetNumberField(TEXT("schemaVersion"), 1);
        Report->SetStringField(TEXT("route"), Route);
        Report->SetStringField(TEXT("status"), bCompleted ? TEXT("completed") : TEXT("failed"));
        Report->SetStringField(TEXT("reason"), Reason);
        Report->SetStringField(TEXT("scope"), TEXT("development-diagnostics"));
        Report->SetNumberField(TEXT("expectedDistanceMeters"), Length / 100.0);
        Report->SetNumberField(TEXT("distanceMeters"), DistanceCentimeters / 100.0);
        Report->SetNumberField(TEXT("commandedSpeedMetersPerSecond"), SpeedCentimetersPerSecond / 100.0);
        Report->SetNumberField(TEXT("streamingRangeMeters"), StreamingRangeMeters);
        Report->SetNumberField(TEXT("preparationSeconds"), PreparationSeconds);
        Report->SetNumberField(TEXT("elapsedRouteSeconds"), bRunning ? FPlatformTime::Seconds() - RouteStartSeconds : 0.0);
        Report->SetNumberField(TEXT("floorSamples"), FloorSamples);
        Report->SetNumberField(TEXT("missingFloorSamples"), MissingFloorSamples);
        Report->SetNumberField(TEXT("detailArrivalSamples"), DetailArrivalSamples);
        Report->SetNumberField(TEXT("missingDetailArrivalSamples"), MissingDetailArrivalSamples);
        Report->SetNumberField(TEXT("detailArrivalRadiusMeters"), DetailRadiusMeters);
        Report->SetNumberField(TEXT("worstGameFrameMs"), WorstFrameMilliseconds);

        FString Text;
        const FString Destination = FPaths::ConvertRelativePathToFull(ReportPath);
        bSaved = FJsonSerializer::Serialize(Report, TJsonWriterFactory<>::Create(&Text)) &&
            IFileManager::Get().MakeDirectory(*FPaths::GetPath(Destination), true) &&
            FFileHelper::SaveStringToFile(Text, *Destination, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
        if (!bSaved)
        {
            UE_LOG(LogTNWKValley, Error, TEXT("Could not write valley route report '%s'."), *Destination);
        }
    }

    if (bExitWhenFinished)
    {
        const bool bDiagnosticsPass = bCompleted && bSaved && MissingDetailArrivalSamples == 0 && MissingFloorSamples == 0;
        FPlatformMisc::RequestExitWithStatus(false, bDiagnosticsPass ? 0 : 1, TEXT("TNWKValleyTraversalPawn"));
    }
}

FVector ATNWKValleyTraversalPawn::GetVelocity() const
{
    return TravelVelocity;
}

ATNWKValleyProxyGameMode::ATNWKValleyProxyGameMode()
{
    DefaultPawnClass = ATNWKMercyPreviewPawn::StaticClass();
    PlayerControllerClass = ATNWKStreamingProbeController::StaticClass();
}

void ATNWKValleyProxyGameMode::PostLogin(APlayerController* NewPlayer)
{
    Super::PostLogin(NewPlayer);

    constexpr TCHAR SettingsPath[] = TEXT("/Game/World/Prototype/DA_StreamingSettings.DA_StreamingSettings");
    UTNWKStreamingSourceComponent* Source = NewPlayer
        ? NewPlayer->FindComponentByClass<UTNWKStreamingSourceComponent>() : nullptr;
    if (Source)
    {
        Source->SetStreamingSettings(LoadObject<UTNWKStreamingSettings>(nullptr, SettingsPath));
        UE_LOG(LogTNWKValley, Display, TEXT("Mercy Valley streaming radius %.0f m"), Source->GetEffectiveRangeMeters());
    }
}

UClass* ATNWKValleyProxyGameMode::GetDefaultPawnClassForController_Implementation(AController* InController)
{
    const FString Route = RouteArgument();
    if (Route.Equals(TEXT("Straight"), ESearchCase::IgnoreCase) || Route.Equals(TEXT("Curve"), ESearchCase::IgnoreCase))
    {
        return ATNWKValleyTraversalPawn::StaticClass();
    }
    return Super::GetDefaultPawnClassForController_Implementation(InController);
}
