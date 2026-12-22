#include "Prompts/TNWKSymbols.h"

#define LOCTEXT_NAMESPACE "TNWKSymbols"

bool FTNWKSymbolSpec::IsLabelled() const
{
    switch (Symbol)
    {
    case ETNWKSymbol::Shoulder:
    case ETNWKSymbol::Trigger:
    case ETNWKSymbol::Stick:
    case ETNWKSymbol::Pill:
    case ETNWKSymbol::Touchpad:
    case ETNWKSymbol::KeyCap:
        return true;
    default:
        return false;
    }
}

namespace TNWKSymbols
{
    FTNWKSymbolSpec ForKey(const FKey& Key)
    {
        FTNWKSymbolSpec Out;
        const auto Is = [&Out](ETNWKSymbol Symbol, const FText& Label = FText()) { Out.Symbol = Symbol; Out.Label = Label; };

        if (!Key.IsValid()) { return Out; }
        if (Key == EKeys::Gamepad_FaceButton_Bottom) { Is(ETNWKSymbol::Cross); }
        else if (Key == EKeys::Gamepad_FaceButton_Right) { Is(ETNWKSymbol::Circle); }
        else if (Key == EKeys::Gamepad_FaceButton_Left) { Is(ETNWKSymbol::Square); }
        else if (Key == EKeys::Gamepad_FaceButton_Top) { Is(ETNWKSymbol::Triangle); }
        else if (Key == EKeys::Gamepad_LeftShoulder) { Is(ETNWKSymbol::Shoulder, INVTEXT("L1")); }
        else if (Key == EKeys::Gamepad_RightShoulder) { Is(ETNWKSymbol::Shoulder, INVTEXT("R1")); }
        else if (Key == EKeys::Gamepad_LeftTrigger || Key == EKeys::Gamepad_LeftTriggerAxis) { Is(ETNWKSymbol::Trigger, INVTEXT("L2")); }
        else if (Key == EKeys::Gamepad_RightTrigger || Key == EKeys::Gamepad_RightTriggerAxis) { Is(ETNWKSymbol::Trigger, INVTEXT("R2")); }
        else if (Key == EKeys::Gamepad_LeftThumbstick) { Is(ETNWKSymbol::Stick, INVTEXT("L3")); }
        else if (Key == EKeys::Gamepad_RightThumbstick) { Is(ETNWKSymbol::Stick, INVTEXT("R3")); }
        else if (Key == EKeys::Gamepad_Left2D || Key == EKeys::Gamepad_LeftX || Key == EKeys::Gamepad_LeftY
            || Key == EKeys::Gamepad_LeftStick_Up || Key == EKeys::Gamepad_LeftStick_Down
            || Key == EKeys::Gamepad_LeftStick_Left || Key == EKeys::Gamepad_LeftStick_Right) { Is(ETNWKSymbol::Stick, INVTEXT("L")); }
        else if (Key == EKeys::Gamepad_Right2D || Key == EKeys::Gamepad_RightX || Key == EKeys::Gamepad_RightY
            || Key == EKeys::Gamepad_RightStick_Up || Key == EKeys::Gamepad_RightStick_Down
            || Key == EKeys::Gamepad_RightStick_Left || Key == EKeys::Gamepad_RightStick_Right) { Is(ETNWKSymbol::Stick, INVTEXT("R")); }
        else if (Key == EKeys::Gamepad_Special_Right) { Is(ETNWKSymbol::Pill, LOCTEXT("Options", "Options")); }
        // The small button left of the touchpad: what a DualShock 4 sends here until the project's own controller layer reads the touchpad (US-ENG-05).
        else if (Key == EKeys::Gamepad_Special_Left) { Is(ETNWKSymbol::Pill, LOCTEXT("Share", "Share")); }
        else if (Key == EKeys::Gamepad_DPad_Up) { Is(ETNWKSymbol::DPadUp); }
        else if (Key == EKeys::Gamepad_DPad_Down) { Is(ETNWKSymbol::DPadDown); }
        else if (Key == EKeys::Gamepad_DPad_Left) { Is(ETNWKSymbol::DPadLeft); }
        else if (Key == EKeys::Gamepad_DPad_Right) { Is(ETNWKSymbol::DPadRight); }
        else if (Key.IsGamepadKey()) { Is(ETNWKSymbol::Pill, Key.GetDisplayName(false)); } // The project's Share key, or a pad this game does not know.
        else if (Key == EKeys::LeftMouseButton) { Is(ETNWKSymbol::MouseLeft); }
        else if (Key == EKeys::RightMouseButton) { Is(ETNWKSymbol::MouseRight); }
        else if (Key == EKeys::MiddleMouseButton) { Is(ETNWKSymbol::MouseMiddle); }
        else if (Key == EKeys::MouseScrollUp || Key == EKeys::MouseScrollDown || Key == EKeys::MouseWheelAxis) { Is(ETNWKSymbol::MouseWheel); }
        else if (Key == EKeys::Mouse2D || Key == EKeys::MouseX || Key == EKeys::MouseY) { Is(ETNWKSymbol::MouseMove); }
        else { Is(ETNWKSymbol::KeyCap, KeyLabel(Key)); }
        return Out;
    }

    FText KeyLabel(const FKey& Key)
    {
        if (!Key.IsValid()) { return LOCTEXT("Unset", "Not set"); }
        if (Key == EKeys::SpaceBar) { return LOCTEXT("Space", "Space"); }
        if (Key == EKeys::LeftShift) { return LOCTEXT("Shift", "Shift"); }
        if (Key == EKeys::RightShift) { return LOCTEXT("RightShift", "Right Shift"); }
        if (Key == EKeys::LeftControl) { return LOCTEXT("Ctrl", "Ctrl"); }
        if (Key == EKeys::RightControl) { return LOCTEXT("RightCtrl", "Right Ctrl"); }
        if (Key == EKeys::LeftAlt) { return LOCTEXT("Alt", "Alt"); }
        if (Key == EKeys::RightAlt) { return LOCTEXT("RightAlt", "Right Alt"); }
        if (Key == EKeys::Escape) { return LOCTEXT("Esc", "Esc"); }
        if (Key == EKeys::Enter) { return LOCTEXT("Enter", "Enter"); }
        if (Key == EKeys::Tab) { return LOCTEXT("Tab", "Tab"); }
        if (Key == EKeys::BackSpace) { return LOCTEXT("Backspace", "Backspace"); }
        if (Key == EKeys::CapsLock) { return LOCTEXT("Caps", "Caps"); }
        if (Key == EKeys::PageUp) { return LOCTEXT("PageUp", "Pg Up"); }
        if (Key == EKeys::PageDown) { return LOCTEXT("PageDown", "Pg Dn"); }
        if (Key == EKeys::Insert) { return LOCTEXT("Insert", "Ins"); }
        if (Key == EKeys::Delete) { return LOCTEXT("Delete", "Del"); }
        if (Key == EKeys::Up) { return LOCTEXT("Up", "Up"); }
        if (Key == EKeys::Down) { return LOCTEXT("Down", "Down"); }
        if (Key == EKeys::Left) { return LOCTEXT("Left", "Left"); }
        if (Key == EKeys::Right) { return LOCTEXT("Right", "Right"); }
        if (Key == EKeys::ThumbMouseButton) { return LOCTEXT("Mouse4", "Mouse 4"); }
        if (Key == EKeys::ThumbMouseButton2) { return LOCTEXT("Mouse5", "Mouse 5"); }
        return Key.GetDisplayName(false);
    }
}

#undef LOCTEXT_NAMESPACE
