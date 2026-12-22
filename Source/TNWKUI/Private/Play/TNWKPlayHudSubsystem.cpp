#include "Play/TNWKPlayHudSubsystem.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Cover/TNWKCoverStyle.h"
#include "Cover/TNWKCoverVisuals.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"
#include "Paper/TNWKScreenHost.h"
#include "Play/STNWKPlayMenu.h"
#include "Prompts/TNWKPromptSubsystem.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "TNWKPlayHud"

using namespace TNWKCoverLayout;

namespace
{
    constexpr float ObjectivePx = 40.0f;
    constexpr float SupportPx = 22.0f;
    constexpr float FadeSeconds = 0.6f;
    constexpr float HudScrimAlpha = 0.6f;

    FLinearColor WithAlpha(FLinearColor Colour, float Alpha)
    {
        Colour.A = Alpha;
        return Colour;
    }

    const FSlateBrush* HudScrim()
    {
        static const FSlateRoundedBoxBrush Brush(FLinearColor::White, 4.0f);
        return &Brush;
    }

    ETNWKPromptRole RoleOf(ETNWKPromptButton Button)
    {
        switch (Button)
        {
        case ETNWKPromptButton::Back: return ETNWKPromptRole::Back;
        case ETNWKPromptButton::Adjust: return ETNWKPromptRole::Adjust;
        case ETNWKPromptButton::Mount: return ETNWKPromptRole::Doors;
        default: return ETNWKPromptRole::Primary;
        }
    }
}

void UTNWKPlayHudSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Prompts = Collection.InitializeDependency<UTNWKPromptSubsystem>();
    Visuals = MakeShared<FTNWKCoverVisuals>();
    Visuals->InitFromStyle(*GetDefault<UTNWKCoverStyle>(), nullptr, nullptr, nullptr);
}

void UTNWKPlayHudSubsystem::Deinitialize()
{
    MenuChosen.Unbind();
    Menu.Reset();
    RemoveWidgets();
    Super::Deinitialize();
}

void UTNWKPlayHudSubsystem::RemoveWidgets()
{
    if (UGameViewportClient* Client = Viewport.Get())
    {
        if (HudWidget.IsValid()) { Client->RemoveViewportWidgetContent(HudWidget.ToSharedRef()); }
        if (MenuWidget.IsValid()) { Client->RemoveViewportWidgetContent(MenuWidget.ToSharedRef()); }
    }
    HudWidget.Reset();
    MenuWidget.Reset();
}

void UTNWKPlayHudSubsystem::EnsureHud()
{
    if (!FApp::CanEverRender() || !FSlateApplication::IsInitialized())
    {
        return;
    }
    UGameViewportClient* Client = GetGameInstance() ? GetGameInstance()->GetGameViewportClient() : nullptr;
    if (!Client || (HudWidget.IsValid() && Viewport == Client))
    {
        return;
    }
    RemoveWidgets();
    Viewport = Client;

    const TWeakObjectPtr<UTNWKPlayHudSubsystem> Weak(this);
    const TSharedPtr<FTNWKCoverVisuals> V = Visuals;
    const auto FontOf = [V](ETNWKCoverFace Face, float Px, ETNWKTextRole TextRole)
    {
        return TAttribute<FSlateFontInfo>::CreateLambda([V, Face, Px, TextRole]() { return V->Font(Face, Px, TextRole); });
    };

    SAssignNew(HudWidget, STNWKPlayScaler).Visuals(V)
    [
        SNew(SOverlay).Visibility(EVisibility::HitTestInvisible)

        // Objective line: top left inside the HUD margin.
        + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(TAttribute<FMargin>::CreateLambda([V]() { return HudMargin(V->bWideHudMargin); }))
        [
            SNew(SBorder).BorderImage(HudScrim()).Padding(FMargin(20.0f, 10.0f))
            .Visibility_Lambda([Weak]() { return Weak.IsValid() && Weak->GetObjectiveOpacity() > 0.0f ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
            .BorderBackgroundColor_Lambda([Weak]() { return FSlateColor(WithAlpha(Scrim(), Weak.IsValid() ? HudScrimAlpha * Weak->GetObjectiveOpacity() : 0.0f)); })
            .ColorAndOpacity_Lambda([Weak]() { return FLinearColor(1.0f, 1.0f, 1.0f, Weak.IsValid() ? Weak->GetObjectiveOpacity() : 0.0f); })
            [
                SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight()
                [
                    SNew(STextBlock).ColorAndOpacity(UiInk()).Font(FontOf(ETNWKCoverFace::Display, ObjectivePx, ETNWKTextRole::Button))
                    .Text_Lambda([Weak]() { return Weak.IsValid() ? Weak->Objective : FText(); })
                ]
                + SVerticalBox::Slot().AutoHeight()
                [
                    SNew(STextBlock).ColorAndOpacity(UiMuted()).Font(FontOf(ETNWKCoverFace::Text, SupportPx, ETNWKTextRole::Small))
                    .Text_Lambda([Weak]() { return Weak.IsValid() ? Weak->ObjectiveSupport : FText(); })
                    .Visibility_Lambda([Weak]() { return Weak.IsValid() && !Weak->ObjectiveSupport.IsEmpty() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
                ]
            ]
        ]

        // The saved sign: top right, where nothing else is. A word, not a symbol or anything that turns.
        + SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(TAttribute<FMargin>::CreateLambda([V]() { return HudMargin(V->bWideHudMargin); }))
        [
            SNew(SBorder).BorderImage(HudScrim()).Padding(FMargin(14.0f, 6.0f))
            .Visibility_Lambda([Weak]() { return Weak.IsValid() && Weak->GetSavedOpacity() > 0.0f ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
            .BorderBackgroundColor_Lambda([Weak]() { return FSlateColor(WithAlpha(Scrim(), Weak.IsValid() ? HudScrimAlpha * Weak->GetSavedOpacity() : 0.0f)); })
            .ColorAndOpacity_Lambda([Weak]() { return FLinearColor(1.0f, 1.0f, 1.0f, Weak.IsValid() ? Weak->GetSavedOpacity() : 0.0f); })
            [
                SNew(STextBlock).Font(FontOf(ETNWKCoverFace::Text, SupportPx, ETNWKTextRole::Small))
                .ColorAndOpacity_Lambda([Weak]() { return FSlateColor(Weak.IsValid() && Weak->bSaveFailed ? FLinearColor(FColor(0xE0, 0x67, 0x5C)) : UiMuted()); })
                .Text_Lambda([Weak]() { return Weak.IsValid() && Weak->bSaveFailed ? LOCTEXT("SaveFailed", "The game could not be saved") : LOCTEXT("Saved", "Saved"); })
            ]
        ]
    ];
    Client->AddViewportWidgetContent(HudWidget.ToSharedRef(), HudZOrder);
}

void UTNWKPlayHudSubsystem::SetObjective(const FText& Line, const FText& Support)
{
    EnsureHud();
    if (Line.EqualTo(Objective) && Support.EqualTo(ObjectiveSupport))
    {
        return;
    }
    Objective = Line;
    ObjectiveSupport = Support;
    ObjectiveShownAt = FApp::GetCurrentTime();
}

void UTNWKPlayHudSubsystem::ClearObjective()
{
    Objective = FText();
    ObjectiveSupport = FText();
}

void UTNWKPlayHudSubsystem::ShowObjectiveAgain()
{
    ObjectiveShownAt = FApp::GetCurrentTime();
}

void UTNWKPlayHudSubsystem::ShowSaved(bool bOk)
{
    EnsureHud();
    bSaveFailed = !bOk;
    SavedShownAt = FApp::GetCurrentTime();
}

float UTNWKPlayHudSubsystem::GetSavedOpacity() const
{
    const double Age = FApp::GetCurrentTime() - SavedShownAt;
    return static_cast<float>(FMath::Clamp(((bSaveFailed ? ObjectiveSeconds : SavedSeconds) + FadeSeconds - Age) / FadeSeconds, 0.0, 1.0));
}

float UTNWKPlayHudSubsystem::GetObjectiveOpacity() const
{
    if (Objective.IsEmpty())
    {
        return 0.0f;
    }
    const double Age = FApp::GetCurrentTime() - ObjectiveShownAt;
    return static_cast<float>(FMath::Clamp((ObjectiveSeconds + FadeSeconds - Age) / FadeSeconds, 0.0, 1.0));
}

void UTNWKPlayHudSubsystem::SetPrompt(const FTNWKPlayPrompt& InPrompt)
{
    Prompt = InPrompt;
    if (UTNWKPromptSubsystem* Drawn = Prompts.Get())
    {
        FTNWKPromptEntry Entry;
        Entry.Verb = InPrompt.Verb;
        Entry.Role = RoleOf(InPrompt.Button);
        Entry.bHold = InPrompt.bHold;
        Entry.bToggle = bToggleHolds;
        Entry.Progress = InPrompt.Progress;
        Drawn->SetPrompts(MakeArrayView(&Entry, 1));
    }
}

void UTNWKPlayHudSubsystem::ClearPrompt()
{
    Prompt.Reset();
    if (UTNWKPromptSubsystem* Drawn = Prompts.Get()) { Drawn->ClearPrompts(); }
}

bool UTNWKPlayHudSubsystem::IsUsingGamepad() const
{
    return Prompts.IsValid() && Prompts->IsUsingController();
}

void UTNWKPlayHudSubsystem::SetTextSize(ETNWKTextSize Size)
{
    Visuals->TextSize = Size;
}

void UTNWKPlayHudSubsystem::SetWideMargin(bool bWide)
{
    Visuals->bWideHudMargin = bWide;
}

void UTNWKPlayHudSubsystem::KeepFocus() const
{
    FTNWKScreenHost::KeepFocus(MenuWidget, Viewport.Get());
}

void UTNWKPlayHudSubsystem::OpenMenu(const FTNWKPlayMenu& InMenu, FTNWKOnMenuChosen OnChosen)
{
    EnsureHud();
    CloseMenu();
    Menu = InMenu;
    MenuChosen = OnChosen;
    if (UGameViewportClient* Client = Viewport.Get())
    {
        const TWeakObjectPtr<UTNWKPlayHudSubsystem> Weak(this);
        SAssignNew(MenuWidget, STNWKPlayMenu).Visuals(Visuals).Menu(InMenu)
            .UsingController_Lambda([Weak]() { return Weak.IsValid() && Weak->IsUsingGamepad(); })
            .OnChosen_Lambda([Weak](int32 Button)
            {
                if (Weak.IsValid()) { Weak->ChooseMenuButton(Button); }
            });
        Client->AddViewportWidgetContent(MenuWidget.ToSharedRef(), MenuZOrder);
        SetPointer(true);
        FSlateApplication::Get().SetAllUserFocus(MenuWidget, EFocusCause::SetDirectly);
    }
}

void UTNWKPlayHudSubsystem::CloseMenu()
{
    Menu.Reset();
    MenuChosen.Unbind();
    if (MenuWidget.IsValid())
    {
        if (UGameViewportClient* Client = Viewport.Get())
        {
            Client->RemoveViewportWidgetContent(MenuWidget.ToSharedRef());
        }
        MenuWidget.Reset();
        if (FSlateApplication::IsInitialized())
        {
            FSlateApplication::Get().SetAllUserFocusToGameViewport();
        }
        SetPointer(false);
    }
}

void UTNWKPlayHudSubsystem::SetPointer(bool bShown)
{
    APlayerController* Controller = GetGameInstance()->GetFirstLocalPlayerController();
    if (!Controller)
    {
        return;
    }
    Controller->SetShowMouseCursor(bShown);
    if (bShown)
    {
        FInputModeGameAndUI Mode;
        Mode.SetHideCursorDuringCapture(false);
        // Named here too: closing one menu and opening the next in a frame would otherwise leave focus on the game.
        if (MenuWidget.IsValid()) { Mode.SetWidgetToFocus(MenuWidget); }
        Controller->SetInputMode(Mode);
    }
    else
    {
        Controller->SetInputMode(FInputModeGameOnly());
    }
}

void UTNWKPlayHudSubsystem::ChooseMenuButton(int32 Button)
{
    if (Menu.IsSet() && Menu->Buttons.IsValidIndex(Button))
    {
        const FTNWKOnMenuChosen Chosen = MenuChosen;
        CloseMenu();
        Chosen.ExecuteIfBound(Button);
    }
}

#undef LOCTEXT_NAMESPACE
