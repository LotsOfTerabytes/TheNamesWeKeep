#pragma once

// A horse's temper (HRS-04, HRS-05, D-CH-10): how much it trusts, what frightens it and what it does about it.
// Pure logic with no world, tested by TNWK.Horses.Bond, TNWK.Horses.Fear and TNWK.Horses.ThrowSafety.
//
// Nothing here is Blueprint-visible and nothing here may reach a screen, a sound cue, rumble or the light bar. The
// player learns a horse's mind from what the horse does: how far it comes, how soon, and how still it stands.

#include "CoreMinimal.h"
#include "TNWKHorseTemper.generated.h"

/** What a person does for a horse. */
UENUM(BlueprintType)
enum class ETNWKHorseCare : uint8
{
    Groom,
    Feed,
    Calm,
    /** A minute in the saddle without a fright. */
    Ride
};

/** Things a horse minds. Thunder and a train whistle are Noise. */
UENUM(BlueprintType)
enum class ETNWKHorseStimulus : uint8
{
    Gunfire,
    Fire,
    Predator,
    Crowd,
    Noise
};

/** What the horse is seen to do. For animation and sound as behaviour, never as a readout. */
UENUM(BlueprintType)
enum class ETNWKHorseMood : uint8
{
    Settled,
    /** Head up, ears towards it. */
    Alert,
    /** Will not go that way. */
    Balking,
    /** A quick sidestep away. */
    Shying,
    Bolting,
    Rearing
};

struct TNWKHORSES_API FTNWKHorseTemper
{
    /** How far off a whistle still brings the horse. */
    static float WhistleRangeMetres(float Bond);

    /** From hearing the whistle to moving off. */
    static float ResponseSeconds(float Bond);

    /**
     * How strong a stimulus (0 to 1, as it reaches the horse) has to be before the horse moves its feet. A rider
     * steadies it. Spirit is the horse's own unevenness for this one moment, -1 to 1.
     */
    static float NerveAgainst(float Bond, bool bRidden, float Spirit);

    /** Fright lost each second. Being calmed trebles it. */
    static float SettlingPerSecond(float Bond, bool bBeingCalmed);

    /** Bond gained by an act of care. The same care again within minutes counts for little, and it slows as it grows. */
    static float BondGain(ETNWKHorseCare Care, float Bond, float SecondsSinceSameCare);

    /** How strongly a stimulus reaches a horse, 0 to 1. */
    static float Reaching(float Strength, float DistanceMetres, float RangeMetres);

    /**
     * How near a horse will go to a fire of this strength, whatever its bond (C5_04). A burning building is 1 and
     * keeps it 30 m off; a cook fire is 0.1. A led horse trusts the person on foot and goes nearer.
     */
    static float FireStandoffMetres(float Strength, bool bLed);
};

/** Fright building and fading in one horse. */
struct TNWKHORSES_API FTNWKHorseFright
{
    /** A sudden thing reaches the horse. Returns what it does now; Settled when it only notes it or is already reacting. */
    ETNWKHorseMood Startle(float Reaching, float Nerve);

    /** Fades fright. Call each think. */
    void Settle(float DeltaSeconds, float PerSecond);

    /** A hand on the neck takes most of it away at once. */
    void Soothe() { Level *= 0.35f; }

    void Reset() { Level = 0.0f; SinceReaction = 100.0f; }

    /** Head up and listening, though not moving. */
    bool IsOnEdge() const { return Level > 0.12f; }

private:
    float Level = 0.0f;
    float SinceReaction = 100.0f;
};

/** What is known about where a thrown rider would land. */
struct TNWKHORSES_API FTNWKThrowLanding
{
    /** Drop from the horse's feet to the ground at the landing; a missing floor counts as a very long drop. */
    float DropMetres = 0.0f;
    float WaterDepthMetres = 0.0f;
    bool bBlocked = false;
    bool bInFire = false;
    /** Seconds until a train reaches the landing. Large when it is not on a line. */
    float SecondsToTrain = 1000.0f;
};

/** Throw safety (D-CH-14): a landing that could kill anyone is refused, and the throw becomes a rear. */
struct TNWKHORSES_API FTNWKThrowSafety
{
    static constexpr float MaxDropMetres = 1.5f;
    static constexpr float MaxWaterMetres = 0.5f;
    static constexpr float MinTrainSeconds = 10.0f;

    static bool IsSafe(const FTNWKThrowLanding& Landing);
};
