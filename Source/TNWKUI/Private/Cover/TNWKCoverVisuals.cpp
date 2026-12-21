#include "Cover/TNWKCoverVisuals.h"

#include "Brushes/SlateColorBrush.h"
#include "Cover/TNWKCoverStyle.h"
#include "Styling/CoreStyle.h"

void FTNWKCoverVisuals::InitFromStyle(const UTNWKCoverStyle& Style, const UObject* DisplayObject,
    const UObject* PrintObject, const UObject* TextObject)
{
    CaptionBandHeight = Style.CaptionBandHeight;
    RuleWidth = Style.RuleWidth;
    NoticeColumnWidth = Style.NoticeColumnWidth;
    DisplayFontObject = DisplayObject;
    PrintFontObject = PrintObject;
    TextFontObject = TextObject;
    DisplayTypeface = Style.DisplayTypeface;
    PrintTypeface = Style.PrintTypeface;
    PrintItalicTypeface = Style.PrintItalicTypeface;
    TextTypeface = Style.TextTypeface;
}

FSlateFontInfo FTNWKCoverVisuals::Font(ETNWKCoverFace Face, float ReferencePx, TNWKCoverLayout::ETNWKTextRole Role) const
{
    using namespace TNWKCoverLayout;

    // The overlay already multiplies everything by the layout scale; add only what the text floor and the player's
    // setting ask for on top, so the drawn size is ReferencePx * multiplier * max(layout, 0.85).
    const float Layout = FMath::Max(GetLayoutScale(), 0.01f);
    const float DrawnPx = EffectiveTextPx(ReferencePx, Role, TextSize, PhysicalSize);
    const float SlateSize = PxToSlateFontSize(DrawnPx / Layout);

    const UObject* Object = nullptr;
    FName Typeface;
    bool bItalicFallback = false;
    switch (Face)
    {
    case ETNWKCoverFace::Display:     Object = DisplayFontObject; Typeface = DisplayTypeface; break;
    case ETNWKCoverFace::Print:       Object = PrintFontObject; Typeface = PrintTypeface; break;
    case ETNWKCoverFace::PrintItalic: Object = PrintFontObject; Typeface = PrintItalicTypeface; bItalicFallback = true; break;
    case ETNWKCoverFace::TextItalic:  Object = TextFontObject; Typeface = FName(TEXT("Italic")); bItalicFallback = true; break;
    default:                          Object = TextFontObject; Typeface = TextTypeface; break;
    }

    FSlateFontInfo Info = Object != nullptr
        ? FSlateFontInfo(Object, SlateSize, Typeface)
        // TEMP: engine default face until the OFL fonts are imported as font assets.
        : FCoreStyle::GetDefaultFontStyle(bItalicFallback ? FName(TEXT("Italic")) : FName(TEXT("Regular")), SlateSize);

    if (Face == ETNWKCoverFace::Display)
    {
        Info.LetterSpacing = Role == ETNWKTextRole::Button ? ButtonLetterSpacing : DisplayLetterSpacing;
    }
    return Info;
}

FMargin FTNWKCoverVisuals::ContentPadding() const
{
    FMargin Margin = TNWKCoverLayout::HudMargin(bWideHudMargin);
    Margin.Bottom = FMath::Max(Margin.Bottom, CaptionBandHeight);
    return Margin;
}

namespace TNWKCoverWidgets
{
    const FSlateBrush* WhiteBrush()
    {
        static const FSlateColorBrush Brush(FLinearColor::White);
        return &Brush;
    }
}
