#include "Subtitles/TNWKSubtitleLayout.h"

#include "Cover/TNWKCoverLayout.h"

namespace TNWKSubtitleLayoutPrivate
{
    static bool IsPhrasePunctuation(TCHAR Char)
    {
        switch (Char)
        {
        case TEXT(','):
        case TEXT('.'):
        case TEXT(';'):
        case TEXT(':'):
        case TEXT('!'):
        case TEXT('?'):
        case 0x2014: // em dash
        case 0x2013: // en dash
        case 0x2026: // ellipsis
            return true;
        default:
            return false;
        }
    }

    static int32 SkipSpaces(const FString& Text, int32 Position)
    {
        while (Position < Text.Len() && FChar::IsWhitespace(Text[Position]))
        {
            ++Position;
        }
        return Position;
    }

    static FString Slice(const FString& Text, int32 From, int32 To)
    {
        return Text.Mid(From, To - From).TrimStartAndEnd();
    }

    /** Best split of Words[From..] into at most Lines lines, minimising the longest line. Returns that length, or MAX_int32. */
    static int32 BestBreak(const TArray<FString>& Words, int32 From, int32 Lines, int32 MaxChars, TArray<int32>& OutStarts)
    {
        // Length of words [From, To) joined by single spaces.
        auto LineLength = [&Words](int32 Start, int32 End)
        {
            int32 Length = 0;
            for (int32 Index = Start; Index < End; ++Index)
            {
                Length += Words[Index].Len() + (Index > Start ? 1 : 0);
            }
            return Length;
        };

        if (From >= Words.Num())
        {
            OutStarts.Reset();
            return 0;
        }

        const int32 Whole = LineLength(From, Words.Num());
        if (Lines == 1)
        {
            OutStarts.Reset();
            return Whole <= MaxChars ? Whole : MAX_int32;
        }

        int32 Best = Whole <= MaxChars ? Whole : MAX_int32;
        TArray<int32> BestStarts;
        for (int32 End = From + 1; End < Words.Num(); ++End)
        {
            const int32 First = LineLength(From, End);
            if (First > MaxChars)
            {
                break;
            }
            TArray<int32> RestStarts;
            const int32 Rest = BestBreak(Words, End, Lines - 1, MaxChars, RestStarts);
            if (Rest == MAX_int32)
            {
                continue;
            }
            const int32 Longest = FMath::Max(First, Rest);
            if (Longest < Best)
            {
                Best = Longest;
                BestStarts.Reset();
                BestStarts.Add(End);
                BestStarts.Append(RestStarts);
            }
        }
        OutStarts = MoveTemp(BestStarts);
        return Best;
    }
}

namespace TNWKSubtitleLayout
{
    int32 MaxLinesPerCard(ETNWKSubtitleSize Size)
    {
        return Size == ETNWKSubtitleSize::Px42 ? 3 : 2;
    }

    float SubtitlePx(ETNWKSubtitleSize Size)
    {
        switch (Size)
        {
        case ETNWKSubtitleSize::Px24: return 24.0f;
        case ETNWKSubtitleSize::Px34: return 34.0f;
        case ETNWKSubtitleSize::Px42: return 42.0f;
        default:                      return 28.0f;
        }
    }

    float ScrimAlpha(ETNWKSubtitleScrim Setting, bool bRaised)
    {
        const float Base = Setting == ETNWKSubtitleScrim::Percent100 ? 1.0f
            : Setting == ETNWKSubtitleScrim::Percent85 ? 0.85f : 0.74f;
        return bRaised ? FMath::Max(Base, 0.85f) : Base;
    }

    TArray<int32> FindPunctuationMarks(const FString& Text)
    {
        TArray<int32> Marks;
        for (int32 Index = 0; Index + 1 < Text.Len(); ++Index)
        {
            if (TNWKSubtitleLayoutPrivate::IsPhrasePunctuation(Text[Index]) && FChar::IsWhitespace(Text[Index + 1]))
            {
                const FString Before = Text.Left(Index);
                const bool bTitle = Text[Index] == TEXT('.') && (Before.EndsWith(TEXT("Mr"), ESearchCase::CaseSensitive) || Before.EndsWith(TEXT("Mrs"), ESearchCase::CaseSensitive) || Before.EndsWith(TEXT("Dr"), ESearchCase::CaseSensitive));
                if (bTitle) { continue; } // "Mr." does not end a phrase.
                Marks.Add(Index + 1);
            }
        }
        return Marks;
    }

    bool SplitPages(const FString& Text, const TArray<int32>& PhraseMarks, int32 MaxChars, TArray<FString>& OutPages)
    {
        using namespace TNWKSubtitleLayoutPrivate;

        OutPages.Reset();
        MaxChars = FMath::Max(1, MaxChars);
        bool bAllAtMarks = true;

        int32 Position = SkipSpaces(Text, 0);
        int32 End = Text.Len();
        while (End > Position && FChar::IsWhitespace(Text[End - 1]))
        {
            --End;
        }

        while (End - Position > MaxChars)
        {
            int32 Break = INDEX_NONE;
            for (const int32 Mark : PhraseMarks)
            {
                if (Mark > Position && Mark - Position <= MaxChars && Mark < End)
                {
                    Break = FMath::Max(Break, Mark);
                }
            }

            if (Break == INDEX_NONE)
            {
                bAllAtMarks = false;
                for (int32 Index = Position + MaxChars; Index > Position; --Index)
                {
                    if (Index < End && FChar::IsWhitespace(Text[Index]))
                    {
                        Break = Index;
                        break;
                    }
                }
                if (Break == INDEX_NONE)
                {
                    Break = Position + MaxChars;
                }
            }

            const FString Page = Slice(Text, Position, Break);
            if (!Page.IsEmpty())
            {
                OutPages.Add(Page);
            }
            Position = SkipSpaces(Text, Break);
        }

        if (End > Position)
        {
            OutPages.Add(Slice(Text, Position, End));
        }
        return bAllAtMarks;
    }

    bool FitsCard(const FString& Page, int32 MaxLines)
    {
        if (Page.Len() > MaxLines * MaxCharsPerLine)
        {
            return false;
        }
        const TArray<FString> Lines = BreakLines(Page, MaxLines);
        if (Lines.Num() > MaxLines)
        {
            return false;
        }
        for (const FString& Line : Lines)
        {
            if (Line.Len() > MaxCharsPerLine)
            {
                return false;
            }
        }
        return true;
    }

    bool SplitCardPages(const FString& Text, const TArray<int32>& PhraseMarks, int32 MaxLines, TArray<FString>& OutPages)
    {
        using namespace TNWKSubtitleLayoutPrivate;

        OutPages.Reset();
        MaxLines = FMath::Max(1, MaxLines);
        const int32 MaxChars = MaxLines * MaxCharsPerLine;
        bool bAllAtMarks = true;

        TArray<int32> Marks = PhraseMarks;
        Marks.Sort([](int32 A, int32 B) { return A > B; });

        int32 Position = SkipSpaces(Text, 0);
        int32 End = Text.Len();
        while (End > Position && FChar::IsWhitespace(Text[End - 1]))
        {
            --End;
        }

        while (End > Position)
        {
            const FString Rest = Slice(Text, Position, End);
            if (FitsCard(Rest, MaxLines))
            {
                OutPages.Add(Rest);
                break;
            }

            int32 Break = INDEX_NONE;
            for (const int32 Mark : Marks)
            {
                if (Mark > Position && Mark < End && Mark - Position <= MaxChars && FitsCard(Slice(Text, Position, Mark), MaxLines))
                {
                    Break = Mark;
                    break;
                }
            }

            if (Break == INDEX_NONE)
            {
                bAllAtMarks = false;
                for (int32 Index = FMath::Min(Position + MaxChars, End - 1); Index > Position; --Index)
                {
                    if (FChar::IsWhitespace(Text[Index]) && FitsCard(Slice(Text, Position, Index), MaxLines))
                    {
                        Break = Index;
                        break;
                    }
                }
                if (Break == INDEX_NONE)
                {
                    // One unbreakable run: cut it at a line's width so it still shows.
                    Break = FMath::Min(Position + MaxCharsPerLine, End);
                }
            }

            const FString Page = Slice(Text, Position, Break);
            if (!Page.IsEmpty())
            {
                OutPages.Add(Page);
            }
            Position = SkipSpaces(Text, Break);
        }
        return bAllAtMarks;
    }

    TArray<FString> BreakLines(const FString& Page, int32 MaxLines, int32 MaxChars)
    {
        TArray<FString> Words;
        Page.ParseIntoArrayWS(Words);
        TArray<FString> Lines;
        if (Words.Num() == 0)
        {
            return Lines;
        }

        if (Page.Len() <= MaxChars)
        {
            Lines.Add(FString::Join(Words, TEXT(" ")));
            return Lines;
        }

        TArray<int32> Starts;
        if (TNWKSubtitleLayoutPrivate::BestBreak(Words, 0, FMath::Max(1, MaxLines), MaxChars, Starts) != MAX_int32)
        {
            int32 From = 0;
            Starts.Add(Words.Num());
            for (const int32 To : Starts)
            {
                TArray<FString> Slice(Words.GetData() + From, To - From);
                Lines.Add(FString::Join(Slice, TEXT(" ")));
                From = To;
            }
            return Lines;
        }

        // No fit (a very long word, or a page longer than the card): greedy wrap with hard cuts, so it still shows.
        FString Current;
        for (FString Word : Words)
        {
            while (Word.Len() > MaxChars)
            {
                if (!Current.IsEmpty())
                {
                    Lines.Add(Current);
                    Current.Reset();
                }
                Lines.Add(Word.Left(MaxChars));
                Word.RightChopInline(MaxChars);
            }
            const int32 Needed = Current.IsEmpty() ? Word.Len() : Current.Len() + 1 + Word.Len();
            if (Needed > MaxChars)
            {
                Lines.Add(Current);
                Current = Word;
            }
            else
            {
                Current = Current.IsEmpty() ? Word : Current + TEXT(" ") + Word;
            }
        }
        if (!Current.IsEmpty())
        {
            Lines.Add(Current);
        }
        return Lines;
    }

    float ReadingSeconds(int32 Characters)
    {
        return FMath::Max(MinPageSeconds, 0.5f + static_cast<float>(Characters) / CharsPerSecond);
    }

    FLinearColor SpeakerColour(FName Speaker)
    {
        using TNWKCoverLayout::Hex;
        static const FName Amos(TEXT("amos"));
        static const FName Nell(TEXT("nell"));
        static const FName Rosa(TEXT("rosa"));
        static const FName Bea(TEXT("bea"));
        static const FName Harker(TEXT("harker"));

        // FName comparison ignores case, so "Amos" and "amos" match.
        if (Speaker == Amos)   { return Hex(TEXT("D9C7A3")); }
        if (Speaker == Nell)   { return Hex(TEXT("F2938A")); }
        if (Speaker == Rosa)   { return Hex(TEXT("E8C98A")); }
        if (Speaker == Bea)    { return Hex(TEXT("C9C08F")); }
        if (Speaker == Harker) { return Hex(TEXT("B9C6D6")); }
        return TNWKCoverLayout::UiInk();
    }

    FText SpeakerDisplayName(FName Speaker)
    {
        if (Speaker.IsNone())
        {
            return FText::GetEmpty();
        }
        FString Name = Speaker.ToString().Replace(TEXT("_"), TEXT(" "));
        if (Name.Len() > 0)
        {
            Name[0] = FChar::ToUpper(Name[0]);
        }
        return FText::AsCultureInvariant(Name);
    }

    bool IsUntimedChoiceMission(FName MissionId)
    {
        return MissionId == FName(TEXT("C2_05")) || MissionId == FName(TEXT("C6_01")) || MissionId == FName(TEXT("C6_05"));
    }

    float ContrastRatio(const FLinearColor& A, const FLinearColor& B)
    {
        auto Luminance = [](const FLinearColor& Colour)
        {
            return 0.2126f * Colour.R + 0.7152f * Colour.G + 0.0722f * Colour.B;
        };
        const float La = Luminance(A);
        const float Lb = Luminance(B);
        return (FMath::Max(La, Lb) + 0.05f) / (FMath::Min(La, Lb) + 0.05f);
    }

    FLinearColor ScrimOverMidGrey(float Alpha)
    {
        // Composited in linear light: the darker (more conservative) result of the two blending spaces.
        const FLinearColor Scrim = TNWKCoverLayout::Scrim();
        const FLinearColor Grey = TNWKCoverLayout::Hex(TEXT("777777"));
        FLinearColor Out = Scrim * Alpha + Grey * (1.0f - Alpha);
        Out.A = 1.0f;
        return Out;
    }
}
