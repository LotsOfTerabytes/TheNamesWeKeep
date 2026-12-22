#include "Paper/TNWKNotebook.h"
#include "Paper/TNWKSurveyMap.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

namespace TNWKPaperTests
{
    static constexpr EAutomationTestFlags Flags =
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

    static FName Id(const TCHAR* Name) { return FName(Name); }

    static FString AllText(const FTNWKNotebook& Book)
    {
        FString Out;
        for (const FTNWKNotebookPage& Page : Book.Pages)
        {
            Out += Page.Heading.ToString() + TEXT("\n");
            for (const FTNWKPageLine& Line : Page.Lines) { Out += Line.Text.ToString() + TEXT("\n"); }
        }
        return Out;
    }

    static FTNWKFundLine Money(const TCHAR* Kind, int32 Amount, const TCHAR* Source)
    {
        FTNWKFundLine Line;
        Line.Kind = FName(Kind);
        Line.Amount = Amount;
        Line.Source = FName(Source);
        return Line;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKPaperMapFrameTest, "TNWK.UI.Paper.MapFrames", TNWKPaperTests::Flags)

bool FTNWKPaperMapFrameTest::RunTest(const FString& Parameters)
{
    const FTNWKSurveySheet& Sheet = FTNWKSurveySheet::Get();
    const FTNWKMapPlace* Mercy = Sheet.FindPlace(TNWKPaperTests::Id(TEXT("mercy")));
    if (!TestNotNull(TEXT("Mercy is on the sheet"), Mercy)) { return false; }

    // World +Y is north here: walking north goes up the sheet, and east is the side the sheet has it on.
    const FBox2D Everywhere(FVector2D(-100000.0, -100000.0), FVector2D(100000.0, 100000.0));
    const FTNWKMapFrame Ground = FTNWKMapFrame::Ground(Everywhere, FVector2D::ZeroVector, Mercy->At, 90.0f);
    FVector2f At;
    float Heading = 0.0f;
    Ground.ToSheet(FVector2D(0.0, 52000.0), 90.0f, At, Heading);
    TestTrue(TEXT("520 m north is 100 units up"), At.Equals(Mercy->At + FVector2f(0.0f, -100.0f), 0.1f));
    TestTrue(TEXT("Facing north"), FMath::Abs(FRotator3f::NormalizeAxis(Heading)) < 0.1f);
    Ground.ToSheet(FVector2D(-52000.0, 0.0), 180.0f, At, Heading);
    TestTrue(TEXT("World -X is east when +Y is north"), At.Equals(Mercy->At + FVector2f(100.0f, 0.0f), 0.1f));
    TestTrue(TEXT("Facing east"), FMath::IsNearlyEqual(Heading, 90.0f, 0.1f));

    FVector2D Back;
    TestTrue(TEXT("Ground answers the other way"), Ground.ToWorld(At, Back));
    TestTrue(TEXT("Round trip"), Back.Equals(FVector2D(-52000.0, 0.0), 1.0));

    // A straight grey-box road laid along the drawn one.
    const FTNWKMapStroke* Road = Sheet.FindRoad(TNWKPaperTests::Id(TEXT("riggs_road")));
    if (TestNotNull(TEXT("The Riggs road is on the sheet"), Road))
    {
        const FTNWKMapFrame Along = FTNWKMapFrame::AlongRoad(Everywhere, FVector2D(60000.0, 0.0), FVector2D(60000.0, 31000.0), TNWKPaperTests::Id(TEXT("riggs_road")));
        Along.ToSheet(FVector2D(60000.0, 0.0), 90.0f, At, Heading);
        TestTrue(TEXT("Starts where the road starts"), At.Equals(Road->Points[0], 0.5f));
        Along.ToSheet(FVector2D(60200.0, 31000.0), 90.0f, At, Heading);
        TestTrue(TEXT("Ends where the road ends"), At.Equals(Road->Points.Last(), 0.5f));
        FVector2D Unused;
        TestFalse(TEXT("A road stretch has no single world position"), Along.ToWorld(At, Unused));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKPaperMapDiscoveryTest, "TNWK.UI.Paper.MapDiscovery", TNWKPaperTests::Flags)

bool FTNWKPaperMapDiscoveryTest::RunTest(const FString& Parameters)
{
    using TNWKPaperTests::Id;

    const FTNWKSurveySheet& Sheet = FTNWKSurveySheet::Get();
    FTNWKSurveyMapModel Map;
    const FTNWKMapPlace& Mercy = *Sheet.FindPlace(Id(TEXT("mercy")));
    const FTNWKMapPlace& Ruins = *Sheet.FindPlace(Id(TEXT("black_creek_ruins")));
    const FTNWKMapPlace& Lark = *Sheet.FindPlace(Id(TEXT("lark_siding")));
    TestTrue(TEXT("Home is known"), Map.GetMark(Mercy) == ETNWKPlaceMark::Visited);
    TestTrue(TEXT("The ruins are not, yet"), Map.GetMark(Ruins) == ETNWKPlaceMark::Unknown);

    TestTrue(TEXT("No frame, no marker"), Map.UpdatePlayer(FVector::ZeroVector, 0.0f).IsNone() && !Map.HasPlayer());

    const FBox2D Everywhere(FVector2D(-1000000.0, -1000000.0), FVector2D(1000000.0, 1000000.0));
    Map.Frames.Add(FTNWKMapFrame::Ground(Everywhere, FVector2D::ZeroVector, Mercy.At, 0.0f));
    FVector2D World;
    TestTrue(TEXT("Where the ruins are"), Map.Frames[0].ToWorld(Ruins.At, World));
    TestEqual(TEXT("Riding there marks them"), Map.UpdatePlayer(FVector(World, 0.0), 0.0f), Ruins.Id);
    TestTrue(TEXT("Only the first time"), Map.UpdatePlayer(FVector(World, 0.0), 0.0f).IsNone());
    TestTrue(TEXT("Inked in"), Map.GetMark(Ruins) == ETNWKPlaceMark::Visited);

    // Lark Siding stays off the sheet until C3_03 is over, even for a player who rides there.
    Map.Frames[0].ToWorld(Lark.At, World);
    TestTrue(TEXT("Riding there early says nothing"), Map.UpdatePlayer(FVector(World, 0.0), 0.0f).IsNone());
    TestTrue(TEXT("And draws nothing"), Map.GetMark(Lark) == ETNWKPlaceMark::Unknown);
    Map.SetStory({ Id(TEXT("C3_03")) }, { Id(TEXT("C3_03")) }, NAME_None);
    TestTrue(TEXT("After C3_03 it is there"), Map.GetMark(Lark) != ETNWKPlaceMark::Unknown);

    // The valley's own roads replace the drawn ones inside it, and the drawn ones carry on outside.
    FTNWKSurveyMapModel Valley;
    const FBox2D Ground(FVector2D(-80000.0, -57600.0), FVector2D(92800.0, 96000.0));
    Valley.Frames.Add(FTNWKMapFrame::Ground(Ground, FVector2D::ZeroVector, Mercy.At, 0.0f, 1.0f / 4.2f));
    Valley.SetSurvey(Valley.Frames[0], { { FVector2D(-2200.0, 4600.0), FVector2D(-20000.0, 70500.0), FVector2D(-17500.0, 94000.0) } }, {});
    TestTrue(TEXT("The road is laid, and goes on to Riggs"), Valley.GetSurvey().Num() > 1);
    TestFalse(TEXT("The drawn road makes way"), Valley.IsStrokeShown(*Sheet.FindRoad(Id(TEXT("riggs_road")))));
    TestTrue(TEXT("The laid one shows"), Valley.IsStrokeShown(Valley.GetSurvey()[0]));
    Valley.UpdatePlayer(FVector(-23100.0, 73500.0, 0.0), 0.0f);
    TestTrue(TEXT("The valley's archive is the sheet's"), Valley.GetMark(*Sheet.FindPlace(Id(TEXT("black_creek_archive")))) == ETNWKPlaceMark::Visited);

    Map.SetPin(FVector2f(300.0f, 300.0f));
    const FTNWKMapMarks Kept = FTNWKMapMarks::FromString(Map.GetMarks().ToString());
    TestTrue(TEXT("Marks survive the save"), Kept.Visited == Map.GetMarks().Visited);
    TestTrue(TEXT("So does the pin"), Kept.Pin.IsSet() && Kept.Pin->Equals(FVector2f(300.0f, 300.0f), 0.1f));
    TestEqual(TEXT("Unknown places are dropped"), FTNWKMapMarks::FromString(TEXT("nowhere,mercy")).Visited.Num(), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKPaperMapViewTest, "TNWK.UI.Paper.MapView", TNWKPaperTests::Flags)

bool FTNWKPaperMapViewTest::RunTest(const FString& Parameters)
{
    FTNWKMapView View;
    View.Zoom = 4.0f;
    View.Centre = FVector2f(500.0f, 400.0f);
    const FVector2f Pointer(700.0f, 300.0f);
    const FVector2f Under = View.ToSheet(Pointer);
    View.ZoomAt(Pointer, 1.5f);
    TestTrue(TEXT("The point under the pointer stays under it"), View.ToSheet(Pointer).Equals(Under, 0.05f));
    View.Pan(FVector2f(100000.0f, 100000.0f));
    const FVector2f Corner = View.ToSheet(FVector2f::ZeroVector);
    TestTrue(TEXT("The sheet can't be dragged off the table"), Corner.X >= -0.1f && Corner.Y >= -0.1f);
    View.ZoomAt(Pointer, 0.0001f);
    TestEqual(TEXT("Never smaller than the whole sheet"), View.Zoom, FTNWKMapView::MinZoom);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKPaperNotebookTest, "TNWK.UI.Paper.Notebook", TNWKPaperTests::Flags)

bool FTNWKPaperNotebookTest::RunTest(const FString& Parameters)
{
    using namespace TNWKPaperTests;

    TestTrue(TEXT("All 36 required missions and more have notes"), FTNWKNotebook::AllMissions().Num() >= 36);
    for (const FTNWKMissionNote& Note : FTNWKNotebook::AllMissions())
    {
        TestTrue(Note.Id.ToString() + TEXT(" is worded"), !Note.Title.IsEmpty() && !Note.Errand.IsEmpty() && !Note.Log.IsEmpty());
        TestTrue(Note.Id.ToString() + TEXT(" is on the sheet or nowhere"), Note.Place.IsNone() || FTNWKSurveySheet::Get().FindPlace(Note.Place) != nullptr);
    }

    FTNWKSurveyMapModel Map;
    FTNWKPaperStory Story;
    Story.Mission = Id(TEXT("P01"));
    Story.Objective = FText::FromString(TEXT("Get the table inside"));
    const FTNWKPageFit Fit;
    FTNWKNotebook Book = FTNWKNotebook::Build(Story, Map, Fit);
    TestTrue(TEXT("Amos's hand"), Book.Hand == ETNWKHand::Amos);
    TestTrue(TEXT("What he is doing comes first"), Book.Pages[0].Lines[0].Text.EqualTo(Story.Objective));
    TestTrue(TEXT("With the sketch"), Book.Pages[0].bDoorSketch);
    TestFalse(TEXT("Nobody he hasn't met"), AllText(Book).Contains(TEXT("Harriet Pike")));

    // Near the end, on a small page: every page holds what it can and no more.
    Story.Mission = NAME_None;
    Story.Objective = FText();
    for (const FTNWKMissionNote& Note : FTNWKNotebook::AllMissions())
    {
        if (Note.Id == Id(TEXT("C5_04"))) { break; }
        Story.Completed.Add(Note.Id);
    }
    FTNWKPageFit Small;
    Small.CharactersPerLine = 30;
    Small.LinesPerPage = 10;
    Book = FTNWKNotebook::Build(Story, Map, Small);
    for (const FTNWKNotebookPage& Page : Book.Pages)
    {
        int32 Used = 0;
        for (const FTNWKPageLine& Line : Page.Lines) { Used += Small.LinesFor(Line.Text); }
        TestTrue(TEXT("The page holds its lines"), Used <= Small.LinesPerPage);
    }
    TestTrue(TEXT("Bea is written of in the past after C4_03"), AllText(Book).Contains(TEXT("Ran the meetings")));
    TestTrue(TEXT("Every section can be found"), Book.Pages[Book.FindSection(ETNWKNotebookSection::Places)].Section == ETNWKNotebookSection::Places);

    Story.Protagonist = Id(TEXT("nell"));
    Book = FTNWKNotebook::Build(Story, Map, Fit);
    TestTrue(TEXT("Nell's hand"), Book.Hand == ETNWKHand::Nell);
    bool bStruck = false;
    for (const FTNWKNotebookPage& Page : Book.Pages)
    {
        bStruck |= Page.Lines.ContainsByPredicate([](const FTNWKPageLine& Line) { return Line.Style == ETNWKLineStyle::Struck; });
    }
    TestTrue(TEXT("Her corrections stay on the page"), bStruck);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKPaperFundTest, "TNWK.UI.Paper.FundBookAndSlate", TNWKPaperTests::Flags)

bool FTNWKPaperFundTest::RunTest(const FString& Parameters)
{
    using TNWKPaperTests::Money;

    TArray<FTNWKFundLine> Lines;
    for (int32 Index = 0; Index < 13; ++Index) { Lines.Add(Money(TEXT("supplies"), -3, TEXT("P02"))); }
    Lines.Add(Money(TEXT("subscriptions"), 20, TEXT("C4_04")));
    Lines.Add(Money(TEXT("subscriptions"), 5, TEXT("E01")));
    const TArray<FTNWKFundPage> Pages = FTNWKFundBook::Build(80, Lines);
    if (!TestEqual(TEXT("Full page, rest of Bea's, Tom's, Nell's"), Pages.Num(), 4)) { return false; }
    TestEqual(TEXT("Twelve rows to a page"), Pages[0].Rows.Num(), FTNWKFundBook::RowsPerPage);
    TestTrue(TEXT("Bea, Bea, Tom, Nell"), Pages[0].Keeper == ETNWKHand::Bea && Pages[1].Keeper == ETNWKHand::Bea
        && Pages[2].Keeper == ETNWKHand::Tom && Pages[3].Keeper == ETNWKHand::Nell);
    for (int32 Index = 1; Index < Pages.Num(); ++Index)
    {
        TestEqual(TEXT("Carried forward is brought forward"), Pages[Index].BroughtForward, Pages[Index - 1].CarriedForward);
    }
    TestEqual(TEXT("The sum"), Pages.Last().CarriedForward, 80 - 39 + 25);
    TestTrue(TEXT("Money out is in the out column"), Pages[0].Rows[0].In.IsEmpty() && !Pages[0].Rows[0].Out.IsEmpty());

    FTNWKSlateCounts Counts;
    TestEqual(TEXT("A clean slate"), TNWKSlate::Lines(Counts).Num(), 0);
    Counts.Seats = 7;
    Counts.bRationing = true;
    TestEqual(TEXT("Only what was counted"), TNWKSlate::Lines(Counts).Num(), 2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKPaperDocumentTest, "TNWK.UI.Paper.Documents", TNWKPaperTests::Flags)

bool FTNWKPaperDocumentTest::RunTest(const FString& Parameters)
{
    FTNWKPaperStory Story;
    TestEqual(TEXT("Nothing in hand at the start"), FTNWKPaperDocument::InHand(Story).Num(), 0);
    Story.Completed.Add(FName(TEXT("P02")));
    TestEqual(TEXT("The notice after P02"), FTNWKPaperDocument::InHand(Story).Num(), 1);
    for (const FTNWKPaperDocument& Each : FTNWKPaperDocument::All())
    {
        const FString Words = Each.Transcript().ToString();
        for (const FText& Paragraph : Each.Body) { TestTrue(TEXT("The transcript has every paragraph"), Words.Contains(Paragraph.ToString())); }
    }
    return true;
}

#endif
