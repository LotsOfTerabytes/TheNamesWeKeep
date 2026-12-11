#pragma once

#include "CoreMinimal.h"
#include "Cover/TNWKCoverTypes.h"

/**
 * One frame of input to the cover stack.
 *
 * PresentedAlpha and PresentedSerial describe the most recent frame the swap chain actually presented:
 * the composed alpha the cover widget painted into that frame and the paint serial of that paint.
 * LatestPaintSerial is the serial of the most recent paint on the game thread, presented or not.
 */
struct TNWKUI_API FTNWKCoverFrame
{
    double Now = 0.0;
    float PresentedAlpha = 0.0f;
    uint64 PresentedSerial = 0;
    uint64 LatestPaintSerial = 0;
};

/**
 * The Cover API's state machine, with no engine, widget or clock dependencies so automation tests can drive it
 * frame by frame. UTNWKCoverSubsystem owns one and feeds it real time and presented-frame reports.
 *
 * Rules (US-UI-04, D-WS-04, WORLD_STREAMING_ARCHITECTURE.md change policy):
 * - Tokens are reference counted: the cover reveals only when every token has been released.
 * - IsCovered() is true only once a fully opaque frame painted after the fade reached full opacity has been presented.
 * - A token releases once EndWhenReady was called, all its work is complete, and its minimum hold has passed
 *   since it was fully covered. Nothing releases before the screen is covered.
 * - Work outliving the hold limit raises one Overrun event per token; the cover is never revealed early.
 * - A new token during the reveal turns the fade back and waits for a new presented opaque frame.
 * - The reveal keeps full opacity for RevealPrimeFrames frames after world rendering resumes (one frame,
 *   33.3 ms at 30 fps: the reveal latency US-UI-04 allows), so the first world frame is never half built.
 */
class TNWKUI_API FTNWKCoverStack
{
public:
    /** Tokens and work handles are sized for this many at once (US-UI-04 capacity headroom). Beyond it the stack still works. */
    static constexpr int32 DesignCapacity = 64;

    /** Composed alpha at or above this counts as fully opaque (rounds to 255 in an 8-bit swap chain). */
    static constexpr float OpaqueThreshold = 254.5f / 255.0f;

    /** Frames of full opacity after world rendering resumes, before the reveal fade starts. */
    static constexpr int32 RevealPrimeFrames = 1;

    FTNWKCoverStack();

    /** Starts a cover. Always succeeds; returns a new token. */
    FTNWKCoverToken Begin(ETNWKCoverReason Reason, const FTNWKCoverCard& Card, const FTNWKCoverOptions& Options,
        const FTNWKCoverTiming& Timing, double Now);

    /** Registers named work that must complete before Token can release. Invalid handle if Token is not active. */
    FTNWKCoverWorkHandle AddPendingWork(FTNWKCoverToken Token, FName Name, double Now);

    /** Marks work done. False if the handle is unknown or already complete. */
    bool CompleteWork(FTNWKCoverWorkHandle Handle, double Now);

    /** Asks Token to release once its work is done and its minimum hold has passed. False if Token is not active. */
    bool EndWhenReady(FTNWKCoverToken Token);

    /** Replaces the card a token shows (used when a notice is answered). False if Token is not active. */
    bool UpdateCard(FTNWKCoverToken Token, const FTNWKCoverCard& Card);

    /** Clears the awaiting-player flag and restarts the stale clock (a notice was answered). */
    bool MarkPlayerAnswered(FTNWKCoverToken Token, double Now);

    /** Steps the state machine. Call once per frame, before Slate paints. */
    void Advance(const FTNWKCoverFrame& Frame);

    /** Drops every token and work item without revealing gradually (subsystem shutdown only). */
    void Reset();

    ETNWKCoverPhase GetPhase() const { return Phase; }
    bool IsCovered() const { return Phase == ETNWKCoverPhase::Covered; }
    bool IsActive() const { return Phase != ETNWKCoverPhase::Clear; }

    /** The alpha the cover widget should paint this frame. */
    float GetRequestedAlpha() const { return Alpha; }

    /** True when the world need not render: fully covered and no token asked for rendered frames. */
    bool ShouldSuspendWorldRendering() const;

    bool IsTokenActive(FTNWKCoverToken Token) const;
    int32 GetActiveTokenCount() const { return Entries.Num(); }
    int32 GetPendingWorkCount() const { return Work.Num(); }
    int32 GetPendingWorkCount(FTNWKCoverToken Token) const;
    TArray<FName> GetPendingWorkNames(FTNWKCoverToken Token) const;

    /** The card on screen: the newest active token with a card, else the card being revealed, else none. */
    const FTNWKCoverCard& GetDisplayedCard() const;

    /** The token whose card is on screen, or invalid. */
    FTNWKCoverToken GetDisplayedToken() const;

    /** Increments whenever the displayed card or its token changes, so the presenter knows to rebuild. */
    uint32 GetDisplayRevision() const { return DisplayRevision; }

    /** Fade-in time of the newest token (the presenter's card blend uses it). */
    float GetCurrentFadeInSeconds() const;

    TArray<FTNWKCoverEvent> ConsumeEvents();
    TArray<FTNWKCoverRecord> ConsumeRecords();

    /** Human-readable state for the debug overlay and the console. */
    void GetDebugLines(TArray<FString>& OutLines, double Now) const;

private:
    struct FEntry
    {
        FTNWKCoverToken Token;
        ETNWKCoverReason Reason = ETNWKCoverReason::MissionStartFade;
        FTNWKCoverCard Card;
        FTNWKCoverOptions Options;
        FTNWKCoverTiming Timing;
        double BeganAt = 0.0;
        double CoveredAt = -1.0;
        double StaleClockFrom = 0.0;
        bool bEndRequested = false;
        bool bOverrunReported = false;
        bool bStaleReported = false;
        TArray<FTNWKCoverWorkRecord> WorkLog;
    };

    struct FWork
    {
        FTNWKCoverWorkHandle Handle;
        FTNWKCoverToken Token;
        FName Name;
        double AddedAt = 0.0;
    };

    FEntry* FindEntry(FTNWKCoverToken Token);
    const FEntry* FindEntry(FTNWKCoverToken Token) const;
    void AdvanceCovering(const FTNWKCoverFrame& Frame, double Delta);
    void AdvanceCovered(double Now);
    void AdvanceRevealing(double Now, double Delta);
    void StartCovering();
    void ReleaseEntry(int32 Index, double Now);
    void PushEvent(ETNWKCoverEventType Type, const FEntry& Entry, double Now);
    void RefreshDisplay();

    TArray<FEntry> Entries;
    TArray<FWork> Work;
    TArray<FTNWKCoverEvent> PendingEvents;
    TArray<FTNWKCoverRecord> PendingRecords;

    ETNWKCoverPhase Phase = ETNWKCoverPhase::Clear;
    float Alpha = 0.0f;
    bool bOpaqueRequested = false;
    uint64 OpaqueSerialFloor = 0;
    int32 RevealPrimeFramesLeft = 0;
    float RevealSeconds = 0.3f;
    double LastNow = 0.0;
    bool bHasLastNow = false;

    int32 NextTokenId = 1;
    int32 NextWorkId = 1;

    FTNWKCoverCard RevealCard;
    FTNWKCoverToken DisplayedToken;
    uint32 DisplayRevision = 0;
};
