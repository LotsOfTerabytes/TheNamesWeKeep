// The Names We Keep: unofficial fan concept. Input symbols as data (US-UI-01, DESIGN.md section 4): which outline and
// which printed label stands for a key or a button. Shapes are drawn in-house; colour never identifies an input.

#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"

enum class ETNWKSymbol : uint8
{
    None,
    // DualShock 4.
    Cross,
    Circle,
    Square,
    Triangle,
    /** Rounded bar with a label: L1, R1. */
    Shoulder,
    /** Trigger shape with a label: L2, R2. */
    Trigger,
    /** Stick disc with a label: L3, R3, L, R. */
    Stick,
    /** Small pill with a label: Options, Share. */
    Pill,
    /** Wide rounded pill: Touchpad. */
    Touchpad,
    DPad,
    DPadUp,
    DPadDown,
    DPadLeft,
    DPadRight,
    // Keyboard and mouse.
    KeyCap,
    MouseLeft,
    MouseRight,
    MouseMiddle,
    MouseWheel,
    MouseMove
};

/** One symbol, ready to draw. */
struct TNWKUI_API FTNWKSymbolSpec
{
    ETNWKSymbol Symbol = ETNWKSymbol::None;
    /** Printed on the key, bar, pill or disc. Empty for the shapes that carry their own meaning. */
    FText Label;

    bool IsController() const { return Symbol >= ETNWKSymbol::Cross && Symbol <= ETNWKSymbol::DPadRight; }
    bool IsLabelled() const;
};

namespace TNWKSymbols
{
    /** The symbol for a bound key. An invalid key gives None. */
    TNWKUI_API FTNWKSymbolSpec ForKey(const FKey& Key);

    /**
     * The key's printed label, short enough for a key cap. Letter keys follow the active Windows layout, because Windows
     * reports the letter printed on the key (so W on QWERTY is Z on AZERTY).
     */
    TNWKUI_API FText KeyLabel(const FKey& Key);
}
