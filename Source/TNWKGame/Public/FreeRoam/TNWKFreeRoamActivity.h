// The Names We Keep: unofficial fan concept. Free roam (US-GPL-08): what the valley offers between missions.
// Plain definitions. An activity can never reward the player: it has no way to name a track, the ledger, the fund
// or a fact, so nothing here can turn ordinary life into a score (STORY_BIBLE.md, restitution guardrails).

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "TNWKFreeRoamActivity.generated.h"

UENUM(BlueprintType)
enum class ETNWKRoamActivityKind : uint8
{
    /** One press (or hold), a few seconds, done: water the horse, wash your face. */
    Moment,
    /** Stay as long as you like: sit on the step, look over the valley. */
    Dwell,
    /** Hold to keep working; every StrokeSeconds is a stroke. Letting go pauses it. */
    Work,
    /** A page on paper: a posted notice, a road sign. */
    Read,
    /** Take something up (CarryId) that a SetDown of the same CarryId takes. */
    PickUp,
    SetDown,
    /** Asks how long to rest, then passes the time behind a cover. */
    Rest
};

/**
 * One small thing to do. Make them in code with TNWKFreeRoamKit, or as data assets. Register with
 * UTNWKFreeRoamDirector::AddActivity. Every field has a working default except ActivityId, Verb and Location.
 */
UCLASS(BlueprintType)
class TNWKGAME_API UTNWKFreeRoamActivity : public UDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, Category = "Activity")
    FName ActivityId;

    UPROPERTY(EditAnywhere, Category = "Activity")
    ETNWKRoamActivityKind Kind = ETNWKRoamActivityKind::Moment;

    /** The prompt: a plain verb phrase ("Split wood"). */
    UPROPERTY(EditAnywhere, Category = "Activity")
    FText Verb;

    /** Shown while dwelling ("Get up"). */
    UPROPERTY(EditAnywhere, Category = "Activity")
    FText StopVerb;

    UPROPERTY(EditAnywhere, Category = "Activity")
    FVector Location = FVector::ZeroVector;

    /** Which way a seated or standing player faces. */
    UPROPERTY(EditAnywhere, Category = "Activity")
    float FacingYaw = 0.0f;

    UPROPERTY(EditAnywhere, Category = "Activity", meta = (ClampMin = "60", ClampMax = "600"))
    float Range = 210.0f;

    /** Seconds to hold before it begins; 0 is a press. Ignored by Work, which is held throughout. */
    UPROPERTY(EditAnywhere, Category = "Activity", meta = (ClampMin = "0", ClampMax = "2"))
    float HoldSeconds = 0.0f;

    /** How long a Moment takes. */
    UPROPERTY(EditAnywhere, Category = "Activity", meta = (ClampMin = "0", ClampMax = "20"))
    float MomentSeconds = 1.5f;

    UPROPERTY(EditAnywhere, Category = "Activity", meta = (ClampMin = "0.3", ClampMax = "4"))
    float StrokeSeconds = 1.4f;

    UPROPERTY(EditAnywhere, Category = "Activity", meta = (ClampMin = "1", ClampMax = "60"))
    int32 StrokeCount = 6;

    /** What Speaker says of it: the first line the first time, the second the second. Then nothing. */
    UPROPERTY(EditAnywhere, Category = "Activity")
    TArray<FText> Lines;

    /** Lines are said only while this is the protagonist: Amos's thoughts are never Nell's. */
    UPROPERTY(EditAnywhere, Category = "Activity")
    FName Speaker = TEXT("amos");

    /** Read: the page. */
    UPROPERTY(EditAnywhere, Category = "Activity")
    FText PageTitle;

    UPROPERTY(EditAnywhere, Category = "Activity")
    TArray<FText> PageBody;

    UPROPERTY(EditAnywhere, Category = "Activity")
    FName CarryId;

    /** A cue name for the audio side; the director raises it with every event of this activity. */
    UPROPERTY(EditAnywhere, Category = "Activity")
    FName SoundCue;

    UPROPERTY(EditAnywhere, Category = "Activity", meta = (ClampMin = "0"))
    float CooldownSeconds = 2.0f;

    /** Hours it is offered, [HourFrom, HourTo), wrapping midnight. Equal means always. */
    UPROPERTY(EditAnywhere, Category = "Activity", meta = (ClampMin = "0", ClampMax = "24"))
    float HourFrom = 0.0f;

    UPROPERTY(EditAnywhere, Category = "Activity", meta = (ClampMin = "0", ClampMax = "24"))
    float HourTo = 0.0f;

    /** Story span [FromPosition, UntilPosition) in beat positions ("P02+", "C1_05+", "END"). None is open. */
    UPROPERTY(EditAnywhere, Category = "Activity")
    FName FromPosition;

    UPROPERTY(EditAnywhere, Category = "Activity")
    FName UntilPosition;

    /** The horse has to be close by, led or ridden. */
    UPROPERTY(EditAnywhere, Category = "Activity")
    bool bNeedsHorse = false;

    /** Can be done from the saddle. */
    UPROPERTY(EditAnywhere, Category = "Activity")
    bool bFromTheSaddle = false;

    /** Dwell: the player sits (the SeatPlayer hook places them). */
    UPROPERTY(EditAnywhere, Category = "Activity")
    bool bSeated = false;

    /** Places this makes the player aware of (a road sign, a view). They appear in the notebook as heard of. */
    UPROPERTY(EditAnywhere, Category = "Activity")
    TArray<FName> TellsOfPlaces;

    // Code-only hooks, all optional.
    TFunction<void()> OnBegin;
    TFunction<void(int32 /*Stroke, from 1*/)> OnStroke;
    TFunction<void(bool /*bCompleted*/)> OnEnd;
    /** Asked while the player is in range. */
    TFunction<bool()> IsWanted;
    /** For something that moves (the horse, a person). */
    TFunction<FVector()> Follow;

    FVector WhereNow() const { return Follow ? Follow() : Location; }
    bool IsOfferedAt(float ClockMinutes) const;
    /** Hours as [From, To) on a 24-hour clock, wrapping midnight; equal ends mean always. */
    static bool IsInHours(float ClockMinutes, float FromHour, float ToHour);
};

UENUM(BlueprintType)
enum class ETNWKMissionStartKind : uint8
{
    /** Someone waits: OffererId. */
    Person,
    /** A place to go. */
    Place
};

/** Where and how one mission starts: who offers it, the verb, the pencil note. One per mission record. */
UCLASS(BlueprintType)
class TNWKGAME_API UTNWKMissionStartAsset : public UDataAsset
{
    GENERATED_BODY()

public:
    /** The bible's ID: P02, C1_01, or a companion mission's. */
    UPROPERTY(EditAnywhere, Category = "Start")
    FName MissionId;

    UPROPERTY(EditAnywhere, Category = "Start")
    ETNWKMissionStartKind Kind = ETNWKMissionStartKind::Place;

    UPROPERTY(EditAnywhere, Category = "Start")
    FName OffererId;

    /** False until someone places it: the note still shows, but there is nothing to walk up to. */
    UPROPERTY(EditAnywhere, Category = "Start")
    bool bPlaced = false;

    UPROPERTY(EditAnywhere, Category = "Start")
    FVector Location = FVector::ZeroVector;

    UPROPERTY(EditAnywhere, Category = "Start", meta = (ClampMin = "60", ClampMax = "800"))
    float Range = 300.0f;

    UPROPERTY(EditAnywhere, Category = "Start")
    FText Verb;

    /** Called out once as the player comes near, and never nagged. Empty for no hail. */
    UPROPERTY(EditAnywhere, Category = "Start")
    FText HailLine;

    UPROPERTY(EditAnywhere, Category = "Start", meta = (ClampMin = "0", ClampMax = "6000"))
    float HailRange = 1600.0f;

    /** The notebook's pencil note. */
    UPROPERTY(EditAnywhere, Category = "Start")
    FText PencilNote;

    /** Road-graph node for directions; None when it is close to home. */
    UPROPERTY(EditAnywhere, Category = "Start")
    FName RoadNode;

    UPROPERTY(EditAnywhere, Category = "Start", meta = (ClampMin = "0", ClampMax = "24"))
    float HourFrom = 0.0f;

    UPROPERTY(EditAnywhere, Category = "Start", meta = (ClampMin = "0", ClampMax = "24"))
    float HourTo = 0.0f;

    TFunction<FVector()> Follow;

    FVector WhereNow() const { return Follow ? Follow() : Location; }
    void PlaceAt(const FVector& Where) { Location = Where; bPlaced = true; }
};
