#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "TNWKGameInstanceSubsystem.h"
#include "Subtitles/TNWKSubtitleModel.h"
#include "Subtitles/TNWKSubtitleTypes.h"
#include "TNWKSubtitleSubsystem.generated.h"

class STNWKSubtitleOverlay;
class UGameViewportClient;
class UTNWKConversationDirector;
class UWorld;
struct FActorsInitializedParams;
struct FTNWKCoverVisuals;

/**
 * Subtitles, captions and dialogue choices (US-UI-02; DLG-11, DLG-14).
 *
 * Renders what the conversation director (US-AUD-03) reports and nothing else: a line is subtitled only between its
 * start and end events, and a choice returns only its option index to the director, which calls the mission
 * runtime. This subsystem never writes story state.
 *
 * Wiring: it binds itself to each game world's UTNWKConversationDirector when the world's actors are initialised,
 * and unbinds when the world begins tearing down. BindToDirector is public for tests and for wiring that creates
 * the director later. Captions have no director event yet; the audio side calls ShowCaption.
 *
 * Drawn above the cover screens (Z order 1000 against the cover's 900), so subtitles stay readable over a fade or
 * a chapter card. Subtitles and captions are on by default; the setting controls live in US-UI-05.
 */
UCLASS()
class TNWKUI_API UTNWKSubtitleSubsystem final : public UTNWKGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    /** Above UTNWKCoverSubsystem::ViewportZOrder (900). */
    static constexpr int32 ViewportZOrder = 1000;

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    /** Binds to a director's line, choice and end events. Replaces any earlier binding. Null unbinds. */
    void BindToDirector(UTNWKConversationDirector* Director);
    void UnbindDirector();
    bool IsBoundToDirector() const;

    // Event entry points. The director binding calls these; tests and other sources may too.
    void HandleLineStarted(const FTNWKSubtitleLine& Line);
    void HandleLineEnded(int64 ConversationKey, FName LineId, ETNWKSubtitleLineEnd Reason);
    void HandleConversationEnded(int64 ConversationKey);

    /** A story-critical sound (DLG-14). Text comes from the line database by caption ID; brackets are added here. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Subtitles")
    void ClearCaptions();
    void ShowCaption(FName CaptionId, const FText& Text, float DurationSeconds);

    /**
     * Opens the choice panel. At most three options are shown (extras are dropped and logged, DLG-11). There is never
     * a visible timer; a timeout in C2_05, C6_01 or C6_05 is logged as an error. OnConfirmed fires once.
     */
    void OfferChoice(const FTNWKChoiceRequest& Request, FTNWKOnChoiceConfirmed OnConfirmed);

    /** The director resolved the choice (or the conversation ended). */
    void CloseChoice(int64 ConversationKey);

    bool IsChoiceOpen() const { return ActiveChoice.IsSet(); }
    int32 GetSelectedChoiceRow() const;

    /** For the input layer (US-ENG-05) when the panel does not hold Slate focus. */
    void MoveChoiceSelection(int32 Delta, bool bFromNavigation = true);
    void ConfirmChoice();
    void ConfirmChoiceRow(int32 Row);

    // Settings (defaults set here; the controls are in US-UI-05).
    UFUNCTION(BlueprintCallable, Category = "TNWK|Subtitles")
    void SetSubtitlesEnabled(bool bEnabled);

    UFUNCTION(BlueprintCallable, Category = "TNWK|Subtitles")
    void SetCaptionsEnabled(bool bEnabled);

    UFUNCTION(BlueprintCallable, Category = "TNWK|Subtitles")
    void SetSubtitleSize(ETNWKSubtitleSize Size);

    UFUNCTION(BlueprintCallable, Category = "TNWK|Subtitles")
    void SetScrimOpacity(ETNWKSubtitleScrim Opacity);

    /** Raise the scrim to at least 85% over bright frames (snow in C5_02, the July cell in C6_05). UTNWKScrimGovernor will drive this. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Subtitles")
    void SetScrimRaised(bool bRaised);

    /** DLG-05: also subtitle the nearest out-of-focus conversation. Off by default. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Subtitles")
    void SetShowBackgroundConversation(bool bEnabled);

    UFUNCTION(BlueprintCallable, Category = "TNWK|Subtitles")
    void SetWideHudMargin(bool bWide);

    /** The keys bound to Use: they answer a choice too, beside Enter and Cross. */
    void SetUseKeys(const TArray<FKey>& Keys) { UseKeys = Keys; }

    UFUNCTION(BlueprintPure, Category = "TNWK|Subtitles")
    bool AreSubtitlesEnabled() const { return Model.AreSubtitlesEnabled(); }

    UFUNCTION(BlueprintPure, Category = "TNWK|Subtitles")
    bool AreCaptionsEnabled() const { return Model.AreCaptionsEnabled(); }

    const FTNWKSubtitleModel& GetModel() const { return Model; }

    /** The conversation key used for a director handle: Index in the high 32 bits, Serial in the low. */
    static int64 MakeConversationKey(int32 HandleIndex, int32 HandleSerial);

private:
    struct FActiveChoice
    {
        FTNWKChoiceRequest Request;
        FTNWKOnChoiceConfirmed OnConfirmed;
        int32 Selected = 0;
        int32 ConfirmedRow = INDEX_NONE;
        double ConfirmedAt = -1.0;
        double CloseAt = -1.0;
        bool bFromNavigation = false;
    };

    void OnWorldActorsInitialized(const FActorsInitializedParams& Params);
    void OnWorldBeginTearDown(UWorld* World);

    bool TickSubtitles(float DeltaSeconds);
    void EnsureTicking();
    bool EnsureOverlay();
    void RemoveOverlay();
    void PushCards();
    void PushChoice();
    void PushSelection();
    void FinishCloseChoice();
    float CurrentScrimAlpha() const;
    double NowSeconds() const;

    FTNWKSubtitleModel Model;
    TOptional<FActiveChoice> ActiveChoice;
    TArray<FKey> UseKeys = { EKeys::E };

    TSharedPtr<FTNWKCoverVisuals> Visuals;
    TSharedPtr<STNWKSubtitleOverlay> Overlay;
    TWeakObjectPtr<UGameViewportClient> OverlayViewport;

    TWeakObjectPtr<UTNWKConversationDirector> BoundDirector;
    TWeakObjectPtr<UWorld> BoundWorld;
    FDelegateHandle SubtitleHandle;
    FDelegateHandle LineEndedHandle;
    FDelegateHandle ChoiceOfferedHandle;
    FDelegateHandle ChoiceResolvedHandle;
    FDelegateHandle ConversationEndedHandle;
    FDelegateHandle WorldActorsHandle;
    FDelegateHandle WorldTearDownHandle;

    FTSTicker::FDelegateHandle TickerHandle;
    uint32 PushedRevision = MAX_uint32;
    ETNWKSubtitleScrim ScrimSetting = ETNWKSubtitleScrim::Percent74;
    bool bScrimRaised = false;
    bool bFocusTaken = false;
    bool bInWorldTearDown = false;
};
