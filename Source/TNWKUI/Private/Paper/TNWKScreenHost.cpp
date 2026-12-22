#include "Paper/TNWKScreenHost.h"

#include "Cover/TNWKCoverVisuals.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"
#include "Widgets/SWidget.h"

bool FTNWKScreenHost::Prepare(const UGameInstance* Game, FTNWKCoverVisuals& Visuals)
{
    const UGameViewportClient* Client = Game ? Game->GetGameViewportClient() : nullptr;
    if (!Client || !FApp::CanEverRender() || !FSlateApplication::IsInitialized())
    {
        return false;
    }
    FVector2D Size = FVector2D::ZeroVector;
    Client->GetViewportSize(Size);
    if (Size.X > 1.0 && Size.Y > 1.0)
    {
        Visuals.PhysicalSize = FVector2f(static_cast<float>(Size.X), static_cast<float>(Size.Y));
    }
    return true;
}

void FTNWKScreenHost::Show(UGameInstance* Game, const TSharedRef<SWidget>& Widget, int32 ZOrder)
{
    Hide();
    UGameViewportClient* Client = Game ? Game->GetGameViewportClient() : nullptr;
    if (!Client)
    {
        return;
    }
    Shown = Widget;
    Viewport = Client;
    Owner = Game;
    Client->AddViewportWidgetContent(Widget, ZOrder);
    if (APlayerController* Controller = Game->GetFirstLocalPlayerController())
    {
        Controller->SetShowMouseCursor(true);
        FInputModeGameAndUI Mode;
        Mode.SetHideCursorDuringCapture(false);
        Mode.SetWidgetToFocus(Widget);
        Controller->SetInputMode(Mode);
    }
    FSlateApplication::Get().SetAllUserFocus(Widget, EFocusCause::SetDirectly);
}

void FTNWKScreenHost::KeepFocus(const TSharedPtr<SWidget>& Widget, const UGameViewportClient* Client)
{
    if (!Widget.IsValid() || !Client || !FSlateApplication::IsInitialized() || Widget->HasAnyUserFocusOrFocusedDescendants())
    {
        return;
    }
    const TSharedPtr<SWidget> Now = FSlateApplication::Get().GetKeyboardFocusedWidget();
    if (!Now.IsValid() || Now == Client->GetGameViewportWidget())
    {
        FSlateApplication::Get().SetAllUserFocus(Widget, EFocusCause::SetDirectly);
    }
}

void FTNWKScreenHost::Hide()
{
    if (!Shown.IsValid())
    {
        return;
    }
    if (UGameViewportClient* Client = Viewport.Get())
    {
        Client->RemoveViewportWidgetContent(Shown.ToSharedRef());
    }
    Shown.Reset();
    if (FSlateApplication::IsInitialized())
    {
        FSlateApplication::Get().SetAllUserFocusToGameViewport();
    }
    const UGameInstance* Game = Owner.Get();
    if (APlayerController* Controller = Game ? Game->GetFirstLocalPlayerController() : nullptr)
    {
        Controller->SetShowMouseCursor(false);
        Controller->SetInputMode(FInputModeGameOnly());
    }
}
