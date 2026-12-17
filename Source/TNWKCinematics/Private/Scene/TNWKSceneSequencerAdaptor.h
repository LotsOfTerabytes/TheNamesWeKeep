// The Names We Keep - unofficial fan concept. Cinematics department (US-CIN-01).
//
// The only class that touches Sequencer. A UE6 port changes this file and its .cpp, nothing else
// (US-CIN-01 extension headroom).

#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtrTemplates.h"

class AActor;
class ALevelSequenceActor;
class ULevelSequence;
class ULevelSequencePlayer;
class UWorld;

class FTNWKSceneSequencerAdaptor
{
public:
    ~FTNWKSceneSequencerAdaptor();

    /** Spawn a sequence actor and player for Sequence in World. Never auto-plays; pauses at its end. */
    bool Create(UWorld* World, ULevelSequence* Sequence);

    /** Override a possessable by binding tag with a live character (D-CH-07). */
    void BindTag(FName BindingTag, AActor* Actor);

    void Play();
    void Pause();

    /** Move to a scene time without playing the span between (skip, line-gate hold). Events in between do not fire. */
    void JumpToSeconds(double Seconds);

    /** Seconds since the sequence's start frame. */
    double GetCurrentSeconds() const;
    double GetDurationSeconds() const;

    /** At or within one display frame of the end. */
    bool IsAtEnd() const;

    /** PHY-10: a scene must evaluate frame-locked so every playback samples the same frames. */
    bool IsFrameLocked() const;

    bool IsValid() const;

    /** Stop, drop binding overrides and destroy the sequence actor. Characters keep their last pose and place. */
    void Destroy();

private:
    ULevelSequencePlayer* GetPlayer() const;

    TWeakObjectPtr<ALevelSequenceActor> SequenceActor;
    TWeakObjectPtr<ULevelSequence> Sequence;
};
