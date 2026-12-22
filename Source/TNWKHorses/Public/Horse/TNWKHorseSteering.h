#pragma once

// How a horse turns (HRS-02): pure logic with no world, tested directly (TNWK.Horses.Steering*).
//
// The rider points where they want to go and the horse goes there. What each gait changes is the shape of the
// turn, never whether the horse answers:
// - The peak yaw rate falls smoothly with ground speed, so there is no step at a gait change: a standing horse
//   spins about its hocks, a galloping one runs a real arc.
// - Yaw rate eases in and out over a fixed short time, and never overshoots the heading.
// - A sharp turn slows the horse by itself, and the slower it goes the tighter it turns.
// - The horse leans into the turn.

#include "CoreMinimal.h"
#include "Horse/TNWKHorseGaitTypes.h"

struct TNWKHORSES_API FTNWKHorseSteering
{
    /** Heading errors under this need no slowing. */
    static constexpr float FreeTurnDegrees = 35.0f;
    /** Heading errors from here up get the slowest, tightest turn. */
    static constexpr float SharpTurnDegrees = 130.0f;
    static constexpr float MaxLeanDegrees = 10.0f;

    /** Shortest signed turn from one yaw to another, (-180, 180]. Positive turns right. */
    static float HeadingError(float FromYaw, float ToYaw);

    /** Peak yaw rate at a ground speed, interpolated between the forward gaits in the table. */
    static float PeakYawRate(const FTNWKHorseGaitTable& Table, float SpeedMetresPerSecond);

    /** Next yaw rate while turning towards a heading. Rate times DeltaSeconds never passes the heading. */
    static float AdvanceTowardHeading(float CurrentRate, float HeadingErrorDegrees, float PeakRate, float EaseSeconds, float DeltaSeconds);

    /** Next yaw rate while following a held rate (reins held to one side). */
    static float AdvanceTowardRate(float CurrentRate, float WantedRate, float PeakRate, float EaseSeconds, float DeltaSeconds);

    /** The fastest the horse carries itself through a turn this sharp, given the speed the rider asked for. */
    static float TurnSpeedCap(float AskedSpeedMetresPerSecond, float HeadingErrorDegrees);

    /** 0 to 1: how much of its speed a horse keeps on a slope. Positive pitch is uphill. */
    static float SlopeSpeedScale(float SlopePitchDegrees);

    /** The pace intent that keeps the gait suited to a speed cap, so a hard turn at a gallop is collected into a canter. */
    static float PaceCeilingForSpeed(const FTNWKHorseGaitTable& Table, float SpeedCapMetresPerSecond);

    /** Lean into the turn in degrees; positive leans right. */
    static float LeanForTurn(float ForwardSpeedMetresPerSecond, float YawRateDegreesPerSecond);

    /**
     * Where the body sits relative to the capsule's centre: leaned and pitched about the ground under it, and
     * reared about the hind feet. RearAlpha is 0 on four feet and 1 at the top of a rear.
     */
    static FTransform BodyPose(float LeanDegrees, float PitchDegrees, float RearAlpha, float CapsuleHalfHeightCm);
};
