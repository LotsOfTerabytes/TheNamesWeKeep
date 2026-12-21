#include "STNWKNoticeScreen.h"

#include "InputCoreTypes.h"
#include "Input/Events.h"
#include "Input/NavigationReply.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "TNWKCover"

void STNWKNoticeScreen::Construct(const FArguments& InArgs)
{
    using namespace TNWKCoverLayout;

    Visuals = InArgs._Visuals;
    IsArmed = InArgs._IsArmed;
    OnAnswered = InArgs._OnAnswered;
    bControllerSymbols = InArgs._UseControllerSymbols;
    const FTNWKNoticeRequest& Request = InArgs._Request;
    const TSharedPtr<FTNWKCoverVisuals> V = Visuals;
    const float Column = V.IsValid() ? V->NoticeColumnWidth : 960.0f;

    auto BodyFont = [V]() { return V->Font(ETNWKCoverFace::Text, BodyPx, ETNWKTextRole::Body); };

    TSharedRef<SVerticalBox> Stack = SNew(SVerticalBox);

    Stack->AddSlot()
    .AutoHeight()
    [
        SNew(STextBlock)
        .Text(Request.Title)
        .LineHeightPercentage(1.02f)
        .WrapTextAt(Column)
        .ColorAndOpacity(FSlateColor(Ink950()))
        .Font_Lambda([V]() { return V->Font(ETNWKCoverFace::Display, DisplayLargePx, ETNWKTextRole::DisplayLarge); })
    ];

    if (!Request.Body.IsEmpty())
    {
        Stack->AddSlot()
        .AutoHeight()
        .Padding(FMargin(0.0f, 24.0f, 0.0f, 0.0f))
        [
            SNew(STextBlock)
            .Text(Request.Body)
            .WrapTextAt(Column)
            .LineHeightPercentage(BodyLineHeight)
            .ColorAndOpacity(FSlateColor(Ink950()))
            .Font_Lambda(BodyFont)
        ];
    }

    if (Request.Kind == ETNWKNoticeKind::ContinuousSequence)
    {
        // New detail: draft wording for the writers.
        const FText Intro = Request.ExpiringArcTitles.Num() > 0
            ? LOCTEXT("ArcsIntro", "These companion stories close if you go on:")
            : LOCTEXT("ArcsNone", "No companion stories are left open.");

        Stack->AddSlot()
        .AutoHeight()
        .Padding(FMargin(0.0f, 24.0f, 0.0f, 0.0f))
        [
            SNew(STextBlock)
            .Text(Intro)
            .WrapTextAt(Column)
            .LineHeightPercentage(BodyLineHeight)
            .ColorAndOpacity(FSlateColor(Ink800()))
            .Font_Lambda(BodyFont)
        ];

        for (const FText& ArcTitle : Request.ExpiringArcTitles)
        {
            Stack->AddSlot()
            .AutoHeight()
            .Padding(FMargin(24.0f, 8.0f, 0.0f, 0.0f))
            [
                SNew(STextBlock)
                .Text(ArcTitle)
                .WrapTextAt(Column - 24.0f)
                .LineHeightPercentage(BodyLineHeight)
                .ColorAndOpacity(FSlateColor(Ink950()))
                .Font_Lambda(BodyFont)
            ];
        }
    }

    if (!Request.ClosingLine.IsEmpty())
    {
        Stack->AddSlot()
        .AutoHeight()
        .Padding(FMargin(0.0f, 24.0f, 0.0f, 0.0f))
        [
            SNew(STextBlock)
            .Text(Request.ClosingLine)
            .WrapTextAt(Column)
            .LineHeightPercentage(BodyLineHeight)
            .ColorAndOpacity(FSlateColor(Ink950()))
            .Font_Lambda(BodyFont)
        ];
    }

    Stack->AddSlot()
    .AutoHeight()
    .Padding(FMargin(-12.0f, 48.0f, 0.0f, 0.0f))
    [
        SNew(SHorizontalBox)
        + SHorizontalBox::Slot()
        .AutoWidth()
        [
            SNew(STNWKPaperButton)
            .Label(LOCTEXT("NoticeContinue", "Continue"))
            .Glyph_Lambda([this]() { return GlyphFor(ContinueButton); })
            .KeyLabel_Lambda([this]() { return KeyLabelFor(ContinueButton); })
            .IsSelected_Lambda([this]() { return SelectedIndex == ContinueButton; })
            .ShowFocusRing_Lambda([this]() { return bShowFocusRing; })
            .IsPressed_Lambda([this]() { return PressedIndex == ContinueButton; })
            .Visuals(V)
            .OnClicked_Lambda([this]()
            {
                if (IsArmed.Get(false))
                {
                    Answer(ETNWKNoticeAnswer::Continue);
                }
            })
            .OnHovered_Lambda([this]() { Select(ContinueButton, false); })
        ]
        + SHorizontalBox::Slot()
        .AutoWidth()
        .Padding(FMargin(24.0f, 0.0f, 0.0f, 0.0f))
        [
            SNew(STNWKPaperButton)
            .Label(LOCTEXT("NoticeNotYet", "Not yet"))
            .Glyph_Lambda([this]() { return GlyphFor(NotYetButton); })
            .KeyLabel_Lambda([this]() { return KeyLabelFor(NotYetButton); })
            .IsSelected_Lambda([this]() { return SelectedIndex == NotYetButton; })
            .ShowFocusRing_Lambda([this]() { return bShowFocusRing; })
            .IsPressed_Lambda([this]() { return PressedIndex == NotYetButton; })
            .Visuals(V)
            .OnClicked_Lambda([this]()
            {
                if (IsArmed.Get(false))
                {
                    Answer(ETNWKNoticeAnswer::NotYet);
                }
            })
            .OnHovered_Lambda([this]() { Select(NotYetButton, false); })
        ]
    ];

    ChildSlot
    [
        SNew(SBox)
        .Padding_Lambda([V]() { return V.IsValid() ? V->ContentPadding() : FMargin(0.0f); })
        .HAlign(HAlign_Center)
        .VAlign(VAlign_Center)
        [
            SNew(SBox)
            .WidthOverride(Column)
            [
                Stack
            ]
        ]
    ];
}

bool STNWKNoticeScreen::IsAcceptKey(const FKey& Key)
{
    return Key == EKeys::Gamepad_FaceButton_Bottom || Key == EKeys::Enter || Key == EKeys::SpaceBar
        || Key == EKeys::Virtual_Accept;
}

bool STNWKNoticeScreen::IsBackKey(const FKey& Key)
{
    return Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Escape || Key == EKeys::Virtual_Back;
}

FReply STNWKNoticeScreen::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
    const FKey Key = InKeyEvent.GetKey();
    NoteController(Key.IsGamepadKey());

    // While the notice is up it owns input: nothing leaks to the game behind it.
    if (bAnswered || !IsArmed.Get(false) || InKeyEvent.IsRepeat())
    {
        return FReply::Handled();
    }

    if (IsBackKey(Key))
    {
        Answer(ETNWKNoticeAnswer::NotYet);
        return FReply::Handled();
    }

    if (IsAcceptKey(Key))
    {
        PressedIndex = SelectedIndex;
        return FReply::Handled();
    }

    if (Key == EKeys::Left || Key == EKeys::Up || Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_DPad_Up)
    {
        Select(ContinueButton, true);
    }
    else if (Key == EKeys::Right || Key == EKeys::Down || Key == EKeys::Gamepad_DPad_Right || Key == EKeys::Gamepad_DPad_Down)
    {
        Select(NotYetButton, true);
    }
    else if (Key == EKeys::Tab)
    {
        Select(SelectedIndex == ContinueButton ? NotYetButton : ContinueButton, true);
    }
    return FReply::Handled();
}

FReply STNWKNoticeScreen::OnKeyUp(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
    const FKey Key = InKeyEvent.GetKey();
    if (!bAnswered && IsAcceptKey(Key) && PressedIndex != INDEX_NONE && PressedIndex == SelectedIndex && IsArmed.Get(false))
    {
        const int32 Index = PressedIndex;
        PressedIndex = INDEX_NONE;
        Answer(Index == ContinueButton ? ETNWKNoticeAnswer::Continue : ETNWKNoticeAnswer::NotYet);
        return FReply::Handled();
    }
    if (IsAcceptKey(Key))
    {
        PressedIndex = INDEX_NONE;
    }
    return FReply::Handled();
}

FReply STNWKNoticeScreen::OnAnalogValueChanged(const FGeometry& MyGeometry, const FAnalogInputEvent& InAnalogInputEvent)
{
    if (FMath::Abs(InAnalogInputEvent.GetAnalogValue()) > 0.5f)
    {
        NoteController(true);
    }
    // Unhandled so Slate's navigation config turns the left stick into navigation events.
    return FReply::Unhandled();
}

FNavigationReply STNWKNoticeScreen::OnNavigation(const FGeometry& MyGeometry, const FNavigationEvent& InNavigationEvent)
{
    if (!bAnswered && IsArmed.Get(false))
    {
        switch (InNavigationEvent.GetNavigationType())
        {
        case EUINavigation::Left:
        case EUINavigation::Up:
        case EUINavigation::Previous:
            Select(ContinueButton, true);
            break;
        case EUINavigation::Right:
        case EUINavigation::Down:
        case EUINavigation::Next:
            Select(NotYetButton, true);
            break;
        default:
            break;
        }
    }
    // Focus never leaves the notice.
    return FNavigationReply::Stop();
}

FReply STNWKNoticeScreen::OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
    MouseTravelPx += FVector2f(MouseEvent.GetCursorDelta()).Size();
    if (MouseTravelPx >= TNWKCoverLayout::MouseSwitchTravelPx)
    {
        NoteController(false);
    }
    return FReply::Unhandled();
}

FReply STNWKNoticeScreen::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
    NoteController(false);
    // Clicks on the paper itself do nothing, and keep focus on the notice.
    return FReply::Handled().SetUserFocus(SharedThis(this), EFocusCause::Mouse);
}

void STNWKNoticeScreen::Answer(ETNWKNoticeAnswer InAnswer)
{
    if (bAnswered)
    {
        return;
    }
    bAnswered = true;
    PressedIndex = INDEX_NONE;
    OnAnswered.ExecuteIfBound(InAnswer);
}

void STNWKNoticeScreen::Select(int32 Index, bool bFromNavigation)
{
    SelectedIndex = Index;
    bShowFocusRing = bFromNavigation;
    if (PressedIndex != Index)
    {
        PressedIndex = INDEX_NONE;
    }
}

void STNWKNoticeScreen::NoteController(bool bController)
{
    if (bController != bControllerSymbols)
    {
        bControllerSymbols = bController;
    }
    if (bController)
    {
        MouseTravelPx = 0.0f;
    }
}

ETNWKGlyph STNWKNoticeScreen::GlyphFor(int32 Index) const
{
    if (!bControllerSymbols)
    {
        return ETNWKGlyph::KeyCap;
    }
    return Index == ContinueButton ? ETNWKGlyph::Cross : ETNWKGlyph::Circle;
}

FText STNWKNoticeScreen::KeyLabelFor(int32 Index) const
{
    // Confirm and Back are protected bindings (US-UI-05 remapping); labels still come from the key's display name.
    return Index == ContinueButton ? EKeys::Enter.GetDisplayName(false) : EKeys::Escape.GetDisplayName(false);
}

#undef LOCTEXT_NAMESPACE
