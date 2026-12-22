#include "Paper/TNWKPaperWidgets.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Prompts/STNWKSymbol.h"
#include "Rendering/DrawElements.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

using namespace TNWKCoverLayout;

namespace TNWKPaperUi
{
    bool IsCompact(const FTNWKCoverVisuals& Visuals)
    {
        return Visuals.GetLayoutScale() < 0.9f;
    }

    TAttribute<FSlateFontInfo> Font(const TSharedPtr<FTNWKCoverVisuals>& Visuals, ETNWKCoverFace Face, float Px, ETNWKTextRole Role)
    {
        return TAttribute<FSlateFontInfo>::CreateLambda([Visuals, Face, Px, Role]() { return Visuals->Font(Face, Px, Role); });
    }

    TSharedRef<STextBlock> Text(const TSharedPtr<FTNWKCoverVisuals>& Visuals, const TAttribute<FText>& Words, ETNWKCoverFace Face, float Px,
        ETNWKTextRole Role, const FLinearColor& Colour, bool bWrap)
    {
        return SNew(STextBlock)
            .Text(Words)
            .Font(Font(Visuals, Face, Px, Role))
            .ColorAndOpacity(FSlateColor(Colour))
            .AutoWrapText(bWrap);
    }

    static TSharedRef<SWidget> HintSymbol(const TSharedPtr<FTNWKCoverVisuals>& Visuals, const TAttribute<bool>& UsingController, const FKey& Pad, const FKey& Key,
        const FLinearColor& Ink)
    {
        const FTNWKSymbolSpec PadSpec = TNWKSymbols::ForKey(Pad);
        const FTNWKSymbolSpec KeySpec = TNWKSymbols::ForKey(Key);
        return SNew(STNWKSymbol)
            .Visuals(Visuals)
            .InkColour(Ink)
            .Spec_Lambda([UsingController, PadSpec, KeySpec]() { return UsingController.Get() ? PadSpec : KeySpec; });
    }

    TSharedRef<SWidget> Hint(const TSharedPtr<FTNWKCoverVisuals>& Visuals, const TAttribute<bool>& UsingController, const FKey& Pad, const FKey& Key,
        const FText& Label, const FLinearColor& Ink)
    {
        return Hint2(Visuals, UsingController, Pad, FKey(), Key, FKey(), Label, Ink);
    }

    TSharedRef<SWidget> Hint2(const TSharedPtr<FTNWKCoverVisuals>& Visuals, const TAttribute<bool>& UsingController, const FKey& PadA, const FKey& PadB,
        const FKey& KeyA, const FKey& KeyB, const FText& Label, const FLinearColor& Ink)
    {
        return SNew(SHorizontalBox)
            .Visibility(EVisibility::HitTestInvisible)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [
                HintSymbol(Visuals, UsingController, PadA, KeyA, Ink)
            ]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4.0f, 0.0f, 0.0f, 0.0f)
            [
                HintSymbol(Visuals, UsingController, PadB, KeyB, Ink)
            ]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.0f, 0.0f, 28.0f, 0.0f)
            [
                Text(Visuals, Label, ETNWKCoverFace::Text, MinTextPxAtReference, ETNWKTextRole::Small, Ink)
            ];
    }

    bool IsBackKey(const FKey& Key)
    {
        return Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Escape || Key == EKeys::Virtual_Back;
    }

    bool IsAcceptKey(const FKey& Key)
    {
        return Key == EKeys::Gamepad_FaceButton_Bottom || Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == EKeys::Virtual_Accept;
    }
}

void STNWKSheet::Construct(const FArguments& InArgs)
{
    Kind = InArgs._Kind;
    ChildSlot.Padding(InArgs._Padding)
    [
        InArgs._Content.Widget
    ];
}

int32 STNWKSheet::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
    FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
    static const FSlateRoundedBoxBrush Corner(FLinearColor::White, 2.0f);
    static const FSlateRoundedBoxBrush Soft(FLinearColor::White, 10.0f);
    const FVector2f Size = AllottedGeometry.GetLocalSize();

    // Level 2, lit from the upper left. Three flat layers stand in for the baked sprite until there is one; no blur.
    for (int32 Step = 3; Step >= 1; --Step)
    {
        const float Spread = 5.0f * static_cast<float>(Step);
        FSlateDrawElement::MakeBox(OutDrawElements, LayerId,
            AllottedGeometry.ToPaintGeometry(Size + FVector2f(Spread, Spread), FSlateLayoutTransform(FVector2f(-Spread * 0.25f, Spread * 0.5f + 2.0f))),
            &Soft, ESlateDrawEffect::None, TNWKInk::Alpha(Scrim(), 0.09f));
    }
    const FLinearColor Ground = Kind == ETNWKSheetKind::Squared ? TNWKPaperUi::PaperAmos() : Kind == ETNWKSheetKind::Ledger ? TNWKPaperUi::PaperNell() : Paper();
    FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 1, AllottedGeometry.ToPaintGeometry(), &Corner, ESlateDrawEffect::None, Ground);

    if (Kind == ETNWKSheetKind::Squared)
    {
        const FLinearColor Grid = TNWKPaperUi::GridLine();
        for (float X = 15.0f; X < Size.X; X += 15.0f) { TNWKInk::Fill(OutDrawElements, LayerId + 2, AllottedGeometry, FVector2f(X, 0.0f), FVector2f(1.0f, Size.Y), Grid); }
        for (float Y = 15.0f; Y < Size.Y; Y += 15.0f) { TNWKInk::Fill(OutDrawElements, LayerId + 2, AllottedGeometry, FVector2f(0.0f, Y), FVector2f(Size.X, 1.0f), Grid); }
    }
    else if (Kind == ETNWKSheetKind::Ledger)
    {
        for (float Y = 104.0f; Y < Size.Y - 12.0f; Y += 26.0f)
        {
            TNWKInk::Fill(OutDrawElements, LayerId + 2, AllottedGeometry, FVector2f(0.0f, Y), FVector2f(Size.X, 1.0f), TNWKPaperUi::LedgerRule());
        }
        TNWKInk::Fill(OutDrawElements, LayerId + 3, AllottedGeometry, FVector2f(44.0f, 0.0f), FVector2f(1.0f, Size.Y), TNWKPaperUi::LedgerMargin());
        TNWKInk::Fill(OutDrawElements, LayerId + 3, AllottedGeometry, FVector2f(48.0f, 0.0f), FVector2f(1.0f, Size.Y), TNWKPaperUi::LedgerMargin());
    }
    return SCompoundWidget::OnPaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 4, InWidgetStyle, bParentEnabled);
}

void STNWKPaperTab::Construct(const FArguments& InArgs)
{
    IsActive = InArgs._IsActive;
    OnChosen = InArgs._OnChosen;
    const TAttribute<bool> Active = IsActive;
    ChildSlot
    [
        SNew(SBox)
        .MinDesiredHeight(TNWKPaperUi::TabRowPx - 8.0f)
        .VAlign(VAlign_Center)
        .Padding(FMargin(18.0f, 6.0f))
        [
            SNew(STextBlock)
            .Text(InArgs._Label)
            .Font(TNWKPaperUi::Font(InArgs._Visuals, ETNWKCoverFace::Display, TNWKPaperUi::MenuItemPx, ETNWKTextRole::Button))
            .ColorAndOpacity_Lambda([Active]() { return FSlateColor(Active.Get() ? Ink950() : Ink800()); })
        ]
    ];
}

int32 STNWKPaperTab::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
    FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
    if (IsActive.Get() || IsHovered())
    {
        TNWKInk::Fill(OutDrawElements, LayerId, AllottedGeometry, FVector2f(8.0f, 0.0f), FVector2f(FMath::Max(0.0f, AllottedGeometry.GetLocalSize().X - 16.0f), RulePx), CardRed());
    }
    return SCompoundWidget::OnPaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 1, InWidgetStyle, bParentEnabled);
}

FReply STNWKPaperTab::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
    if (MouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
    {
        return FReply::Unhandled();
    }
    OnChosen.ExecuteIfBound();
    return FReply::Handled();
}
