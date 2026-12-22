#include "TNWKInputGlyphs.h"

#include "TNWKInputActionRegistry.h"

#define LOCTEXT_NAMESPACE "TNWK.InputGlyphs"

namespace TNWKInputGlyphsPrivate
{
    struct FEntry
    {
        FKey Key;
        FName DualShockId;
        FText DualShockLabel;
        FName GenericId;
        FText GenericLabel;
    };

    const TArray<FEntry>& GetPadEntries()
    {
        static const TArray<FEntry> Entries = {
            { EKeys::Gamepad_FaceButton_Bottom, "DS4.Cross", LOCTEXT("Cross", "Cross"), "Pad.FaceBottom", LOCTEXT("FaceBottom", "Lower button") },
            { EKeys::Gamepad_FaceButton_Right, "DS4.Circle", LOCTEXT("Circle", "Circle"), "Pad.FaceRight", LOCTEXT("FaceRight", "Right button") },
            { EKeys::Gamepad_FaceButton_Left, "DS4.Square", LOCTEXT("Square", "Square"), "Pad.FaceLeft", LOCTEXT("FaceLeft", "Left button") },
            { EKeys::Gamepad_FaceButton_Top, "DS4.Triangle", LOCTEXT("Triangle", "Triangle"), "Pad.FaceTop", LOCTEXT("FaceTop", "Upper button") },
            { EKeys::Gamepad_LeftShoulder, "DS4.L1", LOCTEXT("L1", "L1"), "Pad.L1", LOCTEXT("LeftShoulder", "Left shoulder") },
            { EKeys::Gamepad_RightShoulder, "DS4.R1", LOCTEXT("R1", "R1"), "Pad.R1", LOCTEXT("RightShoulder", "Right shoulder") },
            { EKeys::Gamepad_LeftTrigger, "DS4.L2", LOCTEXT("L2", "L2"), "Pad.L2", LOCTEXT("LeftTrigger", "Left trigger") },
            { EKeys::Gamepad_RightTrigger, "DS4.R2", LOCTEXT("R2", "R2"), "Pad.R2", LOCTEXT("RightTrigger", "Right trigger") },
            { EKeys::Gamepad_LeftThumbstick, "DS4.L3", LOCTEXT("L3", "L3"), "Pad.L3", LOCTEXT("LeftStickClick", "Left stick click") },
            { EKeys::Gamepad_RightThumbstick, "DS4.R3", LOCTEXT("R3", "R3"), "Pad.R3", LOCTEXT("RightStickClick", "Right stick click") },
            { EKeys::Gamepad_Left2D, "DS4.LeftStick", LOCTEXT("DS4LeftStick", "Left stick"), "Pad.LeftStick", LOCTEXT("LeftStick", "Left stick") },
            { EKeys::Gamepad_Right2D, "DS4.RightStick", LOCTEXT("DS4RightStick", "Right stick"), "Pad.RightStick", LOCTEXT("RightStick", "Right stick") },
            { EKeys::Gamepad_Special_Left, "DS4.Touchpad", LOCTEXT("Touchpad", "Touchpad"), "Pad.SpecialLeft", LOCTEXT("SpecialLeft", "Left centre button") },
            { EKeys::Gamepad_Special_Right, "DS4.Options", LOCTEXT("Options", "Options"), "Pad.SpecialRight", LOCTEXT("SpecialRight", "Right centre button") },
            { EKeys::Gamepad_DPad_Up, "DS4.DPadUp", LOCTEXT("DS4DPadUp", "Up"), "Pad.DPadUp", LOCTEXT("DPadUp", "Up") },
            { EKeys::Gamepad_DPad_Down, "DS4.DPadDown", LOCTEXT("DS4DPadDown", "Down"), "Pad.DPadDown", LOCTEXT("DPadDown", "Down") },
            { EKeys::Gamepad_DPad_Left, "DS4.DPadLeft", LOCTEXT("DS4DPadLeft", "Left"), "Pad.DPadLeft", LOCTEXT("DPadLeft", "Left") },
            { EKeys::Gamepad_DPad_Right, "DS4.DPadRight", LOCTEXT("DS4DPadRight", "Right"), "Pad.DPadRight", LOCTEXT("DPadRight", "Right") }
        };
        return Entries;
    }

    FName GetMouseId(const FKey& Key)
    {
        if (Key == EKeys::LeftMouseButton) { return "Mouse.Left"; }
        if (Key == EKeys::RightMouseButton) { return "Mouse.Right"; }
        if (Key == EKeys::MiddleMouseButton) { return "Mouse.Middle"; }
        if (Key == EKeys::ThumbMouseButton) { return "Mouse.Thumb1"; }
        if (Key == EKeys::ThumbMouseButton2) { return "Mouse.Thumb2"; }
        if (Key == EKeys::MouseScrollUp) { return "Mouse.WheelUp"; }
        if (Key == EKeys::MouseScrollDown) { return "Mouse.WheelDown"; }
        if (Key == EKeys::MouseWheelAxis) { return "Mouse.Wheel"; }
        if (Key == EKeys::Mouse2D) { return "Mouse.Move"; }
        return NAME_None;
    }
}

FTNWKInputGlyph FTNWKInputGlyphs::Find(const FKey& Key, ETNWKGlyphStyle PadStyle)
{
    FTNWKInputGlyph Glyph;
    if (!Key.IsValid())
    {
        return Glyph;
    }

    if (Key.IsGamepadKey())
    {
        const TNWKInputGlyphsPrivate::FEntry* Entry = TNWKInputGlyphsPrivate::GetPadEntries().FindByPredicate(
            [&Key](const TNWKInputGlyphsPrivate::FEntry& Candidate) { return Candidate.Key == Key; });
        if (Entry)
        {
            const bool bDualShock = PadStyle == ETNWKGlyphStyle::DualShock4;
            Glyph.GlyphId = bDualShock ? Entry->DualShockId : Entry->GenericId;
            Glyph.Label = bDualShock ? Entry->DualShockLabel : Entry->GenericLabel;
        }
        return Glyph;
    }

    Glyph.Label = Key.GetDisplayName(false);
    Glyph.GlyphId = TNWKInputGlyphsPrivate::GetMouseId(Key);
    if (Glyph.GlyphId.IsNone())
    {
        Glyph.GlyphId = FName(*(FString(TEXT("Key.")) + Key.ToString()));
        Glyph.bKeyCap = true;
    }
    return Glyph;
}

#undef LOCTEXT_NAMESPACE
