#include "Cover/TNWKCoverStyle.h"

#include "Engine/Font.h"

#define LOCTEXT_NAMESPACE "TNWKCover"

FTNWKCoverTiming UTNWKCoverStyle::ResolveTiming(ETNWKCoverReason Reason, const FTNWKCoverCard& Card,
    const FTNWKCoverOptions& Options, bool bReducedMotion) const
{
    FTNWKCoverTiming Timing;
    Timing.FadeInSeconds = Card.IsPaper() ? CardFadeInSeconds : FadeSeconds;
    Timing.RevealSeconds = RevealSeconds;
    Timing.StaleSeconds = StaleWarningSeconds;

    if (bReducedMotion)
    {
        Timing.FadeInSeconds = FMath::Min(Timing.FadeInSeconds, ReducedMotionFadeSeconds);
        Timing.RevealSeconds = FMath::Min(Timing.RevealSeconds, ReducedMotionFadeSeconds);
    }

    switch (Card.Kind)
    {
    case ETNWKCoverCardKind::Chapter:    Timing.MinHoldSeconds = ChapterCardMinHoldSeconds; break;
    case ETNWKCoverCardKind::Dated:      Timing.MinHoldSeconds = DatedCardMinHoldSeconds; break;
    case ETNWKCoverCardKind::TimePasses: Timing.MinHoldSeconds = TimePassesMinHoldSeconds; break;
    case ETNWKCoverCardKind::Sleep:      Timing.MinHoldSeconds = SleepMinHoldSeconds; break;
    case ETNWKCoverCardKind::Restart:    Timing.MinHoldSeconds = RestartMinHoldSeconds; break;
    default:                             Timing.MinHoldSeconds = 0.0f; break;
    }

    Timing.HoldLimitSeconds = SwapHoldLimitSeconds;
    if (Options.bSeasonChange || Reason == ETNWKCoverReason::DatedCard)
    {
        Timing.HoldLimitSeconds = SeasonChangeHoldLimitSeconds;
    }
    if (Reason == ETNWKCoverReason::Load)
    {
        Timing.HoldLimitSeconds = FMath::Max(Timing.HoldLimitSeconds, LoadHoldLimitSeconds);
    }
    if (Reason == ETNWKCoverReason::Notice)
    {
        // A notice waits for the player; any work behind it is still held to the swap limit.
        Timing.MinHoldSeconds = 0.0f;
    }
    return Timing;
}

UTNWKChapterTitles::UTNWKChapterTitles()
{
    // Chapter names from docs/STORY_BIBLE.md ("Full campaign") and world-state/data/calendar.json.
    auto Add = [this](const TCHAR* Id, const FText& Number, const FText& Title)
    {
        FTNWKChapterTitle& Row = Chapters.AddDefaulted_GetRef();
        Row.ChapterId = FName(Id);
        Row.NumberLine = Number;
        Row.Title = Title;
    };

    Add(TEXT("P"), LOCTEXT("ChapterP", "Prologue"), LOCTEXT("ChapterPTitle", "Getting a letter home"));
    Add(TEXT("C1"), LOCTEXT("Chapter1", "Chapter One"), LOCTEXT("Chapter1Title", "Buying a Tomorrow"));
    Add(TEXT("C2"), LOCTEXT("Chapter2", "Chapter Two"), LOCTEXT("Chapter2Title", "The People on the Paper"));
    Add(TEXT("C3"), LOCTEXT("Chapter3", "Chapter Three"), LOCTEXT("Chapter3Title", "A Family Can Leave"));
    Add(TEXT("C4"), LOCTEXT("Chapter4", "Chapter Four"), LOCTEXT("Chapter4Title", "The Last Payroll"));
    Add(TEXT("C5"), LOCTEXT("Chapter5", "Chapter Five"), LOCTEXT("Chapter5Title", "Open the Door"));
    Add(TEXT("C6"), LOCTEXT("Chapter6", "Chapter Six"), LOCTEXT("Chapter6Title", "What He Says Under Oath"));
    Add(TEXT("E"), LOCTEXT("ChapterE", "Epilogue"), LOCTEXT("ChapterETitle", "The Names We Keep"));
}

const FTNWKChapterTitle* UTNWKChapterTitles::FindChapter(FName ChapterId) const
{
    return Chapters.FindByPredicate([ChapterId](const FTNWKChapterTitle& Row) { return Row.ChapterId == ChapterId; });
}

FName UTNWKChapterTitles::ChapterIdForMission(FName MissionId)
{
    const FString Id = MissionId.ToString();
    if (Id.Len() >= 2 && (Id[0] == TEXT('P') || Id[0] == TEXT('E')) && FChar::IsDigit(Id[1]))
    {
        return FName(Id.Left(1));
    }
    if (Id.Len() >= 4 && Id[0] == TEXT('C') && FChar::IsDigit(Id[1]) && Id[2] == TEXT('_'))
    {
        return FName(Id.Left(2));
    }
    return NAME_None;
}

#undef LOCTEXT_NAMESPACE
