#pragma once

#include "CoreMinimal.h"
#include "WorldPartition/DataLayer/DataLayerInstance.h"

class UWorld;

/** Data Layers by asset name (`S_Leaf`, `M_P01_TableCarry`). Called on events, never per frame. */
namespace TNWKWorldDataLayers
{
    const UDataLayerInstance* Find(const UWorld& World, FName LayerName);

    /** False if this map has no such runtime layer. */
    bool SetState(const UWorld& World, FName LayerName, EDataLayerRuntimeState State);

    EDataLayerRuntimeState GetState(const UWorld& World, FName LayerName);

    /** The content bounds of every loaded cell that carries the layer; invalid if none is loaded. */
    FBox GetLoadedBounds(const UWorld& World, FName LayerName);

    /** Every streaming source has everything it asked for (always true outside World Partition). */
    bool IsStreamingComplete(const UWorld& World);
}
