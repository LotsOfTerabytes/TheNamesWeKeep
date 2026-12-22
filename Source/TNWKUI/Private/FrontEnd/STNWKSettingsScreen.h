#pragma once

#include "CoreMinimal.h"
#include "Cover/TNWKCoverVisuals.h"
#include "FrontEnd/TNWKBindingList.h"
#include "FrontEnd/TNWKPlayerSettings.h"
#include "Widgets/SCompoundWidget.h"

class SBox;
class SScrollBox;

DECLARE_DELEGATE_OneParam(FTNWKOnShareChosen, float /*Share*/);
DECLARE_DELEGATE_OneParam(FTNWKOnStepChosen, int32 /*Delta*/);

/** The value side of a row: a ruled slider, or a word between two arrows. Mouse and touchpad use it directly. */
class STNWKSettingControl : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(STNWKSettingControl)
        : _bSlider(false)
        , _Share(0.0f)
    {}
        SLATE_ARGUMENT(TSharedPtr<FTNWKCoverVisuals>, Visuals)
        SLATE_ARGUMENT(bool, bSlider)
        SLATE_ATTRIBUTE(FText, Value)
        SLATE_ATTRIBUTE(float, Share)
        SLATE_EVENT(FTNWKOnShareChosen, OnShare)
        SLATE_EVENT(FTNWKOnStepChosen, OnStep)
    SLATE_END_ARGS()

    static constexpr float WidthPx = 470.0f;
    static constexpr float TrackPx = 320.0f;

    void Construct(const FArguments& InArgs);
    virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
        FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
    virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
    virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
    virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;

private:
    void Drag(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) const;

    TAttribute<float> Share;
    FTNWKOnShareChosen OnShare;
    FTNWKOnStepChosen OnStep;
    bool bSlider = false;
};

/** One row of any page: underlined in card red when picked out, ringed when the keys or the controller did it. */
class STNWKSettingLine : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(STNWKSettingLine)
        : _IsSelected(false)
        , _ShowRing(false)
    {}
        SLATE_ATTRIBUTE(bool, IsSelected)
        SLATE_ATTRIBUTE(bool, ShowRing)
        SLATE_EVENT(FSimpleDelegate, OnPointed)
        SLATE_EVENT(FSimpleDelegate, OnPressed)
        SLATE_DEFAULT_SLOT(FArguments, Content)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);
    virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
        FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
    virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
    virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;

private:
    TAttribute<bool> IsSelected;
    TAttribute<bool> ShowRing;
    FSimpleDelegate OnPointed;
    FSimpleDelegate OnPressed;
};

DECLARE_DELEGATE_OneParam(FTNWKOnSettingsEdited, const FTNWKPlayerSettings&);

/** Settings as paper: tabs, one list of rows, one line of help. Works with keys, mouse, touchpad or controller alone. */
class STNWKSettingsScreen : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(STNWKSettingsScreen)
        : _StartPage(ETNWKSettingsPage::Controls)
        , _UsingController(false)
    {}
        SLATE_ARGUMENT(TSharedPtr<FTNWKCoverVisuals>, Visuals)
        SLATE_ARGUMENT(FTNWKPlayerSettings, Settings)
        /** Null leaves the page of keys and buttons out. */
        SLATE_ARGUMENT(TSharedPtr<FTNWKRemapModel>, Remap)
        /** The rows to show. Empty shows them all. */
        SLATE_ARGUMENT(TSet<FName>, InUse)
        SLATE_ARGUMENT(ETNWKSettingsPage, StartPage)
        SLATE_ATTRIBUTE(bool, UsingController)
        SLATE_EVENT(FTNWKOnSettingsEdited, OnEdited)
        SLATE_EVENT(FSimpleDelegate, OnClose)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);

    virtual bool SupportsKeyboardFocus() const override { return true; }
    virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
    virtual FReply OnKeyUp(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override { return FReply::Handled(); }
    virtual FReply OnAnalogValueChanged(const FGeometry& MyGeometry, const FAnalogInputEvent& InAnalogInputEvent) override { return FReply::Handled(); }
    virtual FReply OnPreviewMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
    virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;

private:
    bool IsButtonsPage() const { return Page == ETNWKSettingsPage::Buttons; }
    bool IsAsking() const { return Remap.IsValid() && Remap->GetState() == FTNWKRemapModel::EState::Asking; }
    bool IsListening() const { return Remap.IsValid() && Remap->GetState() == FTNWKRemapModel::EState::Listening; }
    /** This page's rows, less the ones nothing answers to. */
    TArray<const FTNWKSettingRow*> RowsOf(ETNWKSettingsPage Which) const;
    bool HasPage(ETNWKSettingsPage Which) const { return Which == ETNWKSettingsPage::Buttons ? Remap.IsValid() : !RowsOf(Which).IsEmpty(); }

    void Turn(int32 Delta);
    void SetPage(ETNWKSettingsPage InPage);
    void Refresh();
    TSharedRef<SWidget> BuildSetting(int32 Index);
    TSharedRef<SWidget> BuildBinding(int32 Index);
    TSharedRef<SWidget> BuildBindingCell(int32 Index, bool bPad);
    TSharedRef<SWidget> BuildHints() const;

    void Select(int32 Delta);
    void Step(int32 Index, int32 Delta, bool bWrap);
    void Edited();
    void ResetPage();
    void Close();
    FText HelpText() const;

    TSharedPtr<FTNWKCoverVisuals> Visuals;
    FTNWKPlayerSettings Settings;
    TSharedPtr<FTNWKRemapModel> Remap;
    TAttribute<bool> UsingController;
    FTNWKOnSettingsEdited OnEdited;
    FSimpleDelegate OnClose;

    TSharedPtr<SScrollBox> List;
    TSharedPtr<SBox> Hints;
    TArray<TSharedPtr<SWidget>> Lines;
    TSet<FName> InUse;
    /** The rows of the open page. The pages themselves are never freed. */
    TArray<const FTNWKSettingRow*> Shown;
    /** The key just given to an action, still held down: its repeats don't move the list. */
    FKey JustGiven;
    ETNWKSettingsPage Page = ETNWKSettingsPage::Controls;
    int32 Selected = 0;
    /** On the page of keys and buttons: which column. */
    bool bPadColumn = false;
    /** The selection was made with keys or the controller, so it gets the focus ring. */
    bool bKeys = false;
};
