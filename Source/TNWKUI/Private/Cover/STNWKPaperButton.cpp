#include "STNWKPaperButton.h"

#include "Rendering/DrawElements.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "InputCoreTypes.h"

namespace TNWKPaperButtonPrivate
{
    static void AddArc(TArray<FVector2f>& Points, const FVector2f& Centre, float Radius, float FromDegrees, float ToDegrees,
        int32 Segments)
    {
        for (int32 Step = 0; Step <= Segments; ++Step)
        {
            const float Degrees = FMath::Lerp(FromDegrees, ToDegrees, static_cast<float>(Step) / Segments);
            const float Radians = FMath::DegreesToRadians(Degrees);
            Points.Add(Centre + FVector2f(FMath::Cos(Radians), FMath::Sin(Radians)) * Radius);
        }
    }

    static void DrawRect(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, const FVector2f& Offset,
        const FVector2f& Size, const FLinearColor& Tint, ESlateDrawEffect Effects)
    {
        FSlateDrawElement::MakeBox(Out, Layer, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(Offset)),
            TNWKCoverWidgets::WhiteBrush(), Effects, Tint);
    }
}

void STNWKInputGlyph::Construct(const FArguments& InArgs)
{
    using namespace TNWKCoverLayout;

    Glyph = InArgs._Glyph;
    Ink = InArgs._InkColour;
    const TSharedPtr<FTNWKCoverVisuals> Visuals = InArgs._Visuals;
    const FLinearColor LabelInk = Ink;

    ChildSlot
    [
        SNew(SBox)
        .MinDesiredWidth(MinTargetPx)
        .HeightOverride(MinTargetPx)
        .HAlign(HAlign_Center)
        .VAlign(VAlign_Center)
        .Padding(FMargin(10.0f, 0.0f))
        [
            SNew(STextBlock)
            .Text(InArgs._KeyLabel)
            .ColorAndOpacity(FSlateColor(LabelInk))
            .Font_Lambda([Visuals]()
            {
                return Visuals.IsValid()
                    ? Visuals->Font(ETNWKCoverFace::Display, KeyCapLabelPx, ETNWKTextRole::Button)
                    : FSlateFontInfo();
            })
            .Visibility_Lambda([this]()
            {
                return Glyph.Get() == ETNWKGlyph::KeyCap ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
            })
        ]
    ];
}

int32 STNWKInputGlyph::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
    FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
    using namespace TNWKCoverLayout;

    const FVector2f Size = AllottedGeometry.GetLocalSize();
    const FVector2f Centre = Size * 0.5f;
    const FLinearColor Tint = Ink * InWidgetStyle.GetColorAndOpacityTint();
    const ESlateDrawEffect Effects = ShouldBeEnabled(bParentEnabled) ? ESlateDrawEffect::None : ESlateDrawEffect::DisabledEffect;
    const float Stroke = SymbolStrokePx;

    switch (Glyph.Get())
    {
    case ETNWKGlyph::Cross:
    {
        const float Half = SymbolBoxPx * 0.5f - Stroke * 0.5f;
        TArray<FVector2f> First = { Centre + FVector2f(-Half, -Half), Centre + FVector2f(Half, Half) };
        TArray<FVector2f> Second = { Centre + FVector2f(-Half, Half), Centre + FVector2f(Half, -Half) };
        FSlateDrawElement::MakeLines(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), MoveTemp(First),
            Effects, Tint, true, Stroke);
        FSlateDrawElement::MakeLines(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), MoveTemp(Second),
            Effects, Tint, true, Stroke);
        break;
    }
    case ETNWKGlyph::Circle:
    {
        TArray<FVector2f> Ring;
        TNWKPaperButtonPrivate::AddArc(Ring, Centre, SymbolBoxPx * 0.5f - Stroke * 0.5f, 0.0f, 360.0f, 40);
        FSlateDrawElement::MakeLines(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), MoveTemp(Ring),
            Effects, Tint, true, Stroke);
        break;
    }
    case ETNWKGlyph::Square:
    case ETNWKGlyph::Triangle:
    {
        const float Half = SymbolBoxPx * 0.5f - Stroke * 0.5f;
        TArray<FVector2f> Outline = Glyph.Get() == ETNWKGlyph::Square
            ? TArray<FVector2f>{ Centre + FVector2f(-Half, -Half), Centre + FVector2f(Half, -Half), Centre + FVector2f(Half, Half), Centre + FVector2f(-Half, Half) }
            : TArray<FVector2f>{ Centre + FVector2f(0.0f, -Half), Centre + FVector2f(Half, Half), Centre + FVector2f(-Half, Half) };
        const FVector2f First = Outline[0];
        Outline.Add(First);
        FSlateDrawElement::MakeLines(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), MoveTemp(Outline),
            Effects, Tint, true, Stroke);
        break;
    }
    case ETNWKGlyph::KeyCap:
    default:
    {
        const float Inset = Stroke * 0.5f;
        const float Radius = KeyCapRadiusPx;
        const FVector2f Min(Inset, Inset);
        const FVector2f Max(Size.X - Inset, Size.Y - Inset);
        TArray<FVector2f> Outline;
        TNWKPaperButtonPrivate::AddArc(Outline, FVector2f(Min.X + Radius, Min.Y + Radius), Radius, 180.0f, 270.0f, 6);
        TNWKPaperButtonPrivate::AddArc(Outline, FVector2f(Max.X - Radius, Min.Y + Radius), Radius, 270.0f, 360.0f, 6);
        TNWKPaperButtonPrivate::AddArc(Outline, FVector2f(Max.X - Radius, Max.Y - Radius), Radius, 0.0f, 90.0f, 6);
        TNWKPaperButtonPrivate::AddArc(Outline, FVector2f(Min.X + Radius, Max.Y - Radius), Radius, 90.0f, 180.0f, 6);
        Outline.Add(FVector2f(Outline[0]));
        FSlateDrawElement::MakeLines(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), MoveTemp(Outline),
            Effects, Tint, true, Stroke);
        break;
    }
    }

    return SCompoundWidget::OnPaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 1, InWidgetStyle,
        bParentEnabled);
}

void STNWKPaperButton::Construct(const FArguments& InArgs)
{
    using namespace TNWKCoverLayout;

    IsSelected = InArgs._IsSelected;
    ShowFocusRing = InArgs._ShowFocusRing;
    IsPressedExternally = InArgs._IsPressed;
    OnClicked = InArgs._OnClicked;
    OnHovered = InArgs._OnHovered;
    const TSharedPtr<FTNWKCoverVisuals> Visuals = InArgs._Visuals;

    ChildSlot
    [
        SNew(SBox)
        .MinDesiredHeight(MinTargetPx)
        .MinDesiredWidth(MinTargetPx)
        .VAlign(VAlign_Center)
        .Padding(FMargin(12.0f, 8.0f))
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot()
            .AutoWidth()
            .VAlign(VAlign_Center)
            [
                SNew(STNWKInputGlyph)
                .Glyph(InArgs._Glyph)
                .KeyLabel(InArgs._KeyLabel)
                .InkColour(Ink950())
                .Visuals(Visuals)
                .Visibility_Lambda([Show = InArgs._ShowGlyph]() { return Show.Get(true) ? EVisibility::HitTestInvisible : EVisibility::Hidden; })
            ]
            + SHorizontalBox::Slot()
            .AutoWidth()
            .VAlign(VAlign_Center)
            .Padding(FMargin(TargetSpacingPx, 0.0f, 0.0f, 0.0f))
            [
                SNew(STextBlock)
                .Text(InArgs._Label)
                .Font_Lambda([Visuals]()
                {
                    return Visuals.IsValid()
                        ? Visuals->Font(ETNWKCoverFace::Display, PaperButtonPx, ETNWKTextRole::Button)
                        : FSlateFontInfo();
                })
                .ColorAndOpacity_Lambda([this]()
                {
                    return FSlateColor(IsActive() ? CardRedPressed() : Ink950());
                })
            ]
        ]
    ];
}

bool STNWKPaperButton::IsActive() const
{
    return bMousePressed || IsPressedExternally.Get(false);
}

int32 STNWKPaperButton::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
    FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
    using namespace TNWKCoverLayout;

    const int32 ContentLayer = SCompoundWidget::OnPaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId,
        InWidgetStyle, bParentEnabled);
    const int32 DecorationLayer = ContentLayer + 1;

    const FVector2f Size = AllottedGeometry.GetLocalSize();
    const FLinearColor Red = CardRed() * InWidgetStyle.GetColorAndOpacityTint();
    const ESlateDrawEffect Effects = ShouldBeEnabled(bParentEnabled) ? ESlateDrawEffect::None : ESlateDrawEffect::DisabledEffect;

    if (IsSelected.Get(false) || IsActive())
    {
        // Underline across the label area, inside the 12 px side padding, sitting in the 8 px bottom padding.
        const float Thickness = IsActive() ? UnderlineActivePx : UnderlinePx;
        const FVector2f Offset(12.0f, Size.Y - 8.0f + 1.0f);
        TNWKPaperButtonPrivate::DrawRect(OutDrawElements, DecorationLayer, AllottedGeometry, Offset,
            FVector2f(FMath::Max(0.0f, Size.X - 24.0f), Thickness), Red, Effects);
    }

    if (ShowFocusRing.Get(false) && IsSelected.Get(false))
    {
        // Focus ring 0 0 0 3px #B3192B, drawn just outside the button.
        const float Ring = FocusRingPx;
        TNWKPaperButtonPrivate::DrawRect(OutDrawElements, DecorationLayer, AllottedGeometry, FVector2f(-Ring, -Ring),
            FVector2f(Size.X + 2.0f * Ring, Ring), Red, Effects);
        TNWKPaperButtonPrivate::DrawRect(OutDrawElements, DecorationLayer, AllottedGeometry, FVector2f(-Ring, Size.Y),
            FVector2f(Size.X + 2.0f * Ring, Ring), Red, Effects);
        TNWKPaperButtonPrivate::DrawRect(OutDrawElements, DecorationLayer, AllottedGeometry, FVector2f(-Ring, 0.0f),
            FVector2f(Ring, Size.Y), Red, Effects);
        TNWKPaperButtonPrivate::DrawRect(OutDrawElements, DecorationLayer, AllottedGeometry, FVector2f(Size.X, 0.0f),
            FVector2f(Ring, Size.Y), Red, Effects);
    }

    return DecorationLayer;
}

FReply STNWKPaperButton::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
    if (MouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
    {
        return FReply::Unhandled();
    }
    bMousePressed = true;
    return FReply::Handled().CaptureMouse(SharedThis(this));
}

FReply STNWKPaperButton::OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
    if (MouseEvent.GetEffectingButton() != EKeys::LeftMouseButton || !bMousePressed)
    {
        return FReply::Unhandled();
    }

    bMousePressed = false;
    // A laptop touchpad tap arrives as a left click (INP-09).
    if (MyGeometry.IsUnderLocation(MouseEvent.GetScreenSpacePosition()))
    {
        OnClicked.ExecuteIfBound();
    }
    return FReply::Handled().ReleaseMouseCapture();
}

void STNWKPaperButton::OnMouseEnter(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
    SCompoundWidget::OnMouseEnter(MyGeometry, MouseEvent);
    OnHovered.ExecuteIfBound();
}

void STNWKPaperButton::OnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent)
{
    bMousePressed = false;
    SCompoundWidget::OnMouseCaptureLost(CaptureLostEvent);
}
