// The Names We Keep: unofficial fan concept. The in-play interface the early playable needs: the objective line, the
// one prompt at a time its systems share (drawn by UTNWKPromptSubsystem, US-UI-01), and one paper menu used for the
// title, pause and end screens (first cut of US-UI-05's front end). Values are DESIGN.md's; nothing here is a meter,
// a score or a timer.

#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"

#include "TNWKGameInstanceSubsystem.h"
#include "TNWKPlayHudSubsystem.generated.h"

class SWidget;
class UGameViewportClient;
class UTNWKPromptSubsystem;
struct FTNWKCoverVisuals;
enum class ETNWKTextSize : uint8;

/** Which of the four verb buttons a prompt names. The symbol follows the device last used. */
enum class ETNWKPromptButton : uint8
{
    Primary,
    Back,
    Adjust,
    Mount
};

/** The context prompt: a symbol and a plain verb ("Lift the pins"), never "Press X to interact". */
struct TNWKUI_API FTNWKPlayPrompt
{
    FText Verb;
    ETNWKPromptButton Button = ETNWKPromptButton::Primary;
    bool bHold = false;
    /** 0 to 1 while held. */
    float Progress = 0.0f;
};

/** One line of the controls page: the keys, drawn for the device last used, and what they do. A device with none leaves the line out. */
struct TNWKUI_API FTNWKPlayMenuKeys
{
    TArray<FKey> Keyboard;
    TArray<FKey> Pad;
    FText Meaning;
};

/** A full-screen paper menu. */
struct TNWKUI_API FTNWKPlayMenu
{
    FText Title;
    /** One italic line under the title. */
    FText Line;
    /** Reading text, one paragraph per entry. */
    TArray<FText> Body;
    TArray<FTNWKPlayMenuKeys> Keys;
    TArray<FText> Buttons;
    /** Small print at the bottom. */
    FText Footnote;
    /** Paper covers the whole screen (title and end). Otherwise a paper panel over the dimmed world (pause). */
    bool bFullScreen = true;
    /** The button Back or Escape chooses, or INDEX_NONE when backing out is not possible. */
    int32 BackButton = INDEX_NONE;
    /** The button the menu opens on. */
    int32 FirstSelected = 0;
    /** Left and right on a button (-1 or +1). A settings page uses it; it may open a menu again. */
    TFunction<void(int32 Button, int32 Delta)> OnAdjust;
};

DECLARE_DELEGATE_OneParam(FTNWKOnMenuChosen, int32 /*Button*/);

UCLASS()
class TNWKUI_API UTNWKPlayHudSubsystem final : public UTNWKGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    /** Under the cover screens (900) for the objective and prompt. */
    static constexpr int32 HudZOrder = 500;
    /** Over the cover screens and subtitles (1000) for menus. */
    static constexpr int32 MenuZOrder = 1100;
    /** The objective line fades after this long (DESIGN.md, HUD). */
    static constexpr float ObjectiveSeconds = 6.0f;
    /** The one word that says a save was made is gone in this. */
    static constexpr float SavedSeconds = 1.6f;

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    /** Shows the objective line and fades it after six seconds. The same text again does not restart it. */
    void SetObjective(const FText& Line, const FText& Support = FText());
    void ClearObjective();
    /** Brings the line back (Tab or the touchpad). */
    void ShowObjectiveAgain();
    const FText& GetObjective() const { return Objective; }

    /** "Saved", small and brief in the top right corner; a failed save stays as long as an objective, in the error colour. */
    void ShowSaved(bool bOk);
    float GetSavedOpacity() const;

    void SetPrompt(const FTNWKPlayPrompt& InPrompt);
    void ClearPrompt();
    const TOptional<FTNWKPlayPrompt>& GetPrompt() const { return Prompt; }

    /** Which symbols are showing: UTNWKPromptSubsystem decides, for every screen. */
    bool IsUsingGamepad() const;

    void SetTextSize(ETNWKTextSize Size);
    void SetWideMargin(bool bWide);
    /** Holds are one press to start and one to let go: prompts say "Toggle". */
    void SetToggleHolds(bool bToggle) { bToggleHolds = bToggle; }

    /** Opens a menu, replacing any other. OnChosen fires once with the button index; the menu closes first. */
    void OpenMenu(const FTNWKPlayMenu& InMenu, FTNWKOnMenuChosen OnChosen);
    void CloseMenu();
    /** Shows the mouse pointer and lets it reach the interface, or gives the mouse back to the camera. */
    void SetPointer(bool bShown);
    bool IsMenuOpen() const { return Menu.IsSet(); }
    const FTNWKPlayMenu* GetMenu() const { return Menu.GetPtrOrNull(); }
    /** Call every frame while a menu is open, paused or not. */
    void KeepFocus() const;
    /** The menu widget's answer; tests call it too. */
    void ChooseMenuButton(int32 Button);

    /** 0 to 1. */
    float GetObjectiveOpacity() const;

private:
    void EnsureHud();
    void RemoveWidgets();

    TSharedPtr<FTNWKCoverVisuals> Visuals;
    TSharedPtr<SWidget> HudWidget;
    TSharedPtr<SWidget> MenuWidget;
    TWeakObjectPtr<UGameViewportClient> Viewport;

    FText Objective;
    FText ObjectiveSupport;
    double ObjectiveShownAt = -1000.0;
    double SavedShownAt = -1000.0;
    bool bSaveFailed = false;
    TOptional<FTNWKPlayPrompt> Prompt;
    TOptional<FTNWKPlayMenu> Menu;
    FTNWKOnMenuChosen MenuChosen;
    TWeakObjectPtr<UTNWKPromptSubsystem> Prompts;
    bool bToggleHolds = false;
};
