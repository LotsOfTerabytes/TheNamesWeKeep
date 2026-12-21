#include "Streaming/TNWKValleyAuthoring.h"

#if WITH_EDITOR
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Streaming/TNWKStreamingSettings.h"
#include "UObject/UnrealType.h"
#include "WorldPartition/HLOD/HLODLayer.h"
#include "WorldPartition/RuntimeHashSet/RuntimePartitionLHGrid.h"
#include "WorldPartition/RuntimeHashSet/WorldPartitionRuntimeHashSet.h"
#include "WorldPartition/WorldPartition.h"

DEFINE_LOG_CATEGORY_STATIC(LogTNWKValleyAuthoring, Log, All);

namespace
{
    const FName MainGridName(TEXT("Grid_Main"));
    const FVector GridOrigin(-200000.0, -150000.0, 0.0);

    bool ConfigureGrid(URuntimePartitionLHGrid& Grid, FName Name, uint32 CellSize, int32 LoadingRange)
    {
        const UClass* Class = Grid.GetClass();
        const FUInt32Property* Cell = FindFProperty<FUInt32Property>(Class, TEXT("CellSize"));
        const FStructProperty* Origin = FindFProperty<FStructProperty>(Class, TEXT("Origin"));
        const FBoolProperty* TwoDimensional = FindFProperty<FBoolProperty>(Class, TEXT("bIs2D"));
        if (!Cell || !Origin || Origin->Struct != TBaseStructure<FVector>::Get() || !TwoDimensional)
        {
            UE_LOG(LogTNWKValleyAuthoring, Error, TEXT("The pinned UE LHGrid property types changed."));
            return false;
        }

        Grid.Modify();
        Grid.Name = Name;
        Grid.LoadingRange = LoadingRange;
        Grid.BoundsMethod = ERuntimePartitionCellBoundsMethod::UseCellBounds;
        *Cell->ContainerPtrToValuePtr<uint32>(&Grid) = CellSize;
        *Origin->ContainerPtrToValuePtr<FVector>(&Grid) = GridOrigin;
        TwoDimensional->SetPropertyValue_InContainer(&Grid, true);
        return true;
    }
}
#endif

bool UTNWKValleyAuthoring::ConfigureProxyPartition(UWorld* World, UHLODLayer* Merged, UHLODLayer* Distant)
{
#if WITH_EDITOR
    if (!World || World->WorldType != EWorldType::Editor || !World->GetWorldPartition() || !Merged || !Distant)
    {
        UE_LOG(LogTNWKValleyAuthoring, Error, TEXT("Create and open a partitioned editor world before configuring the proxy."));
        return false;
    }

    UWorldPartition* Partition = World->GetWorldPartition();
    UWorldPartitionRuntimeHashSet* HashSet = Cast<UWorldPartitionRuntimeHashSet>(Partition->RuntimeHash);
    const FArrayProperty* Property = HashSet
        ? FindFProperty<FArrayProperty>(HashSet->GetClass(), TEXT("RuntimePartitions")) : nullptr;
    const FStructProperty* Inner = Property ? CastField<FStructProperty>(Property->Inner) : nullptr;
    if (!Inner || Inner->Struct->GetFName() != TEXT("RuntimePartitionDesc") ||
        Inner->Struct->GetStructureSize() != sizeof(FRuntimePartitionDesc))
    {
        UE_LOG(LogTNWKValleyAuthoring, Error, TEXT("The proxy needs the pinned UE Runtime Hash Set."));
        return false;
    }

    TArray<FRuntimePartitionDesc>& Partitions = *Property->ContainerPtrToValuePtr<TArray<FRuntimePartitionDesc>>(HashSet);
    URuntimePartitionLHGrid* MainGrid = Partitions.Num() == 1
        ? Cast<URuntimePartitionLHGrid>(Partitions[0].MainLayer.Get()) : nullptr;
    if (!MainGrid)
    {
        UE_LOG(LogTNWKValleyAuthoring, Error, TEXT("Expected the single stock LHGrid partition of a fresh map."));
        return false;
    }

    World->GetWorldSettings()->Modify();
    Partition->Modify();
    HashSet->Modify();
    if (!ConfigureGrid(*MainGrid, MainGridName,
        static_cast<uint32>(UTNWKStreamingSettings::MainCellSizeMeters * 100.f),
        static_cast<int32>(UTNWKStreamingSettings::MainGridRangeMeters * 100.f)))
    {
        return false;
    }

    URuntimePartitionLHGrid* NearGrid = Cast<URuntimePartitionLHGrid>(MainGrid->CreateHLODRuntimePartition(0));
    URuntimePartitionLHGrid* FarGrid = NearGrid
        ? Cast<URuntimePartitionLHGrid>(NearGrid->CreateHLODRuntimePartition(1)) : nullptr;
    if (!NearGrid || !FarGrid || !ConfigureGrid(*NearGrid, Merged->GetFName(), 51200, 200000) ||
        !ConfigureGrid(*FarGrid, Distant->GetFName(), 102400, 800000))
    {
        return false;
    }

    FRuntimePartitionDesc& Main = Partitions[0];
    Main.Name = MainGridName;
    Main.HLODSetups.Reset(2);
    for (const TPair<URuntimePartitionLHGrid*, UHLODLayer*> Pair :
        {TPair<URuntimePartitionLHGrid*, UHLODLayer*>(NearGrid, Merged), {FarGrid, Distant}})
    {
        FRuntimePartitionHLODSetup& Setup = Main.HLODSetups.AddDefaulted_GetRef();
        Setup.Name = Pair.Value->GetFName();
        Setup.HLODLayers.Add(Pair.Value);
        Setup.PartitionLayer = Pair.Key;
        Setup.bIsSpatiallyLoaded = true;
    }

    Partition->SetDefaultHLODLayer(Merged);
    Partition->SetEnableStreaming(true);
    World->MarkPackageDirty();
    return true;
#else
    return false;
#endif
}
