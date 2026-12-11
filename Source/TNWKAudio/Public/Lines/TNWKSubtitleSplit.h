// The Names We Keep: unofficial fan concept. Subtitle split at phrase marks (US-AUD-02, DESIGN.md Subtitles).
#pragma once

#include "CoreMinimal.h"

namespace TNWKSubtitle
{
    /** Two lines of 42 characters (US-AUD-02, DESIGN.md). */
    inline constexpr int32 MaxCharsPerPage = 84;

    /**
     * Splits `Text` into pages of at most `MaxChars` characters, breaking only at phrase marks (UTF-16 offsets,
     * ascending, as in `FTNWKLineDbRecord::PhraseMarks`). Each page ends at the furthest mark that fits; pages are
     * trimmed of surrounding spaces. Text that fits is one page.
     *
     * Returns false when some page has no mark that fits. The text is still split, at the last space that fits
     * (or hard at `MaxChars` when there is none), so it can be shown, and the line belongs on lint's list.
     * `OutBreaks`, when given, receives the offset of every break in `Text`.
     */
    TNWKAUDIO_API bool SplitAtPhraseMarks(
        FStringView Text,
        TConstArrayView<uint16> PhraseMarks,
        int32 MaxChars,
        TArray<FString>& OutPages,
        TArray<int32>* OutBreaks = nullptr);
}
