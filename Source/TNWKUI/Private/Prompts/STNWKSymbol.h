#pragma once

#include "CoreMinimal.h"
#include "Cover/TNWKCoverVisuals.h"
#include "Prompts/TNWKSymbols.h"
#include "Widgets/SCompoundWidget.h"

/** Small drawing helpers shared by the paper, front-end and prompt widgets. Pixel values are reference pixels. */
namespace TNWKInk
{
    /** Slate line widths are physical pixels; everything else is laid out in reference pixels. */
    float Stroke(float ReferencePx, const FGeometry& Geometry);

    void Line(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, const FVector2f& From, const FVector2f& To,
        const FLinearColor& Colour, float WidthPx);
    void Path(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, TArray<FVector2f>&& Points,
        const FLinearColor& Colour, float WidthPx);
    void Fill(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, const FVector2f& TopLeft, const FVector2f& Size,
        const FLinearColor& Colour);
    /** A filled disc. */
    void Disc(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, const FVector2f& Centre, float Radius,
        const FLinearColor& Colour);
    /** Appends points of a circle arc. Degrees clockwise on screen from the right-hand side. */
    void Arc(TArray<FVector2f>& Points, const FVector2f& Centre, float Radius, float FromDegrees, float ToDegrees, int32 Segments);
    /** A closed rounded outline. */
    TArray<FVector2f> RoundedOutline(const FVector2f& TopLeft, const FVector2f& Size, float Radius);
    /** The 3 px ring around whatever has the keyboard or controller. */
    void FocusRing(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, const FLinearColor& Colour);
    FLinearColor Alpha(FLinearColor Colour, float Opacity);
}

/**
 * One input symbol, 40 px tall, drawn as an outline (DESIGN.md section 4). On the play screen it sits on a dark disc with a
 * hold ring; on paper it is ink with neither.
 */
class STNWKSymbol : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(STNWKSymbol)
        : _InkColour(FLinearColor::Black)
        , _bOnScrim(false)
        , _HoldProgress(-1.0f)
        , _IsPressed(false)
    {}
        SLATE_ARGUMENT(TSharedPtr<FTNWKCoverVisuals>, Visuals)
        SLATE_ATTRIBUTE(FTNWKSymbolSpec, Spec)
        SLATE_ARGUMENT(FLinearColor, InkColour)
        /** Draws the 48 px disc behind the symbol. */
        SLATE_ARGUMENT(bool, bOnScrim)
        /** 0 to 1 for a hold; below zero draws no ring or bar. */
        SLATE_ATTRIBUTE(float, HoldProgress)
        SLATE_ATTRIBUTE(bool, IsPressed)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);

    virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
        FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
    float MinWidth() const;

    TAttribute<FTNWKSymbolSpec> Spec;
    TAttribute<float> HoldProgress;
    TAttribute<bool> IsPressed;
    FLinearColor Ink = FLinearColor::Black;
    bool bOnScrim = false;
};
