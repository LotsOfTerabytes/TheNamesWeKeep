#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Horse/TNWKHorseTypes.h"
#include "Horse/TNWKHorseGaitTypes.h"
#include "Horse/TNWKHorseGaitStateMachine.h"
#include "TNWKHorse.generated.h"

class ATNWKHorse;
class USceneComponent;
class UTNWKHorseBehaviourComponent;
class UTNWKHorseGaitSet;
class UTNWKHorseRiderComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTNWKOnHorseGaitChanged, ETNWKHorseGait, PreviousGait, ETNWKHorseGait, NewGait);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTNWKOnHorsePredictiveStreaming, ATNWKHorse*, Horse, bool, bFeeding);

/**
 * What the horse does of itself, over whatever its rider asks: it shies, refuses a fire, checks before a wall. Set by
 * the behaviour component; C++ only.
 */
struct TNWKHORSES_API FTNWKHorseReflex
{
    /** Ground speed the horse will not go over; 0 stands it still, though it may still turn. */
    float MaxSpeedMetresPerSecond = TNumericLimits<float>::Max();
    /** The horse goes its own way: HeadingYaw and Pace01 replace the rider's for this moment. */
    bool bTakesOver = false;
    float HeadingYaw = 0.0f;
    float Pace01 = 0.0f;
};

/**
 * A named horse (D-CH-09): a character, not a vehicle. The actor is a view of a
 * FTNWKHorseRecord held by UTNWKHorseRegistrySubsystem. It reads the record on spawn and the
 * registry captures it back on stabling, hitching and saving; the actor itself keeps no
 * persistent data (every runtime field is Transient).
 *
 * Locomotion: a gait state machine (walk, trot, canter, gallop, stop, back, rear) sets the
 * character movement's speed, acceleration, braking and turn rate from the gait table. Pace
 * is a held intent. Steering is either a world heading the horse turns to (SetHeadingIntent, for a
 * rider with a camera and for everything that thinks) or a held yaw rate (SetSteerIntent, reins);
 * the last one called wins, and FTNWKHorseSteering shapes both. The animation layer reads GetLocomotionFrame() and
 * the movement component's velocity for motion matching (D-CH-03) and four-hoof placement.
 *
 * Ticks only while moving, mounted or rearing, under STAT_TNWKHorseLocomotion.
 */
UCLASS(Blueprintable)
class TNWKHORSES_API ATNWKHorse : public ACharacter
{
    GENERATED_BODY()

public:
    ATNWKHorse();

    // --- Identity (view of the registry record) ---

    UFUNCTION(BlueprintPure, Category = "Horse")
    FName GetHorseId() const { return HorseId; }

    UFUNCTION(BlueprintPure, Category = "Horse")
    FTNWKHorseAppearance GetAppearance() const { return Appearance; }

    /** Reads a record on spawn. Called by the registry before FinishSpawning. */
    void InitialiseFromRecord(const FTNWKHorseRecord& Record);

    /** Re-applies coat, markings and tack after the registry changes them. */
    void RefreshAppearance(const FTNWKHorseAppearance& NewAppearance);

    /** Writes the actor's changing state (condition, position) into a record. */
    void CaptureIntoRecord(FTNWKHorseRecord& Record) const;

    // --- Locomotion input (from the rider's controller, AI or a scene) ---

    /** Held pace, 0 to 1: trigger depth or a held key. Never a tap count. */
    UFUNCTION(BlueprintCallable, Category = "Horse|Locomotion")
    void SetPaceIntent(float Pace01);

    /**
     * Camera-relative riding: go that way. WorldYaw is the direction the rider wants in world degrees (camera yaw
     * plus the stick's angle), Pace01 the held pace. The horse turns by the short way at a rate its speed allows,
     * collects itself for a sharp turn, and leans. Call it every frame or only on change; at zero pace the horse
     * stops straight and ignores WorldYaw, so a released stick never swings it round.
     */
    UFUNCTION(BlueprintCallable, Category = "Horse|Locomotion")
    void SetHeadingIntent(float WorldYaw, float Pace01);

    /** Turns on the spot to a heading, then settles. For a horse waiting, looking or being led. */
    UFUNCTION(BlueprintCallable, Category = "Horse|Locomotion")
    void FaceHeading(float WorldYaw);

    /**
     * Holds the horse under a speed inside its gait, for keeping level with someone. Zero or less clears it.
     * It never makes the horse faster than its gait.
     */
    UFUNCTION(BlueprintCallable, Category = "Horse|Locomotion")
    void SetSpeedLimit(float MetresPerSecond);

    /** Steer, -1 (left) to 1 (right), scaled by the gait's turn rate. Replaces a heading intent. */
    UFUNCTION(BlueprintCallable, Category = "Horse|Locomotion")
    void SetSteerIntent(float Steer);

    /** Held back-up request; honoured from a standstill only. */
    UFUNCTION(BlueprintCallable, Category = "Horse|Locomotion")
    void SetBackIntent(bool bBack);

    /** Asks the horse to rear (a scene, or fear in US-HOR-02). Returns true if it will. */
    UFUNCTION(BlueprintCallable, Category = "Horse|Locomotion")
    bool RequestRear();

    /** Clears every intent; the horse stops and settles. */
    UFUNCTION(BlueprintCallable, Category = "Horse|Locomotion")
    void ClearIntents();

    UFUNCTION(BlueprintPure, Category = "Horse|Locomotion")
    ETNWKHorseGait GetGait() const { return GaitMachine.GetGait(); }

    UFUNCTION(BlueprintPure, Category = "Horse|Locomotion")
    FTNWKHorseLocomotionFrame GetLocomotionFrame() const { return LocomotionFrame; }

    /** True while above the predictive-streaming speed (10 m/s by default). */
    UFUNCTION(BlueprintPure, Category = "Horse|Streaming")
    bool IsFeedingPredictiveStreaming() const { return bFeedingPredictiveStreaming; }

    /**
     * The body's frame inside the capsule: it leans into turns, pitches with the ground and rises in a rear. The mesh
     * hangs from it; attach stand-in bodies here too. Its rest pose is the capsule's centre.
     */
    UFUNCTION(BlueprintPure, Category = "Horse")
    USceneComponent* GetBodyPivot() const { return BodyPivot; }

    UFUNCTION(BlueprintPure, Category = "Horse")
    UTNWKHorseRiderComponent* GetRiderComponent() const { return RiderComponent; }

    /** Bond, fear, whistle, waiting, following and riding beside someone (US-HOR-02). */
    UFUNCTION(BlueprintPure, Category = "Horse")
    UTNWKHorseBehaviourComponent* GetBehaviour() const { return Behaviour; }

    // --- C++ only, for the behaviour component ---

    void SetReflex(const FTNWKHorseReflex& InReflex);

    /** True while someone is asking the horse to go somewhere. */
    bool HasPaceIntent() const { return PaceIntent > 0.0f; }

    /** Where the horse is being asked to go: the heading intent, or straight on. */
    float GetWantedYaw() const;

    /** Leaves the ground with this upward speed, keeping its way. False unless it is on its feet and moving on. */
    bool Leap(float UpMetresPerSecond);

    /** In the traces (US-HOR-03): the wagon moves the horse, and the horse only shows how it is going. */
    void EnterHarness();
    void DriveInHarness(const FVector& Feet, float Yaw, float SpeedMetresPerSecond, float SlopePitchDegrees, float DeltaSeconds);
    void LeaveHarness();
    bool IsInHarness() const { return bInHarness; }

    /** Hidden state (D-CH-10): never route it to a screen, sound, rumble or the light bar. */
    float GetBond() const { return RuntimeCondition.Bond; }
    void AddBond(float Amount);

    /** The gait table in use: the gait set's, or the built-in defaults. */
    const FTNWKHorseGaitTable& GetGaitTable() const { return GaitMachine.GetTable(); }

    /** Restarts ticking after an intent or mount change. */
    void WakeLocomotion();

    UPROPERTY(BlueprintAssignable, Category = "Horse|Locomotion")
    FTNWKOnHorseGaitChanged OnGaitChanged;

    /** world-streaming subscribes to add or remove this horse as a predictive source (US-WLD-01). */
    UPROPERTY(BlueprintAssignable, Category = "Horse|Streaming")
    FTNWKOnHorsePredictiveStreaming OnPredictiveStreamingChanged;

protected:
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

    /** Art hook: apply the layered coat material, markings masks and tack kit meshes. */
    UFUNCTION(BlueprintImplementableEvent, Category = "Horse")
    void ReceiveAppearanceApplied(const FTNWKHorseAppearance& NewAppearance);

    /** Optional data; the built-in gait table is used when unset. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Horse|Locomotion")
    TObjectPtr<UTNWKHorseGaitSet> GaitSet;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Horse")
    TObjectPtr<UTNWKHorseRiderComponent> RiderComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Horse")
    TObjectPtr<USceneComponent> BodyPivot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Horse")
    TObjectPtr<UTNWKHorseBehaviourComponent> Behaviour;

private:
    void ApplyGaitToMovement(ETNWKHorseGait Gait);
    /** Turns the horse and its momentum together, so it never skates out of a turn. Returns the yaw rate used. */
    float UpdateTurn(ETNWKHorseGait Gait, bool bToHeading, float Heading, float DeltaSeconds);
    void UpdateBodyPose(float DeltaSeconds);
    void UpdateCondition(float DeltaSeconds);
    void UpdateLocomotionFrame(float YawRateDegreesPerSecond);
    void UpdatePredictiveStreaming();
    float GetForwardSpeedMetresPerSecond() const;
    float ComputeSlopePitchDegrees(bool& bOutWalkable) const;
    bool ShouldSleep() const;

    FTNWKGaitStateMachine GaitMachine;

    UPROPERTY(Transient)
    FName HorseId;

    UPROPERTY(Transient)
    FTNWKHorseAppearance Appearance;

    /** Working copy of the record's condition; captured back by the registry. Not Blueprint-visible (D-CH-10). */
    UPROPERTY(Transient)
    FTNWKHorseCondition RuntimeCondition;

    UPROPERTY(Transient)
    float BondFloor = 0.0f;

    UPROPERTY(Transient)
    FTNWKHorseLocomotionFrame LocomotionFrame;

    float PaceIntent = 0.0f;
    FTNWKHorseReflex Reflex;
    float SteerIntent = 0.0f;
    float HeadingIntent = 0.0f;
    float SpeedLimit = 0.0f;
    float YawRate = 0.0f;
    float BodyPitch = 0.0f;
    bool bHeadingMode = false;
    /** Turning on the spot with no pace, until the heading is reached. */
    bool bFacing = false;
    bool bBackIntent = false;
    bool bRearRequested = false;
    bool bWinded = false;
    bool bFeedingPredictiveStreaming = false;
    bool bInHarness = false;
};
