#include "Behaviour/TNWKHorseNavigator.h"
#include "CollisionShape.h"
#include "Components/CapsuleComponent.h"
#include "Containers/StaticArray.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "Horse/TNWKHorse.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"

namespace TNWKHorseNavigatorTuning
{
    static constexpr double CmPerMetre = 100.0;
    static constexpr float Gravity = 9.81f;
    /** The probe: a body-wide shape from knee height up, so kerbs and steps the horse walks over are not obstacles. */
    static constexpr float ProbeRadiusCm = 45.0f;
    static constexpr float ProbeHalfHeightCm = 60.0f;
    static constexpr double ProbeCentreAboveGroundCm = 108.0;
    /** The nose is this far in front of where the probe starts to touch. */
    static constexpr double NoseCm = 90.0;
    /** Slants shallower than this are slid along. */
    static constexpr double GlancingDot = 0.45;
    static constexpr float LedgeMetres = 1.5f;
    static constexpr float ClearanceMetres = 0.25f;

    static FVector HorseFeet(const ATNWKHorse& Horse)
    {
        return Horse.GetActorLocation() - FVector(0.0, 0.0, Horse.GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    }

    /** Along the ground the horse stands on, so a hill is not an obstacle. */
    static FVector AlongGround(const ATNWKHorse& Horse, float WorldYaw)
    {
        const float Off = FMath::DegreesToRadians(static_cast<float>(FRotator::NormalizeAxis(WorldYaw - Horse.GetActorRotation().Yaw)));
        const float Pitch = Horse.GetLocomotionFrame().SlopePitchDegrees * FMath::Cos(Off);
        return FRotator(Pitch, WorldYaw, 0.0f).Vector();
    }
}

float FTNWKHorseNavigator::FanAngle(int32 Index)
{
    static constexpr float Angles[FanCount] = { 0.0f, 25.0f, -25.0f, 50.0f, -50.0f, 80.0f, -80.0f, 115.0f, -115.0f };
    return Angles[FMath::Clamp(Index, 0, FanCount - 1)];
}

bool FTNWKHorseNavigator::ChooseWay(TConstArrayView<float> ClearMetres, float NeededMetres, int32& CommittedSide, float& OutOffsetDegrees)
{
    check(ClearMetres.Num() == FanCount);
    OutOffsetDegrees = 0.0f;
    if (ClearMetres[0] >= NeededMetres)
    {
        CommittedSide = 0;
        return true;
    }
    for (int32 Pass = CommittedSide != 0 ? 0 : 1; Pass < 2; ++Pass)
    {
        // First the side already chosen, then either side: nearest to straight, and the roomier of a pair.
        for (int32 Pair = 1; Pair < FanCount; Pair += 2)
        {
            const float Right = ClearMetres[Pair];
            const float Left = ClearMetres[Pair + 1];
            const bool bRight = Right >= NeededMetres && (Pass == 1 || CommittedSide > 0);
            const bool bLeft = Left >= NeededMetres && (Pass == 1 || CommittedSide < 0);
            if (bRight || bLeft)
            {
                const bool bTakeRight = bRight && (!bLeft || Right >= Left);
                CommittedSide = bTakeRight ? 1 : -1;
                OutOffsetDegrees = FanAngle(bTakeRight ? Pair : Pair + 1);
                return true;
            }
        }
    }
    return false;
}

float FTNWKHorseNavigator::SpeedToStopWithin(float ClearMetres)
{
    return FMath::Sqrt(2.0f * 3.5f * FMath::Max(0.0f, ClearMetres));
}

float FTNWKHorseNavigator::JumpSpeedFor(const FTNWKHorseFence& Fence, float SpeedMetresPerSecond)
{
    if (!Fence.bClearAbove || Fence.HeightMetres > MaxFenceMetres || SpeedMetresPerSecond < 3.0f
        || Fence.SlantDegrees > 35.0f || FMath::Abs(Fence.LandingRiseMetres) > 0.6f)
    {
        return 0.0f;
    }
    const float JumpSpeed = FMath::Sqrt(2.0f * TNWKHorseNavigatorTuning::Gravity * (Fence.HeightMetres + TNWKHorseNavigatorTuning::ClearanceMetres));
    // Up and over: the time spent above the fence's height has to carry the horse's collision, a metre wide, past it.
    const float TimeAbove = 2.0f * FMath::Sqrt(2.0f * TNWKHorseNavigatorTuning::ClearanceMetres / TNWKHorseNavigatorTuning::Gravity);
    return SpeedMetresPerSecond * TimeAbove >= Fence.DepthMetres + 1.1f ? JumpSpeed : 0.0f;
}

float FTNWKHorseNavigator::TakeOffDistanceMetres(float SpeedMetresPerSecond, float JumpSpeedMetresPerSecond)
{
    return SpeedMetresPerSecond * JumpSpeedMetresPerSecond / TNWKHorseNavigatorTuning::Gravity;
}

FTNWKHorseAhead FTNWKHorseNavigator::LookAhead(const ATNWKHorse& Horse, float WorldYaw, float DistanceMetres, const FCollisionQueryParams& Params)
{
    using namespace TNWKHorseNavigatorTuning;
    FTNWKHorseAhead Ahead;
    Ahead.ClearMetres = DistanceMetres;
    const UWorld* World = Horse.GetWorld();
    if (!World || DistanceMetres <= 0.0f)
    {
        return Ahead;
    }
    const FVector Start = HorseFeet(Horse) + FVector(0.0, 0.0, ProbeCentreAboveGroundCm);
    const FVector Along = AlongGround(Horse, WorldYaw);
    FHitResult Hit;
    if (World->SweepSingleByChannel(Hit, Start, Start + Along * (DistanceMetres * CmPerMetre + NoseCm), FQuat::Identity, ECC_Pawn,
        FCollisionShape::MakeCapsule(ProbeRadiusCm, ProbeHalfHeightCm), Params) && Hit.ImpactNormal.Z < 0.8)
    {
        Ahead.bBlocked = true;
        Ahead.HitPoint = Hit.ImpactPoint;
        Ahead.HitNormal = Hit.bStartPenetrating ? -Along : FVector(Hit.ImpactNormal);
        Ahead.ClearMetres = static_cast<float>(FMath::Max(0.0, Hit.Distance - NoseCm) / CmPerMetre);
        Ahead.bGlancing = !Hit.bStartPenetrating
            && FMath::Abs(FVector::DotProduct(Along.GetSafeNormal2D(), Hit.ImpactNormal.GetSafeNormal2D())) < GlancingDot;
    }
    return Ahead;
}

float FTNWKHorseNavigator::GroundAheadMetres(const ATNWKHorse& Horse, float WorldYaw, float DistanceMetres, const FCollisionQueryParams& Params)
{
    using namespace TNWKHorseNavigatorTuning;
    const UWorld* World = Horse.GetWorld();
    if (!World || DistanceMetres <= 0.0f)
    {
        return DistanceMetres;
    }
    constexpr int32 MaxSamples = 10;
    const float Spacing = FMath::Max(1.2f, DistanceMetres / MaxSamples);
    const FVector Direction = FRotator(0.0f, WorldYaw, 0.0f).Vector();
    const FVector Feet = HorseFeet(Horse);
    double Ground = Feet.Z;
    for (float Distance = Spacing; Distance <= DistanceMetres + 0.01f; Distance += Spacing)
    {
        const FVector Over = Feet + Direction * (Distance * CmPerMetre);
        const double AllowedCm = (LedgeMetres + Spacing * 0.7) * CmPerMetre;
        FHitResult Hit;
        if (!World->LineTraceSingleByChannel(Hit, FVector(Over.X, Over.Y, Ground + 150.0), FVector(Over.X, Over.Y, Ground - AllowedCm), ECC_Pawn, Params))
        {
            return Distance - Spacing;
        }
        if (!Hit.bStartPenetrating && Hit.ImpactNormal.Z > 0.5)
        {
            Ground = Hit.ImpactPoint.Z;
        }
    }
    return DistanceMetres;
}

bool FTNWKHorseNavigator::MeasureFence(const ATNWKHorse& Horse, float WorldYaw, const FTNWKHorseAhead& Ahead, const FCollisionQueryParams& Params, FTNWKHorseFence& OutFence)
{
    using namespace TNWKHorseNavigatorTuning;
    const UWorld* World = Horse.GetWorld();
    if (!World || !Ahead.bBlocked)
    {
        return false;
    }
    const FVector Direction = FRotator(0.0f, WorldYaw, 0.0f).Vector();
    const FVector Feet = HorseFeet(Horse);
    const double ToFace = FVector::DotProduct(Ahead.HitPoint - Feet, Direction);

    // Straight down from just above the highest jump, a hand's breadth at a time, to find the top and the far side.
    const double Over = Feet.Z + MaxFenceMetres * CmPerMetre + 30.0;
    double Top = Feet.Z;
    double Depth = 0.0;
    bool bFarSide = false;
    double LandingZ = Feet.Z;
    for (double Past = 5.0; Past <= 185.0; Past += 30.0)
    {
        const FVector At = Feet + Direction * (ToFace + Past);
        FHitResult Hit;
        if (!World->LineTraceSingleByChannel(Hit, FVector(At.X, At.Y, Over), FVector(At.X, At.Y, Feet.Z - 80.0), ECC_Pawn, Params)
            || Hit.bStartPenetrating)
        {
            return false; // A pit beyond it, or it is taller than this.
        }
        if (Hit.ImpactPoint.Z > Feet.Z + 45.0)
        {
            Top = FMath::Max(Top, Hit.ImpactPoint.Z);
            Depth = Past;
            bFarSide = false;
        }
        else if (!bFarSide)
        {
            bFarSide = true;
            LandingZ = Hit.ImpactPoint.Z;
        }
    }
    if (!bFarSide || Depth <= 0.0)
    {
        return false;
    }

    OutFence.DistanceMetres = static_cast<float>(ToFace / CmPerMetre);
    OutFence.HeightMetres = static_cast<float>((Top - Feet.Z) / CmPerMetre);
    OutFence.DepthMetres = static_cast<float>(Depth / CmPerMetre);
    OutFence.LandingRiseMetres = static_cast<float>((LandingZ - Feet.Z) / CmPerMetre);
    OutFence.SlantDegrees = FMath::RadiansToDegrees(static_cast<float>(FMath::Acos(FMath::Clamp(
        -FVector::DotProduct(Direction, Ahead.HitNormal.GetSafeNormal2D()), -1.0, 1.0))));

    // Room for horse and rider in the air, from here to well past the landing.
    const FVector Start = Feet + FVector(0.0, 0.0, OutFence.HeightMetres * CmPerMetre + 30.0 + ProbeHalfHeightCm + ProbeRadiusCm);
    FHitResult Above;
    OutFence.bClearAbove = !World->SweepSingleByChannel(Above, Start, Start + Direction * (ToFace + Depth + 400.0), FQuat::Identity, ECC_Pawn,
        FCollisionShape::MakeCapsule(ProbeRadiusCm, ProbeHalfHeightCm + ProbeRadiusCm), Params);
    return true;
}

void FTNWKHorseJourney::Reset()
{
    Route.Reset();
    NextPoint = 0;
    SinceRoute = 1000.0f;
    Side = 0;
    StillFor = 0.0f;
}

void FTNWKHorseJourney::FindRoute(ATNWKHorse& Horse, const FVector& Goal)
{
    Route.Reset();
    NextPoint = 0;
    RouteGoal = Goal;
    SinceRoute = 0.0f;
    UWorld* World = Horse.GetWorld();
    UNavigationSystemV1* Navigation = World ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World) : nullptr;
    if (Navigation && Navigation->GetDefaultNavDataInstance(FNavigationSystem::DontCreate))
    {
        const UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(World, Horse.GetActorLocation(), Goal, &Horse);
        if (Path && Path->IsValid() && Path->PathPoints.Num() > 1)
        {
            Route = Path->PathPoints;
            NextPoint = 1; // The first is where the horse stands.
        }
    }
    if (Route.IsEmpty())
    {
        Route.Add(Goal);
    }
}

float FTNWKHorseJourney::SteerTowards(ATNWKHorse& Horse, const FVector& Goal, float DeltaSeconds, const FCollisionQueryParams& Params, bool bUseRoute, bool& bOutShut)
{
    bOutShut = false;
    const FVector Here = Horse.GetActorLocation();
    SinceRoute += DeltaSeconds;
    const bool bGoalMoved = FVector::DistSquared2D(Goal, RouteGoal) > FMath::Square(300.0);
    if (!bUseRoute)
    {
        Route.Reset();
        NextPoint = 0;
    }
    else if (Route.IsEmpty() || (bGoalMoved && SinceRoute > 0.5f) || SinceRoute > 4.0f)
    {
        FindRoute(Horse, Goal);
    }
    while (NextPoint < Route.Num() - 1 && FVector::DistSquared2D(Here, Route[NextPoint]) < FMath::Square(200.0))
    {
        ++NextPoint;
    }
    const FVector Aim = NextPoint >= Route.Num() - 1 ? Goal : Route[NextPoint];
    const FVector To = Aim - Here;
    const float Wanted = To.SizeSquared2D() > 1.0 ? static_cast<float>(To.Rotation().Yaw) : static_cast<float>(Horse.GetActorRotation().Yaw);

    // Going nowhere for a while means this side was wrong: try the other.
    if (FVector::DistSquared2D(Here, LastSpot) > FMath::Square(60.0))
    {
        LastSpot = Here;
        StillFor = 0.0f;
    }
    else if ((StillFor += DeltaSeconds) > 2.5f)
    {
        StillFor = 0.0f;
        Side = Side != 0 ? -Side : 1;
    }

    const float AimMetres = static_cast<float>(To.Size2D() / 100.0);
    const float SpeedNow = static_cast<float>(Horse.GetVelocity().Size2D() / 100.0);
    const float See = FMath::Min(AimMetres, FMath::Clamp(2.5f + SpeedNow * 1.2f, 3.0f, 12.0f));
    const FTNWKHorseAhead Straight = FTNWKHorseNavigator::LookAhead(Horse, Wanted, See, Params);
    if (!Straight.bBlocked)
    {
        Side = 0;
        return Wanted;
    }

    TStaticArray<float, FTNWKHorseNavigator::FanCount> Clear;
    Clear[0] = Straight.ClearMetres;
    for (int32 Index = 1; Index < FTNWKHorseNavigator::FanCount; ++Index)
    {
        Clear[Index] = FTNWKHorseNavigator::LookAhead(Horse, Wanted + FTNWKHorseNavigator::FanAngle(Index), See, Params).ClearMetres;
    }
    float Offset = 0.0f;
    // Close in, a shorter clear way will do.
    for (const float Needed : { See * 0.95f, FMath::Min(See, 2.5f) * 0.9f })
    {
        if (FTNWKHorseNavigator::ChooseWay(MakeArrayView(Clear.GetData(), Clear.Num()), Needed, Side, Offset))
        {
            return Wanted + Offset;
        }
    }
    bOutShut = true;
    return Wanted + 180.0f;
}
