// The Names We Keep: unofficial fan concept. Which parts of the outdoors are heard, and how strongly (US-AUD-01).
#pragma once

#include "CoreMinimal.h"
#include "Soundscape/TNWKSoundscapeTypes.h"

struct FTNWKSoundscapeMix
{
    static constexpr int32 LayerCount = static_cast<int32>(ETNWKSoundLayer::Count);

    /** 0 to 1. For a layer of single calls it is also how often they come. */
    float Gain[LayerCount] = {};
    /** 0 out of doors, 1 behind walls. */
    float Muffle = 0.f;

    float& operator[](ETNWKSoundLayer Layer) { return Gain[static_cast<int32>(Layer)]; }
    float operator[](ETNWKSoundLayer Layer) const { return Gain[static_cast<int32>(Layer)]; }
};

namespace TNWKSoundscapeModel
{
    FTNWKSoundscapeMix Resolve(const FTNWKSoundscapeContext& Context);
}
