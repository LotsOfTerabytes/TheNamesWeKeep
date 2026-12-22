#include "Horse/TNWKHorse.h"
#include "Horse/TNWKHorseGaitSet.h"
#include "Horse/TNWKHorseRiderComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TNWKLog.h"
#include "TNWKHorseLog.h"

DECLARE_CYCLE_STAT(TEXT("Horse locomotion"), STAT_TNWKHorseLocomotion, STATGROUP_TNWK);

namespace TNWKHorseUnits
{
    static constexpr float CmPerMetre = 100.0f;
}

ATNWKHorse::ATNWKHorse()
{
    // Ticks only while moving, mounted or rearing (CodingStandard.md: off by default, named budget).
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;

    // A standing horse: about 1.9 m to the top of the capsule. The body's length comes from the
    // physics asset on the shared horse skeleton (RIG-02, US-ANI-01), not from this capsule.
    GetCapsuleComponent()->InitCapsuleSize(50.0f, 95.0f);

    bUseControllerRotationPitch = false;
    bUseControllerRotationYaw = false;
    bUseControllerRotationRoll = false;

    if (UCharacterMovementComponent* Move = GetCharacterMovement())
    {
        // A rider steers through intents and never possesses the horse, so it must move and fall with no controller.
        Move->bRunPhysicsWithNoController = true;
        // The horse turns by its own yaw rate, never by facing its velocity, so backing stays backwards.
        Move->bOrientRotationToMovement = false;
        Move->bUseControllerDesiredRotation = false;
        Move->SetWalkableFloorAngle(35.0f); // 25 degree test slopes plus margin
        Move->MaxStepHeight = 40.0f;
        Move->GroundFriction = 6.0f;
        Move->bUseSeparateBrakingFriction = true;
        Move->BrakingFriction = 0.0f;
        Move->NavAgentProps.AgentRadius = 120.0f;
        Move->NavAgentProps.AgentHeight = 190.0f;
        Move->NavAgentProps.bCanCrouch = false;
        Move->NavAgentProps.bCanJump = false;
    }

    RiderComponent = CreateDefaultSubobject<UTNWKHorseRiderComponent>(TEXT("Rider"));
}

void ATNWKHorse::BeginPlay()
{
    Super::BeginPlay();
    GaitMachine.SetTable(GaitSet ? GaitSet->Table : FTNWKHorseGaitTable::MakeDefault());
    GaitMachine.Reset(ETNWKHorseGait::Stand);
    ApplyGaitToMovement(ETNWKHorseGait::Stand);
    UpdateLocomotionFrame(0.0f);
}

void ATNWKHorse::InitialiseFromRecord(const FTNWKHorseRecord& Record)
{
    HorseId = Record.HorseId;
    RuntimeCondition = Record.Condition;
    RefreshAppearance(Record.MakeAppearance());
}

void ATNWKHorse::RefreshAppearance(const FTNWKHorseAppearance& NewAppearance)
{
    Appearance = NewAppearance;
    ReceiveAppearanceApplied(Appearance);
}

void ATNWKHorse::CaptureIntoRecord(FTNWKHorseRecord& Record) const
{
    Record.Condition = RuntimeCondition;
    Record.Whereabouts.Location = GetActorLocation();
    Record.Whereabouts.YawDegrees = static_cast<float>(GetActorRotation().Yaw);
}

void ATNWKHorse::SetPaceIntent(float Pace01)
{
    PaceIntent = FMath::Clamp(Pace01, 0.0f, 1.0f);
    WakeLocomotion();
}

void ATNWKHorse::SetSteerIntent(float Steer)
{
    SteerIntent = FMath::Clamp(Steer, -1.0f, 1.0f);
    if (!FMath::IsNearlyZero(SteerIntent))
    {
        WakeLocomotion();
    }
}

void ATNWKHorse::SetBackIntent(bool bBack)
{
    bBackIntent = bBack;
    WakeLocomotion();
}

bool ATNWKHorse::RequestRear()
{
    const ETNWKHorseGait Gait = GaitMachine.GetGait();
    const bool bCanRear = Gait == ETNWKHorseGait::Stand || Gait == ETNWKHorseGait::Stop
        || Gait == ETNWKHorseGait::Walk || Gait == ETNWKHorseGait::Trot || Gait == ETNWKHorseGait::Back;
    if (bCanRear)
    {
        bRearRequested = true;
        WakeLocomotion();
    }
    return bCanRear;
}

void ATNWKHorse::ClearIntents()
{
    PaceIntent = 0.0f;
    SteerIntent = 0.0f;
    bBackIntent = false;
    WakeLocomotion();
}

void ATNWKHorse::WakeLocomotion()
{
    if (HasActorBegunPlay() && !IsActorTickEnabled())
    {
        SetActorTickEnabled(true);
    }
}

void ATNWKHorse::Tick(float DeltaSeconds)
{
    SCOPE_CYCLE_COUNTER(STAT_TNWKHorseLocomotion);
    Super::Tick(DeltaSeconds);

    const FTNWKHorseGaitTable& Table = GaitMachine.GetTable();

    // Winded: no gallop below the floor until stamina recovers past floor plus recovery.
    if (bWinded)
    {
        bWinded = RuntimeCondition.Stamina < Table.GallopStaminaFloor + Table.GallopStaminaRecovery;
    }
    else
    {
        bWinded = RuntimeCondition.Stamina <= Table.GallopStaminaFloor;
    }

    FTNWKGaitInput Input;
    Input.PaceIntent = PaceIntent;
    Input.bBackIntent = bBackIntent;
    Input.bRearRequested = bRearRequested;
    Input.bGallopAllowed = !bWinded;
    Input.ForwardSpeedMetresPerSecond = GetForwardSpeedMetresPerSecond();
    bRearRequested = false;

    const ETNWKHorseGait Before = GaitMachine.GetGait();
    const ETNWKHorseGait After = GaitMachine.Advance(Input, DeltaSeconds);
    if (After != Before)
    {
        ApplyGaitToMovement(After);
        OnGaitChanged.Broadcast(Before, After);
    }

    // Drive: forward gaits push along the facing, backing pushes against it, the rest brake.
    const FTNWKGaitSettings Settings = Table.Get(After);
    float YawRate = 0.0f;
    if (FTNWKGaitStateMachine::IsForwardGait(After))
    {
        AddMovementInput(GetActorForwardVector(), 1.0f);
        YawRate = SteerIntent * Settings.TurnRateDegreesPerSecond;
    }
    else if (After == ETNWKHorseGait::Back)
    {
        AddMovementInput(-GetActorForwardVector(), 1.0f);
        YawRate = SteerIntent * Settings.TurnRateDegreesPerSecond;
    }
    else if (After == ETNWKHorseGait::Stand || After == ETNWKHorseGait::Stop)
    {
        // Turning on the spot (or into a stop) at the slower gait rate.
        YawRate = SteerIntent * Settings.TurnRateDegreesPerSecond;
    }
    if (!FMath::IsNearlyZero(YawRate))
    {
        AddActorWorldRotation(FRotator(0.0f, YawRate * DeltaSeconds, 0.0f));
    }

    UpdateCondition(DeltaSeconds);
    UpdateLocomotionFrame(YawRate);
    UpdatePredictiveStreaming();

    if (ShouldSleep())
    {
        SetActorTickEnabled(false);
    }
}

void ATNWKHorse::ApplyGaitToMovement(ETNWKHorseGait Gait)
{
    const FTNWKGaitSettings Settings = GaitMachine.GetTable().Get(Gait);
    if (UCharacterMovementComponent* Move = GetCharacterMovement())
    {
        Move->MaxWalkSpeed = Settings.SpeedMetresPerSecond * TNWKHorseUnits::CmPerMetre;
        Move->MaxAcceleration = Settings.AccelerationMetresPerSecondSquared * TNWKHorseUnits::CmPerMetre;
        Move->BrakingDecelerationWalking = Settings.BrakingMetresPerSecondSquared * TNWKHorseUnits::CmPerMetre;
    }
    if (RiderComponent)
    {
        RiderComponent->ApplyGaitPosture(Settings.RiderPosture);
    }
}

void ATNWKHorse::UpdateCondition(float DeltaSeconds)
{
    const float Rate = GaitMachine.GetTable().Get(GaitMachine.GetGait()).StaminaRatePerSecond;
    RuntimeCondition.Stamina = FMath::Clamp(RuntimeCondition.Stamina + Rate * DeltaSeconds, 0.0f, 1.0f);
}

void ATNWKHorse::UpdateLocomotionFrame(float YawRateDegreesPerSecond)
{
    LocomotionFrame.Gait = GaitMachine.GetGait();
    LocomotionFrame.PreviousGait = GaitMachine.GetPreviousGait();
    LocomotionFrame.TimeInGaitSeconds = GaitMachine.GetTimeInGait();
    LocomotionFrame.ForwardSpeedMetresPerSecond = GetForwardSpeedMetresPerSecond();
    LocomotionFrame.YawRateDegreesPerSecond = YawRateDegreesPerSecond;
    bool bWalkable = true;
    LocomotionFrame.SlopePitchDegrees = ComputeSlopePitchDegrees(bWalkable);
    LocomotionFrame.bOnWalkableGround = bWalkable;
    LocomotionFrame.bHasRider = RiderComponent && RiderComponent->HasSeatedRider();
}

void ATNWKHorse::UpdatePredictiveStreaming()
{
    const FTNWKHorseGaitTable& Table = GaitMachine.GetTable();
    const float Speed = FMath::Abs(LocomotionFrame.ForwardSpeedMetresPerSecond);
    const bool bShouldFeed = bFeedingPredictiveStreaming
        ? Speed > Table.PredictiveStreamingExitMetresPerSecond
        : Speed > Table.PredictiveStreamingEnterMetresPerSecond;
    if (bShouldFeed != bFeedingPredictiveStreaming)
    {
        bFeedingPredictiveStreaming = bShouldFeed;
        OnPredictiveStreamingChanged.Broadcast(this, bShouldFeed);
    }
}

float ATNWKHorse::GetForwardSpeedMetresPerSecond() const
{
    return static_cast<float>(FVector::DotProduct(GetVelocity(), GetActorForwardVector())) / TNWKHorseUnits::CmPerMetre;
}

float ATNWKHorse::ComputeSlopePitchDegrees(bool& bOutWalkable) const
{
    bOutWalkable = true;
    const UCharacterMovementComponent* Move = GetCharacterMovement();
    if (!Move || !Move->CurrentFloor.bBlockingHit)
    {
        bOutWalkable = false;
        return 0.0f;
    }
    bOutWalkable = Move->CurrentFloor.IsWalkableFloor();
    const FVector Normal = Move->CurrentFloor.HitResult.ImpactNormal;
    const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
    // Positive uphill: the ground rises along Forward when the normal leans against it.
    const float Rise = static_cast<float>(-FVector::DotProduct(Normal, Forward));
    const float Up = FMath::Max(static_cast<float>(Normal.Z), KINDA_SMALL_NUMBER);
    return FMath::RadiansToDegrees(FMath::Atan2(Rise, Up));
}

bool ATNWKHorse::ShouldSleep() const
{
    const bool bSettled = GaitMachine.GetGait() == ETNWKHorseGait::Stand
        && FMath::Abs(LocomotionFrame.ForwardSpeedMetresPerSecond) <= GaitMachine.GetTable().StandSpeedMetresPerSecond
        && PaceIntent <= 0.0f && !bBackIntent && FMath::IsNearlyZero(SteerIntent) && !bRearRequested;
    // A seated rider keeps the horse awake for posture and slope; a settled riderless horse sleeps.
    const bool bRidden = RiderComponent && RiderComponent->GetMountState() != ETNWKMountState::Riderless;
    return bSettled && !bRidden;
}
