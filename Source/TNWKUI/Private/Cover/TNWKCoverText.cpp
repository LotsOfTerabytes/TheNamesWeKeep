#include "Cover/TNWKCoverText.h"

#include "Cover/TNWKCoverStyle.h"

#define LOCTEXT_NAMESPACE "TNWKCover"

namespace TNWKCoverTextPrivate
{
    static FText MonthName(int32 Month)
    {
        switch (Month)
        {
        case 1:  return LOCTEXT("MonthJanuary", "January");
        case 2:  return LOCTEXT("MonthFebruary", "February");
        case 3:  return LOCTEXT("MonthMarch", "March");
        case 4:  return LOCTEXT("MonthApril", "April");
        case 5:  return LOCTEXT("MonthMay", "May");
        case 6:  return LOCTEXT("MonthJune", "June");
        case 7:  return LOCTEXT("MonthJuly", "July");
        case 8:  return LOCTEXT("MonthAugust", "August");
        case 9:  return LOCTEXT("MonthSeptember", "September");
        case 10: return LOCTEXT("MonthOctober", "October");
        case 11: return LOCTEXT("MonthNovember", "November");
        case 12: return LOCTEXT("MonthDecember", "December");
        default: return FText::GetEmpty();
        }
    }
}

namespace TNWKCoverText
{
    FText FormatDateline(const FTNWKCoverStoryDate& Date, const FText& Place)
    {
        if (!Date.IsValid())
        {
            return Place;
        }

        // Day and year as plain digits: period print sets "1903", never "1,903".
        const FText Day = FText::AsCultureInvariant(FString::FromInt(Date.Day));
        const FText Year = FText::AsCultureInvariant(FString::FromInt(Date.Year));
        const FText DateText = FText::Format(LOCTEXT("DatelineDate", "{0} {1} {2}"),
            Day, TNWKCoverTextPrivate::MonthName(Date.Month), Year);

        if (Place.IsEmpty())
        {
            return DateText;
        }
        return FText::Format(LOCTEXT("DatelineWithPlace", "{0}, {1}"), Place, DateText);
    }

    FTNWKCoverCard MakeChapterCard(const UTNWKChapterTitles* Titles, FName ChapterId, const FTNWKCoverStoryDate& Date,
        const FText& Place)
    {
        const UTNWKChapterTitles* Source = Titles != nullptr ? Titles : GetDefault<UTNWKChapterTitles>();

        FTNWKCoverCard Card;
        Card.Kind = ETNWKCoverCardKind::Chapter;
        if (const FTNWKChapterTitle* Row = Source->FindChapter(ChapterId))
        {
            Card.NumberLine = Row->NumberLine;
            Card.Title = Row->Title;
        }
        Card.Line = FormatDateline(Date, Place);
        return Card;
    }

    FTNWKCoverCard MakeDatedCard(const FTNWKCoverStoryDate& Date, const FText& Place)
    {
        FTNWKCoverCard Card;
        Card.Kind = ETNWKCoverCardKind::Dated;
        Card.Line = FormatDateline(Date, Place);
        return Card;
    }

    FTNWKCoverCard MakeTimePassesCard(const FTNWKCoverStoryDate& Date, const FText& Title, const FText& Place)
    {
        FTNWKCoverCard Card;
        Card.Kind = ETNWKCoverCardKind::TimePasses;
        // New detail: card wording for the writers to approve.
        Card.Title = Title.IsEmpty() ? LOCTEXT("MonthsPass", "Months pass") : Title;
        Card.Line = FormatDateline(Date, Place);
        return Card;
    }

    FTNWKCoverCard MakeSleepCard(const FTNWKCoverStoryDate& Date, const FText& Title)
    {
        FTNWKCoverCard Card;
        Card.Kind = ETNWKCoverCardKind::Sleep;
        Card.Title = Title;
        Card.Line = FormatDateline(Date);
        return Card;
    }

    FTNWKCoverCard MakeRestartCard(const FText& RestartLine)
    {
        FTNWKCoverCard Card;
        Card.Kind = ETNWKCoverCardKind::Restart;
        Card.Line = RestartLine;
        return Card;
    }

    bool IsRestartLineAllowed(const FString& Line)
    {
        static const TCHAR* const Forbidden[] = { TEXT("failed"), TEXT("game over"), TEXT("you died"), TEXT("wasted") };
        for (const TCHAR* Word : Forbidden)
        {
            if (Line.Contains(Word, ESearchCase::IgnoreCase))
            {
                return false;
            }
        }
        return true;
    }

    FTNWKNoticeRequest MakeContinuousSequenceNotice(FName MissionId, const TArray<FText>& ExpiringArcTitles)
    {
        // New detail: draft wording for the writers (US-UI-04 open question).
        FTNWKNoticeRequest Request;
        Request.Kind = ETNWKNoticeKind::ContinuousSequence;
        Request.MissionId = MissionId;
        Request.Title = LOCTEXT("SequenceTitle", "Before you go on");
        Request.Body = LOCTEXT("SequenceBody",
            "The next two missions run straight through, from the archive at Black Creek to the end of the chapter. "
            "There is no riding out between them.");
        Request.ExpiringArcTitles = ExpiringArcTitles;
        Request.ClosingLine = LOCTEXT("SequenceClosing", "Free roaming as Amos ends here.");
        return Request;
    }

    FTNWKNoticeRequest MakeContentNotice(FName MissionId)
    {
        // New detail: draft wording for the writers. Content follows the bible's P02 and C5_04 summaries.
        FTNWKNoticeRequest Request;
        Request.Kind = ETNWKNoticeKind::ContentAndPhotosensitivity;
        Request.MissionId = MissionId;
        Request.Title = LOCTEXT("ContentTitle", "Content notice");
        if (MissionId == FName(TEXT("P02")))
        {
            Request.Body = LOCTEXT("ContentP02",
                "This mission shows a memory of people trapped behind a barred door in a burning building. "
                "It has flickering firelight.");
        }
        else if (MissionId == FName(TEXT("C5_04")))
        {
            Request.Body = LOCTEXT("ContentC5_04",
                "This mission takes place in a burning building with people trapped inside, and includes gunfire. "
                "It has flickering firelight.");
        }
        else
        {
            Request.Body = LOCTEXT("ContentGeneric", "This mission has scenes some players may want to prepare for.");
        }
        Request.ClosingLine = LOCTEXT("ContentClosing", "You can turn these notices off in Settings.");
        return Request;
    }
}

FTNWKCoverArcStub::FTNWKCoverArcStub()
{
    // Mirrors world-state/data/arcs.json. TEMP until US-NAR-04 provides ITNWKExpiringArcs.
    auto Add = [this](const TCHAR* Id, const FText& Title, const TCHAR* ExpiresBefore)
    {
        Arcs.Add(FArc{ FName(Id), Title, FName(ExpiresBefore) });
    };
    Add(TEXT("arc.rosa_tariff"), LOCTEXT("ArcRosaTariff", "Rosa's tariff book"), TEXT("C5_04"));
    Add(TEXT("arc.price_house"), LOCTEXT("ArcPriceHouse", "The Price house"), TEXT("C5_04"));
    Add(TEXT("arc.tom_recipe"), LOCTEXT("ArcTomRecipe", "Tom's bad recipe"), TEXT("C5_04"));
    Add(TEXT("arc.silas_letters"), LOCTEXT("ArcSilasLetters", "Silas's letters"), TEXT("C5_04"));
    Add(TEXT("arc.bertha_laundry"), LOCTEXT("ArcBerthaLaundry", "Bertha's laundry"), TEXT("C5_04"));
    Add(TEXT("arc.subscriptions"), LOCTEXT("ArcSubscriptions", "Nell's subscriptions"), TEXT("C5_04"));
    Add(TEXT("arc.robbery_other_side"), LOCTEXT("ArcRobberyOtherSide", "The other side of the robbery"), TEXT("C5_04"));
    Add(TEXT("arc.headstones"), LOCTEXT("ArcHeadstones", "The missing headstones"), TEXT("E02"));
}

TArray<FText> FTNWKCoverArcStub::GetOpenArcTitlesBefore(FName MissionId) const
{
    TArray<FText> Titles;
    for (const FArc& Arc : Arcs)
    {
        if (Arc.ExpiresBefore == MissionId && !ResolvedArcIds.Contains(Arc.Id))
        {
            Titles.Add(Arc.Title);
        }
    }
    return Titles;
}

#undef LOCTEXT_NAMESPACE
