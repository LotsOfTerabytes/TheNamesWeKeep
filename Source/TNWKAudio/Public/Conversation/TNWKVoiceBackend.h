// The Names We Keep: unofficial fan concept. Voice playback seam for the conversation director (US-AUD-03).
#pragma once

#include "CoreMinimal.h"
#include "Conversation/TNWKConversationTypes.h"
#include "UObject/SoftObjectPtr.h"
#include "UObject/WeakObjectPtrTemplates.h"

class AActor;
class USoundBase;

/** Backend voice handle. Zero is never a valid voice. */
using FTNWKVoiceId = uint32;
constexpr FTNWKVoiceId TNWKInvalidVoiceId = 0;

enum class ETNWKVoiceEndReason : uint8
{
    /** Played to the end of the line. */
    Completed,
    /** Stopped by `ScheduleStop` or `StopNow`. */
    Stopped,
    /** The backend could not play it (missing audio, no device). The director treats it as delivered. */
    Failed
};

/** Everything a backend needs to play one line. Built by the director; never kept past `Play`. */
struct FTNWKVoicePlayRequest
{
    FName LineId;
    FName Speaker;
    ETNWKLineDelivery Delivery = ETNWKLineDelivery::Spoken;
    float DurationSeconds = 0.f;
    TSoftObjectPtr<USoundBase> Sound;
    /** Speaker's emitter for 3D placement; null plays 2D. */
    TWeakObjectPtr<AActor> Emitter;
};

/** Receives voice timing on the game thread. Backends call it only from inside their own `Tick`. */
class ITNWKVoiceEventSink
{
public:
    virtual ~ITNWKVoiceEventSink() = default;

    /** Audio is audible from this tick; subtitles and gaze start here. */
    virtual void OnVoiceStarted(FTNWKVoiceId Voice) = 0;

    /** The voice has ended; `EndPositionSeconds` is where it stopped. */
    virtual void OnVoiceFinished(FTNWKVoiceId Voice, ETNWKVoiceEndReason Reason, float EndPositionSeconds) = 0;
};

/**
 * Voice playback behind the director. Only backends include middleware headers (US-AUD-01). Implementations:
 * `FTNWKStubVoiceBackend` (timed silent voices for tests), `FTNWKSoundBaseVoiceBackend` (prototype), and later a
 * Wwise backend (D-CH-06, Proposed) that marshals marker and end callbacks from the audio thread into `Tick`.
 *
 * Rules: every call is on the game thread; callbacks are never made synchronously from `Play`, `ScheduleStop` or
 * `StopNow`, only from `Tick`; a stop fades over the given time and never lands mid-word because the director
 * chooses the position.
 */
class ITNWKVoiceBackend
{
public:
    virtual ~ITNWKVoiceBackend() = default;

    virtual void SetEventSink(ITNWKVoiceEventSink* Sink) = 0;

    /** Queues a voice. Returns `TNWKInvalidVoiceId` on failure. `OnVoiceStarted` follows on a later `Tick`. */
    virtual FTNWKVoiceId Play(const FTNWKVoicePlayRequest& Request) = 0;

    /** Stops the voice when playback reaches `AtPositionSeconds`, fading over `FadeSeconds`. */
    virtual void ScheduleStop(FTNWKVoiceId Voice, float AtPositionSeconds, float FadeSeconds) = 0;

    /** Stops at once (used only for voices not yet audible, or when a conversation is torn down). */
    virtual void StopNow(FTNWKVoiceId Voice, float FadeSeconds) = 0;

    /** Seconds into the line, or a negative value when unknown. */
    virtual float GetPlaybackPosition(FTNWKVoiceId Voice) const = 0;

    /** Warms the stream for a line about to be needed (250 ms prefetch target, US-AUD-01). */
    virtual void Prefetch(FName LineId, const TSoftObjectPtr<USoundBase>& Sound) {}

    /** Advances timing and delivers queued callbacks to the sink. */
    virtual void Tick(float DeltaSeconds) = 0;
};
