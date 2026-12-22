#pragma once

#include "CoreMinimal.h"
#include "UObject/NameTypes.h"

enum class ETNWKPreset : uint8;

/**
 * Which foliage instances a preset keeps (US-WLD-05): Lowest 40%, Laptop 60%, High 100%, by a stable hash of the
 * instance's position to 1 cm and its species, so a lower preset always keeps a subset of a higher one's plants. Used
 * by the foliage bake, which sorts by the hash, and by grey-box scatter.
 */
namespace TNWKFoliageDensity
{
    TNWKWORLD_API uint64 HashInstance(const FVector& Location, FName Species);
    TNWKWORLD_API float GetDensity(ETNWKPreset Preset);

    /** Sorts by the hash; ties break on position, so equal input always gives equal output. */
    TNWKWORLD_API void SortByHash(TArray<FTransform>& Instances, FName Species);

    /** How many of a sorted list a preset keeps. */
    TNWKWORLD_API int32 GetKeptCount(int32 Total, ETNWKPreset Preset);
}
