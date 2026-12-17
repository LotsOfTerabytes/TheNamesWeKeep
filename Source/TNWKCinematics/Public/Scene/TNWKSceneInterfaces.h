// The Names We Keep - unofficial fan concept. Cinematics department (US-CIN-01).
//
// Narrow ports the scene director reads through. Each is the smallest slice of another department's contract
// (backlog README, "Contracts between departments") that scenes need. Owners plug in a small adapter that forwards
// to their real system; tests plug in fakes. None of these can write story state: scenes never write facts.

#pragma once

#include "CoreMinimal.h"
#include "Misc/Optional.h"

class AActor;

/** Read-only slice of `IStoryState` (narrative-systems). Read once per scene, at its start (D-WS-04). */
class ITNWKSceneStoryReader
{
public:
    virtual ~ITNWKSceneStoryReader() = default;

    /** `CurrentBeat`: a mission ID while it runs (`C2_01`), or with `+` once complete (`C2_01+`). */
    virtual FName GetCurrentBeat() const = 0;

    /** `StoryDate`: the calendar's ISO date. */
    virtual FString GetStoryDate() const = 0;

    /** `Outcome(key)` (or a flag) as text: `true`, `false`, `warm`. Unset when the key has no value yet. */
    virtual TOptional<FString> GetOutcome(FName Key) const = 0;

    /** `Resolve(objectId)`: the variant ID that shows (`absent_lent`, `present`), or NAME_None if unknown. */
    virtual FName ResolveObject(FName ObjectId) const = 0;
};

/**
 * Slice of the Cover API (ui-ux) for one cover token the mission script began. A scene that starts behind cover:
 * adds its own pending work so the cover cannot reveal early, waits for the opaque frame, takes its snapshot and
 * binds its cast, holds at its first frame, completes its work, and lets the timeline run once the reveal starts.
 * The cover itself reveals only after every pending work (world-streaming's layer swaps) is done, so the first
 * visible frame shows the new dressing. The Cover API's own hold limit bounds the wait (1.5 s on the laptop).
 */
class ITNWKSceneCoverGate
{
public:
    virtual ~ITNWKSceneCoverGate() = default;

    /** A fully opaque frame has been presented (`IsCovered`). */
    virtual bool IsCoverOpaque() const = 0;

    /** The cover is revealing or gone: the scene's first frame is becoming visible. */
    virtual bool IsRevealing() const = 0;

    /** `AddPendingWork(token, name)`. Returns a handle, or 0 if there is no live cover token. */
    virtual int32 AddSceneWork(FName WorkName) = 0;

    /** `CompleteWork(handle)`. */
    virtual void CompleteSceneWork(int32 Handle) = 0;
};

/**
 * Slice of the conversation director API (audio-dialogue, D-CH-05). No Level Sequence plays voice itself
 * (US-CIN-01 AC 7). The conversation director reports line events back through UTNWKSceneDirector::NotifyLine*.
 */
class ITNWKSceneConversations
{
public:
    virtual ~ITNWKSceneConversations() = default;

    /** Start a conversation with the scene's bound cast, by role. Returns false if the director refused it. */
    virtual bool StartSceneConversation(FName SceneId, FName ConversationId, const TMap<FName, AActor*>& CastByRole) = 0;

    /** Player pause: voice stops at its paused point and resumes from it (US-CIN-03 AC 7). */
    virtual void PauseSceneConversations(FName SceneId) = 0;
    virtual void ResumeSceneConversations(FName SceneId) = 0;

    /**
     * Skip: end every conversation the scene started, except that UntilConversationId (if set) is moved to
     * UntilLineId and keeps running, because a choice is never skipped.
     */
    virtual void SkipSceneConversations(FName SceneId, FName UntilConversationId, FName UntilLineId) = 0;

    /** Scene ended or released: stop every conversation it started. */
    virtual void StopSceneConversations(FName SceneId) = 0;
};

/** Slice of world-streaming's streaming sources (US-WLD-03): keep cells and textures resident at scene cameras. */
class ITNWKSceneStreamingHints
{
public:
    virtual ~ITNWKSceneStreamingHints() = default;

    virtual void AddSceneSources(FName SceneId, const TArray<FVector>& Locations, float RadiusCm) = 0;
    virtual void RemoveSceneSources(FName SceneId) = 0;

    /** True once the cells around every source are loaded and visible. */
    virtual bool AreSceneSourcesResident(FName SceneId) const = 0;
};

/**
 * Speaker face priority, consumed by character detail scaling (US-ANI-07). Until that lands the director's minimal
 * path forces LOD0 on the speakers' skinned meshes; the interface is the same so the minimal path can be deleted.
 */
class ITNWKSceneSpeakerSink
{
public:
    virtual ~ITNWKSceneSpeakerSink() = default;

    /** Characters bound in the active scene; detail drops on these before faces do (CIN-08). */
    virtual void SetSceneCast(const TArray<AActor*>& Cast) = 0;

    /** Characters speaking now; their faces stay at full detail for the whole line. */
    virtual void SetSpeakers(const TArray<AActor*>& Speakers) = 0;

    virtual void ClearScene() = 0;
};

/** Profile-level record of scenes seen to their end on this Windows profile (CIN-07). Not story state; not saved in the journal. */
class ITNWKSceneSeenRecord
{
public:
    virtual ~ITNWKSceneSeenRecord() = default;

    virtual bool HasSeenScene(FName SceneId) const = 0;
    virtual void MarkSceneSeen(FName SceneId) = 0;
};

/** Finds the live character that plays a role. The default implementation reads actor tags (`Cast.<Role>`). */
class ITNWKSceneCastSource
{
public:
    virtual ~ITNWKSceneCastSource() = default;

    virtual AActor* FindCastMember(FName Role) const = 0;
};
