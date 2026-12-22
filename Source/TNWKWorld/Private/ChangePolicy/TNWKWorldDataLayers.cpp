#include "ChangePolicy/TNWKWorldDataLayers.h"

#include "Engine/Level.h"
#include "Engine/World.h"
#include "WorldPartition/DataLayer/DataLayerAsset.h"
#include "WorldPartition/DataLayer/DataLayerManager.h"
#include "WorldPartition/WorldPartitionRuntimeCellInterface.h"
#include "WorldPartition/WorldPartitionSubsystem.h"

const UDataLayerInstance* TNWKWorldDataLayers::Find(const UWorld& World, FName LayerName)
{
    const UDataLayerManager* Manager = UDataLayerManager::GetDataLayerManager(&World);
    if (!Manager)
    {
        return nullptr;
    }
    for (const UDataLayerInstance* Instance : Manager->GetDataLayerInstances())
    {
        const UDataLayerAsset* Asset = Instance ? Instance->GetAsset() : nullptr;
        if (Asset && Asset->GetFName() == LayerName)
        {
            return Instance;
        }
    }
    return nullptr;
}

bool TNWKWorldDataLayers::SetState(const UWorld& World, FName LayerName, EDataLayerRuntimeState State)
{
    UDataLayerManager* Manager = UDataLayerManager::GetDataLayerManager(&World);
    const UDataLayerInstance* Instance = Manager ? Find(World, LayerName) : nullptr;
    return Instance && Manager->SetDataLayerInstanceRuntimeState(Instance, State);
}

EDataLayerRuntimeState TNWKWorldDataLayers::GetState(const UWorld& World, FName LayerName)
{
    const UDataLayerManager* Manager = UDataLayerManager::GetDataLayerManager(&World);
    const UDataLayerInstance* Instance = Manager ? Find(World, LayerName) : nullptr;
    return Instance ? Manager->GetDataLayerInstanceRuntimeState(Instance) : EDataLayerRuntimeState::Unloaded;
}

FBox TNWKWorldDataLayers::GetLoadedBounds(const UWorld& World, FName LayerName)
{
    FBox Bounds(ForceInit);
    const UDataLayerInstance* Instance = Find(World, LayerName);
    if (!Instance)
    {
        return Bounds;
    }
    for (const ULevel* Level : World.GetLevels())
    {
        const IWorldPartitionCell* Cell = Level ? Level->GetWorldPartitionRuntimeCell() : nullptr;
        if (Cell && Cell->ContainsDataLayer(Instance))
        {
            Bounds += Cell->GetContentBounds();
        }
    }
    return Bounds;
}

bool TNWKWorldDataLayers::IsStreamingComplete(const UWorld& World)
{
    UWorldPartitionSubsystem* Partition = World.GetSubsystem<UWorldPartitionSubsystem>();
    return !Partition || Partition->IsAllStreamingCompleted();
}
