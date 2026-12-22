#include "Prompts/STNWKSymbol.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Rendering/DrawElements.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"

using namespace TNWKCoverLayout;

namespace TNWKInk
{
    float Stroke(float ReferencePx, const FGeometry& Geometry)
    {
        return FMath::Max(1.0f, ReferencePx * Geometry.Scale);
    }

    FLinearColor Alpha(FLinearColor Colour, float Opacity)
    {
        Colour.A *= Opacity;
        return Colour;
    }

    void Path(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, TArray<FVector2f>&& Points,
        const FLinearColor& Colour, float WidthPx)
    {
        if (Points.Num() > 1)
        {
            FSlateDrawElement::MakeLines(Out, Layer, Geometry.ToPaintGeometry(), MoveTemp(Points), ESlateDrawEffect::None, Colour, true,
                Stroke(WidthPx, Geometry));
        }
    }

    void Line(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, const FVector2f& From, const FVector2f& To,
        const FLinearColor& Colour, float WidthPx)
    {
        Path(Out, Layer, Geometry, TArray<FVector2f>{ From, To }, Colour, WidthPx);
    }

    void Fill(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, const FVector2f& TopLeft, const FVector2f& Size,
        const FLinearColor& Colour)
    {
        FSlateDrawElement::MakeBox(Out, Layer, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(TopLeft)),
            TNWKCoverWidgets::WhiteBrush(), ESlateDrawEffect::None, Colour);
    }

    void Disc(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, const FVector2f& Centre, float Radius,
        const FLinearColor& Colour)
    {
        // No radius: a rounded box rounds itself to half its height.
        static const FSlateRoundedBoxBrush Brush(FLinearColor::White);
        FSlateDrawElement::MakeBox(Out, Layer,
            Geometry.ToPaintGeometry(FVector2f(Radius * 2.0f, Radius * 2.0f), FSlateLayoutTransform(Centre - FVector2f(Radius, Radius))),
            &Brush, ESlateDrawEffect::None, Colour);
    }

    void Arc(TArray<FVector2f>& Points, const FVector2f& Centre, float Radius, float FromDegrees, float ToDegrees, int32 Segments)
    {
        for (int32 Step = 0; Step <= Segments; ++Step)
        {
            const float Radians = FMath::DegreesToRadians(FMath::Lerp(FromDegrees, ToDegrees, static_cast<float>(Step) / static_cast<float>(Segments)));
            Points.Add(Centre + FVector2f(FMath::Cos(Radians), FMath::Sin(Radians)) * Radius);
        }
    }

    TArray<FVector2f> RoundedOutline(const FVector2f& TopLeft, const FVector2f& Size, float Radius)
    {
        const FVector2f Far = TopLeft + Size;
        const float R = FMath::Min(Radius, FMath::Min(Size.X, Size.Y) * 0.5f);
        TArray<FVector2f> Points;
        Points.Reserve(29);
        Arc(Points, FVector2f(TopLeft.X + R, TopLeft.Y + R), R, 180.0f, 270.0f, 6);
        Arc(Points, FVector2f(Far.X - R, TopLeft.Y + R), R, 270.0f, 360.0f, 6);
        Arc(Points, FVector2f(Far.X - R, Far.Y - R), R, 0.0f, 90.0f, 6);
        Arc(Points, FVector2f(TopLeft.X + R, Far.Y - R), R, 90.0f, 180.0f, 6);
        const FVector2f First = Points[0];
        Points.Add(First);
        return Points;
    }

    void FocusRing(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, const FLinearColor& Colour)
    {
        const FVector2f Size = Geometry.GetLocalSize();
        const float Ring = FocusRingPx;
        Fill(Out, Layer, Geometry, FVector2f(-Ring, -Ring), FVector2f(Size.X + 2.0f * Ring, Ring), Colour);
        Fill(Out, Layer, Geometry, FVector2f(-Ring, Size.Y), FVector2f(Size.X + 2.0f * Ring, Ring), Colour);
        Fill(Out, Layer, Geometry, FVector2f(-Ring, 0.0f), FVector2f(Ring, Size.Y), Colour);
        Fill(Out, Layer, Geometry, FVector2f(Size.X, 0.0f), FVector2f(Ring, Size.Y), Colour);
    }
}

namespace TNWKSymbolPaint
{
    static constexpr float DiscPx = 48.0f;
    static constexpr float SmallLabelPx = 20.0f;
    static constexpr float HoldPx = 5.0f;

    static void Mouse(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, const FVector2f& Centre, ETNWKSymbol Symbol,
        const FLinearColor& Ink)
    {
        const FVector2f Size(26.0f, 40.0f - SymbolStrokePx);
        const FVector2f TopLeft = Centre - Size * 0.5f;
        const float ButtonsY = TopLeft.Y + 15.0f;
        if (Symbol == ETNWKSymbol::MouseMove)
        {
            // A smaller mouse with four short arrows.
            const FVector2f Small(14.0f, 20.0f);
            TNWKInk::Path(Out, Layer, Geometry, TNWKInk::RoundedOutline(Centre - Small * 0.5f, Small, 7.0f), Ink, 2.0f);
            for (int32 Turn = 0; Turn < 4; ++Turn)
            {
                const float Radians = UE_HALF_PI * static_cast<float>(Turn);
                const FVector2f Out2(FMath::Cos(Radians), FMath::Sin(Radians));
                const FVector2f Side(-Out2.Y, Out2.X);
                const FVector2f Tip = Centre + Out2 * 19.0f;
                TNWKInk::Path(Out, Layer, Geometry, TArray<FVector2f>{ Tip - Out2 * 4.0f + Side * 4.0f, Tip, Tip - Out2 * 4.0f - Side * 4.0f }, Ink, 2.0f);
            }
            return;
        }
        if (Symbol == ETNWKSymbol::MouseLeft)
        {
            TNWKInk::Fill(Out, Layer, Geometry, TopLeft + FVector2f(4.0f, 5.0f), FVector2f(8.0f, 9.0f), Ink);
        }
        else if (Symbol == ETNWKSymbol::MouseRight)
        {
            TNWKInk::Fill(Out, Layer, Geometry, TopLeft + FVector2f(14.0f, 5.0f), FVector2f(8.0f, 9.0f), Ink);
        }
        TNWKInk::Path(Out, Layer, Geometry, TNWKInk::RoundedOutline(TopLeft, Size, 12.0f), Ink, SymbolStrokePx);
        TNWKInk::Line(Out, Layer, Geometry, FVector2f(TopLeft.X, ButtonsY), FVector2f(TopLeft.X + Size.X, ButtonsY), Ink, 2.0f);
        if (Symbol == ETNWKSymbol::MouseWheel || Symbol == ETNWKSymbol::MouseMiddle)
        {
            TNWKInk::Fill(Out, Layer, Geometry, FVector2f(Centre.X - 3.0f, TopLeft.Y + 4.0f), FVector2f(6.0f, 9.0f), Ink);
        }
        else
        {
            TNWKInk::Line(Out, Layer, Geometry, FVector2f(Centre.X, TopLeft.Y), FVector2f(Centre.X, ButtonsY), Ink, 2.0f);
        }
        if (Symbol == ETNWKSymbol::MouseWheel)
        {
            const float X = TopLeft.X + Size.X + 6.0f;
            TNWKInk::Path(Out, Layer, Geometry, TArray<FVector2f>{ { X - 3.0f, Centre.Y - 5.0f }, { X, Centre.Y - 9.0f }, { X + 3.0f, Centre.Y - 5.0f } }, Ink, 2.0f);
            TNWKInk::Path(Out, Layer, Geometry, TArray<FVector2f>{ { X - 3.0f, Centre.Y + 5.0f }, { X, Centre.Y + 9.0f }, { X + 3.0f, Centre.Y + 5.0f } }, Ink, 2.0f);
        }
    }

    static void DPad(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, const FVector2f& Centre, ETNWKSymbol Symbol,
        const FLinearColor& Ink)
    {
        const float Arm = 14.0f;
        const float Half = 5.0f;
        TArray<FVector2f> Plus = {
            { -Half, -Arm }, { Half, -Arm }, { Half, -Half }, { Arm, -Half }, { Arm, Half }, { Half, Half },
            { Half, Arm }, { -Half, Arm }, { -Half, Half }, { -Arm, Half }, { -Arm, -Half }, { -Half, -Half }, { -Half, -Arm } };
        for (FVector2f& Point : Plus) { Point += Centre; }
        TNWKInk::Path(Out, Layer, Geometry, MoveTemp(Plus), Ink, 2.5f);

        FVector2f Used = FVector2f::ZeroVector;
        if (Symbol == ETNWKSymbol::DPadUp) { Used.Y = -1.0f; }
        else if (Symbol == ETNWKSymbol::DPadDown) { Used.Y = 1.0f; }
        else if (Symbol == ETNWKSymbol::DPadLeft) { Used.X = -1.0f; }
        else if (Symbol == ETNWKSymbol::DPadRight) { Used.X = 1.0f; }
        if (!Used.IsZero())
        {
            const FVector2f Size(Half * 2.0f, Half * 2.0f);
            TNWKInk::Fill(Out, Layer, Geometry, Centre + Used * (Arm - Half) - Size * 0.5f, Size, Ink);
        }
    }
}

void STNWKSymbol::Construct(const FArguments& InArgs)
{
    Spec = InArgs._Spec;
    HoldProgress = InArgs._HoldProgress;
    IsPressed = InArgs._IsPressed;
    Ink = InArgs._InkColour;
    bOnScrim = InArgs._bOnScrim;
    const TSharedPtr<FTNWKCoverVisuals> Visuals = InArgs._Visuals;

    ChildSlot
    [
        SNew(SBox)
        .MinDesiredWidth_Lambda([this]() { return FOptionalSize(MinWidth()); })
        .HeightOverride(bOnScrim ? TNWKSymbolPaint::DiscPx + TNWKSymbolPaint::HoldPx + 3.0f : MinTargetPx)
        .HAlign(HAlign_Center)
        .VAlign(VAlign_Center)
        .Padding(FMargin(10.0f, 0.0f))
        [
            SNew(STextBlock)
            .Text_Lambda([this]() { return Spec.Get().Label; })
            .ColorAndOpacity(FSlateColor(Ink))
            .Font_Lambda([this, Visuals]()
            {
                const float Px = Spec.Get().Symbol == ETNWKSymbol::KeyCap ? KeyCapLabelPx : TNWKSymbolPaint::SmallLabelPx;
                return Visuals.IsValid() ? Visuals->Font(ETNWKCoverFace::Display, Px, ETNWKTextRole::Button) : FSlateFontInfo();
            })
            // Hidden, not collapsed: a box round nothing takes no width, and the drawing would run over what comes next.
            .Visibility_Lambda([this]() { return Spec.Get().IsLabelled() ? EVisibility::HitTestInvisible : Spec.Get().Symbol == ETNWKSymbol::None ? EVisibility::Collapsed : EVisibility::Hidden; })
        ]
    ];
}

float STNWKSymbol::MinWidth() const
{
    const float Least = bOnScrim ? TNWKSymbolPaint::DiscPx : MinTargetPx;
    switch (Spec.Get().Symbol)
    {
    case ETNWKSymbol::None: return 0.0f;
    case ETNWKSymbol::Touchpad: return 96.0f;
    case ETNWKSymbol::Pill: return 72.0f;
    case ETNWKSymbol::Shoulder: return FMath::Max(Least, 52.0f);
    default: return Least;
    }
}

int32 STNWKSymbol::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
    FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
    const FTNWKSymbolSpec Now = Spec.Get();
    if (Now.Symbol == ETNWKSymbol::None)
    {
        return LayerId;
    }

    // Pressed: the symbol sits back to 94% of its size.
    const FGeometry Geometry = IsPressed.Get(false)
        ? AllottedGeometry.MakeChild(FSlateRenderTransform(0.94f), FVector2f(0.5f, 0.5f))
        : AllottedGeometry;
    const FLinearColor StyleTint = InWidgetStyle.GetColorAndOpacityTint();
    const FLinearColor Tint = Ink * StyleTint;
    const FVector2f Size = Geometry.GetLocalSize();
    const FVector2f Centre = Size * 0.5f;
    const float Progress = HoldProgress.Get(-1.0f);
    const bool bRound = Now.IsController() && Now.Symbol != ETNWKSymbol::Shoulder && Now.Symbol != ETNWKSymbol::Pill && Now.Symbol != ETNWKSymbol::Touchpad;
    const int32 Shape = LayerId + 1;

    if (bOnScrim)
    {
        const FLinearColor Backing = TNWKInk::Alpha(Scrim(), 0.6f) * StyleTint;
        const float Radius = TNWKSymbolPaint::DiscPx * 0.5f;
        if (bRound)
        {
            TNWKInk::Disc(OutDrawElements, LayerId, Geometry, Centre, Radius, Backing);
            // The ring means "available". A hold fills it clockwise from the top.
            TArray<FVector2f> Ring;
            TNWKInk::Arc(Ring, Centre, Radius, 0.0f, 360.0f, 48);
            TNWKInk::Path(OutDrawElements, Shape, Geometry, MoveTemp(Ring), Progress >= 0.0f ? TNWKInk::Alpha(Tint, 0.35f) : Tint, SymbolStrokePx);
            if (Progress > 0.0f)
            {
                TArray<FVector2f> Filled;
                TNWKInk::Arc(Filled, Centre, Radius, -90.0f, -90.0f + 360.0f * FMath::Min(Progress, 1.0f), 48);
                TNWKInk::Path(OutDrawElements, Shape, Geometry, MoveTemp(Filled), Tint, TNWKSymbolPaint::HoldPx);
            }
        }
        else
        {
            TNWKInk::Fill(OutDrawElements, LayerId, Geometry, FVector2f(0.0f, Centre.Y - 20.0f), FVector2f(Size.X, MinTargetPx), Backing);
            if (Progress >= 0.0f)
            {
                const float Y = Centre.Y + 20.0f + 2.0f;
                TNWKInk::Fill(OutDrawElements, Shape, Geometry, FVector2f(0.0f, Y), FVector2f(Size.X, TNWKSymbolPaint::HoldPx), TNWKInk::Alpha(Tint, 0.35f));
                TNWKInk::Fill(OutDrawElements, Shape, Geometry, FVector2f(0.0f, Y), FVector2f(Size.X * FMath::Min(Progress, 1.0f), TNWKSymbolPaint::HoldPx), Tint);
            }
        }
    }

    const float Half = SymbolBoxPx * 0.5f - SymbolStrokePx * 0.5f;
    switch (Now.Symbol)
    {
    case ETNWKSymbol::Cross:
        TNWKInk::Line(OutDrawElements, Shape, Geometry, Centre + FVector2f(-Half, -Half), Centre + FVector2f(Half, Half), Tint, SymbolStrokePx);
        TNWKInk::Line(OutDrawElements, Shape, Geometry, Centre + FVector2f(-Half, Half), Centre + FVector2f(Half, -Half), Tint, SymbolStrokePx);
        break;
    case ETNWKSymbol::Circle:
    {
        TArray<FVector2f> Ring;
        TNWKInk::Arc(Ring, Centre, Half, 0.0f, 360.0f, 40);
        TNWKInk::Path(OutDrawElements, Shape, Geometry, MoveTemp(Ring), Tint, SymbolStrokePx);
        break;
    }
    case ETNWKSymbol::Square:
        TNWKInk::Path(OutDrawElements, Shape, Geometry, TArray<FVector2f>{ Centre + FVector2f(-Half, -Half), Centre + FVector2f(Half, -Half),
            Centre + FVector2f(Half, Half), Centre + FVector2f(-Half, Half), Centre + FVector2f(-Half, -Half) }, Tint, SymbolStrokePx);
        break;
    case ETNWKSymbol::Triangle:
        TNWKInk::Path(OutDrawElements, Shape, Geometry, TArray<FVector2f>{ Centre + FVector2f(0.0f, -Half), Centre + FVector2f(Half, Half),
            Centre + FVector2f(-Half, Half), Centre + FVector2f(0.0f, -Half) }, Tint, SymbolStrokePx);
        break;
    case ETNWKSymbol::Stick:
    {
        TArray<FVector2f> Ring;
        TNWKInk::Arc(Ring, Centre, 17.0f, 0.0f, 360.0f, 40);
        TNWKInk::Path(OutDrawElements, Shape, Geometry, MoveTemp(Ring), Tint, 2.0f);
        break;
    }
    case ETNWKSymbol::Trigger:
        // Narrow at the top, a wide curved lip at the bottom.
        TNWKInk::Path(OutDrawElements, Shape, Geometry, TArray<FVector2f>{ Centre + FVector2f(-11.0f, -17.0f), Centre + FVector2f(11.0f, -17.0f),
            Centre + FVector2f(16.0f, 12.0f), Centre + FVector2f(9.0f, 17.0f), Centre + FVector2f(-9.0f, 17.0f), Centre + FVector2f(-16.0f, 12.0f),
            Centre + FVector2f(-11.0f, -17.0f) }, Tint, 2.0f);
        break;
    case ETNWKSymbol::DPad:
    case ETNWKSymbol::DPadUp:
    case ETNWKSymbol::DPadDown:
    case ETNWKSymbol::DPadLeft:
    case ETNWKSymbol::DPadRight:
        TNWKSymbolPaint::DPad(OutDrawElements, Shape, Geometry, Centre, Now.Symbol, Tint);
        break;
    case ETNWKSymbol::MouseLeft:
    case ETNWKSymbol::MouseRight:
    case ETNWKSymbol::MouseMiddle:
    case ETNWKSymbol::MouseWheel:
    case ETNWKSymbol::MouseMove:
        TNWKSymbolPaint::Mouse(OutDrawElements, Shape, Geometry, Centre, Now.Symbol, Tint);
        break;
    default:
    {
        // Key caps, shoulder bars and pills: one rounded outline, told apart by height, radius and label.
        const float Height = Now.Symbol == ETNWKSymbol::KeyCap ? MinTargetPx : Now.Symbol == ETNWKSymbol::Shoulder ? 28.0f : 32.0f;
        const float Radius = Now.Symbol == ETNWKSymbol::KeyCap ? KeyCapRadiusPx : Now.Symbol == ETNWKSymbol::Shoulder ? 9.0f : 16.0f;
        const float Inset = SymbolStrokePx * 0.5f;
        TNWKInk::Path(OutDrawElements, Shape, Geometry, TNWKInk::RoundedOutline(FVector2f(Inset, Centre.Y - Height * 0.5f + Inset),
            FVector2f(Size.X - 2.0f * Inset, Height - 2.0f * Inset), Radius), Tint, SymbolStrokePx);
        break;
    }
    }

    return SCompoundWidget::OnPaint(Args, Geometry, MyCullingRect, OutDrawElements, Shape + 1, InWidgetStyle, bParentEnabled);
}
