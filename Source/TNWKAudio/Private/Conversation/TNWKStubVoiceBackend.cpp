// The Names We Keep: unofficial fan concept.
#include "Conversation/TNWKStubVoiceBackend.h"

FTNWKStubVoiceBackend::FTNWKStubVoiceBackend()
{
    Voices.Reserve(64);
    Pending.Reserve(64);
    History.Reserve(1024);
}

FTNWKVoiceId FTNWKStubVoiceBackend::Play(const FTNWKVoicePlayRequest& Request)
{
    FVoice& Voice = Voices.AddDefaulted_GetRef();
    Voice.Id = NextId++;
    if (NextId == TNWKInvalidVoiceId)
    {
        NextId = 1;
    }
    Voice.Duration = FMath::Max(Request.DurationSeconds, 0.f);

    FTNWKStubVoiceRecord& Record = History.AddDefaulted_GetRef();
    Record.Voice = Voice.Id;
    Record.LineId = Request.LineId;
    Record.Speaker = Request.Speaker;
    Record.DurationSeconds = Voice.Duration;
    Voice.HistoryIndex = History.Num() - 1;
    return Voice.Id;
}

void FTNWKStubVoiceBackend::ScheduleStop(FTNWKVoiceId VoiceId, float AtPositionSeconds, float FadeSeconds)
{
    if (FVoice* Voice = FindVoice(VoiceId))
    {
        Voice->StopAt = FMath::Max(AtPositionSeconds, Voice->Position);
    }
}

void FTNWKStubVoiceBackend::StopNow(FTNWKVoiceId VoiceId, float FadeSeconds)
{
    if (FVoice* Voice = FindVoice(VoiceId))
    {
        Voice->bCancelled = true;
    }
}

float FTNWKStubVoiceBackend::GetPlaybackPosition(FTNWKVoiceId VoiceId) const
{
    const FVoice* Voice = FindVoice(VoiceId);
    return Voice ? Voice->Position : -1.f;
}

void FTNWKStubVoiceBackend::Tick(float DeltaSeconds)
{
    DeltaSeconds = FMath::Max(DeltaSeconds, 0.f);
    Time += DeltaSeconds;

    for (FVoice& Voice : Voices)
    {
        if (Voice.bCancelled)
        {
            Finish(Voice, ETNWKVoiceEndReason::Stopped, Voice.Position);
            continue;
        }
        if (!Voice.bStarted)
        {
            // Audible from this tick at position zero.
            Voice.bStarted = true;
            History[Voice.HistoryIndex].StartTime = Time;
            FPendingCallback& Callback = Pending.AddDefaulted_GetRef();
            Callback.Voice = Voice.Id;
            continue;
        }

        Voice.Position += DeltaSeconds;
        if (Voice.StopAt >= 0.f && Voice.StopAt < Voice.Duration && Voice.Position >= Voice.StopAt)
        {
            Finish(Voice, ETNWKVoiceEndReason::Stopped, Voice.StopAt);
        }
        else if (Voice.Position >= Voice.Duration)
        {
            Finish(Voice, ETNWKVoiceEndReason::Completed, Voice.Duration);
        }
    }

    Voices.RemoveAll([](const FVoice& Voice) { return Voice.bFinished; });

    // Deliver after the voice loop so the sink may call back into this backend.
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

const FTNWKStubVoiceRecord* FTNWKStubVoiceBackend::FindRecord(FTNWKVoiceId VoiceId) const
{
    return History.FindByPredicate([VoiceId](const FTNWKStubVoiceRecord& Record) { return Record.Voice == VoiceId; });
}

void FTNWKStubVoiceBackend::Finish(FVoice& Voice, ETNWKVoiceEndReason Reason, float Position)
{
    Voice.bFinished = true;
    FTNWKStubVoiceRecord& Record = History[Voice.HistoryIndex];
    Record.bFinished = true;
    Record.EndTime = Time;
    Record.EndPositionSeconds = Position;
    Record.Reason = Reason;

    FPendingCallback& Callback = Pending.AddDefaulted_GetRef();
    Callback.Voice = Voice.Id;
    Callback.Reason = Reason;
    Callback.Position = Position;
    Callback.bFinished = true;
}

FTNWKStubVoiceBackend::FVoice* FTNWKStubVoiceBackend::FindVoice(FTNWKVoiceId VoiceId)
{
    return Voices.FindByPredicate([VoiceId](const FVoice& Voice) { return Voice.Id == VoiceId && !Voice.bFinished; });
}

const FTNWKStubVoiceBackend::FVoice* FTNWKStubVoiceBackend::FindVoice(FTNWKVoiceId VoiceId) const
{
    return Voices.FindByPredicate([VoiceId](const FVoice& Voice) { return Voice.Id == VoiceId && !Voice.bFinished; });
}
