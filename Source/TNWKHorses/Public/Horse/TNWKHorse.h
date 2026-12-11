#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Horse/TNWKHorseTypes.h"
#include "Horse/TNWKHorseGaitTypes.h"
#include "Horse/TNWKHorseGaitStateMachine.h"
#include "TNWKHorse.generated.h"

class ATNWKHorse;
class UTNWKHorseGaitSet;
class UTNWKHorseRiderComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTNWKOnHorseGaitChanged, ETNWKHorseGait, PreviousGait, ETNWKHorseGait, NewGait);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTNWKOnHorsePredictiveStreaming, ATNWKHorse*, Horse, bool, bFeeding);

/**
 * A named horse (D-CH-09): a character, not a vehicle. The actor is a view of a
 * FTNWKHorseRecord held by UTNWKHorseRegistrySubsystem. It reads the record on spawn and the
 * registry captures it back on stabling, hitching and saving; the actor itself keeps no
 * persistent data (every runtime field is Transient).
 *
 * Locomotion: a gait state machine (walk, trot, canter, gallop, stop, back, rear) sets the
 * character movement's speed, acceleration, braking and turn rate from the gait table. Pace
 * is a held intent, steering a yaw rate. The animation layer reads GetLocomotionFrame() and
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

    /** Steer, -1 (left) to 1 (right), scaled by the gait's turn rate. */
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

    UFUNCTION(BlueprintPure, Category = "Horse")
    UTNWKHorseRiderComponent* GetRiderComponent() const { return RiderComponent; }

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

private:
    void ApplyGaitToMovement(ETNWKHorseGait Gait);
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
    float SteerIntent = 0.0f;
    bool bBackIntent = false;
    bool bRearRequested = false;
    bool bWinded = false;
    bool bFeedingPredictiveStreaming = false;
};
