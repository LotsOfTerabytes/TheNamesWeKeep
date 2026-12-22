#pragma once

#include "TNWKInputTypes.h"

/** What a prompt draws for one key. US-UI-01 owns the art; this names it. */
struct FTNWKInputGlyph
{
    /** Stable art ID: DS4.Cross, Pad.FaceBottom, Mouse.Right, Key.E. */
    FName GlyphId;

    /** Text for a drawn key cap, a missing symbol, or a screen reader. New text for the writers to approve. */
    FText Label;

    /** Draw Label on a blank key cap rather than looking for a picture. */
    bool bKeyCap = false;

    bool IsValid() const { return !GlyphId.IsNone(); }
};

struct TNWKINPUT_API FTNWKInputGlyphs
{
    /** Never returns a symbol of another maker: a pad without DualShock 4 symbols gets neutral positions. */
    static FTNWKInputGlyph Find(const FKey& Key, ETNWKGlyphStyle PadStyle);
};
