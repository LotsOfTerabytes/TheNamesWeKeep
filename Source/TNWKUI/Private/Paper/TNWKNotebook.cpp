#include "Paper/TNWKNotebook.h"

#include "Paper/TNWKSurveyMap.h"

#define LOCTEXT_NAMESPACE "TNWKNotebookPages"

namespace TNWKNotebookPrivate
{
    static const FName NellId(TEXT("nell"));

    /** Nell keeps the ledger in C3_01, C6_02 and the epilogue (world-state's playable field). */
    static bool IsNells(FName Mission)
    {
        return Mission == FName(TEXT("C3_01")) || Mission == FName(TEXT("C6_02")) || Mission == FName(TEXT("E01")) || Mission == FName(TEXT("E02"))
            || Mission == FName(TEXT("E03")) || Mission == FName(TEXT("E04"));
    }

    struct FPerson
    {
        FText Name;
        FText Line;
        /** Met once this mission has started. */
        FName Met;
        /** From this mission's end the entry reads differently. */
        FName Until;
        FText Later;
        FText LaterName;
    };

    /** WRITERS: NEW LINES, cut from the bible's Main characters section. Amos's words, and only what he would write down. */
    static const TArray<FPerson>& People()
    {
        static const TArray<FPerson> All = {
            { LOCTEXT("Nell", "Nell"), LOCTEXT("PersonNell", "Printer. Keeps the accounts. Wants a newspaper and a reading room. Can't cook."), FName(TEXT("P01")),
                FName(TEXT("C2_05")), LOCTEXT("PersonNellLater", "Printer. Wants a newspaper and a reading room. Has her own room now."), LOCTEXT("NellDuarte", "Nell Duarte") },
            { LOCTEXT("Rosa", "Rosa"), LOCTEXT("PersonRosa", "Drives freight. Mends what I break. Wants a proper business."), FName(TEXT("P01")), NAME_None, FText(), FText() },
            { LOCTEXT("Bea", "Bea"), LOCTEXT("PersonBea", "Runs the meetings. Counts the supplies. Knows who did the work."), FName(TEXT("P01")),
                FName(TEXT("C4_03")), LOCTEXT("PersonBeaLater", "Ran the meetings. Counted the supplies. Knew who did the work."), LOCTEXT("BeaLater", "Bea") },
            { LOCTEXT("Tom", "Tom"), LOCTEXT("PersonTom", "Cooks. Won't say who taught him."), FName(TEXT("P01")), NAME_None, FText(), FText() },
            { LOCTEXT("Silas", "Silas"), LOCTEXT("PersonSilas", "Rides. Opens safes. Copies me. I should stop liking it."), FName(TEXT("P01")), NAME_None, FText(), FText() },
            { LOCTEXT("Prices", "Nathan and June"), LOCTEXT("PersonPrices", "Brakeman. Laundress. He draws the house, she counts the money. Archie is six."), FName(TEXT("C1_02")), NAME_None, FText(), FText() },
            { LOCTEXT("Pike", "Harriet Pike"), LOCTEXT("PersonPike", "Lawyer, at Blackwater. Speaks for Mercy, not for me."), FName(TEXT("C1_03")), NAME_None, FText(), FText() },
            { LOCTEXT("Dane", "Sheriff Dane"), LOCTEXT("PersonDane", "Goes by the warrant. Not Meridian's man."), FName(TEXT("C1_03")), NAME_None, FText(), FText() },
            { LOCTEXT("Harker", "Harker"), LOCTEXT("PersonHarker", "Meridian. Signs the notices."), FName(TEXT("C1_05")), NAME_None, FText(), FText() },
            { LOCTEXT("Bertha", "Bertha Kells"), LOCTEXT("PersonBertha", "Has the laundry at Cinder Row."), FName(TEXT("C2_01")),
                FName(TEXT("C2_05")), LOCTEXT("PersonBerthaLater", "Has the laundry at Cinder Row. Lost her husband at Black Creek."), LOCTEXT("BerthaLater", "Bertha Kells") },
            { LOCTEXT("Lindqvists", "The Lindqvists"), LOCTEXT("PersonLindqvists", "Greta and Anders. Asked me to stay away."), FName(TEXT("C2_02")), NAME_None, FText(), FText() },
            { LOCTEXT("Haddons", "The Haddons"), LOCTEXT("PersonHaddons", "Walt, Ida, Lucy. Gone west to Lark Siding."), FName(TEXT("C3_03")), NAME_None, FText(), FText() },
        };
        return All;
    }

    /** Puts entries on pages. An entry is never split across two. */
    struct FPager
    {
        TArray<FTNWKNotebookPage>& Pages;
        const FTNWKPageFit& Fit;
        int32 Used = 0;

        void Open(ETNWKNotebookSection Section, const FText& Heading)
        {
            FTNWKNotebookPage& Page = Pages.AddDefaulted_GetRef();
            Page.Section = Section;
            Page.Heading = Heading;
            Used = 0;
        }

        void Add(TArray<FTNWKPageLine>&& Entry, int32 ExtraLines = 1)
        {
            int32 Needs = ExtraLines; // The space after an entry.
            for (const FTNWKPageLine& Line : Entry) { Needs += Fit.LinesFor(Line.Text); }
            if (Used > 0 && Used + Needs > Fit.LinesPerPage)
            {
                const ETNWKNotebookSection Section = Pages.Last().Section;
                const FText Heading = Pages.Last().Heading;
                Open(Section, Heading);
            }
            Used += Needs;
            Pages.Last().Lines.Append(MoveTemp(Entry));
        }
    };

    static FTNWKPageLine Line(const FText& Text, ETNWKLineStyle Style = ETNWKLineStyle::Entry)
    {
        FTNWKPageLine Out;
        Out.Text = Text;
        Out.Style = Style;
        return Out;
    }

    static void AddNow(FPager& Pager, const FTNWKPaperStory& Story, const FTNWKSurveyMapModel& Map, bool bNell)
    {
        Pager.Open(ETNWKNotebookSection::Now, Story.Date.IsEmpty() ? LOCTEXT("Today", "Today") : Story.Date);
        if (Story.Mission == FName(TEXT("P01")))
        {
            Pager.Pages.Last().bDoorSketch = true;
            Pager.Used = Pager.Fit.LinesPerPage / 2; // The sketch takes the top half.
        }

        const FTNWKMissionNote* Running = FTNWKNotebook::FindMission(Story.Mission);
        if (Running || !Story.Objective.IsEmpty())
        {
            TArray<FTNWKPageLine> Entry;
            Entry.Add(Line(!Story.Objective.IsEmpty() ? Story.Objective : Running->Errand));
            const FTNWKMapPlace* Place = Running ? FTNWKSurveySheet::Get().FindPlace(Running->Place) : nullptr;
            if (Place && Map.GetMark(*Place) != ETNWKPlaceMark::Unknown)
            {
                const FText Way = Map.DescribeWay(*Place);
                Entry.Add(Line(Way.IsEmpty() ? Place->Name : FText::Format(LOCTEXT("PlaceAndWay", "{0}. {1}"), Place->Name, Way), ETNWKLineStyle::Small));
            }
            Pager.Add(MoveTemp(Entry));
        }
        else
        {
            Pager.Add({ Line(bNell ? LOCTEXT("NothingNell", "No appointments. The day is mine.") : LOCTEXT("NothingAmos", "Nothing promised today.")) });
        }

        // What else could be done: missions that would start, then places heard of and never seen.
        bool bHeaded = false;
        const auto Head = [&Pager, &bHeaded](const FText& Text)
        {
            if (!bHeaded) { Pager.Add({ Line(Text, ETNWKLineStyle::Name) }, 0); }
            bHeaded = true;
        };
        for (const FName Mission : Story.Available)
        {
            const FTNWKMissionNote* Note = FTNWKNotebook::FindMission(Mission);
            if (Note && Mission != Story.Mission)
            {
                Head(LOCTEXT("Waiting", "Waiting on me"));
                Pager.Add({ Line(Note->Errand) }, 0);
            }
        }
        bHeaded = false;
        int32 Listed = 0;
        for (const FTNWKMapPlace& Place : FTNWKSurveySheet::Get().Places)
        {
            if (Map.GetMark(Place) == ETNWKPlaceMark::HeardOf && Listed < 4)
            {
                Head(LOCTEXT("NotSeen", "Not seen yet"));
                const FText Way = Map.DescribeWay(Place);
                Pager.Add({ Line(Way.IsEmpty() ? Place.Name : FText::Format(LOCTEXT("PlaceAndWay", "{0}. {1}"), Place.Name, Way), ETNWKLineStyle::Small) }, 0);
                ++Listed;
            }
        }
    }

    static void AddPeople(FPager& Pager, const TSet<FName>& Started, const TSet<FName>& Completed)
    {
        Pager.Open(ETNWKNotebookSection::People, LOCTEXT("People", "People"));
        for (const FPerson& Person : People())
        {
            if (!Started.Contains(Person.Met)) { continue; }
            const bool bLater = !Person.Until.IsNone() && Completed.Contains(Person.Until);
            Pager.Add({ Line(bLater ? Person.LaterName : Person.Name, ETNWKLineStyle::Name), Line(bLater ? Person.Later : Person.Line) }, 0);
        }
    }

    /** Nell's names page, word for word from docs/VISUAL_REQUIREMENTS.html's sample entry for C3_01. */
    static void AddNames(FPager& Pager)
    {
        Pager.Open(ETNWKNotebookSection::People, LOCTEXT("Names", "Black Creek, 1891. Names."));
        Pager.Add({ Line(LOCTEXT("Ada", "Ada Duarte, my mother.")), Line(LOCTEXT("AdaMark", "Two sources."), ETNWKLineStyle::Mark) });
        Pager.Add({ Line(LOCTEXT("Kells", "Mr. Kells, Bertha's husband.")), Line(LOCTEXT("KellsMark", "First name to confirm."), ETNWKLineStyle::Mark) });
        Pager.Add({ Line(LOCTEXT("Roster", "Duty roster, sheet 3.")), Line(LOCTEXT("RosterMark", "Clerk's copy, witnessed."), ETNWKLineStyle::Mark) });
        Pager.Add({ Line(LOCTEXT("Rescued", "Rescued by A. Rook."), ETNWKLineStyle::Struck), Line(LOCTEXT("Barred", "Barred by A. Rook; then opened.")) });
        Pager.Add({ Line(LOCTEXT("AskTom", "Ask Tom who drove the supply wagons.")) });
    }

    static void AddPlaces(FPager& Pager, const FTNWKSurveyMapModel& Map)
    {
        Pager.Open(ETNWKNotebookSection::Places, LOCTEXT("Places", "Places"));
        for (const FTNWKMapPlace& Place : FTNWKSurveySheet::Get().Places)
        {
            const ETNWKPlaceMark Mark = Map.GetMark(Place);
            if (Mark == ETNWKPlaceMark::Visited)
            {
                Pager.Add({ Line(Place.Name, ETNWKLineStyle::Name), Line(Place.Note) }, 0);
            }
            else if (Mark == ETNWKPlaceMark::HeardOf)
            {
                Pager.Add({ Line(FText::Format(LOCTEXT("HeardOf", "{0}. Not been there."), Place.Name), ETNWKLineStyle::Small) }, 0);
            }
        }
    }

    static void AddDays(FPager& Pager, const FTNWKPaperStory& Story, bool bNell)
    {
        Pager.Open(ETNWKNotebookSection::Days, LOCTEXT("Days", "Days gone"));
        // The last thing that happened comes first: a notebook opened to look something up is opened at the end.
        for (int32 Index = Story.Completed.Num() - 1; Index >= 0; --Index)
        {
            const FTNWKMissionNote* Note = FTNWKNotebook::FindMission(Story.Completed[Index]);
            if (Note && IsNells(Note->Id) == bNell)
            {
                Pager.Add({ Line(Note->Title, ETNWKLineStyle::Name), Line(Note->Log) }, 0);
            }
        }
        if (Pager.Pages.Last().Lines.Num() == 0)
        {
            Pager.Add({ Line(LOCTEXT("NoDays", "Nothing written yet."), ETNWKLineStyle::Small) });
        }
    }
}

int32 FTNWKPageFit::LinesFor(const FText& Text) const
{
    return FMath::Max(1, FMath::DivideAndRoundUp(Text.ToString().Len(), FMath::Max(1, CharactersPerLine)));
}

FTNWKNotebook FTNWKNotebook::Build(const FTNWKPaperStory& Story, const FTNWKSurveyMapModel& Map, const FTNWKPageFit& Fit)
{
    using namespace TNWKNotebookPrivate;

    const bool bNell = Story.Protagonist == NellId;
    TSet<FName> Completed;
    Completed.Append(Story.Completed);
    TSet<FName> Started = Completed;
    if (!Story.Mission.IsNone()) { Started.Add(Story.Mission); }

    FTNWKNotebook Book;
    Book.Hand = bNell ? ETNWKHand::Nell : ETNWKHand::Amos;
    FPager Pager{ Book.Pages, Fit };
    AddNow(Pager, Story, Map, bNell);
    if (bNell)
    {
        AddNames(Pager);
    }
    else
    {
        AddPeople(Pager, Started, Completed);
    }
    AddPlaces(Pager, Map);
    AddDays(Pager, Story, bNell);
    return Book;
}

int32 FTNWKNotebook::FindSection(ETNWKNotebookSection Section) const
{
    const int32 Found = Pages.IndexOfByPredicate([Section](const FTNWKNotebookPage& Page) { return Page.Section == Section; });
    return FMath::Max(0, Found);
}

// ---------------------------------------------------------------------------------------------------------------
// Fund book

ETNWKHand FTNWKFundBook::KeeperFor(FName SourceMission)
{
    const TArray<FTNWKMissionNote>& Missions = FTNWKNotebook::AllMissions();
    const auto At = [&Missions](FName Id) { return Missions.IndexOfByPredicate([Id](const FTNWKMissionNote& Each) { return Each.Id == Id; }); };
    const int32 Source = At(SourceMission);
    const int32 Nells = At(FName(TEXT("E01")));
    const int32 LastRequired = At(FName(TEXT("E04")));
    if (Source == INDEX_NONE || Source > LastRequired)
    {
        return ETNWKHand::Bea; // A companion story: Build carries the current keeper on.
    }
    return Source >= Nells ? ETNWKHand::Nell : Source >= At(FName(TEXT("C4_04"))) ? ETNWKHand::Tom : ETNWKHand::Bea;
}

TArray<FTNWKFundPage> FTNWKFundBook::Build(int32 Opening, const TArray<FTNWKFundLine>& Lines)
{
    const auto Dollars = [](int32 Amount) { return FText::Format(LOCTEXT("Dollars", "${0}"), FMath::Abs(Amount)); };

    TArray<FTNWKFundPage> Pages;
    FTNWKFundPage& First = Pages.AddDefaulted_GetRef();
    First.BroughtForward = Opening;
    First.CarriedForward = Opening;
    ETNWKHand Keeper = ETNWKHand::Bea;
    for (const FTNWKFundLine& Entry : Lines)
    {
        // Keepers only hand the book on; it never goes back.
        const ETNWKHand Writer = KeeperFor(Entry.Source);
        if (Writer == ETNWKHand::Nell || (Writer == ETNWKHand::Tom && Keeper == ETNWKHand::Bea)) { Keeper = Writer; }

        if (Pages.Last().Rows.Num() >= RowsPerPage || (Pages.Last().Keeper != Keeper && Pages.Last().Rows.Num() > 0))
        {
            const int32 Carried = Pages.Last().CarriedForward;
            FTNWKFundPage& Next = Pages.AddDefaulted_GetRef();
            Next.BroughtForward = Carried;
            Next.CarriedForward = Carried;
        }
        FTNWKFundPage& Page = Pages.Last();
        Page.Keeper = Keeper;
        FTNWKFundRow& Row = Page.Rows.AddDefaulted_GetRef();
        Row.Date = Entry.Date;
        Row.What = Describe(Entry.Kind);
        (Entry.Amount >= 0 ? Row.In : Row.Out) = Dollars(Entry.Amount);
        Page.CarriedForward += Entry.Amount;
    }
    return Pages;
}

// ---------------------------------------------------------------------------------------------------------------
// Slate and documents

namespace TNWKSlate
{
    TArray<FText> Lines(const FTNWKSlateCounts& Counts)
    {
        TArray<FText> Out;
        if (Counts.Seats.IsSet()) { Out.Add(FText::Format(LOCTEXT("Seats", "Seats: {0}"), Counts.Seats.GetValue())); }
        if (Counts.FoodDays.IsSet()) { Out.Add(FText::Format(LOCTEXT("Food", "Days of food: {0}"), Counts.FoodDays.GetValue())); }
        if (Counts.Routes.IsSet()) { Out.Add(FText::Format(LOCTEXT("Routes", "Routes surveyed: {0}"), Counts.Routes.GetValue())); }
        if (Counts.bRationing) { Out.Add(LOCTEXT("Rationing", "Rationing")); }
        return Out;
    }
}

FText FTNWKPaperDocument::Transcript() const
{
    TArray<FText> Parts;
    for (const FText* Each : { &Masthead, &Headline })
    {
        if (!Each->IsEmpty()) { Parts.Add(*Each); }
    }
    Parts.Append(Body);
    if (!Signature.IsEmpty()) { Parts.Add(Signature); }
    return FText::Join(FText::FromString(TEXT("\n\n")), Parts);
}

const FTNWKPaperDocument* FTNWKPaperDocument::Find(FName Id)
{
    return All().FindByPredicate([Id](const FTNWKPaperDocument& Each) { return Each.Id == Id; });
}

TArray<const FTNWKPaperDocument*> FTNWKPaperDocument::InHand(const FTNWKPaperStory& Story)
{
    TArray<const FTNWKPaperDocument*> Out;
    for (const FTNWKPaperDocument& Each : All())
    {
        if (Story.Completed.Contains(Each.FromMission) || Story.Documents.Contains(Each.Id)) { Out.Add(&Each); }
    }
    return Out;
}

#undef LOCTEXT_NAMESPACE
