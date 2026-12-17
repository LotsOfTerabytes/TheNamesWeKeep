// The Names We Keep - unofficial fan concept. Cinematics department (US-CIN-01).
//
// Pure scene rules with no world, no Sequencer and no timers, so they are testable alone and shared by the
// director, lint (US-TLS-02) and later stories (US-CIN-02 handoff timing, US-CIN-03 skip and pause).

#pragma once

#include "CoreMinimal.h"
#include "Containers/ArrayView.h"
#include "Templates/Function.h"
#include "UObject/WeakObjectPtrTemplates.h"
#include "Scene/TNWKSceneTypes.h"

class AActor;
class UTNWKSceneAsset;
class ITNWKSceneStoryReader;

/** One cast slot filled by a live character. */
struct TNWKCINEMATICS_API FTNWKBoundCastMember
{
    FName Role;
    FName BindingTag;
    TWeakObjectPtr<AActor> Actor;
    bool bSpeaker = false;
};

/** Result of binding a scene's cast slots to live characters. */
struct TNWKCINEMATICS_API FTNWKCastBindingResult
{
    TArray<FTNWKBoundCastMember> Bound;

    /** Required roles with no live character: the scene must not start. */
    TArray<FName> MissingRequired;

    /** Optional roles with no live character: the scene starts and the binding stays empty. */
    TArray<FName> MissingOptional;

    /** Roles whose character already fills another slot: one character cannot play two roles. */
    TArray<FName> DuplicateActorRoles;

    /** Slots beyond TNWKScene::MaxCast, or with no role or binding tag. */
    TArray<FName> InvalidSlots;

    bool CanPlay() const
    {
        return MissingRequired.IsEmpty() && DuplicateActorRoles.IsEmpty() && InvalidSlots.IsEmpty();
    }

    const FTNWKBoundCastMember* FindRole(FName Role) const;
    AActor* FindActor(FName Role) const;
};

/** Pause and hold reasons for a playing scene. Player pause stops voice too; a hold stops only the timeline. */
struct TNWKCINEMATICS_API FTNWKSceneHoldState
{
    /** Pause from the player or the system (menu, focus loss, controller disconnect). Stops timeline and voice. */
    void AddPause(FName Reason) { Pauses.Add(Reason); }
    void RemovePause(FName Reason) { Pauses.Remove(Reason); }

    /** Hold from the scene itself or the mission script (line gate, script hold). Voice keeps running. */
    void AddHold(FName Reason) { Holds.Add(Reason); }
    void RemoveHold(FName Reason) { Holds.Remove(Reason); }

    bool IsPaused() const { return !Pauses.IsEmpty(); }
    bool IsHeld() const { return !Holds.IsEmpty(); }
    bool HasHold(FName Reason) const { return Holds.Contains(Reason); }

    /** The timeline advances only with no pause and no hold. */
    bool ShouldTimelineRun() const { return Pauses.IsEmpty() && Holds.IsEmpty(); }

    /** Voice runs unless paused; a line gate holds the picture while the line finishes. */
    bool ShouldVoiceRun() const { return Pauses.IsEmpty(); }

    void Reset()
    {
        Pauses.Reset();
        Holds.Reset();
    }

private:
    TSet<FName> Pauses;
    TSet<FName> Holds;
};

/** Tracks which line gates have been passed in a playing scene. */
struct TNWKCINEMATICS_API FTNWKLineGateTracker
{
    /** Gates are copied and sorted by time. */
    void Reset(TConstArrayView<FTNWKSceneLineGate> InGates);

    /** The conversation director reported a line done. Lines may finish before their gate is reached. */
    void MarkLineFinished(FName ConversationId, FName LineId);

    /** Pass every gate strictly before Seconds without waiting (skip). A gate at a choice's start still holds. */
    void PassGatesBefore(double Seconds);

    /** The first unpassed gate at or before Seconds whose line is not finished, or nullptr if the timeline may run. */
    const FTNWKSceneLineGate* FindBlockingGate(double Seconds);

    int32 NumGates() const { return Gates.Num(); }
    int32 NumPassed() const { return NextGate; }

private:
    TArray<FTNWKSceneLineGate> Gates;
    TSet<TPair<FName, FName>> FinishedLines;
    int32 NextGate = 0;
};

/** Stateless scene rules. */
struct TNWKCINEMATICS_API FTNWKScenePlaybackRules
{
    /**
     * Read the scene's listed outcome keys and object IDs from story state once (D-WS-04). With no reader the
     * snapshot is empty and bFromStory is false.
     */
    static FTNWKSceneSnapshot TakeSnapshot(const UTNWKSceneAsset& Scene, const ITNWKSceneStoryReader* Story);

    /** Does one condition hold against a snapshot? */
    static bool EvaluateCondition(const FTNWKSceneCondition& Condition, const FTNWKSceneSnapshot& Snapshot);

    /** First variant rule whose conditions all hold, else the scene's DefaultVariant (CIN-04). */
    static FName SelectVariant(const UTNWKSceneAsset& Scene, const FTNWKSceneSnapshot& Snapshot);

    /**
     * Bind cast slots to live characters through Lookup (role to actor). Never spawns a stand-in: a character missing
     * from play is missing from the scene (D-CH-07).
     */
    static FTNWKCastBindingResult BindCast(TConstArrayView<FTNWKSceneCastSlot> Slots, TFunctionRef<AActor*(FName Role)> Lookup);

    /**
     * Where a skip from NowSeconds lands (CIN-07). Allowed only for a skippable scene seen to its end on this
     * profile, never inside a choice or playable verb, and it stops at the next one or at the scene end.
     */
    static FTNWKSkipResult EvaluateSkip(const UTNWKSceneAsset& Scene, bool bSeenBefore, double NowSeconds, double EndSeconds);

    /** Pause is allowed in every scene phase, including blends and waits (CIN-07). */
    static bool CanPause(ETNWKScenePhase Phase) { return Phase != ETNWKScenePhase::Idle; }

    /** The silence window covering Seconds, or nullptr. Windows are half-open: [Start, End). */
    static const FTNWKMusicSilenceWindow* FindSilenceWindow(TConstArrayView<FTNWKMusicSilenceWindow> Windows, double Seconds);

    /**
     * Camera blend time for a handoff from the live gameplay view to a scene's entry camera (CIN-02), always in
     * [0.5, 1.5] s. Grows with the turn and the distance the camera must travel. Proposed curve; US-CIN-02 tunes it
     * with art direction.
     */
    static double ComputeHandoffBlendSeconds(double AngleDegrees, double DistanceCm);
};
