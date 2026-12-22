#pragma once

#include "CoreMinimal.h"
#include "CollisionQueryParams.h"
#include "Components/ActorComponent.h"
#include "Wagon/TNWKWagonRig.h"
#include "TNWKWagonDriveComponent.generated.h"

class ATNWKHorse;
class USceneComponent;
class USplineComponent;

/** Who has the lines. */
UENUM(BlueprintType)
enum class ETNWKWagonDriving : uint8
{
    /** Straight ahead at the target speed: a scripted move. */
    Straight,
    /** Along a road at the target speed. */
    Road,
    /** Along a road, keeping company with someone riding beside. */
    Escort,
    /** A driver's lines: heading, pace and brake, held. */
    Driver
};

/**
 * Moves its owner as a horse-drawn wagon (HRS-07). The owner's root sits on the ground midway between the axles, facing
 * +X; place it anywhere and the wagon carries on from there. It follows the ground under four wheels, swings the front
 * axle and the team, turns the wheels, stops for anything in the team's way, and never drives its bed through a wall.
 *
 * Costs nothing while it stands. Coupling is one way: the team's pace sets the wagon's, and nothing shoves the horses.
 */
UCLASS(ClassGroup = (TNWK), meta = (BlueprintSpawnableComponent))
class TNWKHORSES_API UTNWKWagonDriveComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UTNWKWagonDriveComponent();

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wagon")
    FTNWKWagonShape Shape;

    /** Off for a set piece on a floor with no collision. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wagon")
    bool bFollowGround = true;

    /** Stops for people, animals and things ahead of the team. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wagon")
    bool bMindsTheWay = true;

    // --- Driving ---

    /** Straight ahead, or along the road once one is set. Centimetres per second; negative backs the team. */
    UFUNCTION(BlueprintCallable, Category = "Wagon")
    void SetTargetSpeed(float CmPerSecond);

    /** The road to follow from here on. It joins the road at its nearest point. */
    UFUNCTION(BlueprintCallable, Category = "Wagon")
    void SetRoad(const TArray<FVector>& Points);

    UFUNCTION(BlueprintCallable, Category = "Wagon")
    void SetRoadFromSpline(const USplineComponent* Spline);

    /** Stops with the front axle this far along the road, in metres. Negative for the road's end. */
    UFUNCTION(BlueprintCallable, Category = "Wagon")
    void SetStopAt(float RoadDistance);

    /**
     * Keeps a rider company along the road: matches their pace, stays about LeadMetres ahead of them, eases up when they
     * fall behind and waits when they stop to look at something. Null goes back to the target speed.
     */
    UFUNCTION(BlueprintCallable, Category = "Wagon")
    void SetEscort(AActor* InRider, float LeadMetres = 1.0f);

    /** A driver's hands (player or AI off the road): the way to go in world degrees, a held pace, and the brake lever. */
    UFUNCTION(BlueprintCallable, Category = "Wagon")
    void SetDriverIntent(float WorldYaw, float Pace01, float Brake01 = 0.0f);

    /** Backs the team slowly for as long as it is held. */
    UFUNCTION(BlueprintCallable, Category = "Wagon")
    void SetDriverBacking(bool bBacking);

    /** Dead stop with the pole straight, for a scene placing the wagon. */
    UFUNCTION(BlueprintCallable, Category = "Wagon")
    void StopNow();

    /** People and cargo aboard, from FTNWKConvoyLoad. Never shown. */
    void SetLoadKg(float Kilograms) { LoadKg = FMath::Max(0.0f, Kilograms); }

    /** From MPC_World, 0 to 1. */
    UFUNCTION(BlueprintCallable, Category = "Wagon")
    void SetWeather(float Wetness, float SnowAmount);

    // --- The parts it moves ---

    /** Wheels in the order front left, front right, rear left, rear right; each turns about its own Y. */
    void SetWheels(TConstArrayView<USceneComponent*> InWheels);

    /** Whatever swings with the pole: front axle, pole, singletrees. Turns about its own Z. */
    void SetFrontAxle(USceneComponent* InFrontAxle) { FrontAxle = InFrontAxle; }

    /** Bodies in the team's places: left wheeler, right wheeler, left leader, right leader. Feet at their origin, facing +X. */
    void SetTeam(TConstArrayView<USceneComponent*> InTeam);

    /** Puts a real horse in the traces. It keeps its name and record; the wagon moves it until Unhitch. */
    UFUNCTION(BlueprintCallable, Category = "Wagon")
    void Hitch(ATNWKHorse* Horse, int32 Place);

    UFUNCTION(BlueprintCallable, Category = "Wagon")
    void Unhitch();

    // --- Reading it ---

    /** Centimetres per second along the wagon. */
    UFUNCTION(BlueprintPure, Category = "Wagon")
    float GetSpeed() const { return Rig.GetSpeed() * 100.0f; }

    /** Just in front of the foremost horses. */
    UFUNCTION(BlueprintPure, Category = "Wagon")
    FVector GetLeadLocation() const;

    UFUNCTION(BlueprintPure, Category = "Wagon")
    float GetRoadMetres() const { return RoadMetres; }

    UFUNCTION(BlueprintPure, Category = "Wagon")
    float GetRoadLength() const { return Road.LengthMetres(); }

    /** True while something ahead is holding the team up. */
    UFUNCTION(BlueprintPure, Category = "Wagon")
    bool IsHeldUp() const { return bHeldUp; }

    float GetPoleAngle() const { return Rig.GetPoleAngle(); }

    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    FTNWKWagonCommand MakeCommand(const FVector& Location, float Yaw, float DeltaSeconds);
    float EscortSpeed(float DeltaSeconds);
    /** Clear road ahead of the foremost horse, in metres, up to See. */
    float ClearAhead(const FVector& Location, float Yaw, float See) const;
    bool WouldHit(const FVector& FromLocation, const FVector& ToLocation, const FQuat& Rotation) const;
    void SettleOnGround(FVector& InOutLocation, float Yaw, float DeltaSeconds);
    void PlaceParts(const FVector& Location, float Yaw, float DeltaSeconds);
    void SetDriving(ETNWKWagonDriving NewDriving);
    FCollisionQueryParams MakeParams() const;

    /** The wagon, its team and everyone aboard, left out of its own queries. Refreshed when it looks ahead. */
    FCollisionQueryParams Aboard;
    FTNWKWagonRig Rig;
    FTNWKRoadPath Road;
    ETNWKWagonDriving Driving = ETNWKWagonDriving::Straight;

    float TargetSpeed = 0.0f;
    float RoadMetres = 0.0f;
    float StopAt = -1.0f;
    float DriverYaw = 0.0f;
    float DriverPace = 0.0f;
    float DriverBrake = 0.0f;
    bool bDriverBacking = false;

    UPROPERTY(Transient)
    TWeakObjectPtr<AActor> Rider;
    float RiderLead = 1.0f;
    float RiderSpeed = 0.0f;
    FVector RiderWas = FVector::ZeroVector;
    bool bRiderSeen = false;

    float LoadKg = 0.0f;
    float Wet = 0.0f;
    float Snow = 0.0f;
    float Pitch = 0.0f;
    float Roll = 0.0f;
    float SinceLook = 0.0f;
    float Clear = 1000.0f;
    bool bHeldUp = false;
    /** One more pass is due although it stands: it was just placed, stopped or given parts. */
    bool bUnsettled = true;
    bool bSnapToGround = true;
    FVector LastLocation = FVector::ZeroVector;
    float LastYaw = 0.0f;

    UPROPERTY(Transient)
    TArray<TObjectPtr<USceneComponent>> Wheels;
    TArray<FVector> WheelRest;
    float TeamPitch[4] = {};

    UPROPERTY(Transient)
    TObjectPtr<USceneComponent> FrontAxle;

    UPROPERTY(Transient)
    TArray<TObjectPtr<USceneComponent>> Team;

    UPROPERTY(Transient)
    TArray<TWeakObjectPtr<ATNWKHorse>> Hitched;
};
