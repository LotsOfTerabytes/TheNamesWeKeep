#pragma once

#include "CoreMinimal.h"
#include "Cover/TNWKCoverVisuals.h"
#include "Paper/TNWKNotebook.h"
#include "Paper/TNWKPaperSubsystem.h"
#include "Widgets/SCompoundWidget.h"

class SBox;
class SScrollBox;
class STNWKSurveyMap;

/** The paper stack: tabs for the notebook, the map, the fund book and papers in hand, over the dimmed world. */
class STNWKPaperScreen : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(STNWKPaperScreen)
        : _StartTab(ETNWKPaperTab::Notebook)
        , _UsingController(false)
        , _bOneDocument(false)
    {}
        SLATE_ARGUMENT(TSharedPtr<FTNWKCoverVisuals>, Visuals)
        SLATE_ARGUMENT(FTNWKPaperStory, Story)
        SLATE_ARGUMENT(TSharedPtr<FTNWKSurveyMapModel>, Map)
        SLATE_ARGUMENT(ETNWKPaperTab, StartTab)
        /** The keys that opened the map and the notebook, whatever the player has made them. */
        SLATE_ARGUMENT(TArray<FKey>, MapKeys)
        SLATE_ARGUMENT(TArray<FKey>, NotebookKeys)
        SLATE_ATTRIBUTE(bool, UsingController)
        /** Shows only the first of Story.Documents: no tabs, no list. */
        SLATE_ARGUMENT(bool, bOneDocument)
        SLATE_ARGUMENT(FTNWKOnReadAloud, OnReadAloud)
        SLATE_EVENT(FSimpleDelegate, OnMarksChanged)
        SLATE_EVENT(FSimpleDelegate, OnClose)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);

    virtual bool SupportsKeyboardFocus() const override { return true; }
    virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
    virtual FReply OnKeyUp(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
    virtual FReply OnAnalogValueChanged(const FGeometry& MyGeometry, const FAnalogInputEvent& InAnalogInputEvent) override;
    virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
    virtual FReply OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
    virtual void OnFocusLost(const FFocusEvent& InFocusEvent) override;
    virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

private:
    void SetTab(ETNWKPaperTab InTab);
    void Refresh();
    void TurnPage(int32 Delta);
    int32 PagesShown() const { return bCompact ? 1 : 2; }
    int32 PageCount() const;
    void Close();

    TSharedRef<SWidget> BuildTabs();
    TSharedRef<SWidget> BuildNotebook();
    TSharedRef<SWidget> BuildNotebookPage(int32 Index) const;
    TSharedRef<SWidget> BuildMap();
    TSharedRef<SWidget> BuildFundBook();
    TSharedRef<SWidget> BuildFundPage(int32 Index) const;
    TSharedRef<SWidget> BuildDocuments();
    TSharedRef<SWidget> BuildDocument(const FTNWKPaperDocument& Document) const;
    TSharedRef<SWidget> BuildHints() const;
    TSharedRef<SWidget> Button(const FText& Label, FSimpleDelegate OnClicked) const;

    TSharedPtr<FTNWKCoverVisuals> Visuals;
    TSharedPtr<FTNWKSurveyMapModel> Map;
    FTNWKPaperStory Story;
    FTNWKNotebook Notebook;
    TArray<FTNWKFundPage> FundPages;
    TArray<const FTNWKPaperDocument*> Papers;
    TAttribute<bool> UsingController;
    TArray<FKey> MapKeys;
    TArray<FKey> NotebookKeys;
    FTNWKOnReadAloud OnReadAloud;
    FSimpleDelegate OnMarksChanged;
    FSimpleDelegate OnClose;

    TSharedPtr<SBox> Body;
    TSharedPtr<SBox> Hints;
    TSharedPtr<STNWKSurveyMap> MapWidget;
    TSharedPtr<SScrollBox> Scroll;

    ETNWKPaperTab Tab = ETNWKPaperTab::Notebook;
    /** Left-hand page of the open spread, for each tab. */
    int32 Page[static_cast<int32>(ETNWKPaperTab::Count)] = {};
    float ScrollPush = 0.0f;
    /** 0 to 4: 100% to 200% in quarters. */
    int32 DocumentZoom = 0;
    bool bTranscript = false;
    bool bCompact = false;
    bool bOneDocument = false;
};

/** Mercy's slate, close up: chalk counts and nothing else. */
class STNWKSlateView : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(STNWKSlateView)
        : _UsingController(false)
    {}
        SLATE_ARGUMENT(TSharedPtr<FTNWKCoverVisuals>, Visuals)
        SLATE_ARGUMENT(FTNWKSlateCounts, Counts)
        SLATE_ATTRIBUTE(bool, UsingController)
        SLATE_EVENT(FSimpleDelegate, OnClose)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);
    virtual bool SupportsKeyboardFocus() const override { return true; }
    virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
    virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;

private:
    FSimpleDelegate OnClose;
};
