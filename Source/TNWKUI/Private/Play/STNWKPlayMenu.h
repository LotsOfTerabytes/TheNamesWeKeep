#pragma once

#include "CoreMinimal.h"
#include "Cover/TNWKCoverVisuals.h"
#include "Play/TNWKPlayHudSubsystem.h"
#include "Widgets/SCompoundWidget.h"

/** Scales its content from the 1920 x 1080 reference, centred 16:9, like the cover and the subtitles. */
class STNWKPlayScaler : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(STNWKPlayScaler) {}
        SLATE_ARGUMENT(TSharedPtr<FTNWKCoverVisuals>, Visuals)
        SLATE_DEFAULT_SLOT(FArguments, Content)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);
    virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

private:
    TSharedPtr<FTNWKCoverVisuals> Visuals;
    float InheritedScale = 1.0f;
};

/** The title, pause and end screens: ink on paper, a vertical list of paper buttons (DESIGN.md §4). */
class STNWKPlayMenu : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(STNWKPlayMenu)
        : _UsingController(false)
    {}
        SLATE_ARGUMENT(TSharedPtr<FTNWKCoverVisuals>, Visuals)
        SLATE_ARGUMENT(FTNWKPlayMenu, Menu)
        SLATE_ATTRIBUTE(bool, UsingController)
        SLATE_EVENT(FTNWKOnMenuChosen, OnChosen)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);

    virtual bool SupportsKeyboardFocus() const override { return true; }
    virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
    virtual FReply OnKeyUp(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
    virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
    {
        return FReply::Handled().SetUserFocus(SharedThis(this), EFocusCause::Mouse); // A click on the paper keeps the keys working.
    }

private:
    void Select(int32 Delta);

    FTNWKOnMenuChosen OnChosen;
    TFunction<void(int32, int32)> OnAdjust;
    int32 Selected = 0;
    int32 Pressed = INDEX_NONE;
    int32 NumButtons = 0;
    int32 BackButton = INDEX_NONE;
    bool bKeys = false;
};
