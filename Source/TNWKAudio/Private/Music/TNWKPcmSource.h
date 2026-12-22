// The Names We Keep: unofficial fan concept. Something that makes stereo sound on the audio thread.
#pragma once

#include "CoreMinimal.h"

class ITNWKPcmSource
{
public:
    virtual ~ITNWKPcmSource() = default;
    /** Fills Frames pairs of interleaved 16-bit samples at 48 kHz. Never blocks for long and never allocates. */
    virtual void RenderPcm(int16* Out, int32 Frames) = 0;
};
