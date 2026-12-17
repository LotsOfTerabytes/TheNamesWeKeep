// The Names We Keep: unofficial fan concept. World-free core of the conversation director (US-AUD-03, D-CH-05).
#pragma once

#include "CoreMinimal.h"
#include "Containers/ArrayView.h"
#include "Conversation/TNWKConversationTypes.h"
#include "Conversation/TNWKLineSource.h"
#include "Conversation/TNWKVoiceBackend.h"
#include "Delegates/Delegate.h"
#include "Math/RandomStream.h"
#include "Misc/TVariant.h"
#include "Templates/Function.h"
#include "Templates/SharedPointer.h"

DECLARE_MULTICAST_DELEGATE_OneParam(FTNWKOnLineEventNative, const FTNWKLineEvent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FTNWKOnSubtitleEventNative, const FTNWKSubtitleEvent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FTNWKOnChoiceOfferedNative, const FTNWKChoiceOfferedEvent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FTNWKOnChoiceResolvedNative, const FTNWKChoiceResolvedEvent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FTNWKOnInterruptedNative, const FTNWKInterruptEvent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FTNWKOnResumedNative, const FTNWKResumeEvent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FTNWKOnConversationEndedNative, const FTNWKConversationEndEvent&);
DECLARE_MULTICAST_DELEGATE_OneParam(FTNWKOnGazeRequestNative, const FTNWKGazeRequest&);

/**
 * The scheduling core of `UTNWKConversationDirector`. It owns no UObjects and reads time only from `Tick`, so the
 * automation tests drive it headless with `FTNWKStubVoiceBackend` and a fixed step.
 *
 * Model (CHARACTER_PIPELINE_REQUIREMENTS.md section 6): a conversation is ordered beats of lines. One live line
 * per speaker across all conversations; a higher priority class sharing a participant interrupts a lower one, and
 * an equal class waits for the earlier one. An interrupted line stops at the next phrase mark within the stop
 * window, else at the next word boundary, with a short fade (DLG-02). When every source has cleared and the resume
 * delay has passed, the interrupted speaker says one of their own unused bridge lines and the unfinished beat
 * replays from its first line; completed beats never replay (DLG-03).
 *
 * Events are queued while the core works and broadcast at the end of `Tick` or of the public call that caused
 * them, so a listener may call back into the director safely. Steady-state ticking allocates nothing: slots, the
 * event queue and the threat list are reserved up front.
 *
 * US-AUD-04 plugs in through the same core: focus and ducking read `GetProgress` and the line events; riding talk
 * supplies a locator and calls `Interrupt` and `Resume` with `OutOfRange`; barks start at `Bark` priority with the
 * `Abandon` resume rule and are refused, never queued, while a participant is claimed.
 */
class TNWKAUDIO_API FTNWKConversationScheduler final : public ITNWKVoiceEventSink
{
public:
    explicit FTNWKConversationScheduler(const FTNWKConversationDirectorTuning& InTuning = FTNWKConversationDirectorTuning());
    virtual ~FTNWKConversationScheduler() override;

    FTNWKConversationScheduler(const FTNWKConversationScheduler&) = delete;
    FTNWKConversationScheduler& operator=(const FTNWKConversationScheduler&) = delete;

    // Wiring. Pointers are non-owning and must outlive the scheduler or be cleared first.
    void SetBackend(TSharedPtr<ITNWKVoiceBackend> InBackend);
    void SetLineSource(const ITNWKLineSource* InLineSource) { LineSource = InLineSource; }
    void SetConditionEvaluator(const ITNWKLineConditionEvaluator* InEvaluator) { ConditionEvaluator = InEvaluator; }
    void SetParticipantLocator(const ITNWKParticipantLocator* InLocator) { Locator = InLocator; }
    /** Capacity only grows; call between frames. */
    void SetTuning(const FTNWKConversationDirectorTuning& InTuning);
    const FTNWKConversationDirectorTuning& GetTuning() const { return Tuning; }

    // The conversation director API (backlog contracts table).
    FTNWKConversationHandle Start(const TSharedRef<const FTNWKConversationDefinition>& Definition, const FTNWKConversationStartParams& Params);
    bool Interrupt(FTNWKConversationHandle Handle, ETNWKInterruptSource Source);
    bool Resume(FTNWKConversationHandle Handle, ETNWKInterruptSource Source);
    bool Stop(FTNWKConversationHandle Handle);
    bool SelectChoice(FTNWKConversationHandle Handle, int32 OptionIndex);
    bool GetProgress(FTNWKConversationHandle Handle, FTNWKConversationProgress& OutProgress) const;
    bool IsLive(FTNWKConversationHandle Handle) const;

    /**
     * Moves a conversation to `LineId` when a scene is skipped (US-CIN-03: a choice is never skipped, so the
     * conversation holding it is moved to its resume line instead of being stopped). The rules match resumption:
     * - Forward only, along the beat path from the current beat (`NextBeat` links, else the following beat). A
     *   completed beat is never replayed; any line of the current, unfinished beat may be the target.
     * - Never past a choice: refused while a choice is offered or pending, or if a beat before the target on the
     *   path carries a choice. The target beat's own choice is offered after its lines as usual.
     * - The playing line stops at once with the stop fade (the skip happens under the scene's cut) and ends with
     *   `ETNWKLineEndReason::Stopped`. A seek is not an interruption: no `OnInterrupted`, no source is added.
     * - Skipped lines do not count as played; beats passed over set `LastCompletedBeat`.
     * - No bridge is owed for what came before the seek, because the listener skipped it. Once a line after the
     *   seek has been heard, a later interruption owes that speaker's own bridge as usual, and an unfinished target
     *   beat replays from the seek line, not from the beat's first line, which was never heard.
     * - Interruption sources still held stay held; the conversation continues at `LineId` once they clear.
     * Returns false and changes nothing when the line is not reachable under these rules.
     */
    bool SeekToLine(FTNWKConversationHandle Handle, FName LineId);

    /** See `ITNWKConversationDirector::BeginThreat` for the contract ai-behaviour follows. */
    void BeginThreat(FName ThreatId, TConstArrayView<FName> Participants);
    /** See `ITNWKConversationDirector::EndThreat`. */
    void EndThreat(FName ThreatId);
    bool IsThreatActive(FName ThreatId) const;

    /** DLG-08: an authored look always wins over system gaze for that participant until cleared. */
    void SetAuthoredGaze(FName Participant, FName LookAt);
    void ClearAuthoredGaze(FName Participant);

    void Tick(float DeltaSeconds);

    double GetTime() const { return Now; }
    int32 GetLiveCount() const;
    /** Calls the visitor for each live conversation (debug overlay, focus). */
    void ForEachLive(TFunctionRef<void(const FTNWKConversationProgress&)> Visitor) const;

    /**
     * DLG-02 stop rule from play position `Position`: the first phrase mark within `Window`, else the first word
     * boundary at or after `Position` (inside the window, or the end of the current word), else the line's end.
     */
    static float FindStopPosition(TConstArrayView<float> PhraseMarks, TConstArrayView<float> WordBoundaries,
        float DurationSeconds, float Position, float Window);

    // ITNWKVoiceEventSink
    virtual void OnVoiceStarted(FTNWKVoiceId Voice) override;
    virtual void OnVoiceFinished(FTNWKVoiceId Voice, ETNWKVoiceEndReason Reason, float EndPositionSeconds) override;

    FTNWKOnLineEventNative OnLineStarted;
    FTNWKOnLineEventNative OnLineEnded;
    FTNWKOnSubtitleEventNative OnSubtitle;
    FTNWKOnChoiceOfferedNative OnChoiceOffered;
    FTNWKOnChoiceResolvedNative OnChoiceResolved;
    FTNWKOnInterruptedNative OnInterrupted;
    FTNWKOnResumedNative OnResumed;
    FTNWKOnConversationEndedNative OnEnded;
    FTNWKOnGazeRequestNative OnGazeRequested;

private:
    struct FSlot
    {
        TSharedPtr<const FTNWKConversationDefinition> Definition;
        FTNWKConversationStartParams Params;
        FRandomStream Random;
        TArray<FName, TInlineAllocator<16>> UsedBridges;
        FName VoiceLineId;
        FName VoiceSpeaker;
        FName BridgeSpeaker;
        FName PendingOptionLine;
        double NextActionTime = 0.0;
        double ResumeNotBefore = 0.0;
        double VoiceStartTime = 0.0;
        double ChoiceOfferedAt = 0.0;
        uint64 StartOrder = 0;
        FTNWKVoiceId Voice = TNWKInvalidVoiceId;
        int32 Serial = 0;
        int32 CurrentBeat = 0;
        int32 LineInBeat = 0;
        /** Line the current beat was entered at: 0, or the seek target. An unfinished beat replays from here. */
        int32 BeatEntryLine = 0;
        int32 LastCompletedBeat = INDEX_NONE;
        int32 ChoiceBeat = INDEX_NONE;
        int32 LinesPlayed = 0;
        int32 BridgesUsed = 0;
        int32 ActiveSources = 0;
        ETNWKConversationState State = ETNWKConversationState::Inactive;
        ETNWKLineKind VoiceKind = ETNWKLineKind::Beat;
        ETNWKInterruptSource LastSource = ETNWKInterruptSource::Threat;
        bool bInUse = false;
        bool bVoiceStarted = false;
        bool bAnyLineStarted = false;
        bool bChoicePending = false;
    };

    struct FActiveThreat
    {
        FName ThreatId;
        TArray<FName> Participants;
    };

    enum class EEventKind : uint8
    {
        LineStarted,
        LineEnded,
        Subtitle,
        ChoiceOffered,
        ChoiceResolved,
        Interrupted,
        Resumed,
        Ended,
        Gaze
    };

    using FEventPayload = TVariant<FTNWKLineEvent, FTNWKSubtitleEvent, FTNWKChoiceOfferedEvent, FTNWKChoiceResolvedEvent,
        FTNWKInterruptEvent, FTNWKResumeEvent, FTNWKConversationEndEvent, FTNWKGazeRequest>;

    struct FQueuedEvent
    {
        EEventKind Kind = EEventKind::LineStarted;
        FEventPayload Payload;
    };

    int32 ResolveSlot(FTNWKConversationHandle Handle) const;
    FTNWKConversationHandle MakeHandle(int32 SlotIndex) const;
    const FTNWKLineRecord* FindLine(FName LineId) const;
    bool IsConditionMet(FName ConditionId) const;
    bool IsSpeakerBusy(FName Speaker, int32 ExceptSlot) const;
    bool AnyThreatAffects(const FSlot& Slot) const;
    bool CanThreatInterrupt(const FSlot& Slot) const;
    float EffectiveChoiceTimeout(const FSlot& Slot, const FTNWKConversationChoice& Choice) const;

    void AdvanceSlot(int32 SlotIndex);
    void PlayNext(int32 SlotIndex);
    /** Marks the current beat complete. Returns true if progress halts for a choice. */
    bool CompleteBeat(int32 SlotIndex, bool bOfferChoiceNow);
    void GoToBeat(FSlot& Slot, int32 BeatIndex);
    void OfferChoice(int32 SlotIndex);
    bool ResolveChoice(int32 SlotIndex, int32 OptionIndex, bool bTimedOut);
    bool StartVoice(int32 SlotIndex, const FTNWKLineRecord& Line, ETNWKLineKind Kind);
    void ApplyLineOutcome(FSlot& Slot, ETNWKLineKind Kind, bool bDelivered);
    bool InterruptSlot(int32 SlotIndex, ETNWKInterruptSource Source);
    bool ResumeSlot(int32 SlotIndex, ETNWKInterruptSource Source);
    void EnterInterrupted(FSlot& Slot);
    void BeginResume(int32 SlotIndex);
    FName NextSpeaker(const FSlot& Slot) const;
    const FTNWKLineRecord* SelectBridge(FSlot& Slot, FName Speaker) const;
    void EndConversation(int32 SlotIndex, ETNWKConversationEndReason Reason);
    void RecomputeBlocking();
    void UpdateRanges();
    void EmitLineStarted(int32 SlotIndex, const FTNWKLineRecord& Line);
    /** Stops the slot's voice now and, if it was audible, queues `OnLineEnded` with `Stopped`. */
    void CutVoice(int32 SlotIndex);
    void FillProgress(int32 SlotIndex, FTNWKConversationProgress& OutProgress) const;

    template <typename EventType>
    void QueueEvent(EEventKind Kind, const EventType& Event);
    void FlushEvents();
    void FlushIfIdle();

    FTNWKConversationDirectorTuning Tuning;
    TSharedPtr<ITNWKVoiceBackend> Backend;
    const ITNWKLineSource* LineSource = nullptr;
    const ITNWKLineConditionEvaluator* ConditionEvaluator = nullptr;
    const ITNWKParticipantLocator* Locator = nullptr;

    TArray<FSlot> Slots;
    TArray<FQueuedEvent> PendingEvents;
    TArray<FActiveThreat> Threats;
    TMap<FName, FName> AuthoredGaze;

    double Now = 0.0;
    float ScheduleAccumulator = 0.f;
    uint64 NextStartOrder = 1;
    bool bInTick = false;
    bool bFlushing = false;
};
