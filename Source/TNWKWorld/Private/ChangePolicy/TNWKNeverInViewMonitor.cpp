#include "ChangePolicy/TNWKNeverInViewMonitor.h"

#include "ChangePolicy/TNWKWorldChangeSubsystem.h"
#include "DrawDebugHelpers.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "WorldPartition/DataLayer/DataLayerAsset.h"
#include "WorldPartition/DataLayer/DataLayerInstance.h"
#include "WorldPartition/WorldPartitionRuntimeCellInterface.h"
#include "WorldState/TNWKWorldStateLog.h"

namespace TNWKNeverInView
{
    /** A level's own first streaming isn't a story change. */
    constexpr double SettleSeconds = 3.0;
    constexpr int32 MaxViolations = 1024;

    TAutoConsoleVariable<int32> CVarOverlay(
        TEXT("tnwk.World.NeverInView"),
        0,
        TEXT("1 draws every world change that happened in view as a red box (D-WS-04)."),
        ECVF_Default);
}

UTNWKNeverInViewMonitor* UTNWKNeverInViewMonitor::Get(const UWorld* World)
{
    return World ? World->GetSubsystem<UTNWKNeverInViewMonitor>() : nullptr;
}

bool UTNWKNeverInViewMonitor::ShouldCreateSubsystem(UObject* Outer) const
{
#if UE_BUILD_SHIPPING
    return false;
#else
    return Super::ShouldCreateSubsystem(Outer);
#endif
}

bool UTNWKNeverInViewMonitor::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UTNWKNeverInViewMonitor::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    AddedHandle = FWorldDelegates::LevelAddedToWorld.AddUObject(this, &UTNWKNeverInViewMonitor::HandleLevelAdded);
    RemovingHandle = FWorldDelegates::PreLevelRemovedFromWorld.AddUObject(this, &UTNWKNeverInViewMonitor::HandleLevelRemoving);
}

void UTNWKNeverInViewMonitor::Deinitialize()
{
    FWorldDelegates::LevelAddedToWorld.Remove(AddedHandle);
    FWorldDelegates::PreLevelRemovedFromWorld.Remove(RemovingHandle);
    if (!Violations.IsEmpty())
    {
        WriteCsv(GetDefaultCsvPath());
    }
    Super::Deinitialize();
}

bool UTNWKNeverInViewMonitor::IsWatching() const
{
    const UWorld* World = GetWorld();
    if (!World || !World->HasBegunPlay() || World->GetTimeSeconds() < TNWKNeverInView::SettleSeconds)
    {
        return false;
    }
    const UTNWKWorldChangeSubsystem* Changes = World->GetSubsystem<UTNWKWorldChangeSubsystem>();
    return !Changes || !Changes->IsCovered();
}

bool UTNWKNeverInViewMonitor::ReportChange(FName Subject, const FBox& Bounds, FName Policy)
{
    if (!Bounds.IsValid || !IsWatching())
    {
        return true;
    }
    FTNWKWorldViews Views;
    bool bCut = false;
    TNWKWorldViews::Gather(*GetWorld(), Views, bCut);
    if (!TNWKWorldViews::AnyCanSee(Views, Bounds))
    {
        return true;
    }
    Record(Subject, FString(), Bounds, Policy, Views);
    return false;
}

void UTNWKNeverInViewMonitor::HandleLevelAdded(ULevel* Level, UWorld* World)
{
    if (World == GetWorld())
    {
        CheckLevel(Level, TEXT("LayerAdded"));
    }
}

void UTNWKNeverInViewMonitor::HandleLevelRemoving(ULevel* Level, UWorld* World)
{
    if (World == GetWorld())
    {
        CheckLevel(Level, TEXT("LayerRemoved"));
    }
}

void UTNWKNeverInViewMonitor::CheckLevel(const ULevel* Level, FName Policy)
{
    const IWorldPartitionCell* Cell = Level ? Level->GetWorldPartitionRuntimeCell() : nullptr;
    if (!Cell || Cell->GetDataLayers().IsEmpty() || !IsWatching())
    {
        return;
    }
    FTNWKWorldViews Views;
    bool bCut = false;
    TNWKWorldViews::Gather(*GetWorld(), Views, bCut);
    if (!TNWKWorldViews::AnyCanSee(Views, Cell->GetContentBounds()))
    {
        return;
    }

    FName LayerName = Cell->GetDataLayers()[0];
    for (const UDataLayerInstance* Instance : Cell->GetDataLayerInstances())
    {
        if (Instance && Instance->GetAsset())
        {
            LayerName = Instance->GetAsset()->GetFName();
            break;
        }
    }
    for (const AActor* Actor : Level->Actors)
    {
        const FBox Bounds = Actor ? Actor->GetComponentsBoundingBox(true) : FBox(ForceInit);
        if (Bounds.IsValid && TNWKWorldViews::AnyCanSee(Views, Bounds))
        {
            Record(LayerName, Actor->GetName(), Bounds, Policy, Views);
        }
    }
}

void UTNWKNeverInViewMonitor::Record(FName Subject, const FString& ActorName, const FBox& Bounds, FName Policy, TConstArrayView<FTNWKWorldView> Views)
{
    const UWorld* World = GetWorld();
    double Nearest = TNumericLimits<double>::Max();
    FTNWKNeverInViewViolation Violation;
    for (const FTNWKWorldView& View : Views)
    {
        const double Distance = FMath::Sqrt(Bounds.ComputeSquaredDistanceToPoint(View.Location));
        if (Distance < Nearest)
        {
            Nearest = Distance;
            Violation.Camera = View.Location;
        }
    }
    Violation.Time = World->GetTimeSeconds();
    if (const UTNWKWorldChangeSubsystem* Changes = World->GetSubsystem<UTNWKWorldChangeSubsystem>())
    {
        Violation.Mission = Changes->GetRunningMission();
    }
    Violation.Subject = Subject;
    Violation.Actor = ActorName;
    Violation.DistanceMeters = Nearest / 100.0;
    Violation.Policy = Policy;
    if (Violations.Num() < TNWKNeverInView::MaxViolations)
    {
        Violations.Add(Violation);
    }
    UE_LOG(LogTNWKWorldState, Warning, TEXT("[WLD.NeverInView] %s %s changed in view at %.0f m (%s, D-WS-04)."),
        *Subject.ToString(), *ActorName, Violation.DistanceMeters, *Policy.ToString());

#if ENABLE_DRAW_DEBUG
    if (TNWKNeverInView::CVarOverlay.GetValueOnGameThread() != 0)
    {
        DrawDebugBox(World, Bounds.GetCenter(), Bounds.GetExtent(), FColor::Red, false, 10.0f, 0, 4.0f);
        DrawDebugString(World, Bounds.GetCenter(), Subject.ToString() + TEXT(" ") + ActorName, nullptr, FColor::Red, 10.0f);
    }
#endif
}

FString UTNWKNeverInViewMonitor::GetDefaultCsvPath()
{
    return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("World"), TEXT("NeverInView.csv"));
}

bool UTNWKNeverInViewMonitor::WriteCsv(const FString& Path) const
{
    FString Text = TEXT("time,mission,subject,actor,distance_m,policy,camera_x,camera_y,camera_z\n");
    for (const FTNWKNeverInViewViolation& Violation : Violations)
    {
        Text += FString::Printf(TEXT("%.2f,%s,%s,%s,%.1f,%s,%.0f,%.0f,%.0f\n"), Violation.Time, *Violation.Mission.ToString(),
            *Violation.Subject.ToString(), *Violation.Actor, Violation.DistanceMeters, *Violation.Policy.ToString(),
            Violation.Camera.X, Violation.Camera.Y, Violation.Camera.Z);
    }
    return FFileHelper::SaveStringToFile(Text, *Path);
}
