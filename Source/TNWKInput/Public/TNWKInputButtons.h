#pragma once

#include "TNWKInputTuning.h"

/**
 * Turns raw button levels into presses, releases and resolved hold-or-toggle states. Each device family keeps its
 * own toggle, so a hold on the keyboard and a toggle on the controller can live side by side.
 */
class TNWKINPUT_API FTNWKInputButtonTracker
{
public:
    /**
     * Once per frame for every button. StillSeconds is how long the player has given no move input.
     * bOutWentDown says which family's button went down this frame, for device detection.
     */
    void Update(ETNWKInputAction Action, const bool (&bRawDown)[TNWKInputFamilyCount], const FTNWKInputTuning& Tuning, float StillSeconds,
        bool (&bOutWentDown)[TNWKInputFamilyCount]);

    const FTNWKButtonState& Get(ETNWKInputAction Action) const { return Buttons[static_cast<int32>(Action)].State; }

    /**
     * Do nothing for this button until it comes up. Used when the context changes under a held key, so the Escape
     * that closes a menu can't open it again.
     */
    void IgnoreUntilReleased(ETNWKInputAction Action, ETNWKInputFamily Family);
    bool IsIgnored(ETNWKInputAction Action, ETNWKInputFamily Family) const;
    void StopIgnoring(ETNWKInputAction Action, ETNWKInputFamily Family);

    /** True while the raw button is held and not ignored. */
    bool IsHeld(ETNWKInputAction Action, ETNWKInputFamily Family) const;

    /** Switch one toggle off, when the thing being held has finished. */
    void ReleaseToggle(ETNWKInputAction Action);
    void ReleaseAllToggles();

    /** Forget everything, with no release edges. */
    void Reset() { *this = FTNWKInputButtonTracker(); }

private:
    struct FFamilyState
    {
        bool bRaw = false;
        bool bHeld = false;
        bool bIgnore = false;
        bool bToggledOn = false;
    };

    struct FButton
    {
        FFamilyState Families[TNWKInputFamilyCount];
        FTNWKButtonState State;
    };

    FButton Buttons[TNWKInputActionCount];
};
