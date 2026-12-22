#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Cover/TNWKCoverVisuals.h"
#include "Subtitles/TNWKSubtitleTypes.h"

class SBox;
class SVerticalBox;

DECLARE_DELEGATE_OneParam(FTNWKOnChoiceRow, int32 /*Row*/);

/**
 * Dialogue choice option (DESIGN.md §4, Dialogue choice): Newsreader 26 px #F3EFE6, padding 8 px 16 px, no icon,
 * no colour for weight. Selected: 3 px #F2695E underline, text unchanged. Confirm: underline 5 px for 100 ms.
 * Focus ring 3 px #F3EFE6 when moved by keys, D-pad or stick. Target at least 40 px tall.
 */
class STNWKChoiceRow : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(STNWKChoiceRow)
        : _Row(0)
        , _IsSelected(false)
        , _IsConfirmed(false)
        , _ShowFocusRing(false)
    {}
        SLATE_ARGUMENT(int32, Row)
        SLATE_ARGUMENT(FText, Text)
        SLATE_ARGUMENT(TSharedPtr<FTNWKCoverVisuals>, Visuals)
        SLATE_ATTRIBUTE(bool, IsSelected)
        SLATE_ATTRIBUTE(bool, IsConfirmed)
        SLATE_ATTRIBUTE(bool, ShowFocusRing)
        SLATE_EVENT(FTNWKOnChoiceRow, OnHovered)
        SLATE_EVENT(FTNWKOnChoiceRow, OnClicked)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);

    virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
        FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle,
        bool bParentEnabled) const override;
    virtual void OnMouseEnter(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
    virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
    virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;

private:
    int32 Row = 0;
    TAttribute<bool> IsSelected;
    TAttribute<bool> IsConfirmed;
    TAttribute<bool> ShowFocusRing;
    FTNWKOnChoiceRow OnHovered;
    FTNWKOnChoiceRow OnClicked;
    bool bPressed = false;
};

/**
 * Subtitles, captions and the choice panel, added to the game viewport above the cover screens (US-UI-02).
 *
 * Layout at the 1920 x 1080 reference (DESIGN.md §4 and §5): bottom centre, at most 1120 px wide, the subtitle
 * block's bottom edge 64 px above the HUD margin (96 px from the screen bottom by default), #0E0C0A scrim at the
 * player's opacity with 4 px corners and 10 px 20 px padding. Choices sit above the subtitles on their own scrim
 * panel. Scaled like the cover: min(width / 1920, height / 1080), text never below 85%, centred 16:9 on ultrawide.
 */
class STNWKSubtitleOverlay : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(STNWKSubtitleOverlay) {}
        SLATE_ARGUMENT(TSharedPtr<FTNWKCoverVisuals>, Visuals)
        /** Row hovered by the mouse or touchpad. */
        SLATE_EVENT(FTNWKOnChoiceRow, OnChoiceHovered)
        /** Row confirmed by a click, Cross or the confirm key. */
        SLATE_EVENT(FTNWKOnChoiceRow, OnChoiceConfirmed)
        /** Selection moved by -1 (up) or +1 (down) with the D-pad, left stick or arrow keys. */
        SLATE_EVENT(FTNWKOnChoiceRow, OnChoiceMoved)
        /** The player's own Use keys. Enter and Cross always confirm. */
        SLATE_ARGUMENT(TFunction<bool(const FKey&)>, IsUseKey)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);

    /** Rebuilds the subtitle and caption cards. */
    void SetCards(const TArray<FTNWKSubtitleCardView>& Cards, float SubtitlePx, float ScrimAlpha);

    /** Shows the choice panel. Rows stay in the order given; at most three are expected. */
    void SetChoice(const TArray<FTNWKChoiceOptionUI>& Options, float ScrimAlpha);
    void ClearChoice();
    bool HasChoice() const { return bChoiceOpen; }

    /** Selection state, read by the rows each frame. */
    void SetSelection(int32 InSelected, int32 InConfirmed, bool bInFromNavigation);

    virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
    virtual bool SupportsKeyboardFocus() const override { return bChoiceOpen; }
    virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
    virtual FNavigationReply OnNavigation(const FGeometry& MyGeometry, const FNavigationEvent& InNavigationEvent) override;

private:
    float GetDPIScale() const;
    FMargin GetBlockPadding() const;

    TSharedPtr<FTNWKCoverVisuals> Visuals;
    TSharedPtr<SVerticalBox> CardBox;
    TSharedPtr<SBox> ChoiceHost;
    FTNWKOnChoiceRow OnChoiceHovered;
    FTNWKOnChoiceRow OnChoiceConfirmed;
    FTNWKOnChoiceRow OnChoiceMoved;
    TFunction<bool(const FKey&)> IsUseKey;

    float InheritedScale = 1.0f;
    int32 Selected = 0;
    int32 Confirmed = INDEX_NONE;
    bool bFromNavigation = false;
    bool bChoiceOpen = false;
};
