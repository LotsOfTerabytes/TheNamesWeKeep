#include "Wagon/TNWKWagonRig.h"
#include "Algo/BinarySearch.h"
#include "Horse/TNWKHorseSteering.h"

namespace TNWKWagonTuning
{
    static constexpr float Gravity = 9.81f;
    /** What one draught horse gives: steady power, the pull it keeps up all day on a hill, and the most it can give for a moment. */
    static constexpr float HorseWatts = 1500.0f;
    static constexpr float HorseSteadyNewtons = 1800.0f;
    static constexpr float HorseHardestNewtons = 3500.0f;
    static constexpr float CrawlMetresPerSecond = 0.5f;
    static constexpr float SubstepSeconds = 1.0f / 60.0f;

    static float RollingShare(const FTNWKWagonShape& Shape, const FTNWKWagonBurden& Burden)
    {
        return Shape.RollingShare * (1.0f + 0.6f * FMath::Clamp(Burden.Wetness, 0.0f, 1.0f)) + 0.09f * FMath::Clamp(Burden.SnowAmount, 0.0f, 1.0f);
    }

    static FVector Way(float Yaw)
    {
        const double Radians = FMath::DegreesToRadians(static_cast<double>(Yaw));
        return FVector(FMath::Cos(Radians), FMath::Sin(Radians), 0.0);
    }

    /** Newtons the team has to give just to keep going. */
    static float Drag(const FTNWKWagonShape& Shape, const FTNWKWagonBurden& Burden)
    {
        const float Weight = (Shape.EmptyKg + FMath::Max(0.0f, Burden.LoadKg)) * Gravity;
        const float Grade = FMath::DegreesToRadians(Burden.GradeDegrees);
        return Weight * (RollingShare(Shape, Burden) * FMath::Cos(Grade) + FMath::Sin(Grade));
    }
}

FTNWKWagonShape FTNWKWagonShape::Coach()
{
    FTNWKWagonShape Shape;
    Shape.EmptyKg = 800.0f;
    Shape.RollingShare = 0.04f;
    Shape.TopSpeedMetresPerSecond = 6.5f;
    return Shape;
}

FTNWKWagonShape FTNWKWagonShape::FourHorseFreight()
{
    FTNWKWagonShape Shape;
    Shape.Horses = 4;
    Shape.EmptyKg = 750.0f;
    Shape.TopSpeedMetresPerSecond = 4.8f;
    return Shape;
}

float FTNWKWagonRig::SpeedForBurden(const FTNWKWagonShape& Shape, const FTNWKWagonBurden& Burden)
{
    using namespace TNWKWagonTuning;
    const float Each = Drag(Shape, Burden) / FMath::Max(1, Shape.Horses);
    if (Each > HorseHardestNewtons)
    {
        return 0.0f; // Nothing alive could move it.
    }
    float Steady = Shape.TopSpeedMetresPerSecond;
    if (Each > 1.0f)
    {
        Steady = FMath::Min(Steady, HorseWatts / Each);
    }
    if (Each > HorseSteadyNewtons)
    {
        Steady = CrawlMetresPerSecond;
    }
    // Down a real hill the driver holds them in, more so with weight behind.
    const float Down = -Burden.GradeDegrees;
    if (Down > 2.0f)
    {
        const float Heavy = FMath::Clamp(Burden.LoadKg / 1800.0f, 0.0f, 1.0f);
        Steady = FMath::Min(Steady, FMath::GetMappedRangeValueClamped(FVector2f(2.0f, 8.0f), FVector2f(4.5f, FMath::Lerp(2.6f, 1.5f, Heavy)), Down));
    }
    return FMath::Max(Steady, CrawlMetresPerSecond);
}

float FTNWKWagonRig::TurningRadiusMetres(const FTNWKWagonShape& Shape)
{
    // The front axle's middle runs a circle of wheelbase over sine of the lock; the outside wheel half a track wider.
    return (Shape.WheelbaseCm / FMath::Sin(FMath::DegreesToRadians(Shape.FullLockDegrees)) + Shape.TrackCm * 0.5f) / 100.0f;
}

void FTNWKWagonRig::Halt()
{
    *this = FTNWKWagonRig();
}

void FTNWKWagonRig::Advance(const FTNWKWagonShape& Shape, const FTNWKWagonBurden& Burden, const FTNWKWagonCommand& Command, float DeltaSeconds,
    FVector& InOutLocation, float& InOutYaw)
{
    // Fixed small steps, so a slow frame turns the same corner as a fast one.
    const int32 Steps = FMath::Clamp(FMath::CeilToInt32(DeltaSeconds / TNWKWagonTuning::SubstepSeconds), 1, 30);
    for (int32 Index = 0; Index < Steps; ++Index)
    {
        Step(Shape, Burden, Command, DeltaSeconds / Steps, InOutLocation, InOutYaw);
    }
    InOutYaw = static_cast<float>(FRotator::NormalizeAxis(InOutYaw));
}

void FTNWKWagonRig::Step(const FTNWKWagonShape& Shape, const FTNWKWagonBurden& Burden, const FTNWKWagonCommand& Command, float DeltaSeconds,
    FVector& InOutLocation, float& InOutYaw)
{
    using namespace TNWKWagonTuning;

    // Pace: what is asked, what the team can pull, and slow while the axle is hard over.
    const float Lock = FMath::Max(Shape.FullLockDegrees, 1.0f);
    const float Hard = FMath::Clamp(FMath::Abs(PoleAngle) / Lock, 0.0f, 1.0f);
    const float Fastest = FMath::Min(SpeedForBurden(Shape, Burden), FMath::Lerp(Shape.TopSpeedMetresPerSecond, 1.5f, FMath::Square(Hard)));
    const float Wanted = Command.Brake01 >= 1.0f ? 0.0f : FMath::Clamp(Command.SpeedMetresPerSecond, -BackingSpeed, Fastest);
    if (FMath::Abs(Wanted) > FMath::Abs(Speed) && Wanted * Speed >= 0.0f && Command.Brake01 <= 0.0f)
    {
        const float Mass = Shape.EmptyKg + FMath::Max(0.0f, Burden.LoadKg);
        const float Spare = (Shape.Horses * HorseHardestNewtons * 0.6f - FMath::Max(0.0f, Drag(Shape, Burden))) / Mass;
        Speed = FMath::FInterpConstantTo(Speed, Wanted, DeltaSeconds, FMath::Clamp(Spare, 0.25f, MaxAcceleration));
    }
    else
    {
        Speed = FMath::FInterpConstantTo(Speed, Wanted, DeltaSeconds, EaseBraking + LeverBraking * FMath::Clamp(Command.Brake01, 0.0f, 1.0f));
    }

    // Steering: the wheelers walk the pole round, quicker when they are moving; the leaders are already turning.
    float WantedPole = 0.0f;
    float WantedLeaders = 0.0f;
    if (Command.HeadingYaw.IsSet())
    {
        const float Off = FTNWKHorseSteering::HeadingError(InOutYaw, Command.HeadingYaw.GetValue());
        WantedPole = FMath::Clamp(Off, -Lock, Lock);
        WantedLeaders = FMath::Clamp(Off - PoleAngle, -28.0f, 28.0f);
    }
    const float Rolling = FMath::Clamp(FMath::Abs(Speed) / 1.5f, 0.0f, 1.0f);
    const bool bMinded = FMath::Abs(Speed) > 0.01f || FMath::Abs(Command.SpeedMetresPerSecond) > 0.01f;
    const float PoleRate = bMinded ? FMath::Min(FMath::Lerp(14.0f, 42.0f, Rolling), 4.0f * FMath::Abs(WantedPole - PoleAngle)) : 0.0f;
    PoleAngle = FMath::FInterpConstantTo(PoleAngle, WantedPole, DeltaSeconds, PoleRate);
    LeadersAngle = FMath::FInterpConstantTo(LeadersAngle, WantedLeaders, DeltaSeconds, bMinded ? 40.0f : 0.0f);

    // The front axle goes where the pole points; the bed follows it.
    const float Bend = FMath::DegreesToRadians(PoleAngle);
    const double HalfBase = Shape.WheelbaseCm * 0.5;
    const double Moved = Speed * DeltaSeconds * 100.0;
    FVector Rear = InOutLocation - Way(InOutYaw) * HalfBase;
    Rear += Way(InOutYaw) * (Moved * FMath::Cos(Bend));
    InOutYaw += static_cast<float>(FMath::RadiansToDegrees(Moved * FMath::Sin(Bend) / Shape.WheelbaseCm));
    InOutLocation = Rear + Way(InOutYaw) * HalfBase;
    FrontRolled += Speed * DeltaSeconds;
    RearRolled += Speed * FMath::Cos(Bend) * DeltaSeconds;
}

void FTNWKWagonRig::TeamPlace(const FTNWKWagonShape& Shape, int32 Horse, const FVector& Location, float Yaw, FVector& OutLocation, float& OutYaw) const
{
    using namespace TNWKWagonTuning;
    const float PoleYaw = Yaw + PoleAngle;
    const FVector FrontAxle = Location + Way(Yaw) * (Shape.WheelbaseCm * 0.5);
    FVector Middle = FrontAxle + Way(PoleYaw) * Shape.WheelersAheadCm;
    OutYaw = PoleYaw;
    if (Horse >= 2)
    {
        OutYaw = PoleYaw + LeadersAngle;
        Middle += Way(PoleYaw + LeadersAngle * 0.5f) * Shape.LeadersAheadCm;
    }
    const float Side = Horse % 2 == 0 ? -1.0f : 1.0f;
    OutLocation = Middle + Way(OutYaw + 90.0f) * (Side * Shape.PairHalfWidthCm);
}

void FTNWKRoadPath::SetPoints(TConstArrayView<FVector> InPoints)
{
    Points.Reset(InPoints.Num());
    Along.Reset(InPoints.Num());
    for (const FVector& Point : InPoints)
    {
        const double Step = Points.IsEmpty() ? 0.0 : FVector::Dist2D(Points.Last(), Point);
        if (!Points.IsEmpty() && Step < 1.0)
        {
            continue; // The same point twice has no direction.
        }
        Along.Add(Points.IsEmpty() ? 0.0f : Along.Last() + static_cast<float>(Step / 100.0));
        Points.Add(Point);
    }
}

int32 FTNWKRoadPath::SegmentAt(float Metres) const
{
    return FMath::Clamp(static_cast<int32>(Algo::UpperBound(Along, Metres)) - 1, 0, Points.Num() - 2);
}

FVector FTNWKRoadPath::PointAt(float Metres) const
{
    if (!IsValid())
    {
        return Points.IsEmpty() ? FVector::ZeroVector : Points[0];
    }
    const int32 Segment = SegmentAt(Metres);
    const float Length = Along[Segment + 1] - Along[Segment];
    // Past the end the road runs straight on, so a wagon near its end keeps its line.
    return Points[Segment] + (Points[Segment + 1] - Points[Segment]) * ((Metres - Along[Segment]) / Length);
}

float FTNWKRoadPath::YawAt(float Metres) const
{
    if (!IsValid())
    {
        return 0.0f;
    }
    const int32 Segment = SegmentAt(Metres);
    const FVector Direction = Points[Segment + 1] - Points[Segment];
    return static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Direction.Y, Direction.X)));
}

float FTNWKRoadPath::Nearest(const FVector& Location, float FromMetres, float ToMetres) const
{
    if (!IsValid())
    {
        return 0.0f;
    }
    const float From = FMath::Clamp(FromMetres, 0.0f, LengthMetres());
    const float To = FMath::Clamp(ToMetres, From, LengthMetres());
    float Best = From;
    double BestSquared = TNumericLimits<double>::Max();
    for (int32 Segment = SegmentAt(From); Segment < Points.Num() - 1 && Along[Segment] <= To; ++Segment)
    {
        const FVector Direction = Points[Segment + 1] - Points[Segment];
        const double Share = FMath::Clamp(((Location.X - Points[Segment].X) * Direction.X + (Location.Y - Points[Segment].Y) * Direction.Y)
            / Direction.SizeSquared2D(), 0.0, 1.0);
        const float Metres = FMath::Clamp(FMath::Lerp(Along[Segment], Along[Segment + 1], static_cast<float>(Share)), From, To);
        const double Squared = FVector::DistSquared2D(Location, PointAt(Metres));
        if (Squared < BestSquared)
        {
            BestSquared = Squared;
            Best = Metres;
        }
    }
    return Best;
}

float FTNWKRoadPath::SpeedForBend(float Metres) const
{
    constexpr float Look = 9.0f;
    const float Ahead = FMath::Min(Metres + Look, LengthMetres());
    const float Middle = FMath::Min(Metres + Look * 0.5f, LengthMetres());
    const float Turned = FMath::DegreesToRadians(FMath::Max(
        FMath::Abs(FTNWKHorseSteering::HeadingError(YawAt(Metres), YawAt(Ahead))),
        FMath::Abs(FTNWKHorseSteering::HeadingError(YawAt(Metres), YawAt(Middle)))));
    return Turned < 0.05f ? 100.0f : FMath::Max(1.4f, FMath::Sqrt(1.4f * Look / Turned));
}
