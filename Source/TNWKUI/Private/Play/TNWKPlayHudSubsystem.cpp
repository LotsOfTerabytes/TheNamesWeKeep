#include "Play/TNWKPlayHudSubsystem.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Cover/STNWKPaperButton.h"
#include "Cover/TNWKCoverStyle.h"
#include "Cover/TNWKCoverVisuals.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"
#include "Play/STNWKPlayMenu.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

using namespace TNWKCoverLayout;

namespace
{
    constexpr float ObjectivePx = 40.0f;
    constexpr float SupportPx = 22.0f;
    constexpr float PromptVerbPx = 32.0f;
    constexpr float HoldBarPx = 5.0f;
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

    ETNWKGlyph PadGlyph(ETNWKPromptButton Button)
    {
        switch (Button)
        {
        case ETNWKPromptButton::Back: return ETNWKGlyph::Circle;
        case ETNWKPromptButton::Adjust: return ETNWKGlyph::Square;
        case ETNWKPromptButton::Mount: return ETNWKGlyph::Triangle;
        default: return ETNWKGlyph::Cross;
        }
    }

    /** The default keys (UTNWKDefaultPlayerInputSource). US-ENG-05's binding map replaces this with the player's own. */
    FText KeyLabel(ETNWKPromptButton Button)
    {
        switch (Button)
        {
        case ETNWKPromptButton::Back: return INVTEXT("Q");
        case ETNWKPromptButton::Adjust: return INVTEXT("R");
        case ETNWKPromptButton::Mount: return INVTEXT("F");
        default: return INVTEXT("E");
        }
    }
}

void UTNWKPlayHudSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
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
    const auto PromptOf = [Weak]() -> const FTNWKPlayPrompt*
    {
        return Weak.IsValid() ? Weak->Prompt.GetPtrOrNull() : nullptr;
    };
    const auto FontOf = [V](ETNWKCoverFace Face, float Px, ETNWKTextRole TextRole)
    {
        return TAttribute<FSlateFontInfo>::CreateLambda([V, Face, Px, TextRole]() { return V->Font(Face, Px, TextRole); });
    };

    SAssignNew(HudWidget, STNWKPlayScaler).Visuals(V)
    [
        SNew(SOverlay).Visibility(EVisibility::HitTestInvisible)

        // Objective line: top left inside the HUD margin.
        + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(HudMargin(false))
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

        // Context prompt: bottom right inside the HUD margin.
        + SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(HudMargin(false))
        [
            SNew(SBorder).BorderImage(HudScrim()).BorderBackgroundColor(WithAlpha(Scrim(), HudScrimAlpha)).Padding(FMargin(16.0f, 10.0f))
            .Visibility_Lambda([PromptOf]() { return PromptOf() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight()
                    [
                        SNew(STNWKInputGlyph).Visuals(V).InkColour(UiInk())
                        .Glyph_Lambda([Weak, PromptOf]()
                        {
                            const FTNWKPlayPrompt* P = PromptOf();
                            return P && Weak->bUsingGamepad ? PadGlyph(P->Button) : ETNWKGlyph::KeyCap;
                        })
                        .KeyLabel_Lambda([PromptOf]() { const FTNWKPlayPrompt* P = PromptOf(); return P ? KeyLabel(P->Button) : FText(); })
                    ]
                    // Hold progress: a bar filling left to right under the symbol.
                    + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 0.0f)
                    [
                        SNew(SBox).HeightOverride(HoldBarPx).HAlign(HAlign_Left)
                        .Visibility_Lambda([PromptOf]() { const FTNWKPlayPrompt* P = PromptOf(); return P && P->bHold ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
                        [
                            SNew(SBox).WidthOverride_Lambda([PromptOf]() { const FTNWKPlayPrompt* P = PromptOf(); return FOptionalSize(P ? MinTargetPx * FMath::Clamp(P->Progress, 0.0f, 1.0f) : 0.0f); })
                            [
                                SNew(SBorder).BorderImage(TNWKCoverWidgets::WhiteBrush()).BorderBackgroundColor(UiInk())
                            ]
                        ]
                    ]
                ]
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(14.0f, 0.0f, 0.0f, 0.0f)
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot().AutoHeight()
                    [
                        SNew(STextBlock).Text(NSLOCTEXT("TNWKPlay", "Hold", "Hold")).ColorAndOpacity(UiMuted())
                        .Font(FontOf(ETNWKCoverFace::Text, MinTextPxAtReference, ETNWKTextRole::Small))
                        .Visibility_Lambda([PromptOf]() { const FTNWKPlayPrompt* P = PromptOf(); return P && P->bHold ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
                    ]
                    + SVerticalBox::Slot().AutoHeight()
                    [
                        SNew(STextBlock).ColorAndOpacity(UiInk()).Font(FontOf(ETNWKCoverFace::Display, PromptVerbPx, ETNWKTextRole::Button))
                        .Text_Lambda([PromptOf]() { const FTNWKPlayPrompt* P = PromptOf(); return P ? P->Verb : FText(); })
                    ]
                ]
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
    EnsureHud();
    Prompt = InPrompt;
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
