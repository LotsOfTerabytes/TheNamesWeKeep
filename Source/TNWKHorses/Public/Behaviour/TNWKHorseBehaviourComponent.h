#pragma once

#include "CoreMinimal.h"
#include "Behaviour/TNWKHorseNavigator.h"
#include "Behaviour/TNWKHorseSenses.h"
#include "Behaviour/TNWKHorseTemper.h"
#include "Behaviour/TNWKRideFormation.h"
#include "Components/ActorComponent.h"
#include "Horse/TNWKHorseGaitTypes.h"
#include "TNWKHorseBehaviourComponent.generated.h"

class ATNWKHorse;
struct FTNWKHorseReflex;

/** What the horse is about when nobody is in the saddle, or when a companion's horse keeps someone company. */
UENUM(BlueprintType)
enum class ETNWKHorseTask : uint8
{
    /** Stands where it was left. */
    Wait,
    /** Loose: head down, wandering a few steps near where it was let go. */
    Graze,
    /** Answering a whistle. */
    Come,
    /** Follows someone of its own accord. */
    Follow,
    /** On a rope behind someone on foot. */
    Led,
    /** Made fast to a rail. */
    Tied,
    /** Keeps its place beside a leader, with or without a companion in the saddle. */
    RideWith
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTNWKOnHorseTaskChanged, ETNWKHorseTask, NewTask);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTNWKOnHorseMoodChanged, ETNWKHorseMood, NewMood);
/** For the conversation director (DLG-06): pause when out of range, resume when back, and pitch voices to the gaits. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FTNWKOnTalkRangeChanged, bool, bInRange, float, DistanceMetres, ETNWKHorseGait, OwnGait, ETNWKHorseGait, LeaderGait);

/**
 * The horse's own mind (US-HOR-02). It drives ATNWKHorse through the same intents a rider uses, and lays reflexes over a
 * rider's: a horse checks before a wall or a drop, will not walk into a fire, and may shy at a shot.
 *
 * Thinks ten times a second, not every frame; the horse's steering smooths what it decides. Everything the horse feels
 * stays in here and in the horse's record. Only what it does can be seen (D-CH-10).
 */
UCLASS(ClassGroup = (TNWK))
class TNWKHORSES_API UTNWKHorseBehaviourComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UTNWKHorseBehaviourComponent();

    // --- What to do ---

    /** Stands here. Also ends any other task. */
    UFUNCTION(BlueprintCallable, Category = "Horse|Behaviour")
    void Stay();

    UFUNCTION(BlueprintCallable, Category = "Horse|Behaviour")
    void Graze(float RadiusMetres = 5.0f);

    /** Comes to someone round whatever is in the way and stops with its near side to them. */
    UFUNCTION(BlueprintCallable, Category = "Horse|Behaviour")
    void ComeTo(AActor* Who);

    UFUNCTION(BlueprintCallable, Category = "Horse|Behaviour")
    void Follow(AActor* Who);

    /** On the rope. A led horse goes nearer a fire than a ridden one, though never into it. */
    UFUNCTION(BlueprintCallable, Category = "Horse|Behaviour")
    void Lead(AActor* Who);

    /** Tied here: it may pull and rear, but it cannot run. Stay() unties it. */
    UFUNCTION(BlueprintCallable, Category = "Horse|Behaviour")
    void Tie();

    /**
     * Rides beside Leader, matching pace, and drops into single file where the way narrows. Leader can be a horse, a
     * wagon or anyone on foot. Place counts from 1; Side is -1 left, 1 right, 0 for whichever is nearer.
     */
    UFUNCTION(BlueprintCallable, Category = "Horse|Behaviour")
    void RideWith(AActor* Leader, ETNWKRideShape Shape = ETNWKRideShape::Abreast, int32 Place = 1, int32 Side = 0);

    /** Grooming, feeding, a calming hand. False when the horse is moving too much for it. */
    UFUNCTION(BlueprintCallable, Category = "Horse|Behaviour")
    bool TakeCare(ETNWKHorseCare Care);

    /** Held while a rider or someone alongside is calming it. */
    UFUNCTION(BlueprintCallable, Category = "Horse|Behaviour")
    void SetBeingCalmed(bool bCalmed) { bBeingCalmed = bCalmed; }

    /** Lets it take fences up to 1.1 m by itself at a trot or faster. Off by default: level design decides where. */
    UFUNCTION(BlueprintCallable, Category = "Horse|Behaviour")
    void SetJumpingAllowed(bool bAllowed) { bJumpingAllowed = bAllowed; }

    /** A scripted scene has the horse: no reflexes, no tasks, until it is given back. */
    UFUNCTION(BlueprintCallable, Category = "Horse|Behaviour")
    void SetHeldByScene(bool bHeld);

    // --- What it is doing ---

    UFUNCTION(BlueprintPure, Category = "Horse|Behaviour")
    ETNWKHorseTask GetTask() const { return Task; }

    UFUNCTION(BlueprintPure, Category = "Horse|Behaviour")
    ETNWKHorseMood GetMood() const { return Mood; }

    /** Head down in the grass, for the animation layer. */
    UFUNCTION(BlueprintPure, Category = "Horse|Behaviour")
    bool IsHeadDown() const { return bHeadDown; }

    UFUNCTION(BlueprintPure, Category = "Horse|Behaviour")
    bool IsInTalkRange() const { return TalkRange.bInRange; }

    UPROPERTY(BlueprintAssignable, Category = "Horse|Behaviour")
    FTNWKOnHorseTaskChanged OnTaskChanged;

    UPROPERTY(BlueprintAssignable, Category = "Horse|Behaviour")
    FTNWKOnHorseMoodChanged OnMoodChanged;

    UPROPERTY(BlueprintAssignable, Category = "Horse|Behaviour")
    FTNWKOnTalkRangeChanged OnTalkRangeChanged;

    // --- C++ only ---

    /** Something sudden within hearing. Called by UTNWKHorseSenseSubsystem. */
    void Startle(ETNWKHorseStimulus Kind, const FVector& Location, float Strength, float RangeMetres);

    ETNWKWhistleResult HearWhistle(AActor* Whistler);

    ATNWKHorse* GetHorse() const;
    const AActor* GetLastRider() const { return LastRider.Get(); }

    /**
     * Off until active-ragdoll recovery exists (US-ANI-05). When on, a badly frightened horse that hardly knows its rider
     * throws them, only onto ground FTNWKThrowSafety passes.
     */
    bool bThrowsAllowed = false;

    /** Adds what other systems know about a landing: water, a train due, a fire zone. */
    TFunction<void(const FVector&, FTNWKThrowLanding&)> LandingAdvisor;

    /** Makes the horse's unevenness repeatable in tests. */
    void SeedSpirit(int32 Seed) { Spirit.Initialize(Seed); }

    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    void SetTask(ETNWKHorseTask NewTask, AActor* Who = nullptr);
    void SetMood(ETNWKHorseMood NewMood, float Seconds);
    void React(ETNWKHorseMood Reaction, const FVector& From);
    bool IsReacting() const;
    bool TryThrow();

    void ThinkComing(ATNWKHorse& Horse, float DeltaSeconds);
    void ThinkFollowing(ATNWKHorse& Horse, float DeltaSeconds, float NearMetres, float FarMetres, float FastestMetresPerSecond);
    void ThinkGrazing(ATNWKHorse& Horse, float DeltaSeconds);
    void ThinkRidingWith(ATNWKHorse& Horse, float DeltaSeconds);

    /** Fires, predators and crowds within range: what they stop the horse doing. */
    void MindSources(ATNWKHorse& Horse, FTNWKHorseReflex& Reflex);
    /** Walls, drops and fences in front. */
    void MindTheWay(ATNWKHorse& Horse, FTNWKHorseReflex& Reflex);

    FCollisionQueryParams MakeParams() const;
    /** How the companion is moving, measured when it does not report a velocity. */
    FTNWKRideMotion ReadCompanion(float DeltaSeconds);

    UPROPERTY(Transient)
    TWeakObjectPtr<AActor> Companion;

    UPROPERTY(Transient)
    TWeakObjectPtr<AActor> LastRider;

    FTNWKHorseFright Fright;
    FTNWKHorseJourney Journey;
    FTNWKTalkRange TalkRange;
    FRandomStream Spirit;

    ETNWKHorseTask Task = ETNWKHorseTask::Wait;
    ETNWKHorseMood Mood = ETNWKHorseMood::Settled;
    float MoodLeft = 0.0f;
    FVector FrightFrom = FVector::ZeroVector;
    float ReactionYaw = 0.0f;
    float ReactionPace = 0.0f;
    float SincePredator = 100.0f;

    float TaskSeconds = 0.0f;
    float ResponseDelay = 0.0f;
    bool bOnTheMove = false;
    bool bHeadDown = false;
    bool bBeingCalmed = false;
    bool bJumpingAllowed = false;
    bool bHeldByScene = false;

    FVector GrazeHome = FVector::ZeroVector;
    FVector GrazeSpot = FVector::ZeroVector;
    float GrazeRadiusCm = 500.0f;
    float NextGrazeStep = 0.0f;

    ETNWKRideShape RideShape = ETNWKRideShape::Abreast;
    int32 RidePlace = 1;
    int32 RideSide = 1;
    bool bNarrow = false;
    float NarrowFor = 0.0f;

    FVector CompanionWas = FVector::ZeroVector;
    float CompanionSpeed = 0.0f;
    bool bCompanionSeen = false;

    float RiddenSeconds = 0.0f;
    double LastCare[4] = { -1.0e6, -1.0e6, -1.0e6, -1.0e6 };
};
