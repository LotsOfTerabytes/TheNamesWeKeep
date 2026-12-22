#include "Play/STNWKPlayMenu.h"

#include "Cover/STNWKPaperButton.h"
#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

using namespace TNWKCoverLayout;

namespace
{
    constexpr float ColumnWidth = 960.0f;
    constexpr float FullScreenWidth = 1240.0f;
    constexpr float ParagraphGap = 14.0f;

    bool IsAccept(const FKey& Key)
    {
        return Key == EKeys::Gamepad_FaceButton_Bottom || Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == EKeys::Virtual_Accept;
    }

    bool IsBack(const FKey& Key)
    {
        return Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Escape || Key == EKeys::Virtual_Back;
    }
}

void STNWKPlayScaler::Construct(const FArguments& InArgs)
{
    Visuals = InArgs._Visuals;
    SetVisibility(EVisibility::SelfHitTestInvisible);
    ChildSlot.HAlign(HAlign_Center).VAlign(VAlign_Center)
    [
        SNew(SDPIScaler)
        .Visibility(EVisibility::SelfHitTestInvisible)
        .DPIScale_Lambda([this]() { return Visuals->GetLayoutScale() / InheritedScale; })
        [
            SNew(SBox)
            .Visibility(EVisibility::SelfHitTestInvisible)
            .WidthOverride(ReferenceWidth)
            .HeightOverride(ReferenceHeight)
            [
                InArgs._Content.Widget
            ]
        ]
    ];
}

void STNWKPlayScaler::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
    SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
    InheritedScale = FMath::Max(AllottedGeometry.Scale, 0.01f);
    Visuals->PhysicalSize = FVector2f(AllottedGeometry.GetLocalSize()) * InheritedScale;
}

void STNWKPlayMenu::Construct(const FArguments& InArgs)
{
    const TSharedPtr<FTNWKCoverVisuals> Visuals = InArgs._Visuals;
    const FTNWKPlayMenu& Menu = InArgs._Menu;
    OnChosen = InArgs._OnChosen;
    NumButtons = Menu.Buttons.Num();
    BackButton = Menu.BackButton;
    OnAdjust = Menu.OnAdjust;
    Selected = FMath::Clamp(Menu.FirstSelected, 0, FMath::Max(0, NumButtons - 1));

    const auto FontOf = [Visuals](ETNWKCoverFace Face, float Px, ETNWKTextRole Role)
    {
        return TAttribute<FSlateFontInfo>::CreateLambda([Visuals, Face, Px, Role]() { return Visuals->Font(Face, Px, Role); });
    };

    const TSharedRef<SVerticalBox> Column = SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight()
        [
            SNew(STextBlock).Text(Menu.Title).ColorAndOpacity(Ink950()).AutoWrapText(true)
            .Font(FontOf(ETNWKCoverFace::Display, Menu.bFullScreen ? DisplayHeroPx : DisplayLargePx,
                Menu.bFullScreen ? ETNWKTextRole::DisplayHero : ETNWKTextRole::DisplayLarge))
        ]
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.0f, RuleGapPx * 0.5f, 0.0f, RuleGapPx)
        [
            SNew(SBox).WidthOverride(Visuals->RuleWidth).HeightOverride(RulePx)
            [
                SNew(SImage).Image(TNWKCoverWidgets::WhiteBrush()).ColorAndOpacity(CardRed())
            ]
        ];

    if (!Menu.Line.IsEmpty())
    {
        Column->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, RuleGapPx)
        [
            SNew(STextBlock).Text(Menu.Line).ColorAndOpacity(Ink800()).AutoWrapText(true)
            .Font(FontOf(ETNWKCoverFace::PrintItalic, BodyPx, ETNWKTextRole::Body))
        ];
    }
    for (const FText& Paragraph : Menu.Body)
    {
        Column->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, ParagraphGap)
        [
            SNew(STextBlock).Text(Paragraph).ColorAndOpacity(Ink950()).AutoWrapText(true).LineHeightPercentage(1.15f)
            .Font(FontOf(ETNWKCoverFace::Text, BodyPx, ETNWKTextRole::Body))
        ];
    }
    for (int32 Index = 0; Index < NumButtons; ++Index)
    {
        Column->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(-12.0f, Index == 0 ? RuleGapPx : TargetSpacingPx, 0.0f, 0.0f)
        [
            SNew(STNWKPaperButton)
            .Label(Menu.Buttons[Index])
            .Visuals(Visuals)
            .Glyph_Lambda([this]() { return bGamepad ? ETNWKGlyph::Cross : ETNWKGlyph::KeyCap; })
            .KeyLabel(NSLOCTEXT("TNWKPlay", "EnterKey", "Enter"))
            .ShowGlyph_Lambda([this, Index]() { return Selected == Index; }) // One key, one button: the one it would press.
            .IsSelected_Lambda([this, Index]() { return Selected == Index; })
            .ShowFocusRing_Lambda([this, Index]() { return bKeys && Selected == Index; })
            .IsPressed_Lambda([this, Index]() { return Pressed == Index; })
            .OnHovered_Lambda([this, Index]() { Selected = Index; bKeys = false; })
            .OnClicked_Lambda([this, Index]() { OnChosen.ExecuteIfBound(Index); })
        ];
    }
    if (!Menu.Footnote.IsEmpty())
    {
        Column->AddSlot().AutoHeight().Padding(0.0f, RuleGapPx * 2.0f, 0.0f, 0.0f)
        [
            SNew(STextBlock).Text(Menu.Footnote).ColorAndOpacity(Ink600()).AutoWrapText(true)
            .Font(FontOf(ETNWKCoverFace::Text, MinTextPxAtReference, ETNWKTextRole::Small))
        ];
    }

    FLinearColor Dim = Scrim();
    Dim.A = 0.74f;
    ChildSlot
    [
        SNew(SOverlay)
        + SOverlay::Slot()
        [
            SNew(SImage).Image(TNWKCoverWidgets::WhiteBrush()).ColorAndOpacity(Menu.bFullScreen ? Paper() : Dim)
        ]
        + SOverlay::Slot()
        [
            SNew(STNWKPlayScaler).Visuals(Visuals)
            [
                SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)
                [
                    SNew(SBox).WidthOverride(Menu.bFullScreen ? FullScreenWidth : ColumnWidth)
                    [
                        SNew(SBorder).BorderImage(TNWKCoverWidgets::WhiteBrush()).BorderBackgroundColor(Paper())
                        .Padding(FMargin(RuleGapPx * 2.0f))
                        [
                            Column
                        ]
                    ]
                ]
            ]
        ]
    ];
}

void STNWKPlayMenu::Select(int32 Delta)
{
    bKeys = true;
    if (NumButtons > 0)
    {
        Selected = (Selected + Delta + NumButtons) % NumButtons;
    }
}

FReply STNWKPlayMenu::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
    const FKey Key = InKeyEvent.GetKey();
    bGamepad = Key.IsGamepadKey();
    if (InKeyEvent.IsRepeat())
    {
        return FReply::Handled();
    }
    if (IsAccept(Key))
    {
        Pressed = Selected;
    }
    else if (IsBack(Key))
    {
        if (BackButton != INDEX_NONE)
        {
            OnChosen.ExecuteIfBound(BackButton);
        }
    }
    else if (Key == EKeys::Up || Key == EKeys::W || Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_LeftStick_Up)
    {
        Select(-1);
    }
    else if (Key == EKeys::Down || Key == EKeys::S || Key == EKeys::Tab || Key == EKeys::Gamepad_DPad_Down || Key == EKeys::Gamepad_LeftStick_Down)
    {
        Select(1);
    }
    else if (OnAdjust)
    {
        const bool bLess = Key == EKeys::Left || Key == EKeys::A || Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_LeftStick_Left;
        const bool bMore = Key == EKeys::Right || Key == EKeys::D || Key == EKeys::Gamepad_DPad_Right || Key == EKeys::Gamepad_LeftStick_Right;
        if (bLess || bMore)
        {
            const TFunction<void(int32, int32)> Adjust = OnAdjust; // It may replace this menu.
            Adjust(Selected, bLess ? -1 : 1);
        }
    }
    return FReply::Handled(); // An open menu owns input: nothing leaks to the game behind it.
}

FReply STNWKPlayMenu::OnKeyUp(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
    if (IsAccept(InKeyEvent.GetKey()) && Pressed != INDEX_NONE)
    {
        const int32 Chosen = Pressed;
        Pressed = INDEX_NONE;
        OnChosen.ExecuteIfBound(Chosen);
    }
    return FReply::Handled();
}
