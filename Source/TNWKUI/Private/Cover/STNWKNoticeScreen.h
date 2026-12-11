#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Cover/TNWKCoverTypes.h"
#include "Cover/TNWKCoverVisuals.h"
#include "STNWKPaperButton.h"

DECLARE_DELEGATE_OneParam(FTNWKOnNoticeChoice, ETNWKNoticeAnswer);

/**
 * Full-screen paper notice (DESIGN.md §4, Continuous sequence warning): what closes, which companion stories expire,
 * and "Continue" (Cross or the confirm key) and "Not yet" (Circle or Esc) as paper buttons. Also used for the
 * content and photosensitivity notice before P02 and C5_04.
 *
 * Input (INP-03, INP-08, INP-09): D-pad, left stick, arrow keys and Tab move the selection; Cross, Enter or Space
 * activate the selected button on release; Circle or Esc always mean "Not yet"; a mouse click or touchpad tap
 * activates a button. Symbols follow the device last used; the mouse switches them only after 50 px of travel.
 * Nothing answers until the notice is armed, and a press must begin while armed, so a held button cannot answer it.
 * The screen returns its answer once and never starts anything itself.
 */
class STNWKNoticeScreen : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(STNWKNoticeScreen)
        : _UseControllerSymbols(true)
        , _IsArmed(false)
    {}
        SLATE_ARGUMENT(FTNWKNoticeRequest, Request)
        SLATE_ARGUMENT(TSharedPtr<FTNWKCoverVisuals>, Visuals)
        SLATE_ARGUMENT(bool, UseControllerSymbols)
        SLATE_ATTRIBUTE(bool, IsArmed)
        SLATE_EVENT(FTNWKOnNoticeChoice, OnAnswered)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);

    virtual bool SupportsKeyboardFocus() const override { return true; }
    virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
    virtual FReply OnKeyUp(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
    virtual FReply OnAnalogValueChanged(const FGeometry& MyGeometry, const FAnalogInputEvent& InAnalogInputEvent) override;
    virtual FNavigationReply OnNavigation(const FGeometry& MyGeometry, const FNavigationEvent& InNavigationEvent) override;
    virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
    virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;

    bool HasAnswered() const { return bAnswered; }

private:
    enum EButton : int32 { ContinueButton = 0, NotYetButton = 1 };

    static bool IsAcceptKey(const FKey& Key);
    static bool IsBackKey(const FKey& Key);

    void Answer(ETNWKNoticeAnswer InAnswer);
    void Select(int32 Index, bool bFromNavigation);
    void NoteController(bool bController);
    ETNWKGlyph GlyphFor(int32 Index) const;
    FText KeyLabelFor(int32 Index) const;

    TSharedPtr<FTNWKCoverVisuals> Visuals;
    TAttribute<bool> IsArmed;
    FTNWKOnNoticeChoice OnAnswered;

    int32 SelectedIndex = ContinueButton;
    int32 PressedIndex = INDEX_NONE;
    bool bShowFocusRing = false;
    bool bControllerSymbols = true;
    bool bAnswered = false;
    float MouseTravelPx = 0.0f;
};
