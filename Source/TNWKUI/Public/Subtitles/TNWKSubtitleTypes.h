#pragma once

#include "CoreMinimal.h"
#include "TNWKSubtitleTypes.generated.h"

/**
 * Subtitle, caption and choice types (US-UI-02). These are UI-side copies of what the conversation director
 * (US-AUD-03) reports, so the layout and model can be tested without the audio module.
 */

/** Subtitle size setting (US-UI-02 scope; the control is in US-UI-05). Default 28 px (DESIGN.md §3, Body Large). */
UENUM(BlueprintType)
enum class ETNWKSubtitleSize : uint8
{
    Px24,
    Px28,
    Px34,
    Px42
};

/** Subtitle scrim opacity setting. Default 74% (DESIGN.md §4, Subtitles). */
UENUM(BlueprintType)
enum class ETNWKSubtitleScrim : uint8
{
    Percent74,
    Percent85,
    Percent100
};

/** Which conversation a line belongs to (DLG-05: only the focused one is subtitled by default). */
UENUM(BlueprintType)
enum class ETNWKSubtitleChannelUI : uint8
{
    Focus,
    Background
};

/** How a line ended, as far as the subtitle card cares. */
enum class ETNWKSubtitleLineEnd : uint8
{
    /** Played out: the card stays until its reading time has passed. */
    Completed,
    /** Stopped at a phrase mark by an interruption: show only what was spoken, briefly. */
    Interrupted,
    /** The conversation was stopped or abandoned. */
    Stopped
};

/** One line to subtitle. */
struct TNWKUI_API FTNWKSubtitleLine
{
    /** Identifies the conversation; a new line in the same conversation replaces the previous card. */
    int64 ConversationKey = 0;
    FName LineId;
    /** Line-database speaker ID: amos, nell, rosa, bea, harker, narrator ... */
    FName Speaker;
    FText Text;
    /** Audio length in seconds; zero when there is no audio (the proof of concept), then timing comes from text length. */
    float DurationSeconds = 0.0f;
    ETNWKSubtitleChannelUI Channel = ETNWKSubtitleChannelUI::Focus;
    /** Phrase marks as UTF-16 offsets into Text (DLG-02). Empty: marks are found at punctuation. */
    TArray<int32> PhraseMarks;
};

/** One visible card, as the overlay draws it. */
struct TNWKUI_API FTNWKSubtitleCardView
{
    bool bCaption = false;
    FName Speaker;
    /** Speaker name as shown; empty for captions and speakerless lines. */
    FText SpeakerName;
    /** Always paired with the name; never the only identifier (DESIGN.md §2). */
    FLinearColor SpeakerColour = FLinearColor::White;
    /** The current page, already broken into lines with '\n'. Captions include their brackets. */
    FString Text;
    ETNWKSubtitleChannelUI Channel = ETNWKSubtitleChannelUI::Focus;
};

/** One choice option (at most three; unavailable options are omitted, never greyed). */
struct TNWKUI_API FTNWKChoiceOptionUI
{
    /** Index the director expects back from SelectChoice. */
    int32 OptionIndex = INDEX_NONE;
    FName LineId;
    FText Text;
};

/** A choice offered by the director. */
struct TNWKUI_API FTNWKChoiceRequest
{
    int64 ConversationKey = 0;
    FName ChoiceId;
    /** The bible mission ID, such as C2_05. */
    FName MissionId;
    TArray<FTNWKChoiceOptionUI> Options;
    /** Never displayed. Recorded so a timed set in C2_05, C6_01 or C6_05 can be reported. */
    float TimeoutSeconds = 0.0f;
};

DECLARE_DELEGATE_TwoParams(FTNWKOnChoiceConfirmed, int64 /*ConversationKey*/, int32 /*OptionIndex*/);
