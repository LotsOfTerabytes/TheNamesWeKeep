#include "FrontEnd/STNWKSettingsScreen.h"

#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "Paper/TNWKPaperWidgets.h"
#include "Play/STNWKPlayMenu.h"
#include "Prompts/STNWKSymbol.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "TNWKSettingsScreen"

using namespace TNWKCoverLayout;

namespace TNWKSettingsScreenPrivate
{
    static constexpr float PanelWidth = 1500.0f;
    static constexpr float RowPx = 56.0f;
    static constexpr float CellPx = 235.0f;
    static constexpr float ArrowPx = 48.0f;
    static constexpr float RingPx = 8.0f;
}

// ---------------------------------------------------------------------------------------------------------------
// Control

void STNWKSettingControl::Construct(const FArguments& InArgs)
{
    bSlider = InArgs._bSlider;
    Share = InArgs._Share;
    OnShare = InArgs._OnShare;
    OnStep = InArgs._OnStep;
    ChildSlot
    [
        SNew(SBox)
        .WidthOverride(WidthPx)
        .MinDesiredHeight(MinTargetPx)
        .HAlign(bSlider ? HAlign_Right : HAlign_Center)
        .VAlign(VAlign_Center)
        [
            TNWKPaperUi::Text(InArgs._Visuals, InArgs._Value, ETNWKCoverFace::Text, BodyPx, ETNWKTextRole::Body, Ink950())
        ]
    ];
}

int32 STNWKSettingControl::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
    FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
    const FVector2f Size = AllottedGeometry.GetLocalSize();
    const float Middle = Size.Y * 0.5f;
    if (bSlider)
    {
        // A ruled line, inked in up to an upright mark.
        const float At = FMath::Clamp(Share.Get(), 0.0f, 1.0f) * TrackPx;
        TNWKInk::Fill(OutDrawElements, LayerId, AllottedGeometry, FVector2f(0.0f, Middle - 1.0f), FVector2f(TrackPx, 2.0f), Ink400());
        TNWKInk::Fill(OutDrawElements, LayerId + 1, AllottedGeometry, FVector2f(0.0f, Middle - 2.0f), FVector2f(At, 4.0f), Ink950());
        TNWKInk::Fill(OutDrawElements, LayerId + 1, AllottedGeometry, FVector2f(At - 4.0f, Middle - 14.0f), FVector2f(8.0f, 28.0f), Ink950());
    }
    else
    {
        for (const float Side : { -1.0f, 1.0f })
        {
            const FVector2f Tip(Side < 0.0f ? 16.0f : Size.X - 16.0f, Middle);
            TNWKInk::Path(OutDrawElements, LayerId, AllottedGeometry, TArray<FVector2f>{ Tip + FVector2f(-Side * 10.0f, -10.0f), Tip, Tip + FVector2f(-Side * 10.0f, 10.0f) },
                Ink950(), SymbolStrokePx);
        }
    }
    return SCompoundWidget::OnPaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 2, InWidgetStyle, bParentEnabled);
}

void STNWKSettingControl::Drag(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) const
{
    const FVector2f At = MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition());
    OnShare.ExecuteIfBound(FMath::Clamp(At.X / TrackPx, 0.0f, 1.0f));
}

FReply STNWKSettingControl::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
    if (MouseEvent.GetEffectingButton() != EKeys::LeftMouseButton) { return FReply::Unhandled(); }
    if (bSlider)
    {
        Drag(MyGeometry, MouseEvent);
        return FReply::Handled().CaptureMouse(SharedThis(this));
    }
    const FVector2f At = MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition());
    OnStep.ExecuteIfBound(At.X < TNWKSettingsScreenPrivate::ArrowPx ? -1 : 1); // The word itself goes on, as the right arrow does.
    return FReply::Handled();
}

FReply STNWKSettingControl::OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
    return HasMouseCapture() ? FReply::Handled().ReleaseMouseCapture() : FReply::Unhandled();
}

FReply STNWKSettingControl::OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
    if (!HasMouseCapture()) { return FReply::Unhandled(); }
    Drag(MyGeometry, MouseEvent);
    return FReply::Handled();
}

// ---------------------------------------------------------------------------------------------------------------
// Row

void STNWKSettingLine::Construct(const FArguments& InArgs)
{
    IsSelected = InArgs._IsSelected;
    ShowRing = InArgs._ShowRing;
    OnPointed = InArgs._OnPointed;
    OnPressed = InArgs._OnPressed;
    ChildSlot[ InArgs._Content.Widget ];
}

int32 STNWKSettingLine::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
    FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
    const FVector2f Size = AllottedGeometry.GetLocalSize();
    const bool bPicked = IsSelected.Get();
    const float Thick = bPicked ? UnderlinePx : FMath::Max(1.0f, 1.0f / FMath::Max(AllottedGeometry.Scale, 0.1f)); // Never under a pixel, or some rows lose their line.
    TNWKInk::Fill(OutDrawElements, LayerId, AllottedGeometry, FVector2f(12.0f, Size.Y - 6.0f - Thick), FVector2f(FMath::Max(0.0f, Size.X - 24.0f), Thick),
        bPicked ? CardRed() : TNWKPaperUi::Divider());
    if (bPicked && ShowRing.Get()) { TNWKInk::FocusRing(OutDrawElements, LayerId + 1, AllottedGeometry, CardRed()); }
    return SCompoundWidget::OnPaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 2, InWidgetStyle, bParentEnabled);
}

FReply STNWKSettingLine::OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
    // Only a mouse that really moves picks a row: a list scrolling under a resting pointer must not.
    if (!FVector2f(MouseEvent.GetCursorDelta()).IsNearlyZero()) { OnPointed.ExecuteIfBound(); }
    return FReply::Unhandled();
}

FReply STNWKSettingLine::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
    if (MouseEvent.GetEffectingButton() != EKeys::LeftMouseButton || !OnPressed.IsBound()) { return FReply::Unhandled(); }
    OnPressed.Execute();
    return FReply::Handled();
}

// ---------------------------------------------------------------------------------------------------------------
// Screen

void STNWKSettingsScreen::Construct(const FArguments& InArgs)
{
    using namespace TNWKSettingsScreenPrivate;

    Visuals = InArgs._Visuals;
    Settings = InArgs._Settings;
    Remap = InArgs._Remap;
    InUse = InArgs._InUse;
    UsingController = InArgs._UsingController;
    OnEdited = InArgs._OnEdited;
    OnClose = InArgs._OnClose;
    Page = HasPage(InArgs._StartPage) ? InArgs._StartPage : ETNWKSettingsPage::Controls;
    bPadColumn = UsingController.Get();
    bKeys = bPadColumn;

    const bool bCompact = TNWKPaperUi::IsCompact(*Visuals);
    const auto TabFor = [this](const FTNWKSettingsPage& Each) -> TSharedRef<SWidget>
    {
        const ETNWKSettingsPage Which = Each.Page;
        return SNew(STNWKPaperTab).Visuals(Visuals).Label(Each.Title)
            .IsActive_Lambda([this, Which]() { return Page == Which; })
            .OnChosen_Lambda([this, Which]() { SetPage(Which); });
    };
    const auto Symbol = [this](const FKey& Pad, const FKey& Key)
    {
        const FTNWKSymbolSpec PadSpec = TNWKSymbols::ForKey(Pad);
        const FTNWKSymbolSpec KeySpec = TNWKSymbols::ForKey(Key);
        const TAttribute<bool> Controller = UsingController;
        return SNew(STNWKSymbol).Visuals(Visuals).InkColour(Ink950()).Spec_Lambda([Controller, PadSpec, KeySpec]() { return Controller.Get() ? PadSpec : KeySpec; });
    };

    const TSharedRef<SVerticalBox> Upright = SNew(SVerticalBox);
    const TSharedRef<SHorizontalBox> Across = SNew(SHorizontalBox);
    if (bCompact) { Upright->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(12.0f, 6.0f)[ Symbol(EKeys::Gamepad_LeftShoulder, EKeys::Q) ]; }
    else { Across->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 8.0f, 0.0f)[ Symbol(EKeys::Gamepad_LeftShoulder, EKeys::Q) ]; }
    for (const FTNWKSettingsPage& Each : FTNWKSettingsPage::All())
    {
        if (!HasPage(Each.Page)) { continue; }
        if (bCompact) { Upright->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, TargetSpacingPx)[ TabFor(Each) ]; }
        else { Across->AddSlot().AutoWidth().Padding(0.0f, 0.0f, TargetSpacingPx, 0.0f)[ TabFor(Each) ]; }
    }
    if (bCompact) { Upright->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(12.0f, 6.0f)[ Symbol(EKeys::Gamepad_RightShoulder, EKeys::E) ]; }
    else { Across->AddSlot().AutoWidth().VAlign(VAlign_Center)[ Symbol(EKeys::Gamepad_RightShoulder, EKeys::E) ]; }

    // The way out and the way back for a mouse or a touchpad alone.
    const TAttribute<EVisibility> Resting = TAttribute<EVisibility>::CreateLambda([this]() { return IsAsking() || IsListening() ? EVisibility::Collapsed : EVisibility::Visible; });
    const TAttribute<EVisibility> Asking = TAttribute<EVisibility>::CreateLambda([this]() { return IsAsking() ? EVisibility::Visible : EVisibility::Collapsed; });
    const TSharedRef<SWidget> Main = SNew(SVerticalBox)
        + SVerticalBox::Slot().FillHeight(1.0f)
        [
            SAssignNew(List, SScrollBox).ScrollBarAlwaysVisible(true)
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(12.0f, 14.0f, 12.0f, 0.0f)
        [
            SNew(SBox).MinDesiredHeight(76.0f)
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().FillWidth(1.0f)
                [
                    TNWKPaperUi::Text(Visuals, TAttribute<FText>::CreateSP(this, &STNWKSettingsScreen::HelpText), ETNWKCoverFace::Text, 22.0f, ETNWKTextRole::Body, Ink800(), true)
                ]
                + SHorizontalBox::Slot().AutoWidth()
                [
                    SNew(SBox).Visibility(Resting)
                    [
                        SNew(SHorizontalBox)
                        + SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, TargetSpacingPx, 0.0f)
                        [
                            SNew(STNWKPaperTab).Visuals(Visuals).Label(LOCTEXT("PutBack", "Put these back"))
                            .OnChosen_Lambda([this]() { ResetPage(); })
                        ]
                        + SHorizontalBox::Slot().AutoWidth()
                        [
                            SNew(STNWKPaperTab).Visuals(Visuals).Label(LOCTEXT("Done", "Done"))
                            .OnChosen_Lambda([this]() { Close(); })
                        ]
                    ]
                ]
                + SHorizontalBox::Slot().AutoWidth()
                [
                    SNew(SBox).Visibility(Asking)
                    [
                        SNew(SHorizontalBox)
                        + SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, TargetSpacingPx, 0.0f)
                        [
                            SNew(STNWKPaperTab).Visuals(Visuals).Label(LOCTEXT("Swap", "Swap them"))
                            .OnChosen_Lambda([this]() { if (Remap.IsValid()) { Remap->Answer(true); Hints->SetContent(BuildHints()); } })
                        ]
                        + SHorizontalBox::Slot().AutoWidth()
                        [
                            SNew(STNWKPaperTab).Visuals(Visuals).Label(LOCTEXT("LeaveIt", "Leave it"))
                            .OnChosen_Lambda([this]() { if (Remap.IsValid()) { Remap->Answer(false); Hints->SetContent(BuildHints()); } })
                        ]
                    ]
                ]
            ]
        ];

    const TSharedRef<SVerticalBox> Sheet = SNew(SVerticalBox);
    if (!bCompact) { Sheet->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 16.0f)[ Across ]; }
    Sheet->AddSlot().FillHeight(1.0f)
    [
        SNew(SHorizontalBox)
        + SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, bCompact ? 24.0f : 0.0f, 0.0f)[ Upright ]
        + SHorizontalBox::Slot().FillWidth(1.0f)[ Main ]
    ];

    FLinearColor Dim = Scrim();
    Dim.A = 0.85f;
    ChildSlot
    [
        SNew(SOverlay)
        + SOverlay::Slot()[ SNew(SImage).Image(TNWKCoverWidgets::WhiteBrush()).ColorAndOpacity(Dim) ]
        + SOverlay::Slot()
        [
            SNew(STNWKPlayScaler).Visuals(Visuals)
            [
                SNew(SBox).HAlign(HAlign_Center).Padding(FMargin(48.0f, 36.0f, 48.0f, 24.0f))
                [
                    SNew(SBox).WidthOverride(PanelWidth)
                    [
                        SNew(SVerticalBox)
                        + SVerticalBox::Slot().FillHeight(1.0f)
                        [
                            SNew(STNWKSheet).Padding(FMargin(36.0f, 28.0f, 36.0f, 20.0f))[ Sheet ]
                        ]
                        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 14.0f, 0.0f, 0.0f)[ SAssignNew(Hints, SBox) ]
                    ]
                ]
            ]
        ]
    ];
    Refresh();
}

TArray<const FTNWKSettingRow*> STNWKSettingsScreen::RowsOf(ETNWKSettingsPage Which) const
{
    TArray<const FTNWKSettingRow*> Out;
    for (const FTNWKSettingRow& Each : FTNWKSettingsPage::All()[static_cast<int32>(Which)].Rows)
    {
        if (InUse.IsEmpty() || InUse.Contains(Each.Id)) { Out.Add(&Each); }
    }
    return Out;
}

void STNWKSettingsScreen::Refresh()
{
    Shown = RowsOf(Page);
    using TNWKSettingsScreenPrivate::RingPx;
    List->ClearChildren();
    Lines.Reset();
    const int32 Num = IsButtonsPage() ? Remap->GetRows().Num() : Shown.Num();
    Selected = FMath::Clamp(Selected, 0, FMath::Max(0, Num - 1));
    for (int32 Index = 0; Index < Num; ++Index)
    {
        const TSharedRef<SWidget> Line = SNew(STNWKSettingLine)
            .IsSelected_Lambda([this, Index]() { return Selected == Index; })
            .ShowRing_Lambda([this]() { return bKeys; })
            .OnPointed_Lambda([this, Index]() { if (!IsListening() && !IsAsking()) { Selected = Index; bKeys = false; } })
            [
                IsButtonsPage() ? BuildBinding(Index) : BuildSetting(Index)
            ];
        Lines.Add(Line);
        List->AddSlot().Padding(RingPx, Index == 0 ? RingPx : 0.0f, 14.0f, Index == Num - 1 ? RingPx : 0.0f)[ Line ]; // Room for the focus ring, which is drawn outside the row.
    }
    List->ScrollToStart();
    Hints->SetContent(BuildHints());
}

TSharedRef<SWidget> STNWKSettingsScreen::BuildSetting(int32 Index)
{
    const FTNWKSettingRow* Row = Shown[Index];
    return SNew(SBox).MinDesiredHeight(TNWKSettingsScreenPrivate::RowPx).Padding(FMargin(16.0f, 6.0f, 16.0f, 12.0f))
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
            [
                TNWKPaperUi::Text(Visuals, Row->Label, ETNWKCoverFace::Text, BodyPx, ETNWKTextRole::Body, Ink950(), true)
            ]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
            [
                SNew(STNWKSettingControl).Visuals(Visuals).bSlider(Row->Kind == ETNWKSettingKind::Slider)
                .Value_Lambda([this, Row]() { return Row->ValueText(Settings); })
                .Share_Lambda([this, Row]() { return Row->GetShare(Settings); })
                .OnShare_Lambda([this, Row, Index](float NewShare)
                {
                    Selected = Index;
                    if (Row->SetShare(Settings, NewShare)) { Edited(); }
                })
                .OnStep_Lambda([this, Index](int32 Delta) { Selected = Index; Step(Index, Delta, true); })
            ]
        ];
}

TSharedRef<SWidget> STNWKSettingsScreen::BuildBinding(int32 Index)
{
    return SNew(SBox).MinDesiredHeight(TNWKSettingsScreenPrivate::RowPx).Padding(FMargin(16.0f, 6.0f, 16.0f, 12.0f))
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
            [
                TNWKPaperUi::Text(Visuals, Remap->GetRows()[Index].Label, ETNWKCoverFace::Text, BodyPx, ETNWKTextRole::Body, Ink950(), true)
            ]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ BuildBindingCell(Index, false) ]
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(TargetSpacingPx, 0.0f, 0.0f, 0.0f)[ BuildBindingCell(Index, true) ]
        ];
}

TSharedRef<SWidget> STNWKSettingsScreen::BuildBindingCell(int32 Index, bool bPad)
{
    const TSharedPtr<FTNWKRemapModel> Model = Remap;
    const auto Row = [Model, Index]() -> const FTNWKBindingRow* { return Model->GetRows().IsValidIndex(Index) ? &Model->GetRows()[Index] : nullptr; };
    const auto Waiting = [Model, Index, bPad]() { return Model->GetState() == FTNWKRemapModel::EState::Listening && Model->GetRow() == Index && Model->IsPad() == bPad; };
    return SNew(STNWKSettingLine)
        .IsSelected_Lambda([this, Index, bPad]() { return Selected == Index && bPadColumn == bPad; })
        .OnPointed_Lambda([this, Index, bPad]() { if (!IsListening() && !IsAsking()) { Selected = Index; bPadColumn = bPad; bKeys = false; } })
        .OnPressed_Lambda([this, Index, bPad]()
        {
            Selected = Index;
            bPadColumn = bPad;
            Remap->Begin(Index, bPad);
            Hints->SetContent(BuildHints());
        })
        [
            SNew(SBox).WidthOverride(TNWKSettingsScreenPrivate::CellPx).HeightOverride(52.0f).HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(FMargin(0.0f, 0.0f, 0.0f, 8.0f))
            [
                SNew(SOverlay)
                + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
                [
                    SNew(STNWKSymbol).Visuals(Visuals).InkColour(Ink950())
                    .Spec_Lambda([Row, Waiting, bPad]()
                    {
                        const FTNWKBindingRow* Now = Row();
                        return Now && !Waiting() ? TNWKSymbols::ForKey(Now->GetKey(bPad)) : FTNWKSymbolSpec();
                    })
                ]
                + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
                [
                    TNWKPaperUi::Text(Visuals, TAttribute<FText>::CreateLambda([Row, Waiting, bPad]()
                    {
                        const FTNWKBindingRow* Now = Row();
                        if (Waiting()) { return bPad ? LOCTEXT("PressAButton", "Press a button") : LOCTEXT("PressAKey", "Press a key"); }
                        return Now && !Now->GetKey(bPad).IsValid() ? LOCTEXT("NoKey", "Nothing") : FText();
                    }), ETNWKCoverFace::TextItalic, 22.0f, ETNWKTextRole::Button, Ink800())
                ]
            ]
        ];
}

TSharedRef<SWidget> STNWKSettingsScreen::BuildHints() const
{
    TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
    const auto One = [&Row, this](const FKey& Pad, const FKey& Key, const FText& Label)
    {
        Row->AddSlot().AutoWidth()[ TNWKPaperUi::Hint(Visuals, UsingController, Pad, Key, Label, UiInk()) ];
    };
    if (IsListening()) { return Row; } // The line on the page says how to leave it.
    if (IsAsking())
    {
        One(EKeys::Gamepad_FaceButton_Bottom, EKeys::Enter, LOCTEXT("Swap", "Swap them"));
        One(EKeys::Gamepad_FaceButton_Right, EKeys::Escape, LOCTEXT("LeaveIt", "Leave it"));
        return Row;
    }
    Row->AddSlot().AutoWidth()[ TNWKPaperUi::Hint2(Visuals, UsingController, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_DPad_Right, EKeys::Left, EKeys::Right,
        IsButtonsPage() ? LOCTEXT("Column", "Keyboard or controller") : LOCTEXT("Change", "Change"), UiInk()) ];
    if (IsButtonsPage()) { One(EKeys::Gamepad_FaceButton_Bottom, EKeys::Enter, LOCTEXT("NewKey", "Give it another")); }
    One(EKeys::Gamepad_FaceButton_Left, EKeys::R, IsButtonsPage() ? LOCTEXT("ResetColumn", "Put this column back") : LOCTEXT("ResetPage", "Put this page back"));
    One(EKeys::Gamepad_FaceButton_Right, EKeys::Escape, LOCTEXT("Done", "Done"));
    return Row;
}

FText STNWKSettingsScreen::HelpText() const
{
    if (IsButtonsPage())
    {
        return Remap->GetMessage().IsEmpty() ? LOCTEXT("ButtonsHelp", "Left column: keyboard and mouse. Right column: controller.") : Remap->GetMessage();
    }
    return Shown.IsValidIndex(Selected) ? Shown[Selected]->Help : FText();
}

void STNWKSettingsScreen::SetPage(ETNWKSettingsPage InPage)
{
    if (InPage == Page) { return; }
    if (Remap.IsValid()) { Remap->Cancel(); }
    Page = InPage;
    Selected = 0;
    Refresh();
}

void STNWKSettingsScreen::Turn(int32 Delta)
{
    const int32 Num = static_cast<int32>(ETNWKSettingsPage::Count);
    int32 Next = static_cast<int32>(Page);
    do { Next = (Next + Delta + Num) % Num; } while (!HasPage(static_cast<ETNWKSettingsPage>(Next)));
    SetPage(static_cast<ETNWKSettingsPage>(Next));
}

void STNWKSettingsScreen::Select(int32 Delta)
{
    bKeys = true;
    if (Lines.Num() == 0) { return; }
    Selected = (Selected + Delta + Lines.Num()) % Lines.Num();
    List->ScrollDescendantIntoView(Lines[Selected], !Visuals->bReducedMotion, EDescendantScrollDestination::IntoView, TNWKSettingsScreenPrivate::RingPx);
}

void STNWKSettingsScreen::Step(int32 Index, int32 Delta, bool bWrap)
{
    if (Shown.IsValidIndex(Index) && Shown[Index]->StepBy(Settings, Delta, bWrap)) { Edited(); }
}

void STNWKSettingsScreen::Edited()
{
    // The screen itself changes with the text size and the margin: everything it draws reads Visuals.
    OnEdited.ExecuteIfBound(Settings);
}

void STNWKSettingsScreen::ResetPage()
{
    if (IsButtonsPage())
    {
        Remap->ResetDevice(bPadColumn);
        return;
    }
    const FTNWKPlayerSettings Fresh;
    for (const FTNWKSettingRow* Row : Shown) { Row->Set(Settings, Row->Get(Fresh)); }
    Edited();
}

void STNWKSettingsScreen::Close()
{
    if (Remap.IsValid()) { Remap->Cancel(); }
    const FSimpleDelegate Done = OnClose; // It removes this widget.
    Done.ExecuteIfBound();
}

FReply STNWKSettingsScreen::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
    const FKey Key = InKeyEvent.GetKey();
    const bool bRepeat = InKeyEvent.IsRepeat();
    if (IsListening())
    {
        // The key that asked for a new key is still coming up: its repeats are not the answer.
        if (!bRepeat)
        {
            Remap->OnKey(Key);
            JustGiven = Key;
            Hints->SetContent(BuildHints());
        }
        return FReply::Handled();
    }
    if (bRepeat && Key == JustGiven) { return FReply::Handled(); }
    JustGiven = FKey();
    if (IsAsking())
    {
        if (!bRepeat && (TNWKPaperUi::IsAcceptKey(Key) || TNWKPaperUi::IsBackKey(Key)))
        {
            Remap->Answer(TNWKPaperUi::IsAcceptKey(Key));
            Hints->SetContent(BuildHints());
        }
        return FReply::Handled();
    }

    // Up, down, left and right repeat while held; everything else is one press.
    if (Key == EKeys::Up || Key == EKeys::W || Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_LeftStick_Up) { Select(-1); return FReply::Handled(); }
    if (Key == EKeys::Down || Key == EKeys::S || Key == EKeys::Gamepad_DPad_Down || Key == EKeys::Gamepad_LeftStick_Down) { Select(1); return FReply::Handled(); }
    const bool bLess = Key == EKeys::Left || Key == EKeys::A || Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_LeftStick_Left;
    const bool bMore = Key == EKeys::Right || Key == EKeys::D || Key == EKeys::Gamepad_DPad_Right || Key == EKeys::Gamepad_LeftStick_Right;
    if (bLess || bMore)
    {
        bKeys = true;
        if (IsButtonsPage())
        {
            bPadColumn = bMore;
        }
        else if (Shown.IsValidIndex(Selected) && (!bRepeat || Shown[Selected]->Kind == ETNWKSettingKind::Slider))
        {
            Step(Selected, bLess ? -1 : 1, false);
        }
        return FReply::Handled();
    }
    if (bRepeat) { return FReply::Handled(); }

    if (TNWKPaperUi::IsBackKey(Key) || Key == EKeys::Gamepad_Special_Right) { Close(); }
    else if (Key == EKeys::Gamepad_LeftShoulder || Key == EKeys::Q) { Turn(-1); }
    else if (Key == EKeys::Gamepad_RightShoulder || Key == EKeys::E || Key == EKeys::Tab) { Turn(1); }
    else if (Key == EKeys::Gamepad_FaceButton_Left || Key == EKeys::R) { ResetPage(); }
    else if (TNWKPaperUi::IsAcceptKey(Key))
    {
        bKeys = true;
        if (IsButtonsPage())
        {
            Remap->Begin(Selected, bPadColumn);
            Hints->SetContent(BuildHints());
        }
        else
        {
            Step(Selected, 1, true);
        }
    }
    return FReply::Handled(); // Nothing leaks to the game behind it.
}

FReply STNWKSettingsScreen::OnPreviewMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
    if (!IsListening()) { return FReply::Unhandled(); }
    if (Remap->IsPad()) { Remap->Cancel(); } // Back at the mouse: the controller's button isn't coming.
    else { Remap->OnKey(MouseEvent.GetEffectingButton()); }
    Hints->SetContent(BuildHints());
    return FReply::Handled();
}

FReply STNWKSettingsScreen::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
    return FReply::Handled().SetUserFocus(SharedThis(this), EFocusCause::Mouse); // A click on the paper keeps the keys working.
}

#undef LOCTEXT_NAMESPACE
