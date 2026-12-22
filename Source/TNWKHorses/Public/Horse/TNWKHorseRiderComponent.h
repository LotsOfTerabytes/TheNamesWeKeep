#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Horse/TNWKHorseTypes.h"
#include "Horse/TNWKHorseGaitTypes.h"
#include "TNWKHorseRiderComponent.generated.h"

class ATNWKHorse;

UENUM(BlueprintType)
enum class ETNWKMountState : uint8
{
    Riderless,
    Mounting,
    Mounted,
    Dismounting
};

/** Why a mount or dismount was refused. None means it may go ahead. */
UENUM(BlueprintType)
enum class ETNWKMountRefusal : uint8
{
    None,
    NotARider,
    Occupied,
    NoRider,
    HorseMoving,
    HorseRearing,
    SideBlocked,
    Busy
};

/** The inputs to a mount or dismount decision, separated from the world so they are testable. */
struct TNWKHORSES_API FTNWKMountQuery
{
    ETNWKMountState State = ETNWKMountState::Riderless;
    ETNWKHorseGait Gait = ETNWKHorseGait::Stand;
    float GroundSpeedMetresPerSecond = 0.0f;
    float MaxSpeedMetresPerSecond = 0.3f;
    bool bRiderImplementsInterface = true;
    bool bSideClear = true;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTNWKOnRiderMountChanged, AActor*, Rider, ETNWKMountSide, Side);

/**
 * Seats one rider on a horse (HRS-03): mount and dismount from both sides, the saddle
 * attachment that pins the pelvis, and the per-gait posture targets the rider layer
 * follows. Does not tick: the horse pushes posture on gait changes.
 */
UCLASS(ClassGroup = (TNWK), meta = (BlueprintSpawnableComponent))
class TNWKHORSES_API UTNWKHorseRiderComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UTNWKHorseRiderComponent();

    /** Saddle socket on the horse mesh; the rider's root attaches here. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rider")
    FName SaddleSocketName = TEXT("SaddleSocket");

    /** Where a rider stands to mount on the left, in horse space (centimetres). Right mirrors Y. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rider")
    FVector LeftMountOffset = FVector(10.0f, -95.0f, 0.0f);

    /** Mount and dismount need the horse at or below this speed. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rider", meta = (ClampMin = "0", ClampMax = "2"))
    float MaxMountSpeedMetresPerSecond = 0.3f;

    /** Clearance capsule tested at the mount point. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rider")
    float ClearanceRadiusCm = 34.0f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rider")
    float ClearanceHalfHeightCm = 88.0f;

    UPROPERTY(BlueprintAssignable, Category = "Rider")
    FTNWKOnRiderMountChanged OnRiderMounted;

    UPROPERTY(BlueprintAssignable, Category = "Rider")
    FTNWKOnRiderMountChanged OnRiderDismounted;

    /** Pure decision rule for mounting. */
    static ETNWKMountRefusal EvaluateMount(const FTNWKMountQuery& Query);

    /** Pure decision rule for dismounting. */
    static ETNWKMountRefusal EvaluateDismount(const FTNWKMountQuery& Query);

    UFUNCTION(BlueprintCallable, Category = "Rider")
    ETNWKMountRefusal CanMount(AActor* InRider, ETNWKMountSide InSide) const;

    UFUNCTION(BlueprintCallable, Category = "Rider")
    ETNWKMountRefusal CanDismount(ETNWKMountSide InSide) const;

    /** Starts a mount; the rider must implement ITNWKHorseRider. */
    UFUNCTION(BlueprintCallable, Category = "Rider")
    bool BeginMount(AActor* InRider, ETNWKMountSide InSide);

    /** Called by the rider when its mount animation reaches the seat. */
    UFUNCTION(BlueprintCallable, Category = "Rider")
    void CompleteMount();

    UFUNCTION(BlueprintCallable, Category = "Rider")
    bool BeginDismount(ETNWKMountSide InSide);

    /** Called by the rider when its dismount animation lands. */
    UFUNCTION(BlueprintCallable, Category = "Rider")
    void CompleteDismount();

    /**
     * Puts a seated rider on the ground at Landing at once, whatever the horse is doing (HRS-05). C++ only: the caller has
     * already checked the landing with FTNWKThrowSafety. The rider hears of it as a dismount and plays its own fall.
     */
    bool ThrowRider(const FVector& Landing, ETNWKMountSide InSide);

    /** Abandons a mount in progress and returns to Riderless without attaching. */
    UFUNCTION(BlueprintCallable, Category = "Rider")
    void CancelMount();

    UFUNCTION(BlueprintPure, Category = "Rider")
    ETNWKMountState GetMountState() const { return MountState; }

    UFUNCTION(BlueprintPure, Category = "Rider")
    AActor* GetRider() const { return Rider.Get(); }

    UFUNCTION(BlueprintPure, Category = "Rider")
    ETNWKMountSide GetMountSide() const { return Side; }

    UFUNCTION(BlueprintPure, Category = "Rider")
    bool HasSeatedRider() const { return MountState == ETNWKMountState::Mounted && Rider.IsValid(); }

    /** World transform a rider stands at to mount from or dismount to Side, facing along the horse. */
    UFUNCTION(BlueprintPure, Category = "Rider")
    FTransform GetMountPointTransform(ETNWKMountSide InSide) const;

    /** World transform of the saddle socket (or the mesh origin before the skeleton has one). */
    UFUNCTION(BlueprintPure, Category = "Rider")
    FTransform GetSaddleTransform() const;

    /**
     * Distance in centimetres from a rider pelvis position to where the current posture puts
     * it. TNWK.Horses.RiderPelvis samples this each frame (criterion 3, at or under 2 cm).
     */
    UFUNCTION(BlueprintPure, Category = "Rider")
    float MeasurePelvisErrorCm(const FVector& RiderPelvisWorld) const;

    /** Pushes the posture for a gait to the seated rider. Called by the horse on gait change. */
    void ApplyGaitPosture(const FTNWKRiderPostureTarget& Posture);

    const FTNWKRiderPostureTarget& GetCurrentPosture() const { return CurrentPosture; }

private:
    ATNWKHorse* GetHorse() const;
    FTNWKMountQuery MakeQuery(ETNWKMountSide InSide, const AActor* InRider, bool bCheckClearance) const;
    bool IsSideClear(ETNWKMountSide InSide, const AActor* IgnoreRider) const;

    UPROPERTY(Transient)
    TWeakObjectPtr<AActor> Rider;

    UPROPERTY(Transient)
    ETNWKMountState MountState = ETNWKMountState::Riderless;

    UPROPERTY(Transient)
    ETNWKMountSide Side = ETNWKMountSide::Left;

    UPROPERTY(Transient)
    FTNWKRiderPostureTarget CurrentPosture;
};
