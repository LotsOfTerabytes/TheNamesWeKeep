#include "STNWKSubtitleOverlay.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "InputCoreTypes.h"
#include "Input/Events.h"
#include "Input/NavigationReply.h"
#include "Rendering/DrawElements.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/Text/STextBlock.h"

namespace TNWKSubtitleOverlayPrivate
{
    /** Subtitle block maximum width (DESIGN.md §4). */
    static constexpr float MaxBlockWidthPx = 1120.0f;
    /** Subtitle block sits this far above the HUD margin (DESIGN.md §5). */
    static constexpr float AboveHudMarginPx = 64.0f;
    static constexpr float ChoicePx = 26.0f;
    static constexpr float SubtitleLineHeight = 1.35f;

    static const FSlateBrush* ScrimBrush()
    {
        // 4 px corners (DESIGN.md §5, Medium radius). Tinted per use to the scrim colour and opacity.
        static const FSlateRoundedBoxBrush Brush(FLinearColor::White, 4.0f);
        return &Brush;
    }

    static FLinearColor ScrimColour(float Alpha)
    {
        FLinearColor Colour = TNWKCoverLayout::Scrim();
        Colour.A = Alpha;
        return Colour;
    }

    static void DrawRect(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geometry, const FVector2f& Offset,
        const FVector2f& Size, const FLinearColor& Tint)
    {
        FSlateDrawElement::MakeBox(Out, Layer, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(Offset)),
            TNWKCoverWidgets::WhiteBrush(), ESlateDrawEffect::None, Tint);
    }
}

void STNWKChoiceRow::Construct(const FArguments& InArgs)
{
    using namespace TNWKCoverLayout;

    Row = InArgs._Row;
    IsSelected = InArgs._IsSelected;
    IsConfirmed = InArgs._IsConfirmed;
    ShowFocusRing = InArgs._ShowFocusRing;
    OnHovered = InArgs._OnHovered;
    OnClicked = InArgs._OnClicked;
    const TSharedPtr<FTNWKCoverVisuals> V = InArgs._Visuals;

    ChildSlot
    [
        SNew(SBox)
        .MinDesiredHeight(MinTargetPx)
        .VAlign(VAlign_Center)
        .Padding(FMargin(16.0f, 8.0f))
        [
            SNew(STextBlock)
            .Text(InArgs._Text)
            .WrapTextAt(TNWKSubtitleOverlayPrivate::MaxBlockWidthPx - 2.0f * 36.0f)
            .LineHeightPercentage(TNWKSubtitleOverlayPrivate::SubtitleLineHeight)
            .ColorAndOpacity(FSlateColor(UiInk()))
            .Font_Lambda([V]()
            {
                return V.IsValid()
                    ? V->Font(ETNWKCoverFace::Text, TNWKSubtitleOverlayPrivate::ChoicePx, ETNWKTextRole::DisplayLarge)
                    : FSlateFontInfo();
            })
        ]
    ];
}

int32 STNWKChoiceRow::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
    FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
    using namespace TNWKCoverLayout;

    const int32 Layer = SCompoundWidget::OnPaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId,
        InWidgetStyle, bParentEnabled) + 1;
    const FVector2f Size = AllottedGeometry.GetLocalSize();
    const FLinearColor Tint = InWidgetStyle.GetColorAndOpacityTint();

    if (IsSelected.Get(false) || IsConfirmed.Get(false))
    {
        // Red means "this one" and nothing else: no colour, icon or rumble ever grades a choice.
        const float Thickness = IsConfirmed.Get(false) ? UnderlineActivePx : UnderlinePx;
        TNWKSubtitleOverlayPrivate::DrawRect(OutDrawElements, Layer, AllottedGeometry, FVector2f(16.0f, Size.Y - 8.0f + 1.0f),
            FVector2f(FMath::Max(0.0f, Size.X - 32.0f), Thickness), Hex(TEXT("F2695E")) * Tint);
    }

    if (ShowFocusRing.Get(false) && IsSelected.Get(false))
    {
        const float Ring = FocusRingPx;
        const FLinearColor Ink = UiInk() * Tint;
        TNWKSubtitleOverlayPrivate::DrawRect(OutDrawElements, Layer, AllottedGeometry, FVector2f(0.0f, 0.0f), FVector2f(Size.X, Ring), Ink);
        TNWKSubtitleOverlayPrivate::DrawRect(OutDrawElements, Layer, AllottedGeometry, FVector2f(0.0f, Size.Y - Ring), FVector2f(Size.X, Ring), Ink);
        TNWKSubtitleOverlayPrivate::DrawRect(OutDrawElements, Layer, AllottedGeometry, FVector2f(0.0f, 0.0f), FVector2f(Ring, Size.Y), Ink);
        TNWKSubtitleOverlayPrivate::DrawRect(OutDrawElements, Layer, AllottedGeometry, FVector2f(Size.X - Ring, 0.0f), FVector2f(Ring, Size.Y), Ink);
    }
    return Layer;
}

void STNWKChoiceRow::OnMouseEnter(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
    SCompoundWidget::OnMouseEnter(MyGeometry, MouseEvent);
    OnHovered.ExecuteIfBound(Row);
}

FReply STNWKChoiceRow::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
    if (MouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
    {
        return FReply::Unhandled();
    }
    bPressed = true;
    return FReply::Handled().CaptureMouse(SharedThis(this));
}

FReply STNWKChoiceRow::OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
    if (MouseEvent.GetEffectingButton() != EKeys::LeftMouseButton || !bPressed)
    {
        return FReply::Unhandled();
    }
    bPressed = false;
    // A laptop touchpad tap arrives as a left click (INP-09).
    if (MyGeometry.IsUnderLocation(MouseEvent.GetScreenSpacePosition()))
    {
        OnClicked.ExecuteIfBound(Row);
    }
    return FReply::Handled().ReleaseMouseCapture();
}

void STNWKSubtitleOverlay::Construct(const FArguments& InArgs)
{
    Visuals = InArgs._Visuals;
    OnChoiceHovered = InArgs._OnChoiceHovered;
    OnChoiceConfirmed = InArgs._OnChoiceConfirmed;
    OnChoiceMoved = InArgs._OnChoiceMoved;
    IsUseKey = InArgs._IsUseKey;

    SetVisibility(EVisibility::SelfHitTestInvisible);

    ChildSlot
    [
        SNew(SBox)
        .Visibility(EVisibility::SelfHitTestInvisible)
        .HAlign(HAlign_Center)
        .VAlign(VAlign_Center)
        [
            SNew(SDPIScaler)
            .Visibility(EVisibility::SelfHitTestInvisible)
            .DPIScale(this, &STNWKSubtitleOverlay::GetDPIScale)
            [
                SNew(SBox)
                .Visibility(EVisibility::SelfHitTestInvisible)
                .WidthOverride(TNWKCoverLayout::ReferenceWidth)
                .HeightOverride(TNWKCoverLayout::ReferenceHeight)
                .Padding(this, &STNWKSubtitleOverlay::GetBlockPadding)
                [
                    SNew(SVerticalBox)
                    .Visibility(EVisibility::SelfHitTestInvisible)
                    + SVerticalBox::Slot()
                    .FillHeight(1.0f)
                    [
                        SNew(SSpacer)
                    ]
                    + SVerticalBox::Slot()
                    .AutoHeight()
                    .HAlign(HAlign_Center)
                    [
                        SAssignNew(ChoiceHost, SBox)
                        .Visibility(EVisibility::SelfHitTestInvisible)
                        .MaxDesiredWidth(TNWKSubtitleOverlayPrivate::MaxBlockWidthPx)
                    ]
                    + SVerticalBox::Slot()
                    .AutoHeight()
                    .HAlign(HAlign_Center)
                    [
                        SAssignNew(CardBox, SVerticalBox)
                        .Visibility(EVisibility::HitTestInvisible)
                    ]
                ]
            ]
        ]
    ];
}

void STNWKSubtitleOverlay::SetCards(const TArray<FTNWKSubtitleCardView>& Cards, float SubtitlePx, float ScrimAlpha)
{
    using namespace TNWKCoverLayout;

    CardBox->ClearChildren();
    const TSharedPtr<FTNWKCoverVisuals> V = Visuals;

    for (int32 Index = 0; Index < Cards.Num(); ++Index)
    {
        const FTNWKSubtitleCardView& Card = Cards[Index];
        const ETNWKCoverFace TextFace = Card.bCaption ? ETNWKCoverFace::TextItalic : ETNWKCoverFace::Text;

        TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
        if (!Card.SpeakerName.IsEmpty())
        {
            // Speaker name first, in the speaker's colour, always written out (colour is never the only cue).
            Row->AddSlot()
            .AutoWidth()
            .VAlign(VAlign_Top)
            .Padding(FMargin(0.0f, 0.0f, 12.0f, 0.0f))
            [
                SNew(STextBlock)
                .Text(Card.SpeakerName)
                .ColorAndOpacity(FSlateColor(Card.SpeakerColour))
                .LineHeightPercentage(TNWKSubtitleOverlayPrivate::SubtitleLineHeight)
                .Font_Lambda([V, SubtitlePx]() { return V->Font(ETNWKCoverFace::Display, SubtitlePx, ETNWKTextRole::DisplayLarge); })
            ];
        }
        Row->AddSlot()
        .AutoWidth()
        .VAlign(VAlign_Top)
        [
            SNew(STextBlock)
            .Text(FText::FromString(Card.Text))
            .ColorAndOpacity(FSlateColor(UiInk()))
            .LineHeightPercentage(TNWKSubtitleOverlayPrivate::SubtitleLineHeight)
            .Justification(ETextJustify::Left)
            .Font_Lambda([V, SubtitlePx, TextFace]() { return V->Font(TextFace, SubtitlePx, ETNWKTextRole::DisplayLarge); })
        ];

        CardBox->AddSlot()
        .AutoHeight()
        .HAlign(HAlign_Center)
        .Padding(FMargin(0.0f, Index > 0 ? 8.0f : 0.0f, 0.0f, 0.0f))
        [
            SNew(SBox)
            .MaxDesiredWidth(TNWKSubtitleOverlayPrivate::MaxBlockWidthPx)
            [
                SNew(SBorder)
                .BorderImage(TNWKSubtitleOverlayPrivate::ScrimBrush())
                .BorderBackgroundColor(TNWKSubtitleOverlayPrivate::ScrimColour(ScrimAlpha))
                .Padding(FMargin(20.0f, 10.0f))
                [
                    Row
                ]
            ]
        ];
    }
}

void STNWKSubtitleOverlay::SetChoice(const TArray<FTNWKChoiceOptionUI>& Options, float ScrimAlpha)
{
    const TSharedPtr<FTNWKCoverVisuals> V = Visuals;
    TSharedRef<SVerticalBox> List = SNew(SVerticalBox);

    for (int32 Row = 0; Row < Options.Num(); ++Row)
    {
        List->AddSlot()
        .AutoHeight()
        .Padding(FMargin(0.0f, Row > 0 ? TNWKCoverLayout::TargetSpacingPx : 0.0f, 0.0f, 0.0f))
        [
            SNew(STNWKChoiceRow)
            .Row(Row)
            .Text(Options[Row].Text)
            .Visuals(V)
            .IsSelected_Lambda([this, Row]() { return Selected == Row; })
            .IsConfirmed_Lambda([this, Row]() { return Confirmed == Row; })
            .ShowFocusRing_Lambda([this]() { return bFromNavigation; })
            .OnHovered(OnChoiceHovered)
            .OnClicked(OnChoiceConfirmed)
        ];
    }

    ChoiceHost->SetContent(
        SNew(SBox)
        .Padding(FMargin(0.0f, 0.0f, 0.0f, 16.0f))
        [
            SNew(SBorder)
            .BorderImage(TNWKSubtitleOverlayPrivate::ScrimBrush())
            .BorderBackgroundColor(TNWKSubtitleOverlayPrivate::ScrimColour(ScrimAlpha))
            .Padding(FMargin(20.0f, 12.0f))
            [
                List
            ]
        ]);
    bChoiceOpen = Options.Num() > 0;
}

void STNWKSubtitleOverlay::ClearChoice()
{
    ChoiceHost->SetContent(SNullWidget::NullWidget);
    bChoiceOpen = false;
    Confirmed = INDEX_NONE;
}

void STNWKSubtitleOverlay::SetSelection(int32 InSelected, int32 InConfirmed, bool bInFromNavigation)
{
    Selected = InSelected;
    Confirmed = InConfirmed;
    bFromNavigation = bInFromNavigation;
    Invalidate(EInvalidateWidgetReason::Paint);
}

void STNWKSubtitleOverlay::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
    SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
    InheritedScale = FMath::Max(AllottedGeometry.Scale, 0.01f);
    if (Visuals.IsValid())
    {
        Visuals->PhysicalSize = FVector2f(AllottedGeometry.GetLocalSize()) * InheritedScale;
    }
}

FReply STNWKSubtitleOverlay::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
    if (!bChoiceOpen || InKeyEvent.IsRepeat())
    {
        return FReply::Unhandled();
    }

    const FKey Key = InKeyEvent.GetKey();
    if (Key == EKeys::Up || Key == EKeys::Gamepad_DPad_Up)
    {
        OnChoiceMoved.ExecuteIfBound(-1);
        return FReply::Handled();
    }
    if (Key == EKeys::Down || Key == EKeys::Gamepad_DPad_Down)
    {
        OnChoiceMoved.ExecuteIfBound(1);
        return FReply::Handled();
    }
    if (Key == EKeys::Gamepad_FaceButton_Bottom || Key == EKeys::Enter || Key == EKeys::Virtual_Accept || (IsUseKey && IsUseKey(Key)))
    {
        OnChoiceConfirmed.ExecuteIfBound(Selected);
        return FReply::Handled();
    }
    // Everything else reaches the game: a choice never freezes the player or starts a clock.
    return FReply::Unhandled();
}

FNavigationReply STNWKSubtitleOverlay::OnNavigation(const FGeometry& MyGeometry, const FNavigationEvent& InNavigationEvent)
{
    if (!bChoiceOpen)
    {
        return SCompoundWidget::OnNavigation(MyGeometry, InNavigationEvent);
    }
    switch (InNavigationEvent.GetNavigationType())
    {
    case EUINavigation::Up:
    case EUINavigation::Previous:
        OnChoiceMoved.ExecuteIfBound(-1);
        break;
    case EUINavigation::Down:
    case EUINavigation::Next:
        OnChoiceMoved.ExecuteIfBound(1);
        break;
    default:
        break;
    }
    return FNavigationReply::Stop();
}

float STNWKSubtitleOverlay::GetDPIScale() const
{
    const float Layout = Visuals.IsValid() ? Visuals->GetLayoutScale() : 1.0f;
    return Layout / InheritedScale;
}

FMargin STNWKSubtitleOverlay::GetBlockPadding() const
{
    const bool bWide = Visuals.IsValid() && Visuals->bWideHudMargin;
    FMargin Margin = TNWKCoverLayout::HudMargin(bWide);
    Margin.Bottom += TNWKSubtitleOverlayPrivate::AboveHudMarginPx;
    return Margin;
}
