#include "Horse/TNWKHorse.h"
#include "Behaviour/TNWKHorseBehaviourComponent.h"
#include "Horse/TNWKHorseGaitSet.h"
#include "Horse/TNWKHorseRiderComponent.h"
#include "Horse/TNWKHorseSteering.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TNWKLog.h"
#include "TNWKHorseLog.h"

DECLARE_CYCLE_STAT(TEXT("Horse locomotion"), STAT_TNWKHorseLocomotion, STATGROUP_TNWK);

namespace TNWKHorseUnits
{
    static constexpr float CmPerMetre = 100.0f;
    /** A horse facing within this of its heading has arrived. */
    static constexpr float FacedDegrees = 1.0f;
    /** Held to less than this, a horse stands rather than shuffles. */
    static constexpr float StandingStillMetresPerSecond = 0.35f;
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

    BodyPivot = CreateDefaultSubobject<USceneComponent>(TEXT("BodyPivot"));
    BodyPivot->SetupAttachment(GetCapsuleComponent());
    if (GetMesh())
    {
        GetMesh()->SetupAttachment(BodyPivot);
    }

    RiderComponent = CreateDefaultSubobject<UTNWKHorseRiderComponent>(TEXT("Rider"));
    Behaviour = CreateDefaultSubobject<UTNWKHorseBehaviourComponent>(TEXT("Behaviour"));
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

void ATNWKHorse::SetHeadingIntent(float WorldYaw, float Pace01)
{
    if (!FMath::IsFinite(WorldYaw) || !FMath::IsFinite(Pace01))
    {
        return;
    }
    SteerIntent = 0.0f;
    bFacing = false;
    bHeadingMode = Pace01 > 0.0f;
    if (bHeadingMode)
    {
        HeadingIntent = WorldYaw;
        bBackIntent = false; // Asked to go somewhere: a horse turns round to it, it does not back there.
    }
    SetPaceIntent(Pace01);
}

void ATNWKHorse::FaceHeading(float WorldYaw)
{
    if (!FMath::IsFinite(WorldYaw))
    {
        return;
    }
    SteerIntent = 0.0f;
    HeadingIntent = WorldYaw;
    bHeadingMode = true;
    bFacing = true;
    SetPaceIntent(0.0f);
}

void ATNWKHorse::SetSpeedLimit(float MetresPerSecond)
{
    SpeedLimit = FMath::IsFinite(MetresPerSecond) ? FMath::Max(0.0f, MetresPerSecond) : 0.0f;
}

void ATNWKHorse::SetSteerIntent(float Steer)
{
    bHeadingMode = false;
    bFacing = false;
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
    SpeedLimit = 0.0f;
    bBackIntent = false;
    bHeadingMode = false;
    bFacing = false;
    WakeLocomotion();
}

void ATNWKHorse::SetReflex(const FTNWKHorseReflex& InReflex)
{
    Reflex = InReflex;
    if (Reflex.bTakesOver)
    {
        WakeLocomotion();
    }
}

float ATNWKHorse::GetWantedYaw() const
{
    return bHeadingMode && PaceIntent > 0.0f ? HeadingIntent : static_cast<float>(GetActorRotation().Yaw);
}

bool ATNWKHorse::Leap(float UpMetresPerSecond)
{
    const UCharacterMovementComponent* Move = GetCharacterMovement();
    if (UpMetresPerSecond <= 0.0f || !Move || !Move->IsMovingOnGround() || !FTNWKGaitStateMachine::IsForwardGait(GetGait()))
    {
        return false;
    }
    LaunchCharacter(FVector(0.0, 0.0, UpMetresPerSecond * TNWKHorseUnits::CmPerMetre), false, true);
    return true;
}

void ATNWKHorse::EnterHarness()
{
    ClearIntents();
    bInHarness = true;
    Behaviour->SetHeldByScene(true);
    GetCharacterMovement()->StopMovementImmediately();
    GetCharacterMovement()->DisableMovement();
    SetActorTickEnabled(false);
}

void ATNWKHorse::DriveInHarness(const FVector& Feet, float Yaw, float SpeedMetresPerSecond, float SlopePitchDegrees, float DeltaSeconds)
{
    if (!bInHarness)
    {
        return;
    }
    const float YawBefore = static_cast<float>(GetActorRotation().Yaw);
    SetActorLocationAndRotation(Feet + FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), FRotator(0.0f, Yaw, 0.0f));

    const float Speed = FMath::Abs(SpeedMetresPerSecond);
    const ETNWKHorseGait Before = GaitMachine.GetGait();
    const ETNWKHorseGait Now = Speed < 0.1f ? ETNWKHorseGait::Stand : SpeedMetresPerSecond < 0.0f ? ETNWKHorseGait::Back
        : Speed < 2.3f ? ETNWKHorseGait::Walk : Speed < 4.6f ? ETNWKHorseGait::Trot : ETNWKHorseGait::Canter;
    LocomotionFrame.TimeInGaitSeconds += DeltaSeconds;
    if (Now != Before)
    {
        GaitMachine.Reset(Now);
        LocomotionFrame.PreviousGait = Before;
        LocomotionFrame.Gait = Now;
        LocomotionFrame.TimeInGaitSeconds = 0.0f;
        OnGaitChanged.Broadcast(Before, Now);
    }
    LocomotionFrame.ForwardSpeedMetresPerSecond = SpeedMetresPerSecond;
    LocomotionFrame.YawRateDegreesPerSecond = DeltaSeconds > 0.0f ? FTNWKHorseSteering::HeadingError(YawBefore, Yaw) / DeltaSeconds : 0.0f;
    LocomotionFrame.SlopePitchDegrees = SlopePitchDegrees;
    YawRate = 0.0f; // Shoulder to shoulder in a pair, a horse does not lean.
    UpdateBodyPose(DeltaSeconds);
}

void ATNWKHorse::LeaveHarness()
{
    if (!bInHarness)
    {
        return;
    }
    bInHarness = false;
    GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    Behaviour->SetHeldByScene(false);
    WakeLocomotion();
}

void ATNWKHorse::AddBond(float Amount)
{
    RuntimeCondition.Bond += Amount;
    RuntimeCondition.Clamp(BondFloor);
}

void ATNWKHorse::WakeLocomotion()
{
    if (HasActorBegunPlay() && !IsActorTickEnabled() && !bInHarness)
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

    // The rider asks; a reflex may answer instead.
    const bool bToHeading = Reflex.bTakesOver || bHeadingMode;
    const float Heading = Reflex.bTakesOver ? Reflex.HeadingYaw : HeadingIntent;
    float Pace = Reflex.bTakesOver ? Reflex.Pace01 : PaceIntent;

    // A sharp turn slows the horse and, past what the gait can carry, brings it down a gait until it comes round.
    float SpeedCap = TNumericLimits<float>::Max();
    if (bToHeading && Pace > 0.0f)
    {
        const float Asked = Table.Get(GaitMachine.DesiredGaitForPace(Pace, GaitMachine.GetGait(), !bWinded)).SpeedMetresPerSecond;
        SpeedCap = FTNWKHorseSteering::TurnSpeedCap(Asked,
            FTNWKHorseSteering::HeadingError(static_cast<float>(GetActorRotation().Yaw), Heading));
        Pace = FMath::Min(Pace, FTNWKHorseSteering::PaceCeilingForSpeed(Table, SpeedCap));
    }
    if (SpeedLimit > 0.0f && !Reflex.bTakesOver)
    {
        SpeedCap = FMath::Min(SpeedCap, SpeedLimit);
    }
    if (Reflex.MaxSpeedMetresPerSecond < SpeedCap)
    {
        SpeedCap = Reflex.MaxSpeedMetresPerSecond;
        Pace = SpeedCap < TNWKHorseUnits::StandingStillMetresPerSecond ? 0.0f
            : FMath::Min(Pace, FTNWKHorseSteering::PaceCeilingForSpeed(Table, SpeedCap));
    }

    FTNWKGaitInput Input;
    Input.PaceIntent = Pace;
    Input.bBackIntent = bBackIntent && !Reflex.bTakesOver;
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

    // Turn first, then drive: forward gaits push along the facing, backing pushes against it, the rest brake.
    YawRate = UpdateTurn(After, bToHeading, Heading, DeltaSeconds);
    if (FTNWKGaitStateMachine::IsForwardGait(After))
    {
        if (UCharacterMovementComponent* Move = GetCharacterMovement())
        {
            const float Speed = FMath::Min(Table.Get(After).SpeedMetresPerSecond, SpeedCap)
                * FTNWKHorseSteering::SlopeSpeedScale(LocomotionFrame.SlopePitchDegrees);
            Move->MaxWalkSpeed = Speed * TNWKHorseUnits::CmPerMetre;
        }
        AddMovementInput(GetActorForwardVector(), 1.0f);
    }
    else if (After == ETNWKHorseGait::Back)
    {
        AddMovementInput(-GetActorForwardVector(), 1.0f);
    }

    UpdateCondition(DeltaSeconds);
    UpdateLocomotionFrame(YawRate);
    UpdateBodyPose(DeltaSeconds);
    UpdatePredictiveStreaming();

    if (ShouldSleep())
    {
        SetActorTickEnabled(false);
    }
}

float ATNWKHorse::UpdateTurn(ETNWKHorseGait Gait, bool bToHeading, float Heading, float DeltaSeconds)
{
    UCharacterMovementComponent* Move = GetCharacterMovement();
    if (Gait == ETNWKHorseGait::Rear || DeltaSeconds <= 0.0f || (Move && Move->IsFalling()))
    {
        return 0.0f; // No feet to turn with.
    }
    const FTNWKHorseGaitTable& Table = GaitMachine.GetTable();
    float Rate = 0.0f;
    if (bToHeading && Gait != ETNWKHorseGait::Back)
    {
        const float Error = FTNWKHorseSteering::HeadingError(static_cast<float>(GetActorRotation().Yaw), Heading);
        const float Speed = static_cast<float>(GetVelocity().Size2D()) / TNWKHorseUnits::CmPerMetre;
        Rate = FTNWKHorseSteering::AdvanceTowardHeading(YawRate, Error, FTNWKHorseSteering::PeakYawRate(Table, Speed),
            Table.TurnEaseSeconds, DeltaSeconds);
        if (bFacing && !Reflex.bTakesOver && FMath::Abs(Error) <= TNWKHorseUnits::FacedDegrees)
        {
            bFacing = false;
            bHeadingMode = false;
        }
    }
    else
    {
        const float Peak = Table.Get(Gait).TurnRateDegreesPerSecond;
        Rate = FTNWKHorseSteering::AdvanceTowardRate(YawRate, SteerIntent * Peak, Peak, Table.TurnEaseSeconds, DeltaSeconds);
    }
    if (!FMath::IsNearlyZero(Rate))
    {
        const FRotator Turn(0.0f, Rate * DeltaSeconds, 0.0f);
        AddActorWorldRotation(Turn);
        if (Move)
        {
            // Character movement only bends velocity through friction, and not at all while slowing to a lower gait.
            Move->Velocity = Turn.RotateVector(Move->Velocity);
        }
    }
    return Rate;
}

void ATNWKHorse::UpdateBodyPose(float DeltaSeconds)
{
    LocomotionFrame.LeanDegrees = FMath::FInterpTo(LocomotionFrame.LeanDegrees,
        FTNWKHorseSteering::LeanForTurn(LocomotionFrame.ForwardSpeedMetresPerSecond, YawRate), DeltaSeconds, 7.0f);
    BodyPitch = FMath::FInterpTo(BodyPitch, LocomotionFrame.SlopePitchDegrees, DeltaSeconds, 6.0f);

    // With a skeleton, the four-hoof rig does this from the same frame (RIG-02); until then the whole body moves.
    if (!BodyPivot || (GetMesh() && GetMesh()->GetSkinnedAsset()))
    {
        return;
    }
    float RearAlpha = 0.0f;
    if (LocomotionFrame.Gait == ETNWKHorseGait::Rear)
    {
        const float Duration = FMath::Max(GaitMachine.GetTable().RearDurationSeconds, 0.1f);
        RearAlpha = FMath::Sin(UE_PI * FMath::Clamp(LocomotionFrame.TimeInGaitSeconds / Duration, 0.0f, 1.0f));
    }
    BodyPivot->SetRelativeTransform(FTNWKHorseSteering::BodyPose(LocomotionFrame.LeanDegrees, BodyPitch, RearAlpha,
        GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()));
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
        && PaceIntent <= 0.0f && !bBackIntent && FMath::IsNearlyZero(SteerIntent) && !bRearRequested
        && !Reflex.bTakesOver && !bFacing && FMath::IsNearlyZero(YawRate) && FMath::Abs(LocomotionFrame.LeanDegrees) < 0.1f
        && FMath::Abs(BodyPitch - LocomotionFrame.SlopePitchDegrees) < 0.5f;
    // A seated rider keeps the horse awake for posture and slope; a settled riderless horse sleeps.
    const bool bRidden = RiderComponent && RiderComponent->GetMountState() != ETNWKMountState::Riderless;
    return bSettled && !bRidden;
}
