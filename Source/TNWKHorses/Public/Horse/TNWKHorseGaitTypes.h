#pragma once

// Gait data (HRS-02, HRS-03). Gait speeds, turn rates and rider posture are data, so the
// TEMP_ clip database (D-CH-16) and a captured or hand-keyed one (CAP-05) swap without
// code. Built-in defaults let the horse run before any data asset exists.

#include "CoreMinimal.h"
#include "Horse/TNWKHorseTypes.h"
#include "TNWKHorseGaitTypes.generated.h"

/**
 * Where the rider's body should be for a gait, relative to the saddle socket. The rider
 * layer (character-animation) pins pelvis to saddle, feet to stirrups and hands to reins;
 * these are the targets it blends toward. HRS-03 and US-HOR-01 criterion 3: the pelvis
 * stays within 2 cm of the saddle at every gait, so PelvisOffsetCm never exceeds
 * MaxPelvisOffsetCm and lean comes from the torso, not the seat.
 */
USTRUCT(BlueprintType)
struct TNWKHORSES_API FTNWKRiderPostureTarget
{
    GENERATED_BODY()

    static constexpr float MaxPelvisOffsetCm = 2.0f;

    /** Pelvis offset from the saddle socket in the socket's space, centimetres. Clamped to 2 cm. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rider")
    FVector PelvisOffsetCm = FVector::ZeroVector;

    /** Torso pitch in degrees; positive leans forward over the withers. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rider", meta = (ClampMin = "-30", ClampMax = "35"))
    float TorsoPitchDegrees = 0.0f;

    /** How much of the horse's turn lean the rider follows, 0 to 1. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rider", meta = (ClampMin = "0", ClampMax = "1"))
    float LeanIntoTurnScale = 0.5f;

    /** How far the hands move forward along the reins from the rest pose, centimetres. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rider", meta = (ClampMin = "0", ClampMax = "30"))
    float HandsForwardCm = 0.0f;

    /** How much of the terrain pitch the rider's torso counters to stay upright, 0 to 1. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rider", meta = (ClampMin = "0", ClampMax = "1"))
    float SlopeCompensation = 0.6f;

    /** Returns a copy with the pelvis offset clamped to MaxPelvisOffsetCm. */
    FTNWKRiderPostureTarget Sanitised() const;
};

/** Tuning for one gait. Speeds in metres per second, as the backlog writes them. */
USTRUCT(BlueprintType)
struct TNWKHORSES_API FTNWKGaitSettings
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gait")
    ETNWKHorseGait Gait = ETNWKHorseGait::Walk;

    /** Target ground speed. Backing uses it as a reverse speed. Zero for Stand, Stop and Rear. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gait", meta = (ClampMin = "0", ClampMax = "20"))
    float SpeedMetresPerSecond = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gait", meta = (ClampMin = "0.1", ClampMax = "20"))
    float AccelerationMetresPerSecondSquared = 2.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gait", meta = (ClampMin = "0.1", ClampMax = "20"))
    float BrakingMetresPerSecondSquared = 3.0f;

    /** Peak yaw rate. Faster gaits turn wider; between gaits it follows ground speed (FTNWKHorseSteering). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gait", meta = (ClampMin = "0", ClampMax = "360"))
    float TurnRateDegreesPerSecond = 90.0f;

    /** Pace intent (0 to 1, trigger depth or held key) at which the horse moves up into this gait. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gait", meta = (ClampMin = "0", ClampMax = "1"))
    float PaceThreshold = 0.0f;

    /** Minimum time in this gait before the next step up or down, so gaits never flicker. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gait", meta = (ClampMin = "0", ClampMax = "3"))
    float MinDwellSeconds = 0.4f;

    /** Change of the hidden stamina value per second in this gait; negative drains. C++ only. */
    UPROPERTY(EditAnywhere, Category = "Gait")
    float StaminaRatePerSecond = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gait")
    FTNWKRiderPostureTarget RiderPosture;

    /** The proposed default for a gait (walk 1.7, trot 3.5, canter 6.0, gallop 13 m/s). */
    static FTNWKGaitSettings MakeDefault(ETNWKHorseGait InGait);
};

/** The whole gait table plus transition rules. */
USTRUCT(BlueprintType)
struct TNWKHORSES_API FTNWKHorseGaitTable
{
    GENERATED_BODY()

    /** One entry per gait. A missing gait falls back to its built-in default. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gait", meta = (TitleProperty = "Gait"))
    TArray<FTNWKGaitSettings> Gaits;

    /** Pace must fall this far below a gait's threshold before the horse drops out of it. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gait", meta = (ClampMin = "0", ClampMax = "0.3"))
    float PaceHysteresis = 0.05f;

    /** Below this ground speed, Stop settles into Stand and Stand may begin backing. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gait", meta = (ClampMin = "0", ClampMax = "1"))
    float StandSpeedMetresPerSecond = 0.2f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gait", meta = (ClampMin = "0.5", ClampMax = "4"))
    float RearDurationSeconds = 1.6f;

    /** Time to ease from straight to the gait's peak yaw rate, and back. Short: the horse answers at once. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gait", meta = (ClampMin = "0.05", ClampMax = "1"))
    float TurnEaseSeconds = 0.22f;

    /** Below this hidden stamina value the horse will not gallop; C++ only. */
    UPROPERTY(EditAnywhere, Category = "Gait", meta = (ClampMin = "0", ClampMax = "1"))
    float GallopStaminaFloor = 0.15f;

    /** Stamina must recover this far above the floor before galloping again; C++ only. */
    UPROPERTY(EditAnywhere, Category = "Gait", meta = (ClampMin = "0", ClampMax = "1"))
    float GallopStaminaRecovery = 0.15f;

    /** Above this speed the horse feeds world-streaming's predictive source (WORLD_STREAMING_ARCHITECTURE.md). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Streaming", meta = (ClampMin = "1", ClampMax = "20"))
    float PredictiveStreamingEnterMetresPerSecond = 10.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Streaming", meta = (ClampMin = "1", ClampMax = "20"))
    float PredictiveStreamingExitMetresPerSecond = 9.0f;

    /** The gait's settings, or its built-in default when the table has no entry. */
    FTNWKGaitSettings Get(ETNWKHorseGait Gait) const;

    /** A table holding every built-in default. */
    static FTNWKHorseGaitTable MakeDefault();
};

/**
 * What the animation layer reads each frame: the motion-matching hook. A Pose Search
 * trajectory and the four-hoof Control Rig read velocity from the movement component;
 * this adds the gait the state machine chose and the terrain the horse stands on.
 */
USTRUCT(BlueprintType)
struct TNWKHORSES_API FTNWKHorseLocomotionFrame
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Horse|Locomotion")
    ETNWKHorseGait Gait = ETNWKHorseGait::Stand;

    UPROPERTY(BlueprintReadOnly, Category = "Horse|Locomotion")
    ETNWKHorseGait PreviousGait = ETNWKHorseGait::Stand;

    UPROPERTY(BlueprintReadOnly, Category = "Horse|Locomotion")
    float TimeInGaitSeconds = 0.0f;

    /** Signed speed along the horse's facing; negative while backing. */
    UPROPERTY(BlueprintReadOnly, Category = "Horse|Locomotion")
    float ForwardSpeedMetresPerSecond = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category = "Horse|Locomotion")
    float YawRateDegreesPerSecond = 0.0f;

    /** Lean into the turn; positive leans right. */
    UPROPERTY(BlueprintReadOnly, Category = "Horse|Locomotion")
    float LeanDegrees = 0.0f;

    /** Ground pitch along the horse's facing; positive uphill. Drives pelvis pitch to slope. */
    UPROPERTY(BlueprintReadOnly, Category = "Horse|Locomotion")
    float SlopePitchDegrees = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category = "Horse|Locomotion")
    bool bOnWalkableGround = true;

    UPROPERTY(BlueprintReadOnly, Category = "Horse|Locomotion")
    bool bHasRider = false;
};
