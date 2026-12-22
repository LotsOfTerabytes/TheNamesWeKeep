#include "Prompts/TNWKPromptSubsystem.h"

#include "Cover/TNWKCoverStyle.h"
#include "Cover/TNWKCoverVisuals.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/Events.h"
#include "Misc/App.h"
#include "Play/STNWKPlayMenu.h"
#include "Prompts/STNWKSymbol.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

/** Watches which device is touched, and never keeps an event for itself. */
class FTNWKDeviceWatcher : public IInputProcessor
{
public:
    explicit FTNWKDeviceWatcher(UTNWKPromptSubsystem* InOwner) : Owner(InOwner) {}

    virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override {}

    virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
    {
        UTNWKPromptSubsystem* Prompts = Owner.Get();
        return Tell(Prompts && Prompts->Switch.OnKeyOrButton(InKeyEvent.GetKey()));
    }

    virtual bool HandleAnalogInputEvent(FSlateApplication& SlateApp, const FAnalogInputEvent& InAnalogInputEvent) override
    {
        UTNWKPromptSubsystem* Prompts = Owner.Get();
        return Tell(Prompts && InAnalogInputEvent.GetKey().IsGamepadKey() && Prompts->Switch.OnStick(InAnalogInputEvent.GetAnalogValue()));
    }

    virtual bool HandleMouseMoveEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override
    {
        UTNWKPromptSubsystem* Prompts = Owner.Get();
        return Tell(Prompts && Prompts->Switch.OnMouseTravel(static_cast<float>(FVector2f(MouseEvent.GetCursorDelta()).Size())));
    }

    virtual bool HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override
    {
        UTNWKPromptSubsystem* Prompts = Owner.Get();
        return Tell(Prompts && Prompts->Switch.OnKeyOrButton(MouseEvent.GetEffectingButton()));
    }

    virtual const TCHAR* GetDebugName() const override { return TEXT("TNWKDeviceWatcher"); }

private:
    bool Tell(bool bChanged)
    {
        if (bChanged) { Owner->DeviceChanged(); }
        return false;
    }

    TWeakObjectPtr<UTNWKPromptSubsystem> Owner;
};

namespace TNWKPromptWidgets
{
    using namespace TNWKCoverLayout;

    /** Moves the fades on. The only thing on the prompt layer that ticks. */
    class SPromptTicker : public SCompoundWidget
    {
    public:
        SLATE_BEGIN_ARGS(SPromptTicker) {}
            SLATE_ARGUMENT(TWeakObjectPtr<UTNWKPromptSubsystem>, Owner)
            SLATE_DEFAULT_SLOT(FArguments, Content)
        SLATE_END_ARGS()

        void Construct(const FArguments& InArgs)
        {
            Owner = InArgs._Owner;
            SetVisibility(EVisibility::HitTestInvisible);
            ChildSlot[ InArgs._Content.Widget ];
        }

        virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override
        {
            SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
            if (UTNWKPromptSubsystem* Prompts = Owner.Get()) { Prompts->AdvanceFades(InDeltaTime); }
        }

    private:
        TWeakObjectPtr<UTNWKPromptSubsystem> Owner;
    };

    static TAttribute<FSlateFontInfo> PromptFont(const TSharedPtr<FTNWKCoverVisuals>& Visuals, ETNWKCoverFace Face, float Px, ETNWKTextRole TextRole)
    {
        return TAttribute<FSlateFontInfo>::CreateLambda([Visuals, Face, Px, TextRole]() { return Visuals->Font(Face, Px, TextRole); });
    }

    static TSharedRef<SWidget> BuildRow(const TSharedPtr<FTNWKCoverVisuals>& Visuals, TWeakObjectPtr<UTNWKPromptSubsystem> Owner, int32 Index)
    {
        const auto Row = [Owner, Index]() -> const UTNWKPromptSubsystem::FRow&
        {
            static const UTNWKPromptSubsystem::FRow None{};
            return Owner.IsValid() ? Owner->GetRow(Index) : None;
        };
        return SNew(SBorder)
            .BorderImage(TNWKCoverWidgets::WhiteBrush())
            .BorderBackgroundColor_Lambda([Row]() { return FSlateColor(TNWKInk::Alpha(Scrim(), 0.6f * Row().Opacity)); })
            .ColorAndOpacity_Lambda([Row]() { return FLinearColor(1.0f, 1.0f, 1.0f, Row().Opacity); })
            .Visibility_Lambda([Row]() { return Row().Opacity > 0.0f ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
            .Padding(FMargin(8.0f, 4.0f, 16.0f, 4.0f))
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                [
                    SNew(STNWKSymbol).Visuals(Visuals).InkColour(UiInk()).bOnScrim(true)
                    .Spec_Lambda([Row, Owner]()
                    {
                        return Owner.IsValid() ? TNWKSymbols::ForKey(Owner->GetKey(Row().Entry.Role, Owner->IsUsingController())) : FTNWKSymbolSpec();
                    })
                    .HoldProgress_Lambda([Row]() { return Row().Entry.bHold ? Row().Entry.Progress : -1.0f; })
                    .IsPressed_Lambda([Row]() { return Row().Entry.bPressed; })
                ]
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(14.0f, 0.0f, 0.0f, 0.0f)
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight()
                    [
                        SNew(STextBlock).ColorAndOpacity(UiMuted())
                        .Font(PromptFont(Visuals, ETNWKCoverFace::Text, MinTextPxAtReference, ETNWKTextRole::Small))
                        .Text_Lambda([Row]() { return Row().Entry.bToggle ? NSLOCTEXT("TNWKPrompts", "Toggle", "Toggle") : NSLOCTEXT("TNWKPrompts", "Hold", "Hold"); })
                        .Visibility_Lambda([Row]() { return Row().Entry.bHold ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
                    ]
                    + SVerticalBox::Slot().AutoHeight()
                    [
                        SNew(STextBlock).ColorAndOpacity(UiInk())
                        .Font(PromptFont(Visuals, ETNWKCoverFace::Display, 32.0f, ETNWKTextRole::Button))
                        .Text_Lambda([Row]() { return Row().Entry.Verb; })
                    ]
                ]
            ];
    }
}

void UTNWKPromptSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Visuals = MakeShared<FTNWKCoverVisuals>();
    Visuals->InitFromStyle(*GetDefault<UTNWKCoverStyle>(), nullptr, nullptr, nullptr);
    Wanted.Reserve(8);

    // INP-02 and INP-08's defaults, until the live bindings are handed over.
    SetKeys(ETNWKPromptRole::Primary, EKeys::Gamepad_FaceButton_Bottom, EKeys::E);
    SetKeys(ETNWKPromptRole::Back, EKeys::Gamepad_FaceButton_Right, EKeys::Q);
    SetKeys(ETNWKPromptRole::Adjust, EKeys::Gamepad_FaceButton_Left, EKeys::R);
    SetKeys(ETNWKPromptRole::Doors, EKeys::Gamepad_FaceButton_Top, EKeys::F);

    if (FApp::CanEverRender() && FSlateApplication::IsInitialized())
    {
        Watcher = MakeShared<FTNWKDeviceWatcher>(this);
        FSlateApplication::Get().RegisterInputPreProcessor(Watcher);
    }
}

void UTNWKPromptSubsystem::Deinitialize()
{
    if (Watcher.IsValid() && FSlateApplication::IsInitialized())
    {
        FSlateApplication::Get().UnregisterInputPreProcessor(Watcher);
    }
    Watcher.Reset();
    RemoveWidget();
    Super::Deinitialize();
}

void UTNWKPromptSubsystem::DeviceChanged()
{
    OnSymbolSetChanged.Broadcast(Switch.IsController());
}

void UTNWKPromptSubsystem::SetPrompts(TConstArrayView<FTNWKPromptEntry> InPrompts)
{
    Wanted.Reset();
    Wanted.Append(InPrompts.GetData(), InPrompts.Num());
    TNWKPrompts::Arrange(Wanted, Mode, Allowed);
    for (int32 Index = 0; Index < TNWKPrompts::MaxVisible; ++Index)
    {
        FRow& Row = Rows[Index];
        Row.bWanted = Wanted.IsValidIndex(Index);
        if (Row.bWanted) { Row.Entry = Wanted[Index]; }
    }
    if (Wanted.Num() > 0) { EnsureWidget(); }
}

void UTNWKPromptSubsystem::SetMode(ETNWKHudMode InMode, ETNWKPromptRole InAllowed)
{
    Mode = InMode;
    Allowed = InAllowed;
    if (Mode != ETNWKHudMode::Normal)
    {
        // These scenes hide at once: a fading prompt would still be a prompt.
        for (FRow& Row : Rows)
        {
            if (Mode == ETNWKHudMode::Nothing || Row.Entry.Role != Allowed) { Row = FRow(); }
        }
        NoticeAge = NoticeSeconds + 1.0f;
    }
}

void UTNWKPromptSubsystem::SetKeys(ETNWKPromptRole PromptRole, const FKey& Pad, const FKey& Keyboard)
{
    if (PromptRole < ETNWKPromptRole::Count)
    {
        PadKeys[static_cast<int32>(PromptRole)] = Pad;
        KeyboardKeys[static_cast<int32>(PromptRole)] = Keyboard;
    }
}

const FKey& UTNWKPromptSubsystem::GetKey(ETNWKPromptRole PromptRole, bool bPad) const
{
    const int32 Index = FMath::Min(static_cast<int32>(PromptRole), static_cast<int32>(ETNWKPromptRole::Count) - 1);
    return bPad ? PadKeys[Index] : KeyboardKeys[Index];
}

void UTNWKPromptSubsystem::Notify(const FText& Line)
{
    if (Mode != ETNWKHudMode::Normal || Line.IsEmpty()) { return; }
    Notice = Line;
    NoticeAge = 0.0f;
    EnsureWidget();
}

float UTNWKPromptSubsystem::GetNoticeOpacity() const
{
    return FMath::Clamp(FMath::Min(NoticeAge / FadeSeconds, (NoticeSeconds - NoticeAge) / 0.3f), 0.0f, 1.0f);
}

void UTNWKPromptSubsystem::AdvanceFades(float DeltaSeconds)
{
    NoticeAge = FMath::Min(NoticeAge + DeltaSeconds, 1000.0f);
    for (FRow& Row : Rows)
    {
        Row.Opacity = FMath::Clamp(Row.Opacity + (Row.bWanted ? 1.0f : -1.0f) * DeltaSeconds / FadeSeconds, 0.0f, 1.0f);
    }
}

void UTNWKPromptSubsystem::SetTextSize(ETNWKTextSize Size)
{
    Visuals->TextSize = Size;
}

void UTNWKPromptSubsystem::SetWideMargin(bool bWide)
{
    Visuals->bWideHudMargin = bWide;
}

void UTNWKPromptSubsystem::EnsureWidget()
{
    using namespace TNWKPromptWidgets;

    if (!FApp::CanEverRender() || !FSlateApplication::IsInitialized()) { return; }
    UGameViewportClient* Client = GetGameInstance() ? GetGameInstance()->GetGameViewportClient() : nullptr;
    if (!Client || (Widget.IsValid() && Viewport == Client)) { return; }
    RemoveWidget();
    Viewport = Client;

    const TSharedPtr<FTNWKCoverVisuals> V = Visuals;
    const TWeakObjectPtr<UTNWKPromptSubsystem> Weak(this);
    const TAttribute<FMargin> Margin = TAttribute<FMargin>::CreateLambda([V]() { return HudMargin(V->bWideHudMargin); });
    TSharedRef<SVerticalBox> Stack = SNew(SVerticalBox);
    for (int32 Index = TNWKPrompts::MaxVisible - 1; Index >= 0; --Index)
    {
        // The primary verb sits nearest the corner.
        Stack->AddSlot().AutoHeight().HAlign(HAlign_Right).Padding(0.0f, TargetSpacingPx, 0.0f, 0.0f)[ BuildRow(V, Weak, Index) ];
    }

    Widget = SNew(SPromptTicker).Owner(Weak)
    [
        SNew(STNWKPlayScaler).Visuals(V)
        [
            SNew(SBox).Padding(Margin)
            [
                SNew(SOverlay)
                + SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom)[ Stack ]
                + SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top)
                [
                    SNew(SBorder).BorderImage(TNWKCoverWidgets::WhiteBrush()).Padding(FMargin(20.0f, 10.0f))
                    .BorderBackgroundColor_Lambda([Weak]() { return FSlateColor(TNWKInk::Alpha(Scrim(), Weak.IsValid() ? 0.74f * Weak->GetNoticeOpacity() : 0.0f)); })
                    .ColorAndOpacity_Lambda([Weak]() { return FLinearColor(1.0f, 1.0f, 1.0f, Weak.IsValid() ? Weak->GetNoticeOpacity() : 0.0f); })
                    .Visibility_Lambda([Weak]() { return Weak.IsValid() && Weak->GetNoticeOpacity() > 0.0f ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
                    [
                        SNew(STextBlock).ColorAndOpacity(UiInk()).Font(PromptFont(V, ETNWKCoverFace::Text, BodyPx, ETNWKTextRole::Body))
                        .Text_Lambda([Weak]() { return Weak.IsValid() ? Weak->GetNotice() : FText(); })
                    ]
                ]
            ]
        ]
    ];
    Client->AddViewportWidgetContent(Widget.ToSharedRef(), PromptZOrder);
}

void UTNWKPromptSubsystem::RemoveWidget()
{
    if (Widget.IsValid())
    {
        if (UGameViewportClient* Client = Viewport.Get()) { Client->RemoveViewportWidgetContent(Widget.ToSharedRef()); }
        Widget.Reset();
    }
}
