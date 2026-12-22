// The Names We Keep: unofficial fan concept.
#include "Music/TNWKSpeechWatch.h"

#include "Conversation/TNWKConversationDirector.h"

void FTNWKSpeechWatch::Bind(UTNWKConversationDirector& Director)
{
    FTNWKConversationScheduler& Scheduler = Director.GetScheduler();
    const TWeakObjectPtr<UTNWKConversationDirector> Weak(&Director);
    Scheduler.OnLineStarted.AddSP(this, &FTNWKSpeechWatch::HandleLineStarted, Weak);
    Scheduler.OnLineEnded.AddSP(this, &FTNWKSpeechWatch::HandleLineEnded);
    Scheduler.OnEnded.AddSP(this, &FTNWKSpeechWatch::HandleConversationEnded);
}

void FTNWKSpeechWatch::HandleLineStarted(const FTNWKLineEvent& Event, TWeakObjectPtr<UTNWKConversationDirector> Director)
{
    FTNWKConversationProgress Progress;
    const UTNWKConversationDirector* From = Director.Get();
    const bool bKnown = From != nullptr && From->GetProgress(Event.Handle, Progress);
    Started(Event.Handle, bKnown ? Progress.Priority : ETNWKPriorityClass::Story, Event.Delivery == ETNWKLineDelivery::Sung);
}

void FTNWKSpeechWatch::HandleLineEnded(const FTNWKLineEvent& Event) { Ended(Event.Handle); }

void FTNWKSpeechWatch::HandleConversationEnded(const FTNWKConversationEndEvent& Event) { Ended(Event.Handle); }

void FTNWKSpeechWatch::Started(FTNWKConversationHandle Handle, ETNWKPriorityClass Priority, bool bSung)
{
    Ended(Handle);
    FVoice& Voice = Voices.AddDefaulted_GetRef();
    Voice.Handle = Handle;
    Voice.Priority = Priority;
    Voice.bSung = bSung;
}

void FTNWKSpeechWatch::Ended(FTNWKConversationHandle Handle)
{
    Voices.RemoveAllSwap([Handle](const FVoice& Voice) { return Voice.Handle == Handle; }, EAllowShrinking::No);
}

bool FTNWKSpeechWatch::HoldsPhrases() const
{
    return Voices.ContainsByPredicate([](const FVoice& Voice) { return Voice.Priority >= ETNWKPriorityClass::Companion; });
}

bool FTNWKSpeechWatch::IsAnyoneSinging() const
{
    return Voices.ContainsByPredicate([](const FVoice& Voice) { return Voice.bSung; });
}

float FTNWKSpeechWatch::ScoreDuckDb() const
{
    float Lowest = 0.f;
    for (const FVoice& Voice : Voices) { Lowest = FMath::Min(Lowest, DuckDbFor(Voice.Priority)); }
    return Lowest;
}

float FTNWKSpeechWatch::DuckDbFor(ETNWKPriorityClass Priority)
{
    switch (Priority)
    {
    case ETNWKPriorityClass::Bark: return 0.f;
    case ETNWKPriorityClass::Ambient: return -3.f;
    case ETNWKPriorityClass::Companion: return -6.f;
    // Scenes will play against their own cue once they have one (US-CIN-01). Until then they are speech like any other.
    case ETNWKPriorityClass::Scene:
    case ETNWKPriorityClass::Mission:
    case ETNWKPriorityClass::Story:
    default: return -9.f;
    }
}
