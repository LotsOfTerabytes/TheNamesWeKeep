#include "Behaviour/TNWKRideFormation.h"
#include "Horse/TNWKHorseGaitTypes.h"

FVector FTNWKRideFormation::SlotOffset(ETNWKRideShape Shape, int32 Place, int32 Side)
{
    const int32 Number = FMath::Max(1, Place);
    const double Way = Side != 0 ? FMath::Sign(static_cast<double>(Side)) : (Number % 2 == 1 ? 1.0 : -1.0);
    const double Row = (Number - 1) / 2;
    switch (Shape)
    {
    case ETNWKRideShape::SingleFile:
        return FVector(-420.0 * Number, 0.0, 0.0);
    case ETNWKRideShape::BesideWagon:
        return FVector(100.0 - 380.0 * Row, 330.0 * Way, 0.0);
    default:
        // Half a neck back, so the leader leads; a second pair rides behind the first.
        return FVector(-40.0 - 400.0 * Row, 230.0 * Way, 0.0);
    }
}

float FTNWKRideFormation::PaceForSpeed(const FTNWKHorseGaitTable& Table, float SpeedMetresPerSecond)
{
    if (SpeedMetresPerSecond <= 0.05f)
    {
        return 0.0f;
    }
    const ETNWKHorseGait Forward[] = { ETNWKHorseGait::Walk, ETNWKHorseGait::Trot, ETNWKHorseGait::Canter };
    for (ETNWKHorseGait Gait : Forward)
    {
        const FTNWKGaitSettings Settings = Table.Get(Gait);
        if (SpeedMetresPerSecond <= Settings.SpeedMetresPerSecond * 1.03f)
        {
            return Settings.PaceThreshold + 0.01f;
        }
    }
    return 1.0f;
}

FTNWKRideOrder FTNWKRideFormation::Solve(const FTNWKRideMotion& Leader, const FTNWKRideMotion& Follower, const FVector& SlotOffsetCm,
    const FTNWKHorseGaitTable& Table)
{
    FTNWKRideOrder Order;
    const FRotator LeaderFacing(0.0f, Leader.Yaw, 0.0f);
    const FVector Forward = LeaderFacing.Vector();
    const FVector Right(-Forward.Y, Forward.X, 0.0);
    const FVector Ahead = Forward * (Leader.SpeedMetresPerSecond * 50.0); // Half a second on.
    Order.Slot = Leader.Location + Ahead + LeaderFacing.RotateVector(SlotOffsetCm);

    const FVector Gap = Order.Slot - Follower.Location;
    const float Behind = static_cast<float>(FVector::DotProduct(Gap, Forward) / 100.0) - Follower.SpeedMetresPerSecond * 0.5f;
    const float Across = static_cast<float>(FVector::DotProduct(Gap, Right) / 100.0);
    const float Away = FMath::Sqrt(FMath::Square(Behind) + FMath::Square(Across));

    if (Leader.SpeedMetresPerSecond < 0.3f)
    {
        // The leader stands: walk to the place if it is any distance off, else wait here.
        if (Away < 1.8f || (Follower.SpeedMetresPerSecond < 0.3f && Away < 3.0f))
        {
            Order.bStand = true;
            Order.HeadingYaw = Leader.Yaw;
            return Order;
        }
        Order.HeadingYaw = static_cast<float>(Gap.Rotation().Yaw);
        Order.SpeedMetresPerSecond = FMath::Clamp(Away * 0.8f, 0.8f, Table.Get(ETNWKHorseGait::Canter).SpeedMetresPerSecond);
        Order.Pace01 = PaceForSpeed(Table, Order.SpeedMetresPerSecond);
        return Order;
    }

    if (Behind < -10.0f)
    {
        // Far out in front, usually because the leader turned round: go back to them.
        Order.HeadingYaw = static_cast<float>(Gap.Rotation().Yaw);
        Order.SpeedMetresPerSecond = FMath::Max(Table.Get(ETNWKHorseGait::Trot).SpeedMetresPerSecond, Leader.SpeedMetresPerSecond);
        Order.Pace01 = PaceForSpeed(Table, Order.SpeedMetresPerSecond);
        return Order;
    }

    // Aim at a point running ahead of the place: near it that is a gentle drift across, far from it a straight line in.
    const float LookMetres = FMath::Max(3.0f, Leader.SpeedMetresPerSecond * 1.1f) + FMath::Max(0.0f, Behind);
    Order.HeadingYaw = Leader.Yaw + FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(Across, LookMetres)), -65.0f, 65.0f);

    // Match, then close: a share of the gap each second, at most one gait up, and never hurried to a stop.
    const ETNWKHorseGait Gaits[] = { ETNWKHorseGait::Walk, ETNWKHorseGait::Trot, ETNWKHorseGait::Canter, ETNWKHorseGait::Gallop };
    float Fastest = Table.Get(ETNWKHorseGait::Gallop).SpeedMetresPerSecond;
    for (int32 Index = 0; Index < 3; ++Index)
    {
        if (Leader.SpeedMetresPerSecond <= Table.Get(Gaits[Index]).SpeedMetresPerSecond * 1.03f)
        {
            Fastest = Table.Get(Gaits[Index + 1]).SpeedMetresPerSecond;
            break;
        }
    }
    const float Closing = Behind > 0.0f ? Behind * 0.6f : Behind * 0.45f;
    Order.SpeedMetresPerSecond = FMath::Clamp(Leader.SpeedMetresPerSecond + Closing, Leader.SpeedMetresPerSecond * 0.3f, Fastest);
    Order.Pace01 = PaceForSpeed(Table, Order.SpeedMetresPerSecond);
    return Order;
}

bool FTNWKTalkRange::Update(float DistanceMetres, float DeltaSeconds)
{
    SinceChange += DeltaSeconds;
    const bool bNow = bInRange ? DistanceMetres <= OutMetres : DistanceMetres < InMetres;
    if (bNow == bInRange || SinceChange < MinSecondsBetween)
    {
        return false;
    }
    bInRange = bNow;
    SinceChange = 0.0f;
    return true;
}
