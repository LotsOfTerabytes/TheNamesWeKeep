#pragma once

#include "CoreMinimal.h"
#include "Subtitles/TNWKSubtitleTypes.h"

/**
 * Which subtitle and caption cards are on screen, with no engine, widget or clock dependencies (US-UI-02).
 * UTNWKSubtitleSubsystem feeds it director events and real time; the tests drive it directly.
 *
 * Rules:
 * - Only played lines are shown: a card exists only between a line's start and its end (plus reading time).
 * - A line is split into pages at phrase marks (at most 84 characters, 126 at the 42 px size), each page broken
 *   into lines of at most 42 characters. Pages share the line's time in proportion to their length.
 * - With no audio (duration zero) the time comes from text length: 15 characters a second, at least 1.5 s a page.
 *   With audio, the card follows the audio but never runs a page faster than it can be read.
 * - A new line in the same conversation replaces that conversation's card at once.
 * - An interrupted line keeps only the page being spoken, for 1 s; no later page is ever shown.
 * - Focus conversation only by default; one background conversation can be added (DLG-05).
 * - Captions are separate from subtitles, bracketed, and stay at least 2 s.
 */
class TNWKUI_API FTNWKSubtitleModel
{
public:
    void SetSubtitlesEnabled(bool bEnabled) { bSubtitles = bEnabled; ++Revision; }
    void SetCaptionsEnabled(bool bEnabled) { bCaptions = bEnabled; ++Revision; }
    void SetShowBackground(bool bEnabled) { bShowBackground = bEnabled; ++Revision; }
    void SetSize(ETNWKSubtitleSize InSize) { Size = InSize; ++Revision; }

    bool AreSubtitlesEnabled() const { return bSubtitles; }
    bool AreCaptionsEnabled() const { return bCaptions; }
    ETNWKSubtitleSize GetSize() const { return Size; }

    /** A line started. Returns false (and shows nothing) for an empty line or a background line when not shown. */
    bool StartLine(const FTNWKSubtitleLine& Line, double Now);

    /** A line ended. Ignored if LineId is not that conversation's current line. */
    void EndLine(int64 ConversationKey, FName LineId, ETNWKSubtitleLineEnd Reason, double Now);

    /** The conversation ended or was stopped: its card goes now. */
    void EndConversation(int64 ConversationKey);

    /** A story-critical sound (DLG-14): voices behind the door, the bar dropping, the press roller, the spoon on the cup. */
    bool ClearCaptions();
    bool ShowCaption(FName CaptionId, const FText& Text, double Now, float DurationSeconds = 0.0f);

    /** Removes cards whose time is up and advances pages. Returns true if what is shown changed. */
    bool Tick(double Now);

    /** Cards to draw, captions first then background then focus (focus nearest the bottom). */
    TArray<FTNWKSubtitleCardView> GetVisibleCards() const;

    /** Increments whenever GetVisibleCards would change. */
    uint32 GetRevision() const { return Revision; }

    int32 GetCardCount() const { return Cards.Num(); }
    void Reset();

private:
    struct FPage
    {
        FString Text;
        /** Seconds from the card's start when this page ends. */
        double EndsAt = 0.0;
    };

    struct FCard
    {
        bool bCaption = false;
        int64 ConversationKey = 0;
        FName LineId;
        FName Speaker;
        ETNWKSubtitleChannelUI Channel = ETNWKSubtitleChannelUI::Focus;
        double StartedAt = 0.0;
        /** Absolute time the card leaves. */
        double ExpiresAt = 0.0;
        TArray<FPage> Pages;
        int32 PageIndex = 0;
    };

    void BuildPages(FCard& Card, const FString& Text, const TArray<int32>& Marks, float AudioSeconds) const;
    int32 PageAt(const FCard& Card, double Now) const;

    TArray<FCard> Cards;
    uint32 Revision = 0;
    ETNWKSubtitleSize Size = ETNWKSubtitleSize::Px28;
    bool bSubtitles = true;
    bool bCaptions = true;
    bool bShowBackground = false;
};
