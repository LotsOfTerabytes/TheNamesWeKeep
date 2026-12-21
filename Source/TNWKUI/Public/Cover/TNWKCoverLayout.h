#pragma once

#include "CoreMinimal.h"
#include "Layout/Margin.h"
#include "Cover/TNWKCoverTypes.h"

/**
 * DESIGN.md tokens used by cover screens, and the scaling rules of DESIGN.md §8.
 * Every pixel value is at the 1920x1080 reference.
 */
namespace TNWKCoverLayout
{
    inline constexpr float ReferenceWidth = 1920.0f;
    inline constexpr float ReferenceHeight = 1080.0f;

    /** Text never drops below 85% of its reference size (17 px for the 20 px minimum). */
    inline constexpr float TextScaleFloor = 0.85f;

    /** The minimum interface text size at the reference resolution, and at any resolution. */
    inline constexpr float MinTextPxAtReference = 20.0f;
    inline constexpr float MinTextPxAnywhere = 17.0f;

    enum class ETNWKTextRole : uint8
    {
        /** League Gothic 96 px. Not scaled by the player's text size. */
        DisplayHero,
        /** League Gothic 60 px. Not in the text-size table; not scaled by it. */
        DisplayLarge,
        /** League Gothic 30-32 px buttons. Not in the text-size table; not scaled by it. */
        Button,
        /** 24 px reading text: Newsreader body, Old Standard TT number line and dateline. 24 / 30 / 36 px. */
        Body,
        /** 20 px: Small and Caption. 20 / 24 / 30 px. */
        Small
    };

    /** min(width / 1920, height / 1080). */
    TNWKUI_API float LayoutScale(const FVector2f& PhysicalSize);

    /** The layout scale with the 0.85 floor. */
    TNWKUI_API float TextScale(const FVector2f& PhysicalSize);

    /** The player's text-size multiplier for a role (DESIGN.md §8, Typography Scaling). */
    TNWKUI_API float PlayerTextMultiplier(ETNWKTextRole Role, ETNWKTextSize Size);

    /** The size in physical pixels that a reference-pixel text size draws at. */
    TNWKUI_API float EffectiveTextPx(float ReferencePx, ETNWKTextRole Role, ETNWKTextSize Size, const FVector2f& PhysicalSize);

    /** Slate font sizes are points at 96 DPI: a CSS pixel size of 24 is a Slate size of 18. */
    TNWKUI_API float PxToSlateFontSize(float Px);

    /** The HUD margin in reference pixels: 48 / 32, or 96 / 64 when the player widens it. */
    TNWKUI_API FMargin HudMargin(bool bWide);

    /** sRGB hex to a linear colour, so Slate output matches the DESIGN.md hex values. */
    TNWKUI_API FLinearColor Hex(const TCHAR* InHex, float Alpha = 1.0f);

    // Colour tokens (DESIGN.md §2).
    inline FLinearColor Scrim()          { return Hex(TEXT("0E0C0A")); }
    inline FLinearColor Paper()          { return Hex(TEXT("F3F1EC")); }
    inline FLinearColor UiInk()          { return Hex(TEXT("F3EFE6")); }
    inline FLinearColor UiMuted()        { return Hex(TEXT("B8B0A3")); }
    inline FLinearColor Ink950()         { return Hex(TEXT("1A1714")); }
    inline FLinearColor Ink800()         { return Hex(TEXT("3A352F")); }
    inline FLinearColor Ink600()         { return Hex(TEXT("5B544B")); }
    inline FLinearColor Ink400()         { return Hex(TEXT("8F877C")); }
    inline FLinearColor CardRed()        { return Hex(TEXT("B3192B")); }
    inline FLinearColor CardRedPressed() { return Hex(TEXT("8E1222")); }

    // Size tokens (DESIGN.md §3, §4, §5), reference pixels.
    inline constexpr float DisplayHeroPx = 96.0f;
    inline constexpr float DisplayLargePx = 60.0f;
    inline constexpr float PaperButtonPx = 30.0f;
    inline constexpr float KeyCapLabelPx = 22.0f;
    inline constexpr float BodyPx = 24.0f;
    inline constexpr float RulePx = 4.0f;
    inline constexpr float RuleGapPx = 24.0f;
    inline constexpr float UnderlinePx = 3.0f;
    inline constexpr float UnderlineActivePx = 5.0f;
    inline constexpr float FocusRingPx = 3.0f;
    inline constexpr float SymbolStrokePx = 3.0f;
    inline constexpr float SymbolBoxPx = 22.0f;
    inline constexpr float MinTargetPx = 40.0f;
    inline constexpr float TargetSpacingPx = 8.0f;
    inline constexpr float KeyCapRadiusPx = 6.0f;
    inline constexpr float MouseSwitchTravelPx = 50.0f;

    // Line heights (DESIGN.md §3).
    inline constexpr float DisplayLineHeight = 1.0f;
    inline constexpr float BodyLineHeight = 1.45f;
    inline constexpr float PrintLineHeight = 1.4f;

    // Letter spacing in Slate units (1/1000 em).
    inline constexpr int32 DisplayLetterSpacing = 10;
    inline constexpr int32 ButtonLetterSpacing = 20;
}
