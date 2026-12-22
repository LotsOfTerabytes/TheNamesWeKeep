// The Names We Keep: unofficial fan concept.
#include "Conversation/TNWKSoundBaseVoiceBackend.h"

#include "HAL/IConsoleManager.h"

#include "Components/AudioComponent.h"
#include "Components/SceneComponent.h"
#include "Conversation/TNWKDialogueLog.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace TNWKSoundBaseBackend
{
    /** Prefetch handles kept alive; beyond this the oldest set is released (prototype bound). */
    constexpr int32 MaxPrefetchHandles = 256;
}

static TAutoConsoleVariable<float> CVarVoiceVolume(TEXT("tnwk.Dialogue.VoiceVolume"), 1.0f, TEXT("Loudness of spoken lines, 0 to 1. Lines keep their length when silent."));

FTNWKSoundBaseVoiceBackend::FTNWKSoundBaseVoiceBackend(UWorld* InWorld)
    : World(InWorld)
{
    Voices.Reserve(32);
    Pending.Reserve(64);
}

FTNWKVoiceId FTNWKSoundBaseVoiceBackend::Play(const FTNWKVoicePlayRequest& Request)
{
    USoundBase* Sound = Request.Sound.Get();
    if (Sound == nullptr && !Request.Sound.IsNull())
    {
        UE_LOG(LogTNWKDialogue, Warning, TEXT("Voice %s was not prefetched; loading synchronously (prototype backend)."),
            *Request.LineId.ToString());
        Sound = Request.Sound.LoadSynchronous();
    }

    UAudioComponent* Component = nullptr;
    UWorld* PlayWorld = World.Get();
    const float Loudness = CVarVoiceVolume.GetValueOnGameThread();
    if (Sound != nullptr && PlayWorld != nullptr && Loudness > 0.0f)
    {
        AActor* Emitter = Request.Emitter.Get();
        if (Emitter != nullptr && Emitter->GetRootComponent() != nullptr)
        {
            Component = UGameplayStatics::SpawnSoundAttached(Sound, Emitter->GetRootComponent(), NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, false, Loudness);
        }
        else
        {
            Component = UGameplayStatics::SpawnSound2D(PlayWorld, Sound, Loudness);
        }
    }

    FVoice& Voice = Voices.AddDefaulted_GetRef();
    Voice.Id = NextId++;
    if (NextId == TNWKInvalidVoiceId)
    {
        NextId = 1;
    }
    Voice.Component = Component;
    Voice.Duration = Request.DurationSeconds;
    if (Voice.Duration <= 0.f && Sound != nullptr)
    {
        const float SoundDuration = Sound->GetDuration();
        Voice.Duration = SoundDuration < INDEFINITELY_LOOPING_DURATION ? SoundDuration : 0.f;
    }
    if (Voice.Duration <= 0.f)
    {
        UE_LOG(LogTNWKDialogue, Warning, TEXT("Voice %s has no duration; it will end at once."), *Request.LineId.ToString());
    }
    return Voice.Id;
}

void FTNWKSoundBaseVoiceBackend::ScheduleStop(FTNWKVoiceId VoiceId, float AtPositionSeconds, float FadeSeconds)
{
    if (FVoice* Voice = FindVoice(VoiceId))
    {
        Voice->StopAt = FMath::Max(AtPositionSeconds, Voice->Position);
        Voice->Fade = FadeSeconds;
    }
}

void FTNWKSoundBaseVoiceBackend::StopNow(FTNWKVoiceId VoiceId, float FadeSeconds)
{
    if (FVoice* Voice = FindVoice(VoiceId))
    {
        Voice->bCancelled = true;
        Voice->Fade = FadeSeconds;
    }
}

float FTNWKSoundBaseVoiceBackend::GetPlaybackPosition(FTNWKVoiceId VoiceId) const
{
    const FVoice* Voice = FindVoice(VoiceId);
    return Voice ? Voice->Position : -1.f;
}

void FTNWKSoundBaseVoiceBackend::Prefetch(FName LineId, const TSoftObjectPtr<USoundBase>& Sound)
{
    if (Sound.IsNull() || Sound.IsValid() || PrefetchHandles.Contains(LineId))
    {
        return;
    }
    if (PrefetchHandles.Num() >= TNWKSoundBaseBackend::MaxPrefetchHandles)
    {
        PrefetchHandles.Reset();
    }
    PrefetchHandles.Add(LineId, Streamable.RequestAsyncLoad(Sound.ToSoftObjectPath()));
}

void FTNWKSoundBaseVoiceBackend::Tick(float DeltaSeconds)
{
    DeltaSeconds = FMath::Max(DeltaSeconds, 0.f);
    for (FVoice& Voice : Voices)
    {
        if (Voice.bCancelled)
        {
            Finish(Voice, ETNWKVoiceEndReason::Stopped, Voice.Position, true);
            continue;
        }
        if (!Voice.bStarted)
        {
            Voice.bStarted = true;
            FPendingCallback& Callback = Pending.AddDefaulted_GetRef();
            Callback.Voice = Voice.Id;
            continue;
        }

        Voice.Position += DeltaSeconds;
        if (Voice.StopAt >= 0.f && Voice.StopAt < Voice.Duration && Voice.Position >= Voice.StopAt)
        {
            Finish(Voice, ETNWKVoiceEndReason::Stopped, Voice.StopAt, true);
        }
        else if (Voice.Position >= Voice.Duration)
        {
            // Data duration is the clock; any tail left in the asset plays out and the component auto-destroys.
            Finish(Voice, ETNWKVoiceEndReason::Completed, Voice.Duration, false);
        }
    }

    Voices.RemoveAll([](const FVoice& Voice) { return Voice.bFinished; });

    for (int32 Index = 0; Index < Pending.Num(); ++Index)
    {
        const FPendingCallback Callback = Pending[Index];
        if (Sink == nullptr)
        {
            continue;
        }
        if (Callback.bFinished)
        {
            Sink->OnVoiceFinished(Callback.Voice, Callback.Reason, Callback.Position);
        }
        else
        {
            Sink->OnVoiceStarted(Callback.Voice);
        }
    }
    Pending.Reset();
}

void FTNWKSoundBaseVoiceBackend::AddReferencedObjects(FReferenceCollector& Collector)
{
    for (FVoice& Voice : Voices)
    {
        Collector.AddReferencedObject(Voice.Component);
    }
}

void FTNWKSoundBaseVoiceBackend::Finish(FVoice& Voice, ETNWKVoiceEndReason Reason, float Position, bool bFadeComponent)
{
    Voice.bFinished = true;
    if (bFadeComponent && Voice.Component != nullptr && IsValid(Voice.Component))
    {
        Voice.Component->FadeOut(Voice.Fade, 0.f);
    }
    Voice.Component = nullptr;

    FPendingCallback& Callback = Pending.AddDefaulted_GetRef();
    Callback.Voice = Voice.Id;
    Callback.Reason = Reason;
    Callback.Position = Position;
    Callback.bFinished = true;
}

FTNWKSoundBaseVoiceBackend::FVoice* FTNWKSoundBaseVoiceBackend::FindVoice(FTNWKVoiceId VoiceId)
{
    return Voices.FindByPredicate([VoiceId](const FVoice& Voice) { return Voice.Id == VoiceId && !Voice.bFinished; });
}

const FTNWKSoundBaseVoiceBackend::FVoice* FTNWKSoundBaseVoiceBackend::FindVoice(FTNWKVoiceId VoiceId) const
{
    return Voices.FindByPredicate([VoiceId](const FVoice& Voice) { return Voice.Id == VoiceId && !Voice.bFinished; });
}
