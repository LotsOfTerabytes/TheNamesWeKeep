// The Names We Keep: unofficial fan concept. Who is talking right now, so the music and the ambience can step back.
#pragma once

#include "CoreMinimal.h"
#include "Conversation/TNWKConversationTypes.h"
#include "Templates/SharedPointer.h"
#include "UObject/WeakObjectPtrTemplates.h"

class UTNWKConversationDirector;

/** Listens to one world's conversation director. Game thread only. */
class FTNWKSpeechWatch : public TSharedFromThis<FTNWKSpeechWatch>
{
public:
    void Bind(UTNWKConversationDirector& Director);

    void Started(FTNWKConversationHandle Handle, ETNWKPriorityClass Priority, bool bSung);
    void Ended(FTNWKConversationHandle Handle);

    /** Nobody is, when false. Barks count here but duck nothing. */
    bool IsAnyoneSpeaking() const { return Voices.Num() > 0; }
    /** Speech that new phrases must wait for. */
    bool HoldsPhrases() const;
    bool IsAnyoneSinging() const;
    /** 0 or below: how far the score goes down for the most important voice. */
    float ScoreDuckDb() const;

    static float DuckDbFor(ETNWKPriorityClass Priority);

private:
    void HandleLineStarted(const FTNWKLineEvent& Event, TWeakObjectPtr<UTNWKConversationDirector> Director);
    void HandleLineEnded(const FTNWKLineEvent& Event);
    void HandleConversationEnded(const FTNWKConversationEndEvent& Event);

    struct FVoice
    {
        FTNWKConversationHandle Handle;
        ETNWKPriorityClass Priority = ETNWKPriorityClass::Bark;
        bool bSung = false;
    };
    TArray<FVoice, TInlineAllocator<8>> Voices;
};
