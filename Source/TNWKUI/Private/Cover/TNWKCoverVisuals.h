#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Cover/TNWKCoverLayout.h"
#include "Cover/TNWKCoverTypes.h"

#include <atomic>

struct FSlateBrush;
class UTNWKCoverStyle;

/** Type faces used on cover screens (DESIGN.md §3). */
enum class ETNWKCoverFace : uint8
{
    /** League Gothic. */
    Display,
    /** Old Standard TT. */
    Print,
    /** Old Standard TT Italic. */
    PrintItalic,
    /** Newsreader. */
    Text,
    /** Newsreader Italic: captions (proposed DESIGN.md addition, US-UI-02). */
    TextItalic
};

/**
 * Shared, game-thread-only presentation state for the cover widgets: resolved fonts, layout tunables and the live
 * scale. Widgets read it through attributes each frame, so a resolution or text-size change applies at once.
 */
struct FTNWKCoverVisuals
{
    /** Builds from the style asset. Font objects must be kept alive by the caller (the subsystem holds them). */
    void InitFromStyle(const UTNWKCoverStyle& Style, const UObject* DisplayObject, const UObject* PrintObject,
        const UObject* TextObject);

    /** A font whose drawn size, after the overlay's layout scale, is the DESIGN.md size with the 0.85 floor and the player's setting. */
    FSlateFontInfo Font(ETNWKCoverFace Face, float ReferencePx, TNWKCoverLayout::ETNWKTextRole Role) const;

    float GetLayoutScale() const { return TNWKCoverLayout::LayoutScale(PhysicalSize); }

    /** Content padding: the HUD margin, with the caption band kept clear at the bottom (caption-safe layout). */
    FMargin ContentPadding() const;

    // Tunables (reference pixels).
    float CaptionBandHeight = 288.0f;
    float RuleWidth = 128.0f;
    float NoticeColumnWidth = 960.0f;

    // Live state.
    FVector2f PhysicalSize = FVector2f(TNWKCoverLayout::ReferenceWidth, TNWKCoverLayout::ReferenceHeight);
    ETNWKTextSize TextSize = ETNWKTextSize::Percent100;
    bool bWideHudMargin = false;
    bool bReducedMotion = false;

private:
    const UObject* DisplayFontObject = nullptr;
    const UObject* PrintFontObject = nullptr;
    const UObject* TextFontObject = nullptr;
    FName DisplayTypeface = TEXT("Regular");
    FName PrintTypeface = TEXT("Regular");
    FName PrintItalicTypeface = TEXT("Italic");
    FName TextTypeface = TEXT("Regular");
};

/**
 * Presented-frame opacity, shared between the cover widget (game thread), a render command per paint and the
 * Slate renderer's back-buffer callback (render thread). See STNWKCoverOverlay and UTNWKCoverSubsystem.
 */
struct FTNWKCoverPresentState
{
    /** Incremented by every paint of the overlay (game thread). */
    std::atomic<uint64> PaintSerial{ 0 };
    /** Composed alpha of the latest paint (game thread). */
    std::atomic<float> PaintedAlpha{ 0.0f };
    /** Composed alpha and paint serial of the latest presented frame (written on the render thread). */
    std::atomic<float> PresentedAlpha{ 0.0f };
    std::atomic<uint64> PresentedSerial{ 0 };
    /** True once the back-buffer callback is bound; paints then enqueue their alpha to the render thread. */
    std::atomic<bool> bRenderThreadHook{ false };
    /** The game window, compared by address on the render thread. Null accepts any window. */
    std::atomic<const void*> GameWindow{ nullptr };

    /** Render thread only: the alpha and serial of the paint whose draw commands are being rendered. */
    float RenderThreadAlpha = 0.0f;
    uint64 RenderThreadSerial = 0;
};

namespace TNWKCoverWidgets
{
    /** A plain white brush, tinted per use. */
    const FSlateBrush* WhiteBrush();
}
