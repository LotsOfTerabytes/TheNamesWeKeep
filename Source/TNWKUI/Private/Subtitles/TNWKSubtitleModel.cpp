#include "Subtitles/TNWKSubtitleModel.h"

#include "Subtitles/TNWKSubtitleLayout.h"

bool FTNWKSubtitleModel::StartLine(const FTNWKSubtitleLine& Line, double Now)
{
    // Whether or not it is shown, a new line ends the conversation's previous card.
    const int32 Removed = Cards.RemoveAll([&Line](const FCard& Card)
    {
        return !Card.bCaption && Card.ConversationKey == Line.ConversationKey;
    });
    if (Removed > 0)
    {
        ++Revision;
    }

    const FString Text = Line.Text.ToString().TrimStartAndEnd();
    if (!bSubtitles || Text.IsEmpty())
    {
        return false;
    }
    if (Line.Channel == ETNWKSubtitleChannelUI::Background)
    {
        if (!bShowBackground)
        {
            return false;
        }
        // At most one background block: the newest replaces any other.
        Cards.RemoveAll([](const FCard& Card) { return !Card.bCaption && Card.Channel == ETNWKSubtitleChannelUI::Background; });
    }

    FCard Card;
    Card.ConversationKey = Line.ConversationKey;
    Card.LineId = Line.LineId;
    Card.Speaker = Line.Speaker;
    Card.Channel = Line.Channel;
    Card.StartedAt = Now;
    const TArray<int32> Marks = Line.PhraseMarks.Num() > 0 ? Line.PhraseMarks : TNWKSubtitleLayout::FindPunctuationMarks(Text);
    BuildPages(Card, Text, Marks, Line.DurationSeconds);
    if (Card.Pages.Num() == 0)
    {
        return false;
    }
    Card.ExpiresAt = Now + Card.Pages.Last().EndsAt;

    Cards.Add(MoveTemp(Card));
    ++Revision;
    return true;
}

void FTNWKSubtitleModel::EndLine(int64 ConversationKey, FName LineId, ETNWKSubtitleLineEnd Reason, double Now)
{
    FCard* Card = Cards.FindByPredicate([ConversationKey, LineId](const FCard& Candidate)
    {
        return !Candidate.bCaption && Candidate.ConversationKey == ConversationKey && Candidate.LineId == LineId;
    });
    if (Card == nullptr)
    {
        return;
    }

    if (Reason == ETNWKSubtitleLineEnd::Completed)
    {
        // The card keeps its reading time; the next line replaces it sooner if it starts first.
        return;
    }

    // Interrupted or stopped: keep only the page being spoken, briefly. Later pages were never spoken.
    const int32 Spoken = PageAt(*Card, Now);
    Card->Pages.SetNum(Spoken + 1);
    Card->PageIndex = Spoken;
    Card->ExpiresAt = FMath::Min(Card->ExpiresAt, Now + TNWKSubtitleLayout::InterruptedHoldSeconds);
    ++Revision;
}

void FTNWKSubtitleModel::EndConversation(int64 ConversationKey)
{
    if (Cards.RemoveAll([ConversationKey](const FCard& Card) { return !Card.bCaption && Card.ConversationKey == ConversationKey; }) > 0)
    {
        ++Revision;
    }
}

bool FTNWKSubtitleModel::ClearCaptions()
{
    const bool bAny = Cards.RemoveAll([](const FCard& Card) { return Card.bCaption; }) > 0;
    Revision += bAny ? 1 : 0;
    return bAny;
}

bool FTNWKSubtitleModel::ShowCaption(FName CaptionId, const FText& Text, double Now, float DurationSeconds)
{
    const FString Body = Text.ToString().TrimStartAndEnd();
    if (!bCaptions || Body.IsEmpty())
    {
        return false;
    }

    // The same caption firing again restarts its time rather than stacking.
    Cards.RemoveAll([CaptionId](const FCard& Card) { return Card.bCaption && Card.LineId == CaptionId; });

    FCard Card;
    Card.bCaption = true;
    Card.LineId = CaptionId;
    Card.StartedAt = Now;
    const FString Bracketed = Body.StartsWith(TEXT("[")) ? Body : FString::Printf(TEXT("[%s]"), *Body);
    const TArray<FString> Lines = TNWKSubtitleLayout::BreakLines(Bracketed, TNWKSubtitleLayout::MaxLinesPerCard(Size));
    FPage Page;
    Page.Text = FString::Join(Lines, TEXT("\n"));
    Page.EndsAt = FMath::Max<double>(TNWKSubtitleLayout::MinCaptionSeconds, DurationSeconds);
    Card.Pages.Add(MoveTemp(Page));
    Card.ExpiresAt = Now + Card.Pages[0].EndsAt;

    // At most two captions at once; the oldest gives way.
    TArray<int32> CaptionIndices;
    for (int32 Index = 0; Index < Cards.Num(); ++Index)
    {
        if (Cards[Index].bCaption)
        {
            CaptionIndices.Add(Index);
        }
    }
    if (CaptionIndices.Num() >= 2)
    {
        Cards.RemoveAt(CaptionIndices[0]);
    }

    Cards.Add(MoveTemp(Card));
    ++Revision;
    return true;
}

bool FTNWKSubtitleModel::Tick(double Now)
{
    bool bChanged = false;
    for (int32 Index = Cards.Num() - 1; Index >= 0; --Index)
    {
        FCard& Card = Cards[Index];
        if (Now >= Card.ExpiresAt)
        {
            Cards.RemoveAt(Index);
            bChanged = true;
            continue;
        }
        const int32 Page = PageAt(Card, Now);
        if (Page != Card.PageIndex)
        {
            Card.PageIndex = Page;
            bChanged = true;
        }
    }
    if (bChanged)
    {
        ++Revision;
    }
    return bChanged;
}

TArray<FTNWKSubtitleCardView> FTNWKSubtitleModel::GetVisibleCards() const
{
    TArray<FTNWKSubtitleCardView> Views;
    auto AddView = [&Views](const FCard& Card)
    {
        if (!Card.Pages.IsValidIndex(Card.PageIndex))
        {
            return;
        }
        FTNWKSubtitleCardView& View = Views.AddDefaulted_GetRef();
        View.bCaption = Card.bCaption;
        View.Speaker = Card.Speaker;
        View.SpeakerName = Card.bCaption ? FText::GetEmpty() : TNWKSubtitleLayout::SpeakerDisplayName(Card.Speaker);
        View.SpeakerColour = TNWKSubtitleLayout::SpeakerColour(Card.Speaker);
        View.Text = Card.Pages[Card.PageIndex].Text;
        View.Channel = Card.Channel;
    };

    for (const FCard& Card : Cards)
    {
        if (Card.bCaption && bCaptions)
        {
            AddView(Card);
        }
    }
    for (const FCard& Card : Cards)
    {
        if (!Card.bCaption && bSubtitles && Card.Channel == ETNWKSubtitleChannelUI::Background)
        {
            AddView(Card);
        }
    }
    for (const FCard& Card : Cards)
    {
        if (!Card.bCaption && bSubtitles && Card.Channel == ETNWKSubtitleChannelUI::Focus)
        {
            AddView(Card);
        }
    }
    return Views;
}

void FTNWKSubtitleModel::Reset()
{
    Cards.Reset();
    ++Revision;
}

void FTNWKSubtitleModel::BuildPages(FCard& Card, const FString& Text, const TArray<int32>& Marks, float AudioSeconds) const
{
    using namespace TNWKSubtitleLayout;

    const int32 MaxLines = MaxLinesPerCard(Size);
    TArray<FString> PageTexts;
    SplitCardPages(Text, Marks, MaxLines, PageTexts);

    int32 TotalChars = 0;
    for (const FString& Page : PageTexts)
    {
        TotalChars += FMath::Max(1, Page.Len());
    }

    double Elapsed = 0.0;
    for (const FString& PageText : PageTexts)
    {
        const int32 Chars = FMath::Max(1, PageText.Len());
        const double AudioShare = AudioSeconds > 0.0f && TotalChars > 0
            ? static_cast<double>(AudioSeconds) * Chars / TotalChars
            : 0.0;
        const double PageSeconds = FMath::Max<double>(AudioShare, ReadingSeconds(Chars));

        FPage& Page = Card.Pages.AddDefaulted_GetRef();
        Page.Text = FString::Join(BreakLines(PageText, MaxLines), TEXT("\n"));
        Elapsed += PageSeconds;
        Page.EndsAt = Elapsed;
    }
}

int32 FTNWKSubtitleModel::PageAt(const FCard& Card, double Now) const
{
    const double Elapsed = Now - Card.StartedAt;
    for (int32 Index = 0; Index < Card.Pages.Num(); ++Index)
    {
        if (Elapsed < Card.Pages[Index].EndsAt)
        {
            return Index;
        }
    }
    return FMath::Max(0, Card.Pages.Num() - 1);
}
