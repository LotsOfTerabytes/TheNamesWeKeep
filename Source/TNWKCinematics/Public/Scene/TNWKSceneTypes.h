// The Names We Keep - unofficial fan concept. Cinematics department (US-CIN-01).
// Data types shared by scene assets, the scene director and the Scene API consumers.

#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPath.h"
#include "Scene/TNWKSceneLimits.h"
#include "TNWKSceneTypes.generated.h"

/** Where a scene condition reads its value from. Always the snapshot, never a live query. */
UENUM(BlueprintType)
enum class ETNWKSceneConditionSource : uint8
{
    /** An outcome or flag key such as `c6_05.visit_tone` or `c1_02.wagon_lent`. */
    Outcome,
    /** The resolved variant of a world object such as `mercy.yard.wagon_2`. */
    ObjectVariant,
    /** The current beat (`C2_01`, `C2_01+`). */
    Beat
};

UENUM(BlueprintType)
enum class ETNWKSceneConditionOp : uint8
{
    Equals,
    NotEquals,
    IsSet,
    IsUnset
};

/** One test against the scene snapshot. */
USTRUCT(BlueprintType)
struct TNWKCINEMATICS_API FTNWKSceneCondition
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene")
    ETNWKSceneConditionSource Source = ETNWKSceneConditionSource::Outcome;

    /** Outcome key or object ID; ignored for Beat. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene")
    FName Key;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene")
    ETNWKSceneConditionOp Op = ETNWKSceneConditionOp::Equals;

    /** Compared as text: `true`, `false`, `warm`, `absent_lent`, `C2_01`. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene")
    FString Value;
};

/**
 * A variant performance rule (CIN-04). Rules are tried in order; the first whose conditions all hold
 * picks the variant. Variants are takes inside one scene asset, never separate scenes.
 */
USTRUCT(BlueprintType)
struct TNWKCINEMATICS_API FTNWKSceneVariantRule
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene")
    FName VariantId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene")
    TArray<FTNWKSceneCondition> AllOf;
};

/** A cast slot bound to a live gameplay character by role (D-CH-07: the gameplay characters, never scene copies). */
USTRUCT(BlueprintType)
struct TNWKCINEMATICS_API FTNWKSceneCastSlot
{
    GENERATED_BODY()

    /** Role of the live character: `Player`, `Amos`, `Nell`, `Hattie` ... `Player` means the controlled pawn. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene")
    FName Role;

    /** Binding tag on the possessable in the Level Sequence that this character overrides. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene")
    FName BindingTag;

    /** A required slot with no live character stops the scene from starting. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene")
    bool bRequired = true;

    /** Speaks in the scene, so the face is kept at full detail while speaking (CIN-08). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene")
    bool bSpeaker = false;
};

/** Prestream hints (CIN-05): where cameras will be and what to load before the trigger. */
USTRUCT(BlueprintType)
struct TNWKCINEMATICS_API FTNWKScenePrestreamHints
{
    GENERATED_BODY()

    /** World positions of the scene's cameras; each becomes a streaming source and a texture view hint. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene")
    TArray<FVector> CameraLocations;

    /** Streaming radius around each camera position, in centimetres. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene", meta = (ClampMin = "0"))
    float SourceRadiusCm = 5000.f;

    /** Animation, face and prop assets to load asynchronously before the trigger. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene")
    TArray<FSoftObjectPath> Assets;

    /** How long before the earliest trigger prestream should finish (US-CIN-01 technical approach). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene", meta = (ClampMin = "0"))
    float LeadSeconds = 2.f;
};

/** A span of scene time in which music must stay silent; published to audio through the Scene API. */
USTRUCT(BlueprintType)
struct TNWKCINEMATICS_API FTNWKMusicSilenceWindow
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene", meta = (ClampMin = "0"))
    double StartSeconds = 0.0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene", meta = (ClampMin = "0"))
    double EndSeconds = 0.0;

    /** Why the music stops (for the score team): `IKnew`, `Death`, `Verdict` ... */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene")
    FName Reason;
};

/** A conversation the conversation director starts at a scene time (D-CH-05: all voice goes through it). */
USTRUCT(BlueprintType)
struct TNWKCINEMATICS_API FTNWKSceneConversationCue
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene")
    FName ConversationId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene", meta = (ClampMin = "0"))
    double StartSeconds = 0.0;
};

/** The timeline holds at AtSeconds until the conversation director reports the line done, so voice of any length fits. */
USTRUCT(BlueprintType)
struct TNWKCINEMATICS_API FTNWKSceneLineGate
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene")
    FName ConversationId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene")
    FName LineId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene", meta = (ClampMin = "0"))
    double AtSeconds = 0.0;
};

UENUM(BlueprintType)
enum class ETNWKSceneInteractiveKind : uint8
{
    /** A dialogue choice: never skipped, never timed in C2_05, C6_01 or C6_05. */
    Choice,
    /** A playable-scene verb such as the C5_05 walk (US-CIN-03): never skipped. */
    PlayableVerb
};

/** A span of the scene the player takes part in. Skip lands at the start of the next one and never inside one. */
USTRUCT(BlueprintType)
struct TNWKCINEMATICS_API FTNWKSceneInteractiveSpan
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene")
    ETNWKSceneInteractiveKind Kind = ETNWKSceneInteractiveKind::Choice;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene", meta = (ClampMin = "0"))
    double StartSeconds = 0.0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene", meta = (ClampMin = "0"))
    double EndSeconds = 0.0;

    /** For a choice: the conversation and line that ask it, so a skip can stop the conversation there. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene")
    FName ConversationId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene")
    FName LineId;
};

UENUM(BlueprintType)
enum class ETNWKSceneCoverPolicy : uint8
{
    /** The scene starts in play or from a seamless handoff; no cover. */
    None,
    /** The scene starts behind a chapter card, fade, sleep or "months pass" card; its snapshot waits for layer swaps. */
    StartsBehindCover
};

UENUM(BlueprintType)
enum class ETNWKSceneEndBehaviour : uint8
{
    /** Control returns to play as soon as the scene reaches its end. */
    ReleaseToPlay,
    /** The scene holds its last frame until the mission script calls ReleaseScene (handoffs, E04). */
    HoldAtEnd
};

UENUM(BlueprintType)
enum class ETNWKScenePhase : uint8
{
    Idle,
    /** Waiting in play for prestream to finish (at most TNWKSceneMaxPrestreamWaitSeconds). */
    WaitingForPrestream,
    /** Waiting behind cover for layer swaps to report done (at most TNWKSceneMaxCoverSeconds). */
    WaitingForCover,
    Playing,
    /** Reached its end with HoldAtEnd; waiting for ReleaseScene. */
    HeldAtEnd
};

UENUM(BlueprintType)
enum class ETNWKSceneEndReason : uint8
{
    Completed,
    Skipped,
    ReleasedByScript,
    /** A required cast member had no live character, or the sequence could not load. */
    FailedToStart,
    /** The world ended while the scene ran. */
    WorldEnded
};

UENUM(BlueprintType)
enum class ETNWKSkipDecision : uint8
{
    Allowed,
    NoActiveScene,
    /** The scene asset is not skippable (marked interactive throughout, or a seamless moment). */
    NotSkippable,
    /** Not yet seen to its end on this Windows profile (CIN-07: skip only on later playthroughs). */
    NotSeenBefore,
    /** The player is inside a choice or playable verb; those are never skipped. */
    InsideInteractiveSpan,
    /** Nothing non-interactive is left before the next choice or the end. */
    NothingToSkip
};

/** Where a skip should land, as decided by FTNWKScenePlaybackRules::EvaluateSkip. */
USTRUCT(BlueprintType)
struct TNWKCINEMATICS_API FTNWKSkipResult
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Scene")
    ETNWKSkipDecision Decision = ETNWKSkipDecision::NoActiveScene;

    UPROPERTY(BlueprintReadOnly, Category = "Scene")
    double TargetSeconds = 0.0;

    /** Index into the scene's interactive spans the skip stops at, or INDEX_NONE for the scene end. */
    UPROPERTY(BlueprintReadOnly, Category = "Scene")
    int32 StopsAtSpan = INDEX_NONE;

    bool IsAllowed() const { return Decision == ETNWKSkipDecision::Allowed; }
};

/**
 * What a scene saw of the story when it started (D-WS-04). Taken once, after startMission returns and after any
 * cover swaps report done; every scene condition reads this, never live state. Scenes never write facts.
 */
USTRUCT(BlueprintType)
struct TNWKCINEMATICS_API FTNWKSceneSnapshot
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Scene")
    FName CurrentBeat;

    /** The story date as the calendar writes it (ISO date). */
    UPROPERTY(BlueprintReadOnly, Category = "Scene")
    FString StoryDate;

    /** Each listed outcome key that is set, with its value as text. Unset keys are absent. */
    UPROPERTY(BlueprintReadOnly, Category = "Scene")
    TMap<FName, FString> Outcomes;

    /** Each listed object ID with its resolved variant ID. */
    UPROPERTY(BlueprintReadOnly, Category = "Scene")
    TMap<FName, FName> ObjectVariants;

    /** False when no story reader was available; conditions then fall back to the default variant. */
    UPROPERTY(BlueprintReadOnly, Category = "Scene")
    bool bFromStory = false;

    const FString* FindOutcome(FName Key) const { return Outcomes.Find(Key); }
    FName FindObjectVariant(FName ObjectId) const
    {
        const FName* Found = ObjectVariants.Find(ObjectId);
        return Found ? *Found : NAME_None;
    }
};
