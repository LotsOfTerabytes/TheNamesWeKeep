#pragma once

#include "CoreMinimal.h"
#include "Subtitles/TNWKSubtitleTypes.h"

/**
 * The subtitle layout library (US-UI-02). Pure functions, so US-AUD-02's import tools and the tests use the same rules
 * as the runtime: at most 42 characters per line, 2 lines per card (3 at the 42 px size), split at phrase marks.
 */
namespace TNWKSubtitleLayout
{
    inline constexpr int32 MaxCharsPerLine = 42;

    /** Reading speed for lines with no audio: 15 characters a second, a common subtitle rate. Proposal. */
    inline constexpr float CharsPerSecond = 15.0f;

    /** Every card page stays at least this long. Proposal. */
    inline constexpr float MinPageSeconds = 1.5f;

    /** A card cut by an interruption stays this long, so it can still be read. Proposal. */
    inline constexpr float InterruptedHoldSeconds = 1.0f;

    /** Captions stay at least 2 s (US-UI-02 criterion 5). */
    inline constexpr float MinCaptionSeconds = 2.0f;

    /** Lines per card: 2, or 3 at the 42 px subtitle size (DESIGN.md §8: "at 150% allow 3"). */
    TNWKUI_API int32 MaxLinesPerCard(ETNWKSubtitleSize Size);

    /** The subtitle size in reference pixels. */
    TNWKUI_API float SubtitlePx(ETNWKSubtitleSize Size);

    /** The scrim alpha for a setting, raised to at least 85% over bright frames. */
    TNWKUI_API float ScrimAlpha(ETNWKSubtitleScrim Setting, bool bRaised);

    /**
     * Phrase marks found at punctuation when the line database gives none: the offset just after ", . ; : ! ?",
     * a dash or an ellipsis that is followed by a space. Offsets point at the start of the next phrase.
     */
    TNWKUI_API TArray<int32> FindPunctuationMarks(const FString& Text);

    /**
     * Splits Text into card pages of at most MaxChars characters, breaking only at phrase marks. Each page ends at
     * the furthest mark that fits. Returns false when some page had no mark that fits; it is then split at the last
     * space that fits (or hard at MaxChars), so it still shows, and the line belongs on lint's list.
     */
    TNWKUI_API bool SplitPages(const FString& Text, const TArray<int32>& PhraseMarks, int32 MaxChars, TArray<FString>& OutPages);

    /**
     * Splits Text into card pages that each fit MaxLines lines of at most 42 characters, breaking at the furthest
     * phrase mark whose page still fits (84 characters do not always break into two lines of 42 at word boundaries).
     * Returns false when some page needed a break off a phrase mark; it still shows, and belongs on lint's list.
     */
    TNWKUI_API bool SplitCardPages(const FString& Text, const TArray<int32>& PhraseMarks, int32 MaxLines, TArray<FString>& OutPages);

    /** True when Page breaks into at most MaxLines lines of at most 42 characters. */
    TNWKUI_API bool FitsCard(const FString& Page, int32 MaxLines);

    /** Breaks one page into at most MaxLines lines of at most MaxCharsPerLine, at spaces, as evenly as possible. */
    TNWKUI_API TArray<FString> BreakLines(const FString& Page, int32 MaxLines, int32 MaxChars = MaxCharsPerLine);

    /** Reading time in seconds for a page of this many characters. */
    TNWKUI_API float ReadingSeconds(int32 Characters);

    /** DESIGN.md §2 speaker colours: Amos, Nell, Rosa, Bea, Harker; everyone else UI ink #F3EFE6. */
    TNWKUI_API FLinearColor SpeakerColour(FName Speaker);

    /** "amos" to "Amos", "narrator" to "Narrator". A table from the line database replaces this when localised. */
    TNWKUI_API FText SpeakerDisplayName(FName Speaker);

    /** Missions where a choice must never have a timer (DLG-11). */
    TNWKUI_API bool IsUntimedChoiceMission(FName MissionId);

    /** WCAG 2.x contrast ratio between two opaque sRGB colours given as linear colours. */
    TNWKUI_API float ContrastRatio(const FLinearColor& A, const FLinearColor& B);

    /** The scrim composited at Alpha over a mid-grey frame (#777777), as DESIGN.md's contrast table assumes. */
    TNWKUI_API FLinearColor ScrimOverMidGrey(float Alpha);
}
