#pragma once

// Riding together (HRS-08, DLG-06): where a companion's horse should be, and how fast, to stay beside someone and talk.
// Pure logic with no world, tested by TNWK.Horses.Formation. The behaviour component and the wagon both use it.

#include "CoreMinimal.h"
#include "TNWKRideFormation.generated.h"

struct FTNWKHorseGaitTable;

UENUM(BlueprintType)
enum class ETNWKRideShape : uint8
{
    /** Level with the leader, close enough to talk without raising a voice. */
    Abreast,
    /** Behind, for a narrow trail. */
    SingleFile,
    /** Out past the wheels, level with the driver's bench. */
    BesideWagon
};

/** How the leader or a follower is moving, in world centimetres and metres per second. */
struct TNWKHORSES_API FTNWKRideMotion
{
    FVector Location = FVector::ZeroVector;
    /** Direction of travel. */
    float Yaw = 0.0f;
    float SpeedMetresPerSecond = 0.0f;
};

/** What the follower's horse should do now. */
struct TNWKHORSES_API FTNWKRideOrder
{
    float HeadingYaw = 0.0f;
    float Pace01 = 0.0f;
    /** Holds the horse inside its gait so it stays level. */
    float SpeedMetresPerSecond = 0.0f;
    /** In place and the leader has stopped: stand and face the leader's way. */
    bool bStand = false;
    /** Where the follower should be, in world centimetres. */
    FVector Slot = FVector::ZeroVector;
};

struct TNWKHORSES_API FTNWKRideFormation
{
    /** Leader-space offset in centimetres. Place counts from 1; odd places ride right, even left, unless Side says. */
    static FVector SlotOffset(ETNWKRideShape Shape, int32 Place, int32 Side);

    /**
     * The order that brings a follower to its place and keeps it there: it aims half a second ahead of the leader, may
     * go one gait faster to close a gap, and eases off rather than turning back when it is a little ahead.
     */
    static FTNWKRideOrder Solve(const FTNWKRideMotion& Leader, const FTNWKRideMotion& Follower, const FVector& SlotOffsetCm,
        const FTNWKHorseGaitTable& Table);

    /** Held pace for a ground speed: the slowest gait that can carry it. */
    static float PaceForSpeed(const FTNWKHorseGaitTable& Table, float SpeedMetresPerSecond);
};

/** Talking range (DLG-06): out at 12 m, back in at 10 m, never two changes within a second. */
struct TNWKHORSES_API FTNWKTalkRange
{
    static constexpr float OutMetres = 12.0f;
    static constexpr float InMetres = 10.0f;
    static constexpr float MinSecondsBetween = 1.0f;

    /** Returns true when the state changed; read bInRange for which way. */
    bool Update(float DistanceMetres, float DeltaSeconds);

    bool bInRange = true;

private:
    float SinceChange = MinSecondsBetween;
};
