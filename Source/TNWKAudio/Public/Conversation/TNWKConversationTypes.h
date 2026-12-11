// The Names We Keep: unofficial fan concept. Conversation director data and event types (US-AUD-03, D-CH-05).
#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPtr.h"
#include "TNWKConversationTypes.generated.h"

class USoundBase;

/** Priority classes, lowest first. A higher class claiming a participant interrupts a lower one (US-AUD-03). */
UENUM(BlueprintType)
enum class ETNWKPriorityClass : uint8
{
    Bark = 0,
    Ambient = 1,
    Companion = 2,
    Mission = 3,
    Story = 4,
    Scene = 5
};

/** DLG-04 interruption sources. A new source is a new value here plus a data row; values are bit indices. */
UENUM(BlueprintType)
enum class ETNWKInterruptSource : uint8
{
    Threat = 0,
    HigherPriorityConversation = 1,
    InteractionNeedsAttention = 2,
    OutOfRange = 3,
    SceneTrigger = 4,
    Count UMETA(Hidden)
};

static_assert(static_cast<int32>(ETNWKInterruptSource::Count) <= 31, "Interrupt sources are stored as bits in an int32.");

/** Bit for one interrupt source inside an int32 mask. */
constexpr int32 TNWKInterruptBit(ETNWKInterruptSource Source)
{
    return 1 << static_cast<int32>(Source);
}

/** Bit for one priority class inside an int32 mask. */
constexpr int32 TNWKPriorityBit(ETNWKPriorityClass Priority)
{
    return 1 << static_cast<int32>(Priority);
}

/** How a playing line stops when its conversation is interrupted (DLG-02). No policy ever cuts mid-word. */
UENUM(BlueprintType)
enum class ETNWKInterruptPolicy : uint8
{
    /** Stop at the next phrase mark within the stop window, else at the next word boundary. */
    FinishPhrase,
    /** Let the current line finish, then pause (sung verses, short barks). */
    FinishLine,
    /** Never interrupted by any source; only Stop ends it (Scene priority). */
    Uninterruptible
};

/** What happens when every interruption source has cleared (DLG-03). */
UENUM(BlueprintType)
enum class ETNWKResumeRule : uint8
{
    /** Bridge line, then replay the unfinished beat from its first line. */
    FromLastCompletedBeat,
    /** Drop the conversation once it has been heard (ambient chatter, barks). */
    Abandon
};

/** How a line is delivered. `Sung` is required by the conversation director API contract. */
UENUM(BlueprintType)
enum class ETNWKLineDelivery : uint8
{
    Spoken,
    Whispered,
    Muttered,
    Shouted,
    CalledOut,
    ReadAloud,
    Sung
};

/** Why a line is playing. */
UENUM(BlueprintType)
enum class ETNWKLineKind : uint8
{
    Beat,
    Bridge,
    ChoiceOption
};

UENUM(BlueprintType)
enum class ETNWKLineEndReason : uint8
{
    /** Played to its end. */
    Completed,
    /** Stopped at a phrase mark or word boundary by an interruption. */
    Interrupted,
    /** Stopped because the conversation was stopped or abandoned. */
    Stopped
};

UENUM(BlueprintType)
enum class ETNWKConversationState : uint8
{
    Inactive,
    Playing,
    /** A line is running out to its stop point after an interruption. */
    Stopping,
    /** Paused until every source clears and the resume delay passes. */
    Interrupted,
    /** Waiting, without a timer unless the data asks for one, for `SelectChoice`. */
    AwaitingChoice,
    /** Stop was called; the current line is running out to its stop point. */
    Ending
};

UENUM(BlueprintType)
enum class ETNWKConversationEndReason : uint8
{
    Completed,
    Stopped,
    Abandoned
};

/** US-AUD-04 adds background subtitles for out-of-focus conversations; US-AUD-03 emits Focus only. */
UENUM(BlueprintType)
enum class ETNWKSubtitleChannel : uint8
{
    Focus,
    Background
};

/**
 * One line as the director needs it. US-AUD-02's `UTNWKLineDatabase` produces these per language; until then
 * `UTNWKLineSetAsset` holds them for prototyping. Times are seconds from the start of the line's audio.
 */
USTRUCT(BlueprintType)
struct TNWKAUDIO_API FTNWKLineRecord
{
    GENERATED_BODY()

    /** Stable ID, `<context>_<speaker>_<sequence>` (US-AUD-02). Never reused. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Line")
    FName LineId;

    /** Exactly one speaker per line, bridge lines included. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Line")
    FName Speaker;

    /** Who the line is addressed to; drives gaze. None means the listener or the next participant. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Line")
    FName Addressee;

    /** Subtitle localisation key, keyed by line ID in US-AUD-02's gather. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Line")
    FName TextKey;

    /** Display text for prototyping and `TEMP_` lines; production text resolves from `TextKey`. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Line")
    FText Text;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Line")
    ETNWKLineDelivery Delivery = ETNWKLineDelivery::Spoken;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Line", meta = (ClampMin = "0.0"))
    float DurationSeconds = 0.f;

    /** Natural stopping points, ascending (DLG-02). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Line")
    TArray<float> PhraseMarks;

    /** Gaps between words, ascending. A stop always lands on a mark, a boundary or the end of the line. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Line")
    TArray<float> WordBoundaries;

    /** Gesture hint for working talk (US-AUD-04 filters it by hand occupancy). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Line")
    FName GestureHint;

    /** Compiled condition ID from US-AUD-02, evaluated read-only over `IStoryState`. None always plays. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Line")
    FName Condition;

    /** Prototype voice asset for the `USoundBase` backend. The Wwise backend resolves events by line ID instead. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Line")
    TSoftObjectPtr<USoundBase> Sound;
};

/** One choice option: the line is worded as how Amos speaks (DLG-11). */
USTRUCT(BlueprintType)
struct TNWKAUDIO_API FTNWKChoiceOption
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Choice")
    FName LineId;

    /** Beat to continue at after the option line. INDEX_NONE continues after the choice's beat. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Choice")
    int32 ContinueAtBeat = INDEX_NONE;
};

/** A choice offered after a beat completes. At most three options; never a colour, icon or score. */
USTRUCT(BlueprintType)
struct TNWKAUDIO_API FTNWKConversationChoice
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Choice")
    FName ChoiceId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Choice")
    TArray<FTNWKChoiceOption> Options;

    /** Zero waits indefinitely. Always treated as zero in the tuning's untimed missions (C2_05, C6_01, C6_05). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Choice", meta = (ClampMin = "0.0"))
    float TimeoutSeconds = 0.f;

    /** Option taken when a timer runs out. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Choice")
    int32 DefaultOption = 0;
};

/** A group of lines that play together. An interrupted beat replays from its first line after the bridge. */
USTRUCT(BlueprintType)
struct TNWKAUDIO_API FTNWKConversationBeat
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Beat")
    TArray<FName> Lines;

    /** Offered once every line of the beat has played. Empty options means no choice. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Beat")
    FTNWKConversationChoice Choice;

    /** Beat to play next. INDEX_NONE plays the following beat. Used to merge branches. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Beat")
    int32 NextBeat = INDEX_NONE;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Beat")
    bool bEndsConversation = false;
};

/** One character's own bridge lines ("where was I"), optionally narrowed by conversation type and source. */
USTRUCT(BlueprintType)
struct TNWKAUDIO_API FTNWKBridgePool
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bridge")
    FName Speaker;

    /** None matches every conversation type. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bridge")
    FName ConversationType;

    /** Bits from `TNWKInterruptBit`. Zero matches every source. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bridge")
    int32 SourceMask = 0;

    /** Every line must have `Speaker` as its only speaker; the director skips any that does not. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bridge")
    TArray<FName> Lines;
};

/** `DA_Conversation` content (CHARACTER_PIPELINE_REQUIREMENTS.md section 6 model). */
USTRUCT(BlueprintType)
struct TNWKAUDIO_API FTNWKConversationDefinition
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Conversation")
    FName ConversationId;

    /** The bible's mission ID (P01, C2_05 ...), or None for free roam. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Conversation")
    FName MissionId;

    /** Data-defined type (Working, Riding, Supper, Ambient ...) used to pick bridge pools. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Conversation")
    FName ConversationType;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Conversation")
    ETNWKPriorityClass Priority = ETNWKPriorityClass::Story;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Conversation")
    ETNWKInterruptPolicy InterruptPolicy = ETNWKInterruptPolicy::FinishPhrase;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Conversation")
    ETNWKResumeRule ResumeRule = ETNWKResumeRule::FromLastCompletedBeat;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Conversation")
    TArray<FName> Participants;

    /** Listener range in centimetres (Unreal units; 1200 = DLG-06's 12 m). Zero disables the range source. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Conversation", meta = (ClampMin = "0.0"))
    float RangeCm = 0.f;

    /** Pause beyond `RangeCm + RangeHysteresisCm`, resume inside `RangeCm` (2 m by default). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Conversation", meta = (ClampMin = "0.0"))
    float RangeHysteresisCm = 200.f;

    /** Compiled start condition from US-AUD-02. None always starts. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Conversation")
    FName StartCondition;

    /** Silence between consecutive lines. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Conversation", meta = (ClampMin = "0.0"))
    float LineGapSeconds = 0.15f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Conversation")
    TArray<FTNWKConversationBeat> Beats;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Conversation")
    TArray<FTNWKBridgePool> BridgePools;

    /** Structural checks the import lint also runs. Returns false with a reason when the director must refuse it. */
    bool Validate(int32 MaxChoiceOptions, FString& OutError) const;
};

/** Per-start parameters. The API names a listener, never "the player". */
USTRUCT(BlueprintType)
struct TNWKAUDIO_API FTNWKConversationStartParams
{
    GENERATED_BODY()

    /** Participant ID of whoever must stay in range. None disables the range source. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Conversation")
    FName Listener;

    /** Seed for bridge and gaze variety. Zero derives one from the conversation ID. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Conversation")
    int32 RandomSeed = 0;
};

USTRUCT(BlueprintType)
struct TNWKAUDIO_API FTNWKConversationHandle
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    int32 Index = INDEX_NONE;

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    int32 Serial = 0;

    bool IsValid() const { return Index != INDEX_NONE; }

    bool operator==(const FTNWKConversationHandle& Other) const
    {
        return Index == Other.Index && Serial == Other.Serial;
    }

    bool operator!=(const FTNWKConversationHandle& Other) const { return !(*this == Other); }

    friend uint32 GetTypeHash(const FTNWKConversationHandle& Handle)
    {
        return HashCombine(::GetTypeHash(Handle.Index), ::GetTypeHash(Handle.Serial));
    }
};

USTRUCT(BlueprintType)
struct TNWKAUDIO_API FTNWKConversationProgress
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    FTNWKConversationHandle Handle;

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    FName ConversationId;

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    ETNWKPriorityClass Priority = ETNWKPriorityClass::Story;

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    ETNWKConversationState State = ETNWKConversationState::Inactive;

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    int32 CurrentBeat = INDEX_NONE;

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    int32 LineInBeat = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    int32 LastCompletedBeat = INDEX_NONE;

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    int32 LinesPlayed = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    int32 BridgesUsed = 0;

    /** Bits from `TNWKInterruptBit` for every source still holding the conversation. */
    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    int32 ActiveSourceMask = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    FName CurrentLineId;
};

/** `OnLineStarted` and `OnLineEnded`. */
USTRUCT(BlueprintType)
struct TNWKAUDIO_API FTNWKLineEvent
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    FTNWKConversationHandle Handle;

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    FName ConversationId;

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    FName LineId;

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    FName Speaker;

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    FName Addressee;

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    FName GestureHint;

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    ETNWKLineDelivery Delivery = ETNWKLineDelivery::Spoken;

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    ETNWKLineKind Kind = ETNWKLineKind::Beat;

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    int32 BeatIndex = INDEX_NONE;

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    float DurationSeconds = 0.f;

    /** `OnLineEnded` only. */
    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    ETNWKLineEndReason EndReason = ETNWKLineEndReason::Completed;

    /** `OnLineEnded` only: where playback stopped. */
    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    float EndPositionSeconds = 0.f;
};

/** `OnSubtitle`, drawn by `ui-ux` (US-UI-02). Subtitles are on by default (DLG-14). */
USTRUCT(BlueprintType)
struct TNWKAUDIO_API FTNWKSubtitleEvent
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    FTNWKConversationHandle Handle;

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    FName LineId;

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    FName Speaker;

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    FName TextKey;

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    FText Text;

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    ETNWKLineDelivery Delivery = ETNWKLineDelivery::Spoken;

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    ETNWKSubtitleChannel Channel = ETNWKSubtitleChannel::Focus;

    /** Phrase marks let `ui-ux` split long subtitles at natural points. */
    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    float DurationSeconds = 0.f;
};

USTRUCT(BlueprintType)
struct TNWKAUDIO_API FTNWKChoiceOptionView
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Choice")
    FName LineId;

    UPROPERTY(BlueprintReadOnly, Category = "Choice")
    FName TextKey;

    UPROPERTY(BlueprintReadOnly, Category = "Choice")
    FText Text;
};

/** `OnChoiceOffered`. Deliberately has no colour, icon, score or consequence field (DLG-11, no meters). */
USTRUCT(BlueprintType)
struct TNWKAUDIO_API FTNWKChoiceOfferedEvent
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Choice")
    FTNWKConversationHandle Handle;

    UPROPERTY(BlueprintReadOnly, Category = "Choice")
    FName ConversationId;

    UPROPERTY(BlueprintReadOnly, Category = "Choice")
    FName MissionId;

    UPROPERTY(BlueprintReadOnly, Category = "Choice")
    FName ChoiceId;

    /** At most three. */
    UPROPERTY(BlueprintReadOnly, Category = "Choice")
    TArray<FTNWKChoiceOptionView> Options;

    /** Zero: the choice waits indefinitely. */
    UPROPERTY(BlueprintReadOnly, Category = "Choice")
    float TimeoutSeconds = 0.f;
};

/** `OnChoiceResolved`, for the mission script, which calls `choose`. The director never writes story state. */
USTRUCT(BlueprintType)
struct TNWKAUDIO_API FTNWKChoiceResolvedEvent
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Choice")
    FTNWKConversationHandle Handle;

    UPROPERTY(BlueprintReadOnly, Category = "Choice")
    FName ConversationId;

    UPROPERTY(BlueprintReadOnly, Category = "Choice")
    FName MissionId;

    UPROPERTY(BlueprintReadOnly, Category = "Choice")
    FName ChoiceId;

    UPROPERTY(BlueprintReadOnly, Category = "Choice")
    int32 OptionIndex = INDEX_NONE;

    UPROPERTY(BlueprintReadOnly, Category = "Choice")
    FName OptionLineId;

    UPROPERTY(BlueprintReadOnly, Category = "Choice")
    bool bTimedOut = false;
};

USTRUCT(BlueprintType)
struct TNWKAUDIO_API FTNWKInterruptEvent
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    FTNWKConversationHandle Handle;

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    FName ConversationId;

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    ETNWKInterruptSource Source = ETNWKInterruptSource::Threat;

    /** The line running out to its stop point, or None between lines. */
    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    FName LineId;

    /** Planned stop position in that line, or -1 between lines. */
    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    float StopPositionSeconds = -1.f;

    /** Play position when the interruption arrived, or -1 between lines. */
    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    float RequestPositionSeconds = -1.f;
};

USTRUCT(BlueprintType)
struct TNWKAUDIO_API FTNWKResumeEvent
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    FTNWKConversationHandle Handle;

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    FName ConversationId;

    /** The speaker's own bridge line, or None when nothing had been heard yet. */
    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    FName BridgeLineId;

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    int32 ResumeBeat = INDEX_NONE;
};

USTRUCT(BlueprintType)
struct TNWKAUDIO_API FTNWKConversationEndEvent
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    FTNWKConversationHandle Handle;

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    FName ConversationId;

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    ETNWKConversationEndReason Reason = ETNWKConversationEndReason::Completed;

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    int32 LinesPlayed = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Conversation")
    int32 BridgesUsed = 0;
};

/** DLG-08 gaze request for character-animation's look-at layer. Authored overrides always win. */
USTRUCT(BlueprintType)
struct TNWKAUDIO_API FTNWKGazeRequest
{
    GENERATED_BODY()

    /** Invalid for authored overrides, which belong to no conversation. */
    UPROPERTY(BlueprintReadOnly, Category = "Gaze")
    FTNWKConversationHandle Handle;

    UPROPERTY(BlueprintReadOnly, Category = "Gaze")
    FName Participant;

    UPROPERTY(BlueprintReadOnly, Category = "Gaze")
    FName LookAt;

    /** Listeners turn to a new speaker after 200 to 400 ms; speakers look at once. */
    UPROPERTY(BlueprintReadOnly, Category = "Gaze")
    float DelaySeconds = 0.f;

    UPROPERTY(BlueprintReadOnly, Category = "Gaze")
    bool bAuthored = false;
};

/** Director tunables, held in `UTNWKConversationTuningAsset` (CodingStandard: tunables in data assets). */
USTRUCT(BlueprintType)
struct TNWKAUDIO_API FTNWKConversationDirectorTuning
{
    GENERATED_BODY()

    FTNWKConversationDirectorTuning();

    /** DLG-02: a phrase mark this close ends the line; otherwise the next word boundary does. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interruption", meta = (ClampMin = "0.0"))
    float StopWindowSeconds = 0.3f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interruption", meta = (ClampMin = "0.0"))
    float StopFadeSeconds = 0.03f;

    /** Wait after the last source clears before the bridge (designed for 0.9 s against DLG-03's 1.5 s). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resumption", meta = (ClampMin = "0.0"))
    float ResumeDelaySeconds = 0.6f;

    /** A threat counts as cleared only after this long without one. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Resumption", meta = (ClampMin = "0.0"))
    float ThreatClearHoldSeconds = 3.f;

    /** Rate of range checks and the debug overlay. Line timing is handled every frame. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Scheduling", meta = (ClampMin = "1.0"))
    float ScheduleRateHz = 10.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaze", meta = (ClampMin = "0.0"))
    float ListenerGazeDelayMinSeconds = 0.2f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gaze", meta = (ClampMin = "0.0"))
    float ListenerGazeDelayMaxSeconds = 0.4f;

    /** Live plus paused conversations (twice DLG-05's four, times four). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Capacity", meta = (ClampMin = "1"))
    int32 MaxConversations = 32;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Choices", meta = (ClampMin = "1", ClampMax = "3"))
    int32 MaxChoiceOptions = 3;

    /** DLG-11: choices in these missions never have a timer. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Choices")
    TArray<FName> UntimedChoiceMissions;

    /** Priority classes a threat interrupts, as bits from `TNWKPriorityBit`. Scenes and barks are excluded. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interruption")
    int32 ThreatInterruptsClassMask = 0;
};
