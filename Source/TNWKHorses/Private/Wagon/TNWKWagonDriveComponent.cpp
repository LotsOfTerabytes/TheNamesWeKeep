#include "Wagon/TNWKWagonDriveComponent.h"
#include "CollisionShape.h"
#include "Components/SceneComponent.h"
#include "Components/SplineComponent.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Horse/TNWKHorse.h"
#include "Horse/TNWKHorseSteering.h"
#include "TNWKLog.h"

DECLARE_CYCLE_STAT(TEXT("Wagon drive"), STAT_TNWKWagonDrive, STATGROUP_TNWK);

namespace TNWKWagonDrive
{
    static constexpr float LookSeconds = 0.1f;
    /** The team pulls up this far short of whatever is in the way. */
    static constexpr float StandOffMetres = 1.2f;
    /** From the middle of the foremost pair to in front of their noses. */
    static constexpr float NoseCm = 130.0f;

    static FVector Forward(float Yaw)
    {
        return FRotator(0.0f, Yaw, 0.0f).Vector();
    }

    /** Ground height and slope under a point, near a height it is expected at. False over a hole. */
    static bool FindGround(const UWorld& World, const FVector& At, const FCollisionQueryParams& Params, FHitResult& OutHit)
    {
        return World.LineTraceSingleByChannel(OutHit, At + FVector(0.0, 0.0, 120.0), At - FVector(0.0, 0.0, 300.0), ECC_Pawn, Params)
            && !OutHit.bStartPenetrating && OutHit.ImpactNormal.Z > 0.6;
    }
}

UTNWKWagonDriveComponent::UTNWKWagonDriveComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
}

void UTNWKWagonDriveComponent::BeginPlay()
{
    Super::BeginPlay();
    Aboard = MakeParams();
    LastLocation = GetOwner()->GetActorLocation();
    LastYaw = static_cast<float>(GetOwner()->GetActorRotation().Yaw);
}

void UTNWKWagonDriveComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    Unhitch();
    Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------------------------------------------------------
// Orders

void UTNWKWagonDriveComponent::SetDriving(ETNWKWagonDriving NewDriving)
{
    Driving = NewDriving;
}

void UTNWKWagonDriveComponent::SetTargetSpeed(float CmPerSecond)
{
    TargetSpeed = CmPerSecond / 100.0f;
    SetDriving(Road.IsValid() ? ETNWKWagonDriving::Road : ETNWKWagonDriving::Straight);
}

void UTNWKWagonDriveComponent::SetRoad(const TArray<FVector>& Points)
{
    Road.SetPoints(Points);
    StopAt = -1.0f;
    const AActor* Owner = GetOwner();
    const FVector FrontPin = Owner->GetActorLocation() + Owner->GetActorForwardVector() * (Shape.WheelbaseCm * 0.5);
    RoadMetres = Road.Nearest(FrontPin, 0.0f, Road.LengthMetres());
    if (Driving != ETNWKWagonDriving::Escort)
    {
        SetDriving(Road.IsValid() ? ETNWKWagonDriving::Road : ETNWKWagonDriving::Straight);
    }
}

void UTNWKWagonDriveComponent::SetRoadFromSpline(const USplineComponent* Spline)
{
    TArray<FVector> Points;
    if (Spline)
    {
        const float Length = Spline->GetSplineLength();
        const int32 Count = FMath::Max(2, FMath::CeilToInt32(Length / 250.0f) + 1);
        Points.Reserve(Count);
        for (int32 Index = 0; Index < Count; ++Index)
        {
            Points.Add(Spline->GetLocationAtDistanceAlongSpline(Length * Index / (Count - 1), ESplineCoordinateSpace::World));
        }
    }
    SetRoad(Points);
}

void UTNWKWagonDriveComponent::SetStopAt(float RoadDistance)
{
    StopAt = RoadDistance;
}

void UTNWKWagonDriveComponent::SetEscort(AActor* InRider, float LeadMetres)
{
    Rider = InRider;
    RiderLead = LeadMetres;
    RiderSpeed = 0.0f;
    bRiderSeen = false;
    SetDriving(InRider ? ETNWKWagonDriving::Escort : Road.IsValid() ? ETNWKWagonDriving::Road : ETNWKWagonDriving::Straight);
}

void UTNWKWagonDriveComponent::SetDriverIntent(float WorldYaw, float Pace01, float Brake01)
{
    if (!FMath::IsFinite(WorldYaw) || !FMath::IsFinite(Pace01) || !FMath::IsFinite(Brake01))
    {
        return;
    }
    DriverYaw = WorldYaw;
    DriverPace = FMath::Clamp(Pace01, 0.0f, 1.0f);
    DriverBrake = FMath::Clamp(Brake01, 0.0f, 1.0f);
    SetDriving(ETNWKWagonDriving::Driver);
}

void UTNWKWagonDriveComponent::SetDriverBacking(bool bBacking)
{
    bDriverBacking = bBacking;
}

void UTNWKWagonDriveComponent::StopNow()
{
    Rig.Halt();
    TargetSpeed = 0.0f;
    DriverPace = 0.0f;
    bDriverBacking = false;
    Rider.Reset();
    SetDriving(Road.IsValid() ? ETNWKWagonDriving::Road : ETNWKWagonDriving::Straight);
    bHeldUp = false;
    bUnsettled = true;
}

void UTNWKWagonDriveComponent::SetWeather(float Wetness, float SnowAmount)
{
    Wet = FMath::Clamp(Wetness, 0.0f, 1.0f);
    Snow = FMath::Clamp(SnowAmount, 0.0f, 1.0f);
}

// ---------------------------------------------------------------------------------------------------------------
// Parts

void UTNWKWagonDriveComponent::SetWheels(TConstArrayView<USceneComponent*> InWheels)
{
    Wheels.Reset();
    WheelRest.Reset();
    for (USceneComponent* Wheel : InWheels)
    {
        if (Wheel)
        {
            Wheels.Add(Wheel);
            WheelRest.Add(Wheel->GetRelativeLocation());
        }
    }
}

void UTNWKWagonDriveComponent::SetTeam(TConstArrayView<USceneComponent*> InTeam)
{
    Team.Reset();
    for (USceneComponent* Body : InTeam)
    {
        if (Body && Team.Num() < 4)
        {
            Team.Add(Body);
        }
    }
    bUnsettled = true;
}

void UTNWKWagonDriveComponent::Hitch(ATNWKHorse* Horse, int32 Place)
{
    if (!Horse || Place < 0 || Place >= FMath::Min(Shape.Horses, 4))
    {
        return;
    }
    if (Hitched.Num() <= Place)
    {
        Hitched.SetNum(Place + 1);
    }
    if (ATNWKHorse* Before = Hitched[Place].Get(); Before && Before != Horse)
    {
        Before->LeaveHarness();
    }
    Hitched[Place] = Horse;
    Horse->EnterHarness();
    Aboard = MakeParams();
    bUnsettled = true;
}

void UTNWKWagonDriveComponent::Unhitch()
{
    for (const TWeakObjectPtr<ATNWKHorse>& Each : Hitched)
    {
        if (ATNWKHorse* Horse = Each.Get())
        {
            Horse->LeaveHarness();
        }
    }
    Hitched.Reset();
}

FVector UTNWKWagonDriveComponent::GetLeadLocation() const
{
    const AActor* Owner = GetOwner();
    const float Yaw = static_cast<float>(Owner->GetActorRotation().Yaw);
    const int32 Foremost = Shape.Horses >= 4 ? 2 : 0;
    FVector Left;
    FVector Right;
    float TeamYaw = Yaw;
    Rig.TeamPlace(Shape, Foremost, Owner->GetActorLocation(), Yaw, Left, TeamYaw);
    Rig.TeamPlace(Shape, Foremost + 1, Owner->GetActorLocation(), Yaw, Right, TeamYaw);
    return (Left + Right) * 0.5 + TNWKWagonDrive::Forward(TeamYaw) * TNWKWagonDrive::NoseCm;
}

// ---------------------------------------------------------------------------------------------------------------
// Moving

FCollisionQueryParams UTNWKWagonDriveComponent::MakeParams() const
{
    FCollisionQueryParams Params(SCENE_QUERY_STAT(TNWKWagon), false, GetOwner());
    TArray<AActor*> Riding;
    GetOwner()->GetAttachedActors(Riding, true, true);
    for (const AActor* Each : Riding)
    {
        Params.AddIgnoredActor(Each);
    }
    for (const TWeakObjectPtr<ATNWKHorse>& Horse : Hitched)
    {
        if (const ATNWKHorse* InTraces = Horse.Get())
        {
            Params.AddIgnoredActor(InTraces);
        }
    }
    return Params;
}

float UTNWKWagonDriveComponent::EscortSpeed(float DeltaSeconds)
{
    const AActor* With = Rider.Get();
    if (!With)
    {
        return TargetSpeed;
    }
    const FVector There = With->GetActorLocation();
    const float Moved = bRiderSeen && DeltaSeconds > 0.0f ? static_cast<float>(FVector::Dist2D(There, RiderWas) / 100.0) / DeltaSeconds : 0.0f;
    RiderSpeed = Moved > 30.0f ? 0.0f : FMath::FInterpTo(RiderSpeed, Moved, DeltaSeconds, 3.0f);
    RiderWas = There;
    bRiderSeen = true;

    const FVector Here = GetOwner()->GetActorLocation();
    const float Ahead = Road.IsValid()
        ? RoadMetres - Shape.WheelbaseCm * 0.005f - Road.Nearest(There, RoadMetres - 60.0f, RoadMetres + 60.0f)
        : static_cast<float>(FVector::DotProduct(Here - There, GetOwner()->GetActorForwardVector()) / 100.0);
    const float Short = RiderLead - Ahead;
    if (Ahead > 14.0f || (RiderSpeed < 0.3f && Short < 3.0f))
    {
        return 0.0f; // Wait for them.
    }
    return FMath::Max(0.0f, RiderSpeed + 0.5f * Short);
}

FTNWKWagonCommand UTNWKWagonDriveComponent::MakeCommand(const FVector& Location, float Yaw, float DeltaSeconds)
{
    FTNWKWagonCommand Command;
    if (Driving == ETNWKWagonDriving::Driver)
    {
        if (bDriverBacking && DriverPace <= 0.0f)
        {
            Command.SpeedMetresPerSecond = -FTNWKWagonRig::BackingSpeed;
        }
        else
        {
            Command.SpeedMetresPerSecond = DriverPace * Shape.TopSpeedMetresPerSecond;
            if (DriverPace > 0.0f || Rig.GetSpeed() > 0.1f)
            {
                Command.HeadingYaw = DriverYaw;
            }
        }
        Command.Brake01 = DriverBrake;
        return Command;
    }

    Command.SpeedMetresPerSecond = Driving == ETNWKWagonDriving::Escort ? EscortSpeed(DeltaSeconds) : TargetSpeed;
    if (Road.IsValid() && Command.SpeedMetresPerSecond >= 0.0f)
    {
        const FVector FrontPin = Location + TNWKWagonDrive::Forward(Yaw) * (Shape.WheelbaseCm * 0.5);
        RoadMetres = Road.Nearest(FrontPin, RoadMetres - 3.0f, RoadMetres + 12.0f);
        // The pole points the way the road runs just ahead (it takes a moment to come round), turned back towards the
        // road by however far off it the axle is. Aiming at a point ahead instead would cut every bend.
        const float Lead = RoadMetres + FMath::Max(0.0f, Rig.GetSpeed()) * 0.25f;
        const FVector RoadWay = (Road.PointAt(Lead + 1.5f) - Road.PointAt(Lead - 1.5f)).GetSafeNormal2D();
        const FVector Off = FrontPin - Road.PointAt(RoadMetres);
        const double OffRight = (Off.Y * RoadWay.X - Off.X * RoadWay.Y) / 100.0;
        const double Ease = 2.5 + 0.5 * FMath::Max(0.0f, Rig.GetSpeed());
        Command.HeadingYaw = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(RoadWay.Y, RoadWay.X) - FMath::Atan2(OffRight, Ease)));
        const float Left = (StopAt >= 0.0f ? StopAt : Road.LengthMetres()) - RoadMetres;
        const float InTime = Left > 0.05f ? FMath::Sqrt(2.0f * 1.8f * Left) : 0.0f;
        Command.SpeedMetresPerSecond = FMath::Min3(Command.SpeedMetresPerSecond, Road.SpeedForBend(RoadMetres), InTime);
    }
    return Command;
}

float UTNWKWagonDriveComponent::ClearAhead(const FVector& Location, float Yaw, float See) const
{
    const UWorld* World = GetWorld();
    if (!World)
    {
        return See;
    }
    FVector Left;
    FVector Right;
    float TeamYaw = Yaw;
    const int32 Foremost = Shape.Horses >= 4 ? 2 : 0;
    Rig.TeamPlace(Shape, Foremost, Location, Yaw, Left, TeamYaw);
    Rig.TeamPlace(Shape, Foremost + 1, Location, Yaw, Right, TeamYaw);
    const FVector Start = (Left + Right) * 0.5 + FVector(0.0, 0.0, 125.0);
    const FVector Along = FRotator(TeamPitch[Foremost], TeamYaw, 0.0f).Vector();
    FHitResult Hit;
    if (World->SweepSingleByChannel(Hit, Start, Start + Along * (See * 100.0 + TNWKWagonDrive::NoseCm), FQuat::Identity, ECC_Pawn,
        FCollisionShape::MakeSphere(Shape.PairHalfWidthCm + 26.0f), Aboard) && Hit.ImpactNormal.Z < 0.7)
    {
        return FMath::Max(0.0f, static_cast<float>((Hit.Distance - TNWKWagonDrive::NoseCm) / 100.0));
    }
    return See;
}

bool UTNWKWagonDriveComponent::WouldHit(const FVector& FromLocation, const FVector& ToLocation, const FQuat& Rotation) const
{
    const UWorld* World = GetWorld();
    const FVector Up(0.0, 0.0, 135.0);
    FHitResult Hit;
    return World && World->SweepSingleByChannel(Hit, FromLocation + Up, ToLocation + Up, Rotation, ECC_Pawn,
        FCollisionShape::MakeBox(FVector(Shape.WheelbaseCm * 0.5 + 40.0, Shape.TrackCm * 0.45, 45.0)), Aboard)
        && !Hit.bStartPenetrating && Hit.ImpactNormal.Z < 0.7;
}

void UTNWKWagonDriveComponent::SettleOnGround(FVector& InOutLocation, float Yaw, float DeltaSeconds)
{
    const UWorld* World = GetWorld();
    if (!bFollowGround || !World)
    {
        return;
    }
    // Front left, front right, rear left, rear right.
    const FRotator Facing(0.0f, Yaw, 0.0f);
    double Heights[4] = {};
    for (int32 Index = 0; Index < 4; ++Index)
    {
        const FVector Corner(Shape.WheelbaseCm * (Index < 2 ? 0.5 : -0.5), Shape.TrackCm * (Index % 2 == 0 ? -0.5 : 0.5), 0.0);
        FHitResult Hit;
        if (!TNWKWagonDrive::FindGround(*World, InOutLocation + Facing.RotateVector(Corner), Aboard, Hit))
        {
            return; // No ground there to read: keep the last lie rather than drop a wheel into nothing.
        }
        Heights[Index] = Hit.ImpactPoint.Z;
    }
    const double Middle = (Heights[0] + Heights[1] + Heights[2] + Heights[3]) * 0.25;
    const float WantedPitch = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2((Heights[0] + Heights[1] - Heights[2] - Heights[3]) * 0.5, static_cast<double>(Shape.WheelbaseCm))));
    const float WantedRoll = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2((Heights[0] + Heights[2] - Heights[1] - Heights[3]) * 0.5, static_cast<double>(Shape.TrackCm))));
    if (bSnapToGround)
    {
        InOutLocation.Z = Middle;
        Pitch = WantedPitch;
        Roll = WantedRoll;
        return;
    }
    // Long timber on iron tyres: it takes a bump slowly, so the bed never jerks (US-HOR-03 criterion 1).
    InOutLocation.Z = FMath::FInterpTo(InOutLocation.Z, Middle, static_cast<double>(DeltaSeconds), 12.0);
    Pitch = FMath::FInterpTo(Pitch, WantedPitch, DeltaSeconds, 7.0f);
    Roll = FMath::FInterpTo(Roll, WantedRoll, DeltaSeconds, 7.0f);
}

void UTNWKWagonDriveComponent::PlaceParts(const FVector& Location, float Yaw, float DeltaSeconds)
{
    if (FrontAxle)
    {
        FrontAxle->SetRelativeRotation(FRotator(0.0f, Rig.GetPoleAngle(), 0.0f));
    }
    const float RadiusMetres = FMath::Max(Shape.WheelRadiusCm, 1.0f) / 100.0f;
    const FRotator Swing(0.0f, Rig.GetPoleAngle(), 0.0f);
    for (int32 Index = 0; Index < Wheels.Num(); ++Index)
    {
        if (USceneComponent* Wheel = Wheels[Index])
        {
            const bool bFront = Index < 2;
            const float Rolled = bFront ? Rig.GetFrontRolled() : Rig.GetRearRolled();
            const float Spin = FMath::Fmod(FMath::RadiansToDegrees(Rolled / RadiusMetres), 360.0f);
            Wheel->SetRelativeRotation(FRotator(-Spin, bFront ? Rig.GetPoleAngle() : 0.0f, 0.0f));
            if (bFront && Wheel->GetAttachParent() != FrontAxle.Get())
            {
                const FVector KingPin(Shape.WheelbaseCm * 0.5, 0.0, WheelRest[Index].Z);
                Wheel->SetRelativeLocation(KingPin + Swing.RotateVector(WheelRest[Index] - KingPin));
            }
        }
    }

    const UWorld* World = GetWorld();
    const int32 Places = FMath::Min(4, FMath::Max(Team.Num(), Hitched.Num()));
    for (int32 Place = 0; Place < Places; ++Place)
    {
        FVector Feet;
        float Facing = Yaw;
        Rig.TeamPlace(Shape, Place, Location, Yaw, Feet, Facing);
        const FVector Forward = TNWKWagonDrive::Forward(Facing);
        Feet.Z += FMath::Tan(FMath::DegreesToRadians(Pitch)) * FVector::DotProduct(Feet - Location, TNWKWagonDrive::Forward(Yaw));
        FHitResult Hit;
        if (bFollowGround && World && TNWKWagonDrive::FindGround(*World, Feet, Aboard, Hit))
        {
            Feet.Z = Hit.ImpactPoint.Z;
            const float Slope = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(-FVector::DotProduct(FVector(Hit.ImpactNormal), Forward), Hit.ImpactNormal.Z)));
            TeamPitch[Place] = bSnapToGround ? Slope : FMath::FInterpTo(TeamPitch[Place], Slope, DeltaSeconds, 6.0f);
        }
        if (Team.IsValidIndex(Place) && Team[Place])
        {
            Team[Place]->SetWorldLocationAndRotation(Feet, FRotator(TeamPitch[Place], Facing, 0.0f));
        }
        if (Hitched.IsValidIndex(Place))
        {
            if (ATNWKHorse* Horse = Hitched[Place].Get())
            {
                Horse->DriveInHarness(Feet, Facing, Rig.GetSpeed(), TeamPitch[Place], DeltaSeconds);
            }
        }
    }
}

void UTNWKWagonDriveComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    SCOPE_CYCLE_COUNTER(STAT_TNWKWagonDrive);
    AActor* Owner = GetOwner();
    if (!Owner || !Owner->GetRootComponent() || DeltaTime <= 0.0f)
    {
        return;
    }
    const FVector Before = Owner->GetActorLocation();
    FVector Location = Before;
    float Yaw = static_cast<float>(Owner->GetActorRotation().Yaw);
    if (FVector::DistSquared(Before, LastLocation) > 1.0 || FMath::Abs(FTNWKHorseSteering::HeadingError(LastYaw, Yaw)) > 0.5f)
    {
        // A scene put it somewhere else: carry on from there.
        bSnapToGround = true;
        bUnsettled = true;
        LastYaw = Yaw;
        RoadMetres = Road.Nearest(Before + TNWKWagonDrive::Forward(Yaw) * (Shape.WheelbaseCm * 0.5), 0.0f, Road.LengthMetres());
    }

    FTNWKWagonCommand Command = MakeCommand(Location, Yaw, DeltaTime);
    if (Rig.GetSpeed() == 0.0f && FMath::IsNearlyZero(Command.SpeedMetresPerSecond, 0.02f) && !bUnsettled)
    {
        bHeldUp = false;
        return;
    }

    SinceLook += DeltaTime;
    Clear -= FMath::Max(0.0f, Rig.GetSpeed()) * DeltaTime;
    if (SinceLook >= TNWKWagonDrive::LookSeconds || bUnsettled)
    {
        SinceLook = 0.0f;
        Aboard = MakeParams();
        const float See = FMath::Square(Rig.GetSpeed()) / 4.0f + 3.0f;
        const float Found = bMindsTheWay ? ClearAhead(Location, Yaw, See) : See;
        Clear = Found < See ? Found : 1000.0f;
    }
    bHeldUp = false;
    if (Command.SpeedMetresPerSecond > 0.0f && Clear < 100.0f)
    {
        const float InTime = FMath::Sqrt(2.0f * 2.0f * FMath::Max(0.0f, Clear - TNWKWagonDrive::StandOffMetres));
        if (InTime < Command.SpeedMetresPerSecond)
        {
            Command.SpeedMetresPerSecond = InTime < 0.2f ? 0.0f : InTime;
            bHeldUp = InTime < 0.2f;
        }
    }

    FTNWKWagonBurden Burden;
    Burden.LoadKg = LoadKg;
    Burden.GradeDegrees = Pitch;
    Burden.Wetness = Wet;
    Burden.SnowAmount = Snow;
    Rig.Advance(Shape, Burden, Command, DeltaTime, Location, Yaw);

    if (WouldHit(Before, Location, FRotator(Pitch, Yaw, Roll).Quaternion()))
    {
        Rig.Block();
        Location = Before;
        Yaw = LastYaw;
        bHeldUp = true;
    }
    // Climb with the slope it is on, then settle: smoothing alone would sink the wheels into a hill.
    Location.Z += FVector::DotProduct(Location - Before, TNWKWagonDrive::Forward(Yaw)) * FMath::Tan(FMath::DegreesToRadians(Pitch));
    SettleOnGround(Location, Yaw, DeltaTime);
    Owner->SetActorLocationAndRotation(Location, FRotator(Pitch, Yaw, Roll), false, nullptr, ETeleportType::TeleportPhysics);
    PlaceParts(Location, Yaw, DeltaTime);

    LastLocation = Owner->GetActorLocation();
    LastYaw = static_cast<float>(Owner->GetActorRotation().Yaw);
    bSnapToGround = false;
    // Pole and bed only move while it rolls, so once it stands there is nothing left to do.
    bUnsettled = false;
}
