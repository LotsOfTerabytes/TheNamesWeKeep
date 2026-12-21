#pragma once

#include "CoreMinimal.h"
#include "TNWKCoverTypes.generated.h"

/**
 * Cover API types (US-UI-04). The Cover API is the ui-ux contract consumed by world-streaming,
 * cinematics, narrative-systems, gameplay-missions and audio-dialogue (docs/backlog/README.md, Contracts).
 */

/** Why the screen is covered. New reasons are enum additions (US-UI-04, extension headroom). */
UENUM(BlueprintType)
enum class ETNWKCoverReason : uint8
{
    /** Full chapter card: number line, title, rule, dateline. */
    ChapterCard,
    /** Fade to #0E0C0A as a mission starts. US-UI-04 lists one MissionFade; start and end are split for telemetry. */
    MissionStartFade,
    /** Fade to #0E0C0A as a mission ends. */
    MissionEndFade,
    /** Sleeping: the clock jumps behind the card. */
    Sleep,
    /** The C6_04 "months pass" cards. */
    TimePasses,
    /** A dated card, such as the one C5_02 starts behind (the season change inside Chapter Five). */
    DatedCard,
    /** Restart from a checkpoint, with the mission's plain restart line. */
    CheckpointRestart,
    /** Loading a save. */
    Load,
    /** A full-screen paper notice that waits for the player (continuous-sequence warning, content notice). */
    Notice
};

/** What the cover shows while it is up. */
UENUM(BlueprintType)
enum class ETNWKCoverCardKind : uint8
{
    /** A plain fade to the scrim colour. */
    None,
    /** The full chapter card on paper. */
    Chapter,
    /** The smaller card layout on paper: a dated line. */
    Dated,
    /** The smaller card layout on paper: "months pass" and a dated line. */
    TimePasses,
    /** The smaller card layout on paper, for sleep. */
    Sleep,
    /** The restart line on the scrim. */
    Restart,
    /** A notice screen on paper. Set by ShowNotice; callers do not build this kind themselves. */
    Notice
};

UENUM(BlueprintType)
enum class ETNWKCoverPhase : uint8
{
    /** Nothing is covering the world. */
    Clear,
    /** The cover is fading in; the world may still be visible. */
    Covering,
    /** A fully opaque frame has been presented. Swaps are safe. */
    Covered,
    /** Every token has been released and the cover is fading out. */
    Revealing
};

UENUM(BlueprintType)
enum class ETNWKCoverEventType : uint8
{
    Began,
    /** The first fully opaque frame was presented. */
    Covered,
    /** A card began to show; audio-dialogue plays the press-roller sound for chapter cards. */
    CardShown,
    /** A token met its conditions and was released. */
    Released,
    /** Pending work outlived the hold limit. The cover stays up; this is logged as CoverOverrun. */
    Overrun,
    /** A token has been neither ended nor given work for a long time; a consumer probably forgot it. */
    Stale,
    RevealStarted,
    Revealed
};

/** The player's text-size setting (DESIGN.md §8, Typography Scaling). Owned by US-UI-05; mirrored here until it lands. */
UENUM(BlueprintType)
enum class ETNWKTextSize : uint8
{
    Percent100,
    Percent125,
    Percent150
};

UENUM(BlueprintType)
enum class ETNWKNoticeKind : uint8
{
    /** Before C5_04: what closes and which companion stories expire. */
    ContinuousSequence,
    /** Before P02 and C5_04: content and photosensitivity notice. The player can turn these off (US-UI-05). */
    ContentAndPhotosensitivity
};

UENUM(BlueprintType)
enum class ETNWKNoticeAnswer : uint8
{
    Continue,
    NotYet
};

/** Handle for one cover request. Zero is invalid. */
USTRUCT(BlueprintType)
struct TNWKUI_API FTNWKCoverToken
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "TNWK|Cover")
    int32 Id = 0;

    bool IsValid() const { return Id > 0; }

    friend bool operator==(const FTNWKCoverToken& A, const FTNWKCoverToken& B) { return A.Id == B.Id; }
    friend bool operator!=(const FTNWKCoverToken& A, const FTNWKCoverToken& B) { return A.Id != B.Id; }
    friend uint32 GetTypeHash(const FTNWKCoverToken& Token) { return ::GetTypeHash(Token.Id); }
};

/** Handle for one piece of pending work registered against a cover token. Zero is invalid. */
USTRUCT(BlueprintType)
struct TNWKUI_API FTNWKCoverWorkHandle
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "TNWK|Cover")
    int32 Id = 0;

    bool IsValid() const { return Id > 0; }

    friend bool operator==(const FTNWKCoverWorkHandle& A, const FTNWKCoverWorkHandle& B) { return A.Id == B.Id; }
    friend uint32 GetTypeHash(const FTNWKCoverWorkHandle& Handle) { return ::GetTypeHash(Handle.Id); }
};

/** A story date (world-state/data/calendar.json). Supplied by the caller until IStoryState (US-NAR-01) is wired in. */
USTRUCT(BlueprintType)
struct TNWKUI_API FTNWKCoverStoryDate
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TNWK|Cover")
    int32 Year = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TNWK|Cover")
    int32 Month = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TNWK|Cover")
    int32 Day = 0;

    bool IsValid() const;
};

/** What a cover displays. All text is already localised and formatted; widgets only display it. */
USTRUCT(BlueprintType)
struct TNWKUI_API FTNWKCoverCard
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TNWK|Cover")
    ETNWKCoverCardKind Kind = ETNWKCoverCardKind::None;

    /** Chapter card: "Chapter Five". Old Standard TT 24 px #5B544B. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TNWK|Cover")
    FText NumberLine;

    /** Chapter card: League Gothic 96 px. Small cards: League Gothic 60 px. Notice: the notice title. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TNWK|Cover")
    FText Title;

    /** Dateline (Old Standard TT Italic 24 px #3A352F) or, for Restart, the restart line (Newsreader 24 px). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TNWK|Cover")
    FText Line;

    /** Keep the paper but hide the text, used once a notice has been answered. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TNWK|Cover")
    bool bHideContent = false;

    bool IsPaper() const
    {
        return Kind != ETNWKCoverCardKind::None && Kind != ETNWKCoverCardKind::Restart;
    }
};

/** Per-token options. */
USTRUCT(BlueprintType)
struct TNWKUI_API FTNWKCoverOptions
{
    GENERATED_BODY()

    /** The swap behind this cover changes the season: the hold limit rises to 8 s (WORLD_STREAMING_ARCHITECTURE.md, Load times). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TNWK|Cover")
    bool bSeasonChange = false;

    /** The swap needs rendered frames (for example a capture or a shader warm-up); world rendering is not suspended. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TNWK|Cover")
    bool bKeepWorldRendering = false;

    /** Waiting for the player (a notice). Exempt from the stale-token warning until answered. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TNWK|Cover")
    bool bAwaitingPlayer = false;
};

/** Resolved timings for one token, in seconds. Built by the subsystem from UTNWKCoverStyle. */
struct TNWKUI_API FTNWKCoverTiming
{
    /** Fade from the world to the cover. */
    float FadeInSeconds = 0.3f;
    /** Fade from the cover back to the world. */
    float RevealSeconds = 0.3f;
    /** Minimum time fully covered before this token may release (reading time for cards). */
    float MinHoldSeconds = 0.0f;
    /** Pending work older than this, measured from fully covered, is an overrun. Zero or less means no limit. */
    float HoldLimitSeconds = 1.5f;
    /** A token neither ended nor holding work for this long is reported stale. Zero or less disables. */
    float StaleSeconds = 30.0f;
};

/** One event from the cover stack, drained by the subsystem and broadcast to consumers. */
struct TNWKUI_API FTNWKCoverEvent
{
    ETNWKCoverEventType Type = ETNWKCoverEventType::Began;
    FTNWKCoverToken Token;
    ETNWKCoverReason Reason = ETNWKCoverReason::MissionStartFade;
    ETNWKCoverCardKind CardKind = ETNWKCoverCardKind::None;
    double Time = 0.0;
    /** Seconds the token had been fully covered when the event fired (Released, Overrun, Stale). */
    double CoveredSeconds = 0.0;
    /** The hold limit in force (Overrun). */
    float HoldLimitSeconds = 0.0f;
    /** Names of work still pending (Overrun). */
    TArray<FName> PendingWork;
};

/** One piece of work as recorded for telemetry (US-QA-01). */
struct TNWKUI_API FTNWKCoverWorkRecord
{
    FName Name;
    double AddedAt = 0.0;
    /** Negative while still pending. */
    double CompletedAt = -1.0;
};

/** One released cover as recorded for telemetry (US-QA-01). Times are FPlatformTime seconds. */
struct TNWKUI_API FTNWKCoverRecord
{
    FTNWKCoverToken Token;
    ETNWKCoverReason Reason = ETNWKCoverReason::MissionStartFade;
    ETNWKCoverCardKind CardKind = ETNWKCoverCardKind::None;
    double BeganAt = 0.0;
    double CoveredAt = -1.0;
    double ReleasedAt = -1.0;
    float HoldLimitSeconds = 0.0f;
    bool bOverran = false;
    TArray<FTNWKCoverWorkRecord> Work;
};

/** A notice request. The notice returns an answer and never starts a mission itself. */
USTRUCT(BlueprintType)
struct TNWKUI_API FTNWKNoticeRequest
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TNWK|Cover")
    ETNWKNoticeKind Kind = ETNWKNoticeKind::ContinuousSequence;

    /** The mission about to start, such as C5_04 or P02 (the bible's mission IDs). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TNWK|Cover")
    FName MissionId;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TNWK|Cover")
    FText Title;

    /** One or two short paragraphs, Newsreader 24 px. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TNWK|Cover")
    FText Body;

    /** Continuous-sequence warning only: the open companion arcs that expire, by title. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TNWK|Cover")
    TArray<FText> ExpiringArcTitles;

    /** A last plain line, such as "Free roaming as Amos ends." */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TNWK|Cover")
    FText ClosingLine;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FTNWKOnCoverEvent, const FTNWKCoverEvent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FTNWKOnCoverRecorded, const FTNWKCoverRecord&);

/**
 * Called once with the player's answer. On NotYet the notice's cover is already ending and Token is for
 * information only. On Continue the caller owns Token: begin its own cover (for example MissionStartFade),
 * then call EndCoverWhenReady(Token), so the screen never reveals between the notice and the mission.
 * Token is invalid when the notice was skipped because the player turned content notices off.
 */
DECLARE_DELEGATE_TwoParams(FTNWKOnNoticeAnswered, ETNWKNoticeAnswer, FTNWKCoverToken);

namespace TNWKCover
{
    TNWKUI_API const TCHAR* ReasonName(ETNWKCoverReason Reason);
}
