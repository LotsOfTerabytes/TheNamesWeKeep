#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "TNWKGameInstanceSubsystem.h"
#include "Cover/TNWKCoverStack.h"
#include "Cover/TNWKCoverTypes.h"
#include "TNWKCoverSubsystem.generated.h"

class STNWKCoverOverlay;
class STNWKNoticeScreen;
class SWidget;
class UGameViewportClient;
class UTNWKChapterTitles;
class UTNWKCoverStyle;
struct FTNWKCoverPresentState;
struct FTNWKCoverVisuals;

/**
 * The Cover API (US-UI-04; docs/backlog/README.md, Contracts): fades, chapter cards, "time passes" and dated cards,
 * sleep and restart covers, and notices, held until every consumer's pending work reports done.
 *
 * Why a game-instance subsystem: a cover must outlive map loads (Load, chapter changes into contained maps) and
 * there is one local player, so one cover per game instance is the whole need; a local-player subsystem would add
 * nothing and would be torn down with the player during travel. US-UI-04's technical approach names the same.
 *
 * Usage (world-streaming, cinematics, narrative-systems, gameplay-missions, audio-dialogue):
 *   Token = Cover->BeginCover(ETNWKCoverReason::MissionEndFade, FTNWKCoverCard(), FTNWKCoverOptions());
 *   Handle = Cover->AddPendingWork(Token, TEXT("L_Yard_C4_04"));   // register before or after IsCovered()
 *   ... when IsCovered() (or OnCoverEvent Covered for Token): apply the swap, then Cover->CompleteWork(Handle);
 *   Cover->EndCoverWhenReady(Token);   // reveals once all work is done and every other token has released
 *
 * Guarantees: IsCovered() is true only from the first presented frame that is fully opaque; nothing reveals while
 * any token is held or any work is pending; work past the hold limit (1.5 s; 8 s for a season change or the dated
 * card; 15 s for a load) logs CoverOverrun with the pending work names and the cover stays up. While fully covered,
 * world rendering is suspended unless a token asks for rendered frames.
 *
 * Game thread only. The subsystem ticks only while a cover is up; idle, it costs nothing per frame.
 */
UCLASS()
class TNWKUI_API UTNWKCoverSubsystem final : public UTNWKGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    /** Viewport Z order of the cover. Subtitles and captions (US-UI-02) must sit above this so they stay readable. */
    static constexpr int32 ViewportZOrder = 900;

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    /** Starts a cover and returns its token. Always succeeds. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Cover")
    FTNWKCoverToken BeginCover(ETNWKCoverReason Reason, const FTNWKCoverCard& Card, const FTNWKCoverOptions& Options);

    /** A plain fade to the scrim with default options. */
    FTNWKCoverToken BeginFade(ETNWKCoverReason Reason);

    /** True only from the first presented frame that is fully opaque until the reveal begins. */
    UFUNCTION(BlueprintPure, Category = "TNWK|Cover")
    bool IsCovered() const;

    UFUNCTION(BlueprintPure, Category = "TNWK|Cover")
    ETNWKCoverPhase GetPhase() const;

    UFUNCTION(BlueprintPure, Category = "TNWK|Cover")
    bool IsTokenActive(FTNWKCoverToken Token) const;

    /** Registers named work that must complete before Token can release. Invalid handle if Token is not active. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Cover")
    FTNWKCoverWorkHandle AddPendingWork(FTNWKCoverToken Token, FName WorkName);

    /** Reports work done. False if the handle is unknown or was already completed. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Cover")
    bool CompleteWork(FTNWKCoverWorkHandle Handle);

    /** Releases Token once its work is done and its card's minimum time has passed. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Cover")
    bool EndCoverWhenReady(FTNWKCoverToken Token);

    /**
     * Shows a notice on paper and returns its cover token. The answer arrives once through OnAnswered; see
     * FTNWKOnNoticeAnswered for who owns the token afterwards. A content notice the player turned off answers
     * Continue at once with an invalid token. Only one unanswered notice can be up; a second returns invalid and
     * answers NotYet.
     */
    FTNWKCoverToken ShowNotice(const FTNWKNoticeRequest& Request, FTNWKOnNoticeAnswered OnAnswered);

    /** Accessibility mirrors until UTNWKAccessibilitySettings (US-UI-05) drives them through OnAccessibilityChanged. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Cover|Accessibility")
    void SetReducedMotion(bool bEnabled);

    UFUNCTION(BlueprintPure, Category = "TNWK|Cover|Accessibility")
    bool IsReducedMotion() const { return bReducedMotion; }

    UFUNCTION(BlueprintCallable, Category = "TNWK|Cover|Accessibility")
    void SetTextSize(ETNWKTextSize Size);

    UFUNCTION(BlueprintCallable, Category = "TNWK|Cover|Accessibility")
    void SetWideHudMargin(bool bWide);

    UFUNCTION(BlueprintCallable, Category = "TNWK|Cover|Accessibility")
    void SetContentNoticesEnabled(bool bEnabled);

    UFUNCTION(BlueprintPure, Category = "TNWK|Cover|Accessibility")
    bool AreContentNoticesEnabled() const { return bContentNoticesEnabled; }

    /** Replaces the tunables (a project data asset). Null restores the class defaults. */
    void SetStyle(UTNWKCoverStyle* InStyle);

    void SetChapterTitles(UTNWKChapterTitles* InTitles);
    const UTNWKChapterTitles* GetChapterTitles() const;

    /** Every cover event: Began, Covered, CardShown (audio-dialogue's press-roller cue), Released, Overrun, Stale, reveal. */
    FTNWKOnCoverEvent OnCoverEvent;

    /** One record per released token, for US-QA-01 telemetry. */
    FTNWKOnCoverRecorded OnCoverRecorded;

    /** The last 64 released covers. */
    const TArray<FTNWKCoverRecord>& GetRecentRecords() const { return RecentRecords; }

    /** State for the debug overlay and `TNWK.Cover.Dump`. */
    void GetDebugLines(TArray<FString>& OutLines) const;

private:
    struct FActiveNotice
    {
        FTNWKCoverToken Token;
        FTNWKNoticeRequest Request;
        FTNWKOnNoticeAnswered Callback;
        double CoveredAt = -1.0;
    };

    bool TickCover(float DeltaSeconds);
    void EnsureTicking();
    bool EnsurePresentation();
    void TearDownPresentation();
    FTNWKCoverFrame BuildFrame(double Now);
    void PushPresentation(double Now);
    void ApplyWorldRendering(bool bForceRestore);
    void FlushEvents();
    TSharedRef<SWidget> BuildContent(const FTNWKCoverCard& Card, FTNWKCoverToken Token);
    void HandleNoticeAnswer(FTNWKCoverToken Token, ETNWKNoticeAnswer Answer);
    bool IsNoticeArmed() const;
    void TakeInputForNotice();
    void RestoreInput();
    void ResolveStyle();
    double NowSeconds() const;

    FTNWKCoverStack Stack;

    UPROPERTY(Transient)
    TObjectPtr<UTNWKCoverStyle> Style;

    UPROPERTY(Transient)
    TObjectPtr<UTNWKChapterTitles> ChapterTitles;

    /** Keeps loaded font assets alive while Slate font infos point at them. */
    UPROPERTY(Transient)
    TArray<TObjectPtr<UObject>> LoadedFonts;

    TSharedPtr<FTNWKCoverVisuals> Visuals;
    TSharedPtr<FTNWKCoverPresentState, ESPMode::ThreadSafe> PresentState;
    TSharedPtr<STNWKCoverOverlay> Overlay;
    TSharedPtr<STNWKNoticeScreen> NoticeWidget;
    TWeakObjectPtr<UGameViewportClient> OverlayViewport;

    FTSTicker::FDelegateHandle TickerHandle;
    FDelegateHandle BackBufferHandle;

    TOptional<FActiveNotice> ActiveNotice;
    TArray<FTNWKCoverRecord> RecentRecords;

    uint32 ShownRevision = MAX_uint32;
    uint64 SimulatedSerial = 0;
    float LastPushedAlpha = 0.0f;
    double OpaqueRequestedSince = -1.0;
    bool bPresentFallback = false;
    bool bSimulatedPresentation = false;
    bool bWorldRenderingSuspended = false;
    bool bSavedDisableWorldRendering = false;
    bool bInputTaken = false;
    bool bSavedShowMouseCursor = false;
    bool bReducedMotion = false;
    bool bContentNoticesEnabled = true;
};
