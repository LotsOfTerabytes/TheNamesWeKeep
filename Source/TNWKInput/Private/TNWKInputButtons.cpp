#include "TNWKInputButtons.h"

#include "TNWKInputActionRegistry.h"

namespace TNWKInputButtonsPrivate
{
    /** Changing direction on the keys passes through still, so a toggled run survives a short gap. */
    constexpr float StillSecondsToStop = 0.3f;
}

void FTNWKInputButtonTracker::Update(ETNWKInputAction Action, const bool (&bRawDown)[TNWKInputFamilyCount], const FTNWKInputTuning& Tuning,
    float StillSeconds, bool (&bOutWentDown)[TNWKInputFamilyCount])
{
    const FTNWKInputActionInfo& Info = FTNWKInputActionRegistry::GetInfo(Action);
    FButton& Button = Buttons[static_cast<int32>(Action)];
    const bool bWasDown = Button.State.bDown;
    bool bDown = false;

    for (int32 Index = 0; Index < TNWKInputFamilyCount; ++Index)
    {
        FFamilyState& Family = Button.Families[Index];
        bOutWentDown[Index] = bRawDown[Index] && !Family.bRaw;
        Family.bRaw = bRawDown[Index];

        const bool bHeld = Family.bRaw && !Family.bIgnore;
        const bool bPressed = bHeld && !Family.bHeld;
        Family.bHeld = bHeld;

        if (Info.bCanToggle && Tuning.GetHoldMode(Action, static_cast<ETNWKInputFamily>(Index)) == ETNWKHoldMode::Toggle)
        {
            if (bPressed)
            {
                Family.bToggledOn = !Family.bToggledOn;
            }
            else if (Info.bEndsWhenStill && StillSeconds > TNWKInputButtonsPrivate::StillSecondsToStop)
            {
                Family.bToggledOn = false;
            }
            bDown |= Family.bToggledOn;
        }
        else
        {
            Family.bToggledOn = false;
            bDown |= bHeld;
        }
    }

    Button.State.bDown = bDown;
    Button.State.bPressed = bDown && !bWasDown;
    Button.State.bReleased = !bDown && bWasDown;
}

void FTNWKInputButtonTracker::IgnoreUntilReleased(ETNWKInputAction Action, ETNWKInputFamily Family)
{
    Buttons[static_cast<int32>(Action)].Families[static_cast<int32>(Family)].bIgnore = true;
}

bool FTNWKInputButtonTracker::IsIgnored(ETNWKInputAction Action, ETNWKInputFamily Family) const
{
    return Buttons[static_cast<int32>(Action)].Families[static_cast<int32>(Family)].bIgnore;
}

void FTNWKInputButtonTracker::StopIgnoring(ETNWKInputAction Action, ETNWKInputFamily Family)
{
    Buttons[static_cast<int32>(Action)].Families[static_cast<int32>(Family)].bIgnore = false;
}

bool FTNWKInputButtonTracker::IsHeld(ETNWKInputAction Action, ETNWKInputFamily Family) const
{
    return Buttons[static_cast<int32>(Action)].Families[static_cast<int32>(Family)].bHeld;
}

void FTNWKInputButtonTracker::ReleaseToggle(ETNWKInputAction Action)
{
    for (FFamilyState& Family : Buttons[static_cast<int32>(Action)].Families)
    {
        Family.bToggledOn = false;
    }
}

void FTNWKInputButtonTracker::ReleaseAllToggles()
{
    for (FButton& Button : Buttons)
    {
        for (FFamilyState& Family : Button.Families)
        {
            Family.bToggledOn = false;
        }
    }
}
