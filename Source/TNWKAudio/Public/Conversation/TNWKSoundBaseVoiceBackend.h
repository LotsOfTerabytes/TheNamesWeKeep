// The Names We Keep: unofficial fan concept. Prototype voice backend on engine audio components (US-AUD-03).
#pragma once

#include "CoreMinimal.h"
#include "Conversation/TNWKVoiceBackend.h"
#include "Engine/StreamableManager.h"
#include "UObject/GCObject.h"
#include "UObject/ObjectPtr.h"

class UAudioComponent;
class UWorld;

/**
 * Plays lines as `USoundBase` assets through `UGameplayStatics` until the Wwise backend lands (D-CH-06 Proposed).
 * The line's data duration is the clock, so subtitles and stops match the stub exactly; a line with no sound
 * (unrecorded, or a headless run without an audio device) plays as a timed silent voice. Prototype only: a sound
 * that was not prefetched loads synchronously, and play position is elapsed time, not the decoder's position.
 */
class TNWKAUDIO_API FTNWKSoundBaseVoiceBackend final : public ITNWKVoiceBackend, public FGCObject
{
public:
    explicit FTNWKSoundBaseVoiceBackend(UWorld* InWorld);

    virtual void SetEventSink(ITNWKVoiceEventSink* InSink) override { Sink = InSink; }
    virtual FTNWKVoiceId Play(const FTNWKVoicePlayRequest& Request) override;
    virtual void ScheduleStop(FTNWKVoiceId Voice, float AtPositionSeconds, float FadeSeconds) override;
    virtual void StopNow(FTNWKVoiceId Voice, float FadeSeconds) override;
    virtual float GetPlaybackPosition(FTNWKVoiceId Voice) const override;
    virtual void Prefetch(FName LineId, const TSoftObjectPtr<USoundBase>& Sound) override;
    virtual void Tick(float DeltaSeconds) override;

    virtual void AddReferencedObjects(FReferenceCollector& Collector) override;
    virtual FString GetReferencerName() const override { return TEXT("FTNWKSoundBaseVoiceBackend"); }

private:
    struct FVoice
    {
        FTNWKVoiceId Id = TNWKInvalidVoiceId;
        TObjectPtr<UAudioComponent> Component;
        float Duration = 0.f;
        float Position = 0.f;
        float StopAt = -1.f;
        float Fade = 0.f;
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

    void Finish(FVoice& Voice, ETNWKVoiceEndReason Reason, float Position, bool bFadeComponent);
    FVoice* FindVoice(FTNWKVoiceId Voice);
    const FVoice* FindVoice(FTNWKVoiceId Voice) const;

    TWeakObjectPtr<UWorld> World;
    ITNWKVoiceEventSink* Sink = nullptr;
    TArray<FVoice> Voices;
    TArray<FPendingCallback> Pending;
    FStreamableManager Streamable;
    TMap<FName, TSharedPtr<FStreamableHandle>> PrefetchHandles;
    FTNWKVoiceId NextId = 1;
};
