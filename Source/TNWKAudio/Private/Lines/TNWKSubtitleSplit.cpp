// The Names We Keep: unofficial fan concept. Subtitle split at phrase marks (US-AUD-02).
#include "Lines/TNWKSubtitleSplit.h"

namespace TNWKSubtitleSplitPrivate
{
    bool IsSpace(TCHAR Char)
    {
        return Char == TEXT(' ') || Char == TEXT('\t') || Char == TEXT('\n') || Char == TEXT('\r');
    }

    int32 SkipSpaces(FStringView Text, int32 Position)
    {
        while (Position < Text.Len() && IsSpace(Text[Position]))
        {
            ++Position;
        }
        return Position;
    }

    void AddPage(FStringView Text, int32 Start, int32 End, TArray<FString>& OutPages)
    {
        FString Page(Text.Mid(Start, End - Start));
        Page.TrimStartAndEndInline();
        if (!Page.IsEmpty())
        {
            OutPages.Add(MoveTemp(Page));
        }
    }
}

bool TNWKSubtitle::SplitAtPhraseMarks(
    FStringView Text,
    TConstArrayView<uint16> PhraseMarks,
    int32 MaxChars,
    TArray<FString>& OutPages,
    TArray<int32>* OutBreaks)
{
    OutPages.Reset();
    if (OutBreaks != nullptr)
    {
        OutBreaks->Reset();
    }

    MaxChars = FMath::Max(MaxChars, 1);
    bool bAllAtMarks = true;
    int32 Start = TNWKSubtitleSplitPrivate::SkipSpaces(Text, 0);
    int32 MarkCursor = 0;

    while (Text.Len() - Start > MaxChars)
    {
        // Trailing spaces never count against the page, so measure to the last non-space character.
        int32 End = Text.Len();
        while (End > Start && TNWKSubtitleSplitPrivate::IsSpace(Text[End - 1]))
        {
            --End;
        }
        if (End - Start <= MaxChars)
        {
            break;
        }

        const int32 Limit = Start + MaxChars;
        int32 Break = INDEX_NONE;
        while (MarkCursor < PhraseMarks.Num() && PhraseMarks[MarkCursor] <= Start)
        {
            ++MarkCursor;
        }
        for (int32 Index = MarkCursor; Index < PhraseMarks.Num() && PhraseMarks[Index] <= Limit; ++Index)
        {
            Break = PhraseMarks[Index];
        }

        if (Break == INDEX_NONE)
        {
            bAllAtMarks = false;
            for (int32 Position = Limit; Position > Start; --Position)
            {
                if (TNWKSubtitleSplitPrivate::IsSpace(Text[Position]))
                {
                    Break = Position;
                    break;
                }
            }
            if (Break == INDEX_NONE)
            {
                Break = Limit;
            }
        }

        TNWKSubtitleSplitPrivate::AddPage(Text, Start, Break, OutPages);
        if (OutBreaks != nullptr)
        {
            OutBreaks->Add(Break);
        }
        Start = TNWKSubtitleSplitPrivate::SkipSpaces(Text, Break);
    }

    TNWKSubtitleSplitPrivate::AddPage(Text, Start, Text.Len(), OutPages);
    return bAllAtMarks;
}
