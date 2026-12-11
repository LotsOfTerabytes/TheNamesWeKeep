// The Names We Keep: unofficial fan concept. Silent, deterministic voice backend for headless tests (US-AUD-03).
#pragma once

#include "CoreMinimal.h"
#include "Conversation/TNWKVoiceBackend.h"

/** One voice as the stub played it, for test assertions. Times are on the stub's own clock. */
struct FTNWKStubVoiceRecord
{
    FTNWKVoiceId Voice = TNWKInvalidVoiceId;
    FName LineId;
    FName Speaker;
    float DurationSeconds = 0.f;
    /** Clock time when it became audible, or -1 if it never did. */
    double StartTime = -1.0;
    /** Clock time when it ended, or -1 while playing. */
    double EndTime = -1.0;
    float EndPositionSeconds = 0.f;
    ETNWKVoiceEndReason Reason = ETNWKVoiceEndReason::Completed;
    bool bFinished = false;
};

/**
 * Plays timed silent voices: a voice becomes audible on the first `Tick` after `Play`, advances by each tick's
 * delta, and ends at its scheduled stop or its duration. Keeps a full history for tests. No audio device needed.
 */
class TNWKAUDIO_API FTNWKStubVoiceBackend final : public ITNWKVoiceBackend
{
public:
    FTNWKStubVoiceBackend();

    virtual void SetEventSink(ITNWKVoiceEventSink* InSink) override { Sink = InSink; }
    virtual FTNWKVoiceId Play(const FTNWKVoicePlayRequest& Request) override;
    virtual void ScheduleStop(FTNWKVoiceId Voice, float AtPositionSeconds, float FadeSeconds) override;
    virtual void StopNow(FTNWKVoiceId Voice, float FadeSeconds) override;
    virtual float GetPlaybackPosition(FTNWKVoiceId Voice) const override;
    virtual void Prefetch(FName LineId, const TSoftObjectPtr<USoundBase>& Sound) override { ++PrefetchCount; }
    virtual void Tick(float DeltaSeconds) override;

    const TArray<FTNWKStubVoiceRecord>& GetHistory() const { return History; }
    const FTNWKStubVoiceRecord* FindRecord(FTNWKVoiceId Voice) const;
    int32 GetActiveVoiceCount() const { return Voices.Num(); }
    int32 GetPrefetchCount() const { return PrefetchCount; }
    double GetTime() const { return Time; }

private:
    struct FVoice
    {
        FTNWKVoiceId Id = TNWKInvalidVoiceId;
        int32 HistoryIndex = INDEX_NONE;
        float Duration = 0.f;
        float Position = 0.f;
        float StopAt = -1.f;
        bool bStarted = false;
        bool bCancelled = false;
        bool bFinished = false;
    };

    struct FPendingCallback
    {
        FTNWKVoiceId Voice = TNWKInvalidVoiceId;
        ETNWKVoiceEndReason Reason = ETNWKVoiceEndReason::Completed;
        float Position = 0.f;
        bool bFinished = false;
    };

    void Finish(FVoice& Voice, ETNWKVoiceEndReason Reason, float Position);
    FVoice* FindVoice(FTNWKVoiceId Voice);
    const FVoice* FindVoice(FTNWKVoiceId Voice) const;

    TArray<FVoice> Voices;
    TArray<FPendingCallback> Pending;
    TArray<FTNWKStubVoiceRecord> History;
    ITNWKVoiceEventSink* Sink = nullptr;
    FTNWKVoiceId NextId = 1;
    double Time = 0.0;
    int32 PrefetchCount = 0;
};
