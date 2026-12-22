#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtrTemplates.h"

class SWidget;
class UGameInstance;
class UGameViewportClient;
struct FTNWKCoverVisuals;

/** Puts one full-screen widget on the game viewport with the keyboard, the controller and the pointer, and takes it off again. */
class FTNWKScreenHost
{
public:
    /** Reads the window size first, so a screen can choose its layout while it is being built. False with no viewport (tests, servers). */
    static bool Prepare(const UGameInstance* Game, FTNWKCoverVisuals& Visuals);

    void Show(UGameInstance* Game, const TSharedRef<SWidget>& Widget, int32 ZOrder);
    /** Gives the keyboard and the mouse back to play. */
    void Hide();
    bool IsShown() const { return Shown.IsValid(); }
    /** Takes the keyboard back if it has gone to the game behind, so an open screen always answers to Escape. */
    void KeepFocus() const { KeepFocus(Shown, Viewport.Get()); }
    static void KeepFocus(const TSharedPtr<SWidget>& Widget, const UGameViewportClient* Client);

private:
    TSharedPtr<SWidget> Shown;
    TWeakObjectPtr<UGameViewportClient> Viewport;
    TWeakObjectPtr<UGameInstance> Owner;
};
