#include "Paper/STNWKPaperScreen.h"

#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "Paper/STNWKSurveyMap.h"
#include "Paper/TNWKPaperWidgets.h"
#include "Play/STNWKPlayMenu.h"
#include "Prompts/STNWKSymbol.h"
#include "Rendering/DrawElements.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "TNWKPaperScreen"

using namespace TNWKCoverLayout;

namespace TNWKPaperScreenPrivate
{
    static constexpr float PageWidth = 740.0f;
    static constexpr float DocumentWidth = 880.0f;
    static constexpr float ScrollPixelsPerSecond = 900.0f;
    static constexpr float HandLineHeight = 1.25f;

    static int32 TabIndex(ETNWKPaperTab Tab) { return static_cast<int32>(Tab); }

    /** Keys that already do something on a page. One of these keeps its job here even when the player has it open the map in play; Escape still puts the paper away. */
    static bool IsPageControl(const FKey& Key)
    {
        static const TSet<FKey> Used = { EKeys::Up, EKeys::Down, EKeys::Left, EKeys::Right, EKeys::W, EKeys::A, EKeys::S, EKeys::D, EKeys::Q, EKeys::E, EKeys::F, EKeys::R, EKeys::T,
            EKeys::PageUp, EKeys::PageDown, EKeys::Home, EKeys::SpaceBar, EKeys::Enter, EKeys::Equals, EKeys::Add, EKeys::Hyphen, EKeys::Subtract,
            EKeys::Gamepad_DPad_Up, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_DPad_Right, EKeys::Gamepad_LeftShoulder, EKeys::Gamepad_RightShoulder,
            EKeys::Gamepad_LeftTrigger, EKeys::Gamepad_RightTrigger, EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_FaceButton_Left, EKeys::Gamepad_FaceButton_Top };
        return Used.Contains(Key);
    }

    static ETNWKCoverFace PrintFace() { return ETNWKCoverFace::Print; }

    static FTNWKPageFit FitFor(const FTNWKCoverVisuals& Visuals, bool bNell)
    {
        // How much larger the hand is drawn than its 26 px, once the text floor and the player's text size have had their say.
        const float Larger = PlayerTextMultiplier(ETNWKTextRole::Body, Visuals.TextSize) * TextScale(Visuals.PhysicalSize) / FMath::Max(Visuals.GetLayoutScale(), 0.01f);
        FTNWKPageFit Fit;
        Fit.CharactersPerLine = FMath::Max(14, FMath::FloorToInt32((bNell ? 42.0f : 46.0f) / Larger));
        Fit.LinesPerPage = FMath::Max(6, FMath::FloorToInt32(15.0f / Larger));
        return Fit;
    }

    /** Amos's sketch for P01, redrawn from the sample page in docs/VISUAL_REQUIREMENTS.html. */
    class SDoorSketch : public SCompoundWidget
    {
    public:
        SLATE_BEGIN_ARGS(SDoorSketch) {}
            SLATE_ARGUMENT(TSharedPtr<FTNWKCoverVisuals>, Visuals)
        SLATE_END_ARGS()

        void Construct(const FArguments& InArgs)
        {
            Visuals = InArgs._Visuals;
        }

        virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(480.0, 300.0); }

        virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
            FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
        {
            constexpr float Scale = 1.1f;
            const FLinearColor Pencil = Ink800();
            const auto Stroke = [&](std::initializer_list<FVector2f> Points, float WidthPx = 2.2f)
            {
                TArray<FVector2f> Line(Points);
                for (FVector2f& Each : Line) { Each *= Scale; }
                TNWKInk::Path(OutDrawElements, LayerId, AllottedGeometry, MoveTemp(Line), Pencil, WidthPx);
            };
            Stroke({ { 40.0f, 240.0f }, { 40.0f, 60.0f }, { 150.0f, 60.0f }, { 150.0f, 240.0f } });
            Stroke({ { 210.0f, 150.0f }, { 370.0f, 150.0f }, { 358.0f, 128.0f }, { 222.0f, 128.0f }, { 210.0f, 150.0f } });
            Stroke({ { 222.0f, 150.0f }, { 222.0f, 230.0f } });
            Stroke({ { 358.0f, 150.0f }, { 358.0f, 224.0f } });
            Stroke({ { 352.0f, 230.0f }, { 364.0f, 230.0f } }, 5.0f);
            Stroke({ { 40.0f, 32.0f }, { 150.0f, 32.0f } });
            Stroke({ { 40.0f, 26.0f }, { 40.0f, 38.0f } });
            Stroke({ { 150.0f, 26.0f }, { 150.0f, 38.0f } });
            Stroke({ { 210.0f, 112.0f }, { 370.0f, 112.0f } });
            Stroke({ { 210.0f, 106.0f }, { 210.0f, 118.0f } });
            Stroke({ { 370.0f, 106.0f }, { 370.0f, 118.0f } });
            Stroke({ { 138.0f, 90.0f }, { 150.0f, 90.0f } }, 5.0f);
            Stroke({ { 138.0f, 200.0f }, { 150.0f, 200.0f } }, 5.0f);

            const FSlateFontInfo Font = Visuals->Font(ETNWKCoverFace::TextItalic, MinTextPxAtReference, ETNWKTextRole::DisplayLarge);
            const auto Write = [&](const FText& Words, float X, float Baseline)
            {
                FSlateDrawElement::MakeText(OutDrawElements, LayerId + 1, AllottedGeometry.ToPaintGeometry(FVector2f(260.0f, 28.0f),
                    FSlateLayoutTransform(FVector2f(X, Baseline - 19.0f) * Scale)), Words, Font, ESlateDrawEffect::None, Ink950());
            };
            Write(LOCTEXT("SketchDoor", "door 34 in"), 50.0f, 24.0f);
            Write(LOCTEXT("SketchTop", "top 38 in"), 250.0f, 104.0f);
            Write(LOCTEXT("SketchPins", "pins"), 158.0f, 98.0f);
            Write(LOCTEXT("SketchLeg", "short leg, card"), 226.0f, 258.0f);
            Write(LOCTEXT("SketchOff", "take the door off"), 30.0f, 262.0f);
            return LayerId + 1;
        }

    private:
        TSharedPtr<FTNWKCoverVisuals> Visuals;
    };
}

void STNWKPaperScreen::Construct(const FArguments& InArgs)
{
    using namespace TNWKPaperScreenPrivate;

    Visuals = InArgs._Visuals;
    Map = InArgs._Map;
    Story = InArgs._Story;
    UsingController = InArgs._UsingController;
    MapKeys = InArgs._MapKeys;
    NotebookKeys = InArgs._NotebookKeys;
    OnReadAloud = InArgs._OnReadAloud;
    OnMarksChanged = InArgs._OnMarksChanged;
    OnClose = InArgs._OnClose;
    bOneDocument = InArgs._bOneDocument;
    bCompact = TNWKPaperUi::IsCompact(*Visuals);
    Tab = InArgs._StartTab;

    Notebook = FTNWKNotebook::Build(Story, *Map, FitFor(*Visuals, Story.Protagonist == FName(TEXT("nell"))));
    FundPages = FTNWKFundBook::Build(Story.FundOpening, Story.Fund);
    // The fund book and the papers open at the latest entry.
    const int32 LastFund = FundPages.Num() - 1;
    Page[TabIndex(ETNWKPaperTab::FundBook)] = LastFund - LastFund % PagesShown();
    if (bOneDocument)
    {
        if (const FTNWKPaperDocument* Only = Story.Documents.Num() > 0 ? FTNWKPaperDocument::Find(Story.Documents[0]) : nullptr) { Papers.Add(Only); }
        Tab = ETNWKPaperTab::Documents;
    }
    else
    {
        Papers = FTNWKPaperDocument::InHand(Story);
        Page[TabIndex(ETNWKPaperTab::Documents)] = FMath::Max(0, Papers.Num() - 1);
    }

    FLinearColor Dim = Scrim();
    Dim.A = bOneDocument ? 0.45f : 0.85f;

    TSharedRef<SVerticalBox> Column = SNew(SVerticalBox);
    TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
    SAssignNew(Body, SBox);
    if (!bOneDocument && !bCompact)
    {
        Column->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 12.0f)[ BuildTabs() ];
    }
    else if (!bOneDocument)
    {
        Row->AddSlot().AutoWidth().VAlign(VAlign_Top).Padding(0.0f, 0.0f, 24.0f, 0.0f)[ BuildTabs() ];
    }
    Row->AddSlot().FillWidth(1.0f)[ Body.ToSharedRef() ];
    Column->AddSlot().FillHeight(1.0f)[ Row ];
    Column->AddSlot().AutoHeight().Padding(0.0f, 10.0f, 0.0f, 0.0f)[ SAssignNew(Hints, SBox) ];

    ChildSlot
    [
        SNew(SOverlay)
        + SOverlay::Slot()
        [
            SNew(SImage).Image(TNWKCoverWidgets::WhiteBrush()).ColorAndOpacity(Dim)
        ]
        + SOverlay::Slot()
        [
            SNew(STNWKPlayScaler).Visuals(Visuals)
            [
                SNew(SBox).Padding(FMargin(48.0f, 28.0f, 48.0f, 24.0f))
                [
                    Column
                ]
            ]
        ]
    ];
    Refresh();
}

TSharedRef<SWidget> STNWKPaperScreen::Button(const FText& Label, FSimpleDelegate OnClicked) const
{
    return SNew(STNWKPaperTab).Visuals(Visuals).Label(Label).OnChosen(OnClicked);
}

TSharedRef<SWidget> STNWKPaperScreen::BuildTabs()
{
    const bool bNell = Notebook.Hand == ETNWKHand::Nell;
    const FText Names[] = { bNell ? LOCTEXT("Ledger", "Ledger") : LOCTEXT("Notebook", "Notebook"), LOCTEXT("Map", "Map"), LOCTEXT("FundBook", "Fund book"),
        LOCTEXT("Papers", "Papers") };
    const auto TabFor = [this](ETNWKPaperTab Which, const FText& Label)
    {
        return SNew(STNWKPaperTab).Visuals(Visuals).Label(Label)
            .IsActive_Lambda([this, Which]() { return Tab == Which; })
            .OnChosen_Lambda([this, Which]() { SetTab(Which); });
    };
    const auto Symbol = [this](const FKey& Pad, const FKey& Key)
    {
        const FTNWKSymbolSpec PadSpec = TNWKSymbols::ForKey(Pad);
        const FTNWKSymbolSpec KeySpec = TNWKSymbols::ForKey(Key);
        const TAttribute<bool> Controller = UsingController;
        return SNew(STNWKSymbol).Visuals(Visuals).InkColour(Ink950()).Spec_Lambda([Controller, PadSpec, KeySpec]() { return Controller.Get() ? PadSpec : KeySpec; });
    };

    TSharedPtr<SWidget> Strip;
    if (bCompact)
    {
        TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
        List->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(12.0f, 8.0f)[ Symbol(EKeys::Gamepad_LeftShoulder, EKeys::Q) ];
        for (int32 Index = 0; Index < static_cast<int32>(ETNWKPaperTab::Count); ++Index)
        {
            List->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, TargetSpacingPx)[ TabFor(static_cast<ETNWKPaperTab>(Index), Names[Index]) ];
        }
        List->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(12.0f, 8.0f)[ Symbol(EKeys::Gamepad_RightShoulder, EKeys::E) ];
        List->AddSlot().AutoHeight().Padding(0.0f, 24.0f, 0.0f, 8.0f)[ Button(LOCTEXT("PutAway", "Put away"), FSimpleDelegate::CreateSP(this, &STNWKPaperScreen::Close)) ];
        Strip = List;
    }
    else
    {
        TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
        Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(16.0f, 0.0f)[ Symbol(EKeys::Gamepad_LeftShoulder, EKeys::Q) ];
        for (int32 Index = 0; Index < static_cast<int32>(ETNWKPaperTab::Count); ++Index)
        {
            Row->AddSlot().AutoWidth().Padding(0.0f, 0.0f, TargetSpacingPx, 0.0f)[ TabFor(static_cast<ETNWKPaperTab>(Index), Names[Index]) ];
        }
        Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(8.0f, 0.0f)[ Symbol(EKeys::Gamepad_RightShoulder, EKeys::E) ];
        Row->AddSlot().FillWidth(1.0f)[ SNew(SBox) ];
        Row->AddSlot().AutoWidth().Padding(0.0f, 0.0f, 16.0f, 0.0f)[ Button(LOCTEXT("PutAway", "Put away"), FSimpleDelegate::CreateSP(this, &STNWKPaperScreen::Close)) ];
        Strip = Row;
    }
    return SNew(SBorder).BorderImage(TNWKCoverWidgets::WhiteBrush()).BorderBackgroundColor(Paper()).Padding(FMargin(0.0f))
    [
        Strip.ToSharedRef()
    ];
}

void STNWKPaperScreen::Refresh()
{
    if (MapWidget.IsValid()) { MapWidget->ReleaseAll(); }
    Scroll.Reset();
    ScrollPush = 0.0f;
    switch (Tab)
    {
    case ETNWKPaperTab::Map: Body->SetContent(BuildMap()); break;
    case ETNWKPaperTab::FundBook: Body->SetContent(BuildFundBook()); break;
    case ETNWKPaperTab::Documents: Body->SetContent(BuildDocuments()); break;
    default: Body->SetContent(BuildNotebook()); break;
    }
    Hints->SetContent(BuildHints());
}

void STNWKPaperScreen::SetTab(ETNWKPaperTab InTab)
{
    if (bOneDocument || InTab == Tab) { return; }
    Tab = InTab;
    Refresh();
}

int32 STNWKPaperScreen::PageCount() const
{
    switch (Tab)
    {
    case ETNWKPaperTab::Notebook: return Notebook.Pages.Num();
    case ETNWKPaperTab::FundBook: return FundPages.Num();
    case ETNWKPaperTab::Documents: return Papers.Num();
    default: return 0;
    }
}

void STNWKPaperScreen::TurnPage(int32 Delta)
{
    int32& Open = Page[TNWKPaperScreenPrivate::TabIndex(Tab)];
    const int32 Step = Tab == ETNWKPaperTab::Documents ? 1 : PagesShown();
    const int32 Next = Open + Delta * Step;
    if (Next >= 0 && Next < PageCount())
    {
        Open = Next;
        Refresh();
    }
}

void STNWKPaperScreen::Close()
{
    const FSimpleDelegate Done = OnClose; // It removes this widget.
    Done.ExecuteIfBound();
}

// ---------------------------------------------------------------------------------------------------------------
// Notebook

TSharedRef<SWidget> STNWKPaperScreen::BuildNotebook()
{
    const int32 Open = Page[TNWKPaperScreenPrivate::TabIndex(ETNWKPaperTab::Notebook)];
    const bool bNell = Notebook.Hand == ETNWKHand::Nell;

    TSharedRef<SHorizontalBox> Sections = SNew(SHorizontalBox);
    struct FSectionTab
    {
        ETNWKNotebookSection Section;
        FText Label;
    };
    const FSectionTab Names[] = {
        { ETNWKNotebookSection::Now, LOCTEXT("SectionNow", "Now") }, { ETNWKNotebookSection::People, bNell ? LOCTEXT("SectionNames", "Names") : LOCTEXT("SectionPeople", "People") },
        { ETNWKNotebookSection::Places, LOCTEXT("SectionPlaces", "Places") }, { ETNWKNotebookSection::Days, LOCTEXT("SectionDays", "Days gone") } };
    for (const FSectionTab& Each : Names)
    {
        const ETNWKNotebookSection Section = Each.Section;
        const int32 First = Notebook.FindSection(Section);
        const bool bHere = Notebook.Pages.IsValidIndex(Open) && (Notebook.Pages[Open].Section == Section
            || (PagesShown() == 2 && Notebook.Pages.IsValidIndex(Open + 1) && Notebook.Pages[Open + 1].Section == Section));
        Sections->AddSlot().AutoWidth().Padding(0.0f, 0.0f, TargetSpacingPx, 0.0f)
        [
            SNew(STNWKPaperTab).Visuals(Visuals).Label(Each.Label).IsActive(bHere)
            .OnChosen_Lambda([this, First]()
            {
                Page[TNWKPaperScreenPrivate::TabIndex(ETNWKPaperTab::Notebook)] = First - First % PagesShown();
                Refresh();
            })
        ];
    }

    TSharedRef<SHorizontalBox> Spread = SNew(SHorizontalBox);
    for (int32 Side = 0; Side < PagesShown(); ++Side)
    {
        Spread->AddSlot().AutoWidth().Padding(Side > 0 ? 3.0f : 0.0f, 0.0f, 0.0f, 0.0f)
        [
            SNew(SBox).WidthOverride(TNWKPaperScreenPrivate::PageWidth)
            [
                BuildNotebookPage(Open + Side)
            ]
        ];
    }
    return SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
        [
            SNew(SBorder).BorderImage(TNWKCoverWidgets::WhiteBrush()).BorderBackgroundColor(bNell ? TNWKPaperUi::PaperNell() : TNWKPaperUi::PaperAmos()).Padding(FMargin(12.0f, 0.0f))
            [
                Sections
            ]
        ]
        + SVerticalBox::Slot().FillHeight(1.0f).HAlign(HAlign_Center)
        [
            Spread
        ];
}

TSharedRef<SWidget> STNWKPaperScreen::BuildNotebookPage(int32 Index) const
{
    const bool bNell = Notebook.Hand == ETNWKHand::Nell;
    TSharedRef<SVerticalBox> Lines = SNew(SVerticalBox);
    if (Notebook.Pages.IsValidIndex(Index))
    {
        const FTNWKNotebookPage& Shown = Notebook.Pages[Index];
        Lines->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 16.0f)
        [
            TNWKPaperUi::Text(Visuals, Shown.Heading, ETNWKCoverFace::Display, TNWKPaperUi::SectionPx, ETNWKTextRole::DisplayLarge, Ink950(), true)
        ];
        if (Shown.bDoorSketch)
        {
            Lines->AddSlot().AutoHeight().HAlign(HAlign_Left)[ SNew(TNWKPaperScreenPrivate::SDoorSketch).Visuals(Visuals) ];
        }
        for (const FTNWKPageLine& Line : Shown.Lines)
        {
            const bool bSmall = Line.Style == ETNWKLineStyle::Small || Line.Style == ETNWKLineStyle::Mark;
            const FLinearColor Colour = Line.Style == ETNWKLineStyle::Small ? Ink600() : Line.Style == ETNWKLineStyle::Mark ? TNWKPaperUi::Link()
                : Line.Style == ETNWKLineStyle::Struck ? TNWKPaperUi::StruckInk() : Line.Style == ETNWKLineStyle::Name ? Ink950() : Ink800();
            // Newsreader Italic stands in for both hands until they are delivered (DESIGN.md section 3).
            const TSharedRef<STextBlock> Words = TNWKPaperUi::Text(Visuals, Line.Text, Line.Style == ETNWKLineStyle::Name ? ETNWKCoverFace::Text : ETNWKCoverFace::TextItalic,
                bSmall ? 22.0f : TNWKPaperUi::HandPx, ETNWKTextRole::Body, Colour, Line.Style != ETNWKLineStyle::Struck);
            Words->SetLineHeightPercentage(TNWKPaperScreenPrivate::HandLineHeight);
            const FMargin Space(0.0f, Line.Style == ETNWKLineStyle::Name ? 8.0f : 0.0f, 0.0f, 4.0f);
            if (Line.Style == ETNWKLineStyle::Struck)
            {
                Lines->AddSlot().AutoHeight().HAlign(HAlign_Left).Padding(Space)
                [
                    SNew(SOverlay)
                    + SOverlay::Slot()[ Words ]
                    + SOverlay::Slot().VAlign(VAlign_Center)
                    [
                        SNew(SBox).HeightOverride(2.0f)[ SNew(SImage).Image(TNWKCoverWidgets::WhiteBrush()).ColorAndOpacity(TNWKPaperUi::StruckInk()) ]
                    ]
                ];
            }
            else
            {
                Lines->AddSlot().AutoHeight().Padding(Space)[ Words ];
            }
        }
    }
    return SNew(STNWKSheet)
        .Kind(bNell ? ETNWKSheetKind::Ledger : ETNWKSheetKind::Squared)
        .Padding(bNell ? FMargin(100.0f, 40.0f, 48.0f, 32.0f) : FMargin(48.0f, 40.0f, 48.0f, 32.0f))
        [
            SNew(SBox).Clipping(EWidgetClipping::ClipToBounds)[ Lines ]
        ];
}

// ---------------------------------------------------------------------------------------------------------------
// Map

TSharedRef<SWidget> STNWKPaperScreen::BuildMap()
{
    if (!MapWidget.IsValid())
    {
        SAssignNew(MapWidget, STNWKSurveyMap).Visuals(Visuals).Model(Map).OnMarksChanged(OnMarksChanged);
    }
    const TWeakPtr<STNWKSurveyMap> Sheet = MapWidget;
    const TSharedPtr<FTNWKSurveyMapModel> Model = Map;
    const auto InHand = [Sheet]() -> const FTNWKMapPlace*
    {
        const TSharedPtr<STNWKSurveyMap> Pinned = Sheet.Pin();
        return Pinned.IsValid() ? Pinned->GetPlaceInHand() : nullptr;
    };

    const TSharedRef<SWidget> Notes = SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight()
        [
            TNWKPaperUi::Text(Visuals, TAttribute<FText>::CreateLambda([InHand]()
            {
                const FTNWKMapPlace* Place = InHand();
                return Place ? Place->Name : LOCTEXT("MapTitle", "Mercy Valley");
            }), ETNWKCoverFace::Display, TNWKPaperUi::SectionPx, ETNWKTextRole::DisplayLarge, Ink950(), true)
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 8.0f)
        [
            TNWKPaperUi::Text(Visuals, TAttribute<FText>::CreateLambda([InHand, Model]()
            {
                const FTNWKMapPlace* Place = InHand();
                if (!Place) { return LOCTEXT("MapHelp", "Open marks are places I have only heard of. They are inked in once I have been."); }
                return Model->GetMark(*Place) == ETNWKPlaceMark::Visited ? Place->Note : LOCTEXT("NotBeen", "Heard of it. Not been there.");
            }), ETNWKCoverFace::TextItalic, BodyPx, ETNWKTextRole::Body, Ink800(), true)
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 24.0f)
        [
            TNWKPaperUi::Text(Visuals, TAttribute<FText>::CreateLambda([InHand, Model]()
            {
                const FTNWKMapPlace* Place = InHand();
                return Place ? Model->DescribeWay(*Place) : FText();
            }), ETNWKCoverFace::Text, 22.0f, ETNWKTextRole::Body, Ink950(), true)
        ]
        + SVerticalBox::Slot().AutoHeight()
        [
            TNWKPaperUi::Text(Visuals, TAttribute<FText>::CreateLambda([Model]()
            {
                if (!Model->GetPin().IsSet()) { return FText(); }
                const FText Way = Model->DescribeWay(Model->GetPin().GetValue());
                return Way.IsEmpty() ? LOCTEXT("PinSet", "Pin is in.") : FText::Format(LOCTEXT("PinWay", "Pin: {0}"), Way);
            }), ETNWKCoverFace::Text, 22.0f, ETNWKTextRole::Body, Ink950(), true)
        ]
        + SVerticalBox::Slot().FillHeight(1.0f)[ SNew(SBox) ]
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(-18.0f, 0.0f, 0.0f, TargetSpacingPx)
        [
            Button(LOCTEXT("FindMe", "Where I am"), FSimpleDelegate::CreateSP(MapWidget.ToSharedRef(), &STNWKSurveyMap::FindPlayer))
        ]
        + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(-18.0f, 0.0f, 0.0f, 0.0f)
        [
            Button(LOCTEXT("PinMiddle", "Pin the middle, or unpin"), FSimpleDelegate::CreateSP(MapWidget.ToSharedRef(), &STNWKSurveyMap::TogglePinAtCentre))
        ];

    return SNew(SHorizontalBox)
        + SHorizontalBox::Slot().FillWidth(1.0f)
        [
            SNew(STNWKSheet).Padding(FMargin(6.0f))[ MapWidget.ToSharedRef() ]
        ]
        + SHorizontalBox::Slot().AutoWidth().Padding(14.0f, 0.0f, 0.0f, 0.0f)
        [
            SNew(SBox).WidthOverride(bCompact ? 340.0f : 400.0f)
            [
                SNew(STNWKSheet).Kind(ETNWKSheetKind::Squared).Padding(FMargin(28.0f, 28.0f, 24.0f, 20.0f))[ Notes ]
            ]
        ];
}

// ---------------------------------------------------------------------------------------------------------------
// Fund book

TSharedRef<SWidget> STNWKPaperScreen::BuildFundBook()
{
    const int32 Open = Page[TNWKPaperScreenPrivate::TabIndex(ETNWKPaperTab::FundBook)];
    TSharedRef<SHorizontalBox> Spread = SNew(SHorizontalBox);
    for (int32 Side = 0; Side < PagesShown(); ++Side)
    {
        Spread->AddSlot().AutoWidth().Padding(Side > 0 ? 3.0f : 0.0f, 0.0f, 0.0f, 0.0f)
        [
            SNew(SBox).WidthOverride(TNWKPaperScreenPrivate::PageWidth)[ BuildFundPage(Open + Side) ]
        ];
    }
    return SNew(SBox).HAlign(HAlign_Center)[ Spread ];
}

TSharedRef<SWidget> STNWKPaperScreen::BuildFundPage(int32 Index) const
{
    TSharedRef<SVerticalBox> Lines = SNew(SVerticalBox);
    if (FundPages.IsValidIndex(Index))
    {
        const FTNWKFundPage& Shown = FundPages[Index];
        const auto Cell = [this](const FText& Words, const FLinearColor& Colour, bool bHand)
        {
            return TNWKPaperUi::Text(Visuals, Words, bHand ? ETNWKCoverFace::TextItalic : ETNWKCoverFace::Text, bHand ? TNWKPaperUi::HandPx : 22.0f, ETNWKTextRole::Body, Colour);
        };
        const auto Row = [&](const FText& Date, const FText& What, const FText& In, const FText& Out, const FLinearColor& Colour, bool bHand)
        {
            Lines->AddSlot().AutoHeight().Padding(0.0f, 5.0f)
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth()[ SNew(SBox).WidthOverride(150.0f)[ Cell(Date, Ink600(), bHand) ] ]
                + SHorizontalBox::Slot().FillWidth(1.0f)[ Cell(What, Colour, bHand) ]
                + SHorizontalBox::Slot().AutoWidth()[ SNew(SBox).WidthOverride(92.0f).HAlign(HAlign_Right)[ Cell(In, Colour, bHand) ] ]
                + SHorizontalBox::Slot().AutoWidth()[ SNew(SBox).WidthOverride(92.0f).HAlign(HAlign_Right)[ Cell(Out, Colour, bHand) ] ]
            ];
        };
        const auto Dollars = [](int32 Amount)
        {
            return Amount < 0 ? FText::Format(LOCTEXT("Short", "${0} short"), -Amount) : FText::Format(LOCTEXT("Dollars", "${0}"), Amount);
        };
        Lines->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 14.0f)
        [
            TNWKPaperUi::Text(Visuals, FTNWKFundBook::KeeperTitle(Shown.Keeper), ETNWKCoverFace::Display, TNWKPaperUi::SectionPx, ETNWKTextRole::DisplayLarge, Ink950(), true)
        ];
        Row(FText(), FText(), LOCTEXT("In", "In"), LOCTEXT("Out", "Out"), Ink600(), false);
        Row(FText(), LOCTEXT("Brought", "Brought forward"), Dollars(Shown.BroughtForward), FText(), Ink800(), true);
        for (const FTNWKFundRow& Each : Shown.Rows)
        {
            Row(Each.Date, Each.What, Each.In, Each.Out, Ink950(), true);
        }
        Row(FText(), LOCTEXT("Carried", "Carried forward"), Dollars(Shown.CarriedForward), FText(), Ink800(), true);
    }
    return SNew(STNWKSheet).Kind(ETNWKSheetKind::Ledger).Padding(FMargin(76.0f, 40.0f, 40.0f, 32.0f))
        [
            SNew(SBox).Clipping(EWidgetClipping::ClipToBounds)[ Lines ]
        ];
}

// ---------------------------------------------------------------------------------------------------------------
// Papers

TSharedRef<SWidget> STNWKPaperScreen::BuildDocuments()
{
    const int32 Open = Page[TNWKPaperScreenPrivate::TabIndex(ETNWKPaperTab::Documents)];
    if (!Papers.IsValidIndex(Open))
    {
        return SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)
            [
                TNWKPaperUi::Text(Visuals, LOCTEXT("NoPapers", "No papers in hand."), ETNWKCoverFace::Text, BodyPx, ETNWKTextRole::Body, UiInk())
            ];
    }
    const FTNWKPaperDocument& Document = *Papers[Open];

    TSharedRef<SVerticalBox> Actions = SNew(SVerticalBox);
    const auto Action = [&Actions, this](const FText& Label, FSimpleDelegate Do)
    {
        Actions->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, TargetSpacingPx)[ Button(Label, Do) ];
    };
    if (Papers.Num() > 1)
    {
        for (int32 Index = 0; Index < Papers.Num(); ++Index)
        {
            Actions->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, TargetSpacingPx)
            [
                SNew(STNWKPaperTab).Visuals(Visuals).Label(Papers[Index]->Label).IsActive(Index == Open)
                .OnChosen_Lambda([this, Index]() { Page[TNWKPaperScreenPrivate::TabIndex(ETNWKPaperTab::Documents)] = Index; Refresh(); })
            ];
        }
        Actions->AddSlot().AutoHeight().Padding(18.0f, 4.0f, 18.0f, 12.0f)
        [
            SNew(SBox).HeightOverride(1.0f)[ SNew(SImage).Image(TNWKCoverWidgets::WhiteBrush()).ColorAndOpacity(TNWKPaperUi::Divider()) ]
        ];
    }
    Action(LOCTEXT("Nearer", "Hold it closer"), FSimpleDelegate::CreateLambda([this]() { DocumentZoom = FMath::Min(DocumentZoom + 1, 4); Refresh(); }));
    Action(LOCTEXT("Farther", "Hold it away"), FSimpleDelegate::CreateLambda([this]() { DocumentZoom = FMath::Max(DocumentZoom - 1, 0); Refresh(); }));
    Action(bTranscript ? LOCTEXT("ShowPage", "Show the page") : LOCTEXT("Transcript", "Transcript"), FSimpleDelegate::CreateLambda([this]() { bTranscript = !bTranscript; Refresh(); }));
    if (OnReadAloud.IsBound())
    {
        const FName Id = Document.Id;
        Action(LOCTEXT("ReadAloud", "Read aloud"), FSimpleDelegate::CreateLambda([this, Id]() { OnReadAloud.ExecuteIfBound(Id); }));
    }
    if (bOneDocument)
    {
        Action(LOCTEXT("PutAway", "Put away"), FSimpleDelegate::CreateSP(this, &STNWKPaperScreen::Close));
    }

    return SNew(SHorizontalBox)
        + SHorizontalBox::Slot().FillWidth(1.0f)
        [
            SAssignNew(Scroll, SScrollBox)
            + SScrollBox::Slot().HAlign(HAlign_Center).Padding(FMargin(24.0f, 4.0f, 24.0f, 24.0f))
            [
                BuildDocument(Document)
            ]
        ]
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top).Padding(12.0f, 4.0f, 0.0f, 0.0f)
        [
            SNew(SBorder).BorderImage(TNWKCoverWidgets::WhiteBrush()).BorderBackgroundColor(Paper()).Padding(FMargin(0.0f, 8.0f, 0.0f, 0.0f))[ Actions ]
        ];
}

TSharedRef<SWidget> STNWKPaperScreen::BuildDocument(const FTNWKPaperDocument& Document) const
{
    using namespace TNWKPaperScreenPrivate;

    // Live text laid out again at each step, so 200% is as sharp as 100%.
    const float Nearer = 1.0f + 0.25f * static_cast<float>(DocumentZoom);
    const float Width = FMath::Min(DocumentWidth * Nearer, bCompact ? 1160.0f : 1460.0f);
    TSharedRef<SVerticalBox> Lines = SNew(SVerticalBox);
    const auto Add = [&Lines](const TSharedRef<STextBlock>& Words, float Below, EHorizontalAlignment Align = HAlign_Fill)
    {
        Words->SetLineHeightPercentage(1.15f);
        Lines->AddSlot().AutoHeight().HAlign(Align).Padding(0.0f, 0.0f, 0.0f, Below)[ Words ];
    };

    if (bTranscript)
    {
        Add(TNWKPaperUi::Text(Visuals, Document.Transcript(), ETNWKCoverFace::Text, BodyPx * Nearer, ETNWKTextRole::Body, Ink950(), true), 0.0f);
    }
    else
    {
        if (!Document.Masthead.IsEmpty())
        {
            const bool bMeridian = Document.Stock == ETNWKPaperStock::Meridian;
            Lines->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 32.0f * Nearer)
            [
                SNew(SBorder).BorderImage(TNWKCoverWidgets::WhiteBrush()).BorderBackgroundColor(bMeridian ? TNWKPaperUi::MeridianBand() : Paper())
                .Padding(FMargin(24.0f, 16.0f)).HAlign(HAlign_Center)
                [
                    TNWKPaperUi::Text(Visuals, Document.Masthead, PrintFace(), 30.0f * Nearer, ETNWKTextRole::Body, bMeridian ? TNWKPaperUi::MeridianGilt() : Ink950(), true)
                ]
            ];
        }
        if (!Document.Headline.IsEmpty())
        {
            Add(TNWKPaperUi::Text(Visuals, Document.Headline, PrintFace(), 48.0f * Nearer, ETNWKTextRole::DisplayLarge, Ink950(), true), 24.0f * Nearer);
        }
        for (const FText& Paragraph : Document.Body)
        {
            Add(TNWKPaperUi::Text(Visuals, Paragraph, PrintFace(), BodyPx * Nearer, ETNWKTextRole::Body, Ink950(), true), 16.0f * Nearer);
        }
        if (!Document.Signature.IsEmpty())
        {
            Lines->AddSlot().AutoHeight().Padding(0.0f, 24.0f * Nearer, 0.0f, 0.0f)
            [
                TNWKPaperUi::Text(Visuals, Document.Signature, ETNWKCoverFace::PrintItalic, BodyPx * Nearer, ETNWKTextRole::Body, Ink800(), true)
            ];
        }
    }
    return SNew(SBox).WidthOverride(Width).MinDesiredHeight(620.0f)
        [
            SNew(STNWKSheet).Padding(FMargin(60.0f, 52.0f))[ Lines ]
        ];
}

// ---------------------------------------------------------------------------------------------------------------
// Foot of the screen

TSharedRef<SWidget> STNWKPaperScreen::BuildHints() const
{
    TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
    const auto One = [&Row, this](const FKey& Pad, const FKey& Key, const FText& Label)
    {
        Row->AddSlot().AutoWidth()[ TNWKPaperUi::Hint(Visuals, UsingController, Pad, Key, Label, UiInk()) ];
    };
    const auto Two = [&Row, this](const FKey& PadA, const FKey& PadB, const FKey& KeyA, const FKey& KeyB, const FText& Label)
    {
        Row->AddSlot().AutoWidth()[ TNWKPaperUi::Hint2(Visuals, UsingController, PadA, PadB, KeyA, KeyB, Label, UiInk()) ];
    };
    switch (Tab)
    {
    case ETNWKPaperTab::Map:
        One(EKeys::Gamepad_Left2D, EKeys::LeftMouseButton, LOCTEXT("HintMove", "Move the sheet"));
        Two(EKeys::Gamepad_LeftTrigger, EKeys::Gamepad_RightTrigger, EKeys::MouseWheelAxis, FKey(), LOCTEXT("HintZoom", "Closer, farther"));
        One(EKeys::Gamepad_FaceButton_Bottom, EKeys::RightMouseButton, LOCTEXT("HintPin", "Pin"));
        Two(EKeys::Gamepad_DPad_Left, EKeys::Gamepad_DPad_Right, EKeys::PageUp, EKeys::PageDown, LOCTEXT("HintPlaces", "Next place"));
        One(EKeys::Gamepad_FaceButton_Left, EKeys::F, LOCTEXT("HintFind", "Where I am"));
        break;
    case ETNWKPaperTab::Documents:
        One(EKeys::Gamepad_FaceButton_Left, EKeys::T, LOCTEXT("HintTranscript", "Transcript"));
        Two(EKeys::Gamepad_LeftTrigger, EKeys::Gamepad_RightTrigger, EKeys::Hyphen, EKeys::Equals, LOCTEXT("HintHold", "Away, closer"));
        if (OnReadAloud.IsBound()) { One(EKeys::Gamepad_FaceButton_Top, EKeys::R, LOCTEXT("HintRead", "Read aloud")); }
        break;
    default:
        Two(EKeys::Gamepad_DPad_Left, EKeys::Gamepad_DPad_Right, EKeys::Left, EKeys::Right, LOCTEXT("HintPages", "Turn the page"));
        break;
    }
    One(EKeys::Gamepad_FaceButton_Right, EKeys::Escape, LOCTEXT("PutAway", "Put away"));
    return Row;
}

// ---------------------------------------------------------------------------------------------------------------
// Input. The screen owns every key while it is open: nothing leaks to the game behind it.

FReply STNWKPaperScreen::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
    const FKey Key = InKeyEvent.GetKey();
    const bool bRepeat = InKeyEvent.IsRepeat();
    const int32 Tabs = static_cast<int32>(ETNWKPaperTab::Count);

    if (!bRepeat)
    {
        if (TNWKPaperUi::IsBackKey(Key) || Key == EKeys::Tab) { Close(); return FReply::Handled(); }
        const bool bMapKey = MapKeys.Contains(Key);
        if ((bMapKey || NotebookKeys.Contains(Key)) && !TNWKPaperScreenPrivate::IsPageControl(Key))
        {
            // The key that opened a page puts it away; the other one changes to its page. A controller's button always puts it away.
            const ETNWKPaperTab Wanted = bMapKey ? ETNWKPaperTab::Map : ETNWKPaperTab::Notebook;
            if (Tab == Wanted || bOneDocument || Key.IsGamepadKey()) { Close(); }
            else { SetTab(Wanted); }
            return FReply::Handled();
        }
        if (Key == EKeys::Gamepad_LeftShoulder || Key == EKeys::Q) { SetTab(static_cast<ETNWKPaperTab>((static_cast<int32>(Tab) + Tabs - 1) % Tabs)); return FReply::Handled(); }
        if (Key == EKeys::Gamepad_RightShoulder || Key == EKeys::E) { SetTab(static_cast<ETNWKPaperTab>((static_cast<int32>(Tab) + 1) % Tabs)); return FReply::Handled(); }
    }

    if (Tab == ETNWKPaperTab::Map)
    {
        if (MapWidget.IsValid()) { MapWidget->KeyDown(Key, bRepeat); }
        return FReply::Handled();
    }
    const bool bUp = Key == EKeys::Up || Key == EKeys::W || Key == EKeys::Gamepad_DPad_Up;
    const bool bDown = Key == EKeys::Down || Key == EKeys::S || Key == EKeys::Gamepad_DPad_Down;
    if (Tab == ETNWKPaperTab::Documents)
    {
        if (bUp || bDown) { ScrollPush = bUp ? -1.0f : 1.0f; return FReply::Handled(); }
        if (bRepeat || Papers.Num() == 0) { return FReply::Handled(); }
        const int32 Closer = Key == EKeys::Gamepad_RightTrigger || Key == EKeys::Equals || Key == EKeys::Add ? 1
            : Key == EKeys::Gamepad_LeftTrigger || Key == EKeys::Hyphen || Key == EKeys::Subtract ? -1 : 0;
        if (Closer != 0) { DocumentZoom = FMath::Clamp(DocumentZoom + Closer, 0, 4); Refresh(); return FReply::Handled(); }
        if (Key == EKeys::Gamepad_FaceButton_Left || Key == EKeys::T) { bTranscript = !bTranscript; Refresh(); return FReply::Handled(); }
        if (Key == EKeys::Gamepad_FaceButton_Top || Key == EKeys::R)
        {
            const int32 Open = Page[TNWKPaperScreenPrivate::TabIndex(Tab)];
            if (Papers.IsValidIndex(Open)) { OnReadAloud.ExecuteIfBound(Papers[Open]->Id); }
            return FReply::Handled();
        }
    }
    else if ((bUp || bDown) && Tab == ETNWKPaperTab::Notebook && !bRepeat)
    {
        // Up and down go to the next section.
        const int32 Open = Page[TNWKPaperScreenPrivate::TabIndex(Tab)];
        const int32 Last = FMath::Min(Open + PagesShown(), Notebook.Pages.Num()) - 1;
        const int32 Current = static_cast<int32>(Notebook.Pages[bDown ? Last : Open].Section);
        const int32 Wanted = FMath::Clamp(Current + (bDown ? 1 : -1), 0, static_cast<int32>(ETNWKNotebookSection::Days));
        const int32 First = Notebook.FindSection(static_cast<ETNWKNotebookSection>(Wanted));
        Page[TNWKPaperScreenPrivate::TabIndex(Tab)] = First - First % PagesShown();
        Refresh();
        return FReply::Handled();
    }
    if (Key == EKeys::Left || Key == EKeys::A || Key == EKeys::PageUp || Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_LeftStick_Left) { TurnPage(-1); }
    else if (Key == EKeys::Right || Key == EKeys::D || Key == EKeys::PageDown || Key == EKeys::SpaceBar || Key == EKeys::Gamepad_DPad_Right
        || Key == EKeys::Gamepad_LeftStick_Right || Key == EKeys::Gamepad_FaceButton_Bottom) { TurnPage(1); }
    return FReply::Handled();
}

FReply STNWKPaperScreen::OnKeyUp(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
    if (MapWidget.IsValid()) { MapWidget->KeyUp(InKeyEvent.GetKey()); }
    ScrollPush = 0.0f;
    return FReply::Handled();
}

FReply STNWKPaperScreen::OnAnalogValueChanged(const FGeometry& MyGeometry, const FAnalogInputEvent& InAnalogInputEvent)
{
    const FKey Key = InAnalogInputEvent.GetKey();
    const float Value = InAnalogInputEvent.GetAnalogValue();
    if (Tab == ETNWKPaperTab::Map && MapWidget.IsValid())
    {
        MapWidget->Stick(Key, Value);
    }
    else if (Tab == ETNWKPaperTab::Documents && (Key == EKeys::Gamepad_LeftY || Key == EKeys::Gamepad_RightY))
    {
        ScrollPush = FMath::Abs(Value) < 0.2f ? 0.0f : -Value;
    }
    return FReply::Handled();
}

FReply STNWKPaperScreen::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
    return FReply::Handled().SetUserFocus(SharedThis(this), EFocusCause::Mouse); // A click on the paper keeps the keys working.
}

FReply STNWKPaperScreen::OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
    if (Tab == ETNWKPaperTab::Notebook || Tab == ETNWKPaperTab::FundBook)
    {
        TurnPage(MouseEvent.GetWheelDelta() > 0.0f ? -1 : 1);
    }
    return FReply::Handled();
}

void STNWKPaperScreen::OnFocusLost(const FFocusEvent& InFocusEvent)
{
    SCompoundWidget::OnFocusLost(InFocusEvent);
    if (MapWidget.IsValid()) { MapWidget->ReleaseAll(); }
    ScrollPush = 0.0f;
}

void STNWKPaperScreen::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
    SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
    if (Scroll.IsValid() && ScrollPush != 0.0f)
    {
        const float To = Scroll->GetScrollOffset() + ScrollPush * TNWKPaperScreenPrivate::ScrollPixelsPerSecond * FMath::Min(InDeltaTime, 0.1f);
        Scroll->SetScrollOffset(FMath::Clamp(To, 0.0f, FMath::Max(0.0f, Scroll->GetScrollOffsetOfEnd())));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Slate

void STNWKSlateView::Construct(const FArguments& InArgs)
{
    const TSharedPtr<FTNWKCoverVisuals> Visuals = InArgs._Visuals;
    OnClose = InArgs._OnClose;
    TSharedRef<SVerticalBox> Lines = SNew(SVerticalBox);
    for (const FText& Each : TNWKSlate::Lines(InArgs._Counts))
    {
        Lines->AddSlot().AutoHeight().Padding(0.0f, 10.0f)
        [
            TNWKPaperUi::Text(Visuals, Each, ETNWKCoverFace::Text, 44.0f, ETNWKTextRole::DisplayLarge, TNWKPaperUi::Chalk())
        ];
    }
    FLinearColor Dim = Scrim();
    Dim.A = 0.45f;
    ChildSlot
    [
        SNew(SOverlay)
        + SOverlay::Slot()[ SNew(SImage).Image(TNWKCoverWidgets::WhiteBrush()).ColorAndOpacity(Dim) ]
        + SOverlay::Slot()
        [
            SNew(STNWKPlayScaler).Visuals(Visuals)
            [
                SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Center)
                [
                    SNew(SBorder).BorderImage(TNWKCoverWidgets::WhiteBrush()).BorderBackgroundColor(Hex(TEXT("5A4632"))).Padding(FMargin(18.0f))
                    [
                        SNew(SBorder).BorderImage(TNWKCoverWidgets::WhiteBrush()).BorderBackgroundColor(TNWKPaperUi::SlateGround()).Padding(FMargin(72.0f, 48.0f, 72.0f, 28.0f))
                        [
                            SNew(SVerticalBox)
                            + SVerticalBox::Slot().AutoHeight()[ Lines ]
                            + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 28.0f, 0.0f, 0.0f)
                            [
                                TNWKPaperUi::Hint(Visuals, InArgs._UsingController, EKeys::Gamepad_FaceButton_Right, EKeys::Escape, LOCTEXT("StepBack", "Step back"), TNWKPaperUi::Chalk())
                            ]
                        ]
                    ]
                ]
            ]
        ]
    ];
}

FReply STNWKSlateView::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
    if (!InKeyEvent.IsRepeat() && (TNWKPaperUi::IsBackKey(InKeyEvent.GetKey()) || TNWKPaperUi::IsAcceptKey(InKeyEvent.GetKey())))
    {
        const FSimpleDelegate Done = OnClose;
        Done.ExecuteIfBound();
    }
    return FReply::Handled();
}

FReply STNWKSlateView::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
    const FSimpleDelegate Done = OnClose;
    Done.ExecuteIfBound();
    return FReply::Handled();
}

#undef LOCTEXT_NAMESPACE
