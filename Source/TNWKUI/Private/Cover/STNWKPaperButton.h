#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Cover/TNWKCoverVisuals.h"

/** Input symbols drawn in-house as monochrome outlines (DESIGN.md §4, Controller and keyboard symbols). */
enum class ETNWKGlyph : uint8
{
    /** DualShock 4 Cross: two crossed strokes in a 22 px box. */
    Cross,
    /** DualShock 4 Circle: a ring in a 22 px box. */
    Circle,
    /** DualShock 4 Square: a square outline in a 22 px box. */
    Square,
    /** DualShock 4 Triangle: a triangle outline in a 22 px box. */
    Triangle,
    /** Keyboard key cap: rounded rectangle 40 px tall, at least 40 px wide, 6 px radius, label in League Gothic 22 px. */
    KeyCap
};

/** One input symbol. Never coloured by input: ink on paper (#1A1714) or UI ink on the scrim (#F3EFE6). */
class STNWKInputGlyph : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(STNWKInputGlyph)
        : _Glyph(ETNWKGlyph::Cross)
        , _InkColour(FLinearColor::Black)
    {}
        SLATE_ATTRIBUTE(ETNWKGlyph, Glyph)
        SLATE_ATTRIBUTE(FText, KeyLabel)
        SLATE_ARGUMENT(FLinearColor, InkColour)
        SLATE_ARGUMENT(TSharedPtr<FTNWKCoverVisuals>, Visuals)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);

    virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
        FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle,
        bool bParentEnabled) const override;

private:
    TAttribute<ETNWKGlyph> Glyph;
    FLinearColor Ink = FLinearColor::Black;
};

/**
 * Paper button (DESIGN.md §4): League Gothic 30 px #1A1714 on paper, padding 8 px 12 px, no border.
 * Selected and hover: 3 px #B3192B underline. Focus ring: 3 px #B3192B. Active: text #8E1222, underline 5 px.
 * At least 40 x 40 px as a pointer target. Hover looks identical to selection, so every input looks the same.
 */
class STNWKPaperButton : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(STNWKPaperButton)
        : _IsSelected(false)
        , _ShowFocusRing(false)
        , _IsPressed(false)
    {}
        SLATE_ARGUMENT(FText, Label)
        SLATE_ATTRIBUTE(ETNWKGlyph, Glyph)
        SLATE_ATTRIBUTE(FText, KeyLabel)
        SLATE_ATTRIBUTE(bool, ShowGlyph)
        SLATE_ATTRIBUTE(bool, IsSelected)
        SLATE_ATTRIBUTE(bool, ShowFocusRing)
        /** Pressed from outside (a held confirm key or button), as well as by the mouse. */
        SLATE_ATTRIBUTE(bool, IsPressed)
        SLATE_ARGUMENT(TSharedPtr<FTNWKCoverVisuals>, Visuals)
        SLATE_EVENT(FSimpleDelegate, OnClicked)
        SLATE_EVENT(FSimpleDelegate, OnHovered)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);

    virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
        FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle,
        bool bParentEnabled) const override;

    virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
    virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
    virtual void OnMouseEnter(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
    virtual void OnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent) override;

private:
    bool IsActive() const;

    TAttribute<bool> IsSelected;
    TAttribute<bool> ShowFocusRing;
    TAttribute<bool> IsPressedExternally;
    FSimpleDelegate OnClicked;
    FSimpleDelegate OnHovered;
    bool bMousePressed = false;
};
