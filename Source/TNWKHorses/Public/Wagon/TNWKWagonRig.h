#pragma once

// How a horse-drawn wagon moves (HRS-07): pure logic with no world, tested by TNWK.Wagons.Rig and TNWK.Wagons.Road.
//
// Geometry: the front axle turns on a king pin, the pole is fixed to that axle, and the wheel pair is hitched either
// side of the pole; a lead pair goes in front of them. So the team steers by walking the pole round, the front axle
// follows the pole, and the bed follows the front axle, cutting the corner as a real one does. The turning circle comes
// from how far the axle turns before a wheel meets the bed.
//
// Pull: each horse gives a steady power and a limited force, so weight, mud, snow and grade set the pace. Nothing pushes
// back on the horses: coupling is one way, which is also why the team cannot be overrun and the bed cannot jitter.

#include "CoreMinimal.h"
#include "TNWKWagonRig.generated.h"

/** A wagon and its team. Lengths in centimetres along the wagon's own forward, measured from midway between the axles. */
USTRUCT(BlueprintType)
struct TNWKHORSES_API FTNWKWagonShape
{
    GENERATED_BODY()

    /** 2 for a pair, 4 for wheelers and leaders. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wagon", meta = (ClampMin = "2", ClampMax = "4"))
    int32 Horses = 2;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wagon")
    float WheelbaseCm = 190.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wagon")
    float TrackCm = 148.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wagon")
    float WheelRadiusCm = 52.0f;

    /** From the front axle to the middle of the wheel pair. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wagon")
    float WheelersAheadCm = 195.0f;

    /** From the wheel pair to the lead pair. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wagon")
    float LeadersAheadCm = 290.0f;

    /** Half the distance between the two horses of a pair. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wagon")
    float PairHalfWidthCm = 48.0f;

    /** How far the front axle turns either way. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wagon", meta = (ClampMin = "10", ClampMax = "80"))
    float FullLockDegrees = 48.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wagon")
    float EmptyKg = 650.0f;

    /** Pull resistance on a dry dirt road, as a share of weight. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wagon")
    float RollingShare = 0.05f;

    /** Fastest the team is driven, whatever the load. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wagon")
    float TopSpeedMetresPerSecond = 5.5f;

    /** A light company coach behind a fast pair. */
    static FTNWKWagonShape Coach();
    /** Rosa's freight wagon behind four. */
    static FTNWKWagonShape FourHorseFreight();
};

/** The ground and the load now. */
struct TNWKHORSES_API FTNWKWagonBurden
{
    float LoadKg = 0.0f;
    /** Positive uphill along the wagon. */
    float GradeDegrees = 0.0f;
    /** 0 to 1, from MPC_World. */
    float Wetness = 0.0f;
    float SnowAmount = 0.0f;
};

struct TNWKHORSES_API FTNWKWagonCommand
{
    /** Wanted ground speed; negative backs the team. */
    float SpeedMetresPerSecond = 0.0f;
    /** The way the pole should point. Without it the team goes straight on. */
    TOptional<float> HeadingYaw;
    /** The lever, 0 to 1. */
    float Brake01 = 0.0f;
};

struct TNWKHORSES_API FTNWKWagonRig
{
    static constexpr float MaxAcceleration = 1.6f;
    static constexpr float EaseBraking = 2.2f;
    static constexpr float LeverBraking = 1.6f;
    static constexpr float BackingSpeed = 0.6f;

    /** Steady speed the team can hold with this burden. */
    static float SpeedForBurden(const FTNWKWagonShape& Shape, const FTNWKWagonBurden& Burden);

    /** Smallest circle the outside front wheel runs, as a radius in metres. */
    static float TurningRadiusMetres(const FTNWKWagonShape& Shape);

    /** Moves the wagon on. Location is midway between the axles, in centimetres; height is left alone. */
    void Advance(const FTNWKWagonShape& Shape, const FTNWKWagonBurden& Burden, const FTNWKWagonCommand& Command, float DeltaSeconds,
        FVector& InOutLocation, float& InOutYaw);

    /** Stops dead with the pole straight, for a scene that places the wagon. */
    void Halt();

    /** Stops dead with the pole where it is: the bed has met something. */
    void Block() { Speed = 0.0f; }

    /** A horse's place in the world. 0 and 1 are the wheelers, left then right; 2 and 3 the leaders. Height is the wagon's. */
    void TeamPlace(const FTNWKWagonShape& Shape, int32 Horse, const FVector& Location, float Yaw, FVector& OutLocation, float& OutYaw) const;

    float GetSpeed() const { return Speed; }
    float GetPoleAngle() const { return PoleAngle; }
    /** Metres the front and rear wheels have rolled since the last Halt, for turning them. */
    float GetFrontRolled() const { return FrontRolled; }
    float GetRearRolled() const { return RearRolled; }

private:
    void Step(const FTNWKWagonShape& Shape, const FTNWKWagonBurden& Burden, const FTNWKWagonCommand& Command, float DeltaSeconds,
        FVector& InOutLocation, float& InOutYaw);

    float Speed = 0.0f;
    float PoleAngle = 0.0f;
    /** The leaders bend into a turn before the pole does. */
    float LeadersAngle = 0.0f;
    float FrontRolled = 0.0f;
    float RearRolled = 0.0f;
};

/** A road as a line of points, with distances along it in metres. */
struct TNWKHORSES_API FTNWKRoadPath
{
    void SetPoints(TConstArrayView<FVector> InPoints);
    bool IsValid() const { return Points.Num() >= 2; }
    float LengthMetres() const { return Along.Num() > 0 ? Along.Last() : 0.0f; }

    FVector PointAt(float Metres) const;
    float YawAt(float Metres) const;

    /** Distance along the road of the point nearest Location, looking only between From and To. */
    float Nearest(const FVector& Location, float FromMetres, float ToMetres) const;

    /** Fastest a wagon should take the bend between here and a little way on. */
    float SpeedForBend(float Metres) const;

private:
    int32 SegmentAt(float Metres) const;

    TArray<FVector> Points;
    TArray<float> Along;
};
