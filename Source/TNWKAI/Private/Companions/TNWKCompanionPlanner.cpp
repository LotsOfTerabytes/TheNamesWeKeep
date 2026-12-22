// The Names We Keep: an unofficial fan concept. Original work.

#include "Companions/TNWKCompanionPlanner.h"

namespace
{
    /** Places round the player, forward and right. The first two are beside, 1.9 m off; the rest fill in behind. */
    const FVector2D CompSlots[FTNWKCompanionPlanner::MaxCompanions] = {
        FVector2D(-45.0, 190.0), FVector2D(-45.0, -190.0), FVector2D(-230.0, 95.0), FVector2D(-230.0, -115.0),
        FVector2D(-240.0, 290.0), FVector2D(-240.0, -300.0), FVector2D(-410.0, 20.0), FVector2D(-420.0, 220.0)
    };

    FVector CompDirection(float YawDegrees)
    {
        const double Radians = FMath::DegreesToRadians(static_cast<double>(YawDegrees));
        return FVector(FMath::Cos(Radians), FMath::Sin(Radians), 0.0);
    }

    float CompYaw(const FVector& Direction)
    {
        return static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Direction.Y, Direction.X)));
    }

    FVector CompFlat(const FVector& Vector)
    {
        return FVector(Vector.X, Vector.Y, 0.0);
    }
}

bool FTNWKCompanionLeader::CanSee(const FVector& Point, double Radius) const
{
    const FVector To = Point - ViewLocation;
    const double Distance = To.Size();
    if (Distance <= Radius)
    {
        return true;
    }
    const double Angle = FMath::Acos(FMath::Clamp(FVector::DotProduct(To / Distance, ViewForward), -1.0, 1.0));
    return Angle < FMath::Acos(FMath::Clamp(ViewConeCos, -1.0, 1.0)) + FMath::Asin(FMath::Min(Radius / Distance, 1.0));
}

FTNWKCompanionPlanner::FTNWKCompanionPlanner()
{
    Companions.Reserve(MaxCompanions);
}

bool FTNWKCompanionPlanner::Add(FName Id)
{
    if (Id.IsNone() || Companions.Num() >= MaxCompanions || Find(Id) != nullptr)
    {
        return false;
    }
    Companions.AddDefaulted_GetRef().Id = Id;
    return true;
}

void FTNWKCompanionPlanner::Remove(FName Id)
{
    Companions.RemoveAll([Id](const FTNWKCompanion& Each) { return Each.Id == Id; });
}

FTNWKCompanion* FTNWKCompanionPlanner::Find(FName Id)
{
    return Companions.FindByPredicate([Id](const FTNWKCompanion& Each) { return Each.Id == Id; });
}

const FTNWKCompanion* FTNWKCompanionPlanner::Find(FName Id) const
{
    return Companions.FindByPredicate([Id](const FTNWKCompanion& Each) { return Each.Id == Id; });
}

void FTNWKCompanionPlanner::ClearPlaces()
{
    Doorways.Reset();
    KeepClear.Reset();
}

void FTNWKCompanionPlanner::Follow(FName Id)
{
    if (FTNWKCompanion* Companion = Find(Id))
    {
        Companion->Mode = ETNWKCompanionMode::Follow;
        Companion->Slot = INDEX_NONE;
    }
}

void FTNWKCompanionPlanner::Wait(FName Id, const FVector& At, float FaceYaw)
{
    if (FTNWKCompanion* Companion = Find(Id))
    {
        Companion->Mode = ETNWKCompanionMode::Wait;
        Companion->Slot = INDEX_NONE;
        Companion->WaitAt = At;
        Companion->WaitYaw = FaceYaw;
    }
}

void FTNWKCompanionPlanner::Withdraw(FName Id, const FVector& To, float Speed)
{
    if (FTNWKCompanion* Companion = Find(Id))
    {
        Companion->Mode = ETNWKCompanionMode::Withdraw;
        Companion->Slot = INDEX_NONE;
        Companion->WaitAt = To;
        Companion->WithdrawSpeed = Speed;
        Companion->WaitYaw = CompYaw(To - Companion->Location);
    }
}

void FTNWKCompanionPlanner::Yield(FName Id, bool bYield)
{
    FTNWKCompanion* Companion = Find(Id);
    if (Companion != nullptr && bYield != (Companion->Mode == ETNWKCompanionMode::Yielded))
    {
        if (bYield)
        {
            Companion->BeforeYield = Companion->Mode;
        }
        Companion->Mode = bYield ? ETNWKCompanionMode::Yielded : Companion->BeforeYield;
        Companion->Slot = INDEX_NONE;
    }
}

ETNWKCompanionGait FTNWKCompanionPlanner::GaitFor(float Speed)
{
    return Speed < 15.0f ? ETNWKCompanionGait::Stand : Speed < 240.0f ? ETNWKCompanionGait::Walk : Speed < 480.0f ? ETNWKCompanionGait::Jog : ETNWKCompanionGait::Run;
}

FVector FTNWKCompanionPlanner::SlotLocation(const FTNWKCompanionLeader& Leader, int32 Slot, double Spacing) const
{
    const FVector Forward = CompDirection(Heading);
    const FVector Right(-Forward.Y, Forward.X, 0.0);
    return Leader.Location + (Forward * CompSlots[Slot].X + Right * CompSlots[Slot].Y) * Spacing;
}

void FTNWKCompanionPlanner::AssignSlots(const FTNWKCompanionLeader& Leader, double Spacing)
{
    bool Taken[MaxCompanions] = {};
    for (const FTNWKCompanion& Companion : Companions)
    {
        if (Companion.Mode == ETNWKCompanionMode::Follow && Companion.Slot != INDEX_NONE)
        {
            Taken[Companion.Slot] = true;
        }
    }
    int32 Following = 0;
    for (const FTNWKCompanion& Companion : Companions)
    {
        Following += Companion.Mode == ETNWKCompanionMode::Follow ? 1 : 0;
    }
    for (FTNWKCompanion& Companion : Companions)
    {
        if (Companion.Mode != ETNWKCompanionMode::Follow)
        {
            continue;
        }
        const double Now = Companion.Slot != INDEX_NONE ? FVector::Dist2D(Companion.Location, SlotLocation(Leader, Companion.Slot, Spacing)) : UE_DOUBLE_BIG_NUMBER;
        int32 Best = Companion.Slot;
        double BestDistance = Now;
        // Only as many places as there are people, so nobody trails behind an empty place beside the player.
        for (int32 Slot = 0; Slot < FMath::Max(Following, 2); ++Slot)
        {
            const double Distance = FVector::Dist2D(Companion.Location, SlotLocation(Leader, Slot, Spacing));
            // A clear gain before changing sides, or two of them swap for ever.
            if (!Taken[Slot] && Distance < BestDistance - (Companion.Slot != INDEX_NONE ? 160.0 : 0.0))
            {
                Best = Slot;
                BestDistance = Distance;
            }
        }
        if (Best != Companion.Slot)
        {
            if (Companion.Slot != INDEX_NONE)
            {
                Taken[Companion.Slot] = false;
            }
            Companion.Slot = Best;
            Taken[Best] = true;
        }
    }
}

FVector FTNWKCompanionPlanner::KeepOutOfTheWay(const FTNWKCompanionLeader& Leader, const FTNWKCompanion& Companion, FVector Target) const
{
    // Out of the player's path, to whichever side they are already on.
    const double Pace = Leader.Velocity.Size2D();
    if (Pace > 60.0)
    {
        const FVector Way = CompFlat(Leader.Velocity) / Pace;
        const FVector Side(-Way.Y, Way.X, 0.0);
        const FVector From = CompFlat(Companion.Location - Leader.Location);
        const double Ahead = FVector::DotProduct(From, Way);
        const double Across = FVector::DotProduct(From, Side);
        if (Ahead > 0.0 && Ahead < 120.0 + Pace && FMath::Abs(Across) < 75.0)
        {
            Target = Companion.Location + Side * (Across < 0.0 ? -150.0 : 150.0);
        }
    }
    for (const FTNWKKeepClear& Place : KeepClear)
    {
        const FVector Out = CompFlat(Target - Place.Centre);
        const double Distance = Out.Size();
        if (Distance < Place.Radius + 35.0)
        {
            const FVector Way = Distance > 1.0 ? Out / Distance : CompDirection(Heading + 180.0f);
            Target = FVector(Place.Centre.X, Place.Centre.Y, Target.Z) + Way * (Place.Radius + 35.0);
        }
    }
    for (const FTNWKCompanionDoorway& Doorway : Doorways)
    {
        const FVector Beside(-Doorway.Through.Y, Doorway.Through.X, 0.0);
        const FVector From = CompFlat(Target - Doorway.Centre);
        const double Along = FVector::DotProduct(From, Doorway.Through);
        const double Across = FVector::DotProduct(From, Beside);
        if (FMath::Abs(Along) < Doorway.Clear && FMath::Abs(Across) < Doorway.HalfWidth + 60.0)
        {
            // Stand to one side of the opening, on the side they are on now.
            const double Now = FVector::DotProduct(CompFlat(Companion.Location - Doorway.Centre), Doorway.Through);
            const double SideOfWall = Now < 0.0 ? -1.0 : 1.0;
            const double SideOfDoor = Across < 0.0 ? -1.0 : 1.0;
            const FVector Clear = Doorway.Centre + Doorway.Through * (SideOfWall * Doorway.Clear) + Beside * (SideOfDoor * (Doorway.HalfWidth + 75.0));
            Target = FVector(Clear.X, Clear.Y, Target.Z);
        }
    }
    return Target;
}

FVector FTNWKCompanionPlanner::ThroughDoorways(const FTNWKCompanionLeader& Leader, FTNWKCompanion& Companion, const FVector& Target, float& InOutSpeed)
{
    Companion.bQueued = false;
    const int32 Self = static_cast<int32>(&Companion - Companions.GetData());
    for (int32 Index = 0; Index < Doorways.Num(); ++Index)
    {
        const FTNWKCompanionDoorway& Doorway = Doorways[Index];
        const FVector Beside(-Doorway.Through.Y, Doorway.Through.X, 0.0);
        const FVector Here = CompFlat(Companion.Location - Doorway.Centre);
        const FVector There = CompFlat(Target - Doorway.Centre);
        const double Side = FVector::DotProduct(Here, Doorway.Through) < 0.0 ? -1.0 : 1.0;
        const double Along = FVector::DotProduct(Here, Doorway.Through) * Side;
        const double AlongThere = FVector::DotProduct(There, Doorway.Through) * Side;
        const double Across = FVector::DotProduct(Here, Beside);
        const double AcrossThere = FVector::DotProduct(There, Beside);
        if (AlongThere > 0.0)
        {
            continue; // Not going through. KeepOutOfTheWay moves anyone who stopped in it.
        }
        const double Share = Along / FMath::Max(Along - AlongThere, 1.0);
        if (FMath::Abs(FMath::Lerp(Across, AcrossThere, Share)) > Doorway.Reach)
        {
            continue; // Round the end of the wall.
        }

        const bool bInLine = FMath::Abs(Across) < Doorway.HalfWidth;
        const FVector LeaderFrom = CompFlat(Leader.Location - Doorway.Centre);
        const bool bLeaderIn = FMath::Abs(FVector::DotProduct(LeaderFrom, Doorway.Through)) < 110.0 && FMath::Abs(FVector::DotProduct(LeaderFrom, Beside)) < Doorway.HalfWidth + 40.0;
        const bool bInside = Along < 60.0 && bInLine;
        const bool bMine = DoorTakenBy[Index] == Self || (DoorTakenBy[Index] == INDEX_NONE && !bLeaderIn);
        if (!bInside && !bMine)
        {
            // Wait to one side of the opening, not in it, one behind another.
            Companion.bQueued = true;
            const FVector Queue = Doorway.Centre + Doorway.Through * (Side * (Doorway.Clear + 80.0 * (Self % 4))) + Beside * ((Across < 0.0 ? -1.0 : 1.0) * (Doorway.HalfWidth + 75.0));
            return FVector(Queue.X, Queue.Y, Target.Z);
        }
        DoorTakenBy[Index] = Self;
        InOutSpeed = FMath::Clamp(InOutSpeed, WalkSpeed, JogSpeed);
        // Line up first, then straight through and well clear of the far side.
        const FVector Lined = Doorway.Centre + Doorway.Through * (Side * 95.0);
        const FVector Beyond = Doorway.Centre - Doorway.Through * (Side * (Doorway.Clear + 40.0));
        const FVector Next = bInLine ? Beyond : Lined;
        return FVector(Next.X, Next.Y, Target.Z);
    }
    return Target;
}

void FTNWKCompanionPlanner::CatchUp(FTNWKCompanion& Companion, const FTNWKCompanionLeader& Leader, float DeltaSeconds, double Spacing, TFunctionRef<bool(FVector&)> IsStandable)
{
    const double Distance = FVector::Dist2D(Companion.Location, Leader.Location);
    const bool bBehind = Distance > CatchUpDistance || (Companion.StuckFor > 1.5f && Distance > 900.0);
    Companion.bCaughtUp = Companion.bWasBehind && Distance < 600.0;
    if (Distance > CatchUpDistance * 0.6)
    {
        Companion.bWasBehind = true;
    }
    else if (Companion.bCaughtUp)
    {
        Companion.bWasBehind = false;
    }
    Companion.BehindFor = bBehind ? Companion.BehindFor + DeltaSeconds : 0.0f;
    if (!Leader.bCut && (Companion.BehindFor < 1.0f || Leader.CanSee(Companion.Location)))
    {
        return;
    }
    if (Leader.bCut)
    {
        // The screen is covered: straight to their place.
        FVector Point = SlotLocation(Leader, FMath::Max(Companion.Slot, 0), Spacing);
        if (IsStandable(Point))
        {
            Companion.bPlace = true;
            Companion.PlaceAt = Point;
        }
        return;
    }
    // Behind the player and out of the picture, then they walk up as if they had been there all along.
    static constexpr float Turns[] = { 180.0f, 155.0f, -155.0f, 130.0f, -130.0f, 105.0f, -105.0f };
    const float ViewYaw = CompYaw(Leader.ViewForward);
    for (const float Turn : Turns)
    {
        FVector Point = Leader.Location + CompDirection(ViewYaw + Turn) * (1100.0 * FMath::Max(Spacing, 1.0));
        if (!Leader.CanSee(Point, 150.0) && IsStandable(Point) && !Leader.CanSee(Point, 150.0))
        {
            Companion.bPlace = true;
            Companion.PlaceAt = Point;
            Companion.BehindFor = 0.0f;
            return;
        }
    }
}

void FTNWKCompanionPlanner::Update(float DeltaSeconds, const FTNWKCompanionLeader& Leader, TFunctionRef<bool(FVector&)> IsStandable)
{
    const double Pace = Leader.Velocity.Size2D();
    if (!bHasHeading || Leader.bCut)
    {
        Heading = Leader.Yaw;
        bHasHeading = true;
    }
    if (Pace > 60.0)
    {
        // Turning on the spot moves nobody; doubling back swings them round over about a second.
        const float Want = CompYaw(Leader.Velocity);
        Heading = FMath::UnwindDegrees(Heading + FMath::Clamp(FMath::FindDeltaAngleDegrees(Heading, Want), -200.0f * DeltaSeconds, 200.0f * DeltaSeconds));
    }
    const double Spacing = Leader.bMounted ? 2.1 : 1.0;
    AssignSlots(Leader, Spacing);

    DoorTakenBy.SetNumUninitialized(Doorways.Num(), EAllowShrinking::No);
    for (int32 Index = 0; Index < Doorways.Num(); ++Index)
    {
        // Whoever is already in it keeps it.
        const FTNWKCompanionDoorway& Doorway = Doorways[Index];
        const FVector Beside(-Doorway.Through.Y, Doorway.Through.X, 0.0);
        DoorTakenBy[Index] = Companions.IndexOfByPredicate([&](const FTNWKCompanion& Each)
        {
            const FVector From = CompFlat(Each.Location - Doorway.Centre);
            return Each.Mode != ETNWKCompanionMode::Yielded && FMath::Abs(FVector::DotProduct(From, Doorway.Through)) < 100.0 && FMath::Abs(FVector::DotProduct(From, Beside)) < Doorway.HalfWidth;
        });
    }

    for (FTNWKCompanion& Companion : Companions)
    {
        Companion.bPlace = false;
        Companion.bCaughtUp = false;
        if (Companion.Mode == ETNWKCompanionMode::Yielded)
        {
            Companion.Speed = 0.0f;
            Companion.Gait = ETNWKCompanionGait::Stand;
            Companion.Target = Companion.Location;
            continue;
        }

        const float Top = Companion.bMounted ? RideSpeed : RunSpeed;
        FVector Target;
        float Speed = 0.0f;
        if (Companion.Mode == ETNWKCompanionMode::Follow)
        {
            CatchUp(Companion, Leader, DeltaSeconds, Spacing, IsStandable);
            const FVector Slot = SlotLocation(Leader, Companion.Slot, Spacing);
            Target = KeepOutOfTheWay(Leader, Companion, Slot);
            const bool bMoved = !Target.Equals(Slot, 1.0);
            const double Off = FVector::Dist2D(Companion.Location, Target);
            const FVector Flat = CompFlat(Leader.Velocity);
            if (Pace > 60.0 && !bMoved)
            {
                // Aim at where the place will be; go at the player's pace, more if behind it, less if ahead.
                const FVector Way = Flat / Pace;
                const double Behind = FVector::DotProduct(CompFlat(Slot - Companion.Location), Way);
                Speed = static_cast<float>(FMath::Clamp(Pace + Behind * 1.4, Pace * 0.55, static_cast<double>(Top)));
                if (Off > 400.0)
                {
                    Speed = FMath::Max(Speed, FMath::Min(static_cast<float>(Pace * 1.35 + 120.0), Top));
                }
                Target += Flat * PredictSeconds;
                Companion.bMoving = true;
            }
            else
            {
                // Standing: leave them be until they are plainly out of place, then settle within a hand's breadth.
                Companion.bMoving = Off > (Companion.bMoving ? 25.0 : bMoved ? 40.0 : 85.0);
                Speed = Companion.bMoving ? static_cast<float>(FMath::Clamp(Off * 1.6, 70.0, Off > 600.0 ? static_cast<double>(Top) : static_cast<double>(FMath::Max(WalkSpeed, static_cast<float>(Pace))))) : 0.0f;
            }
        }
        else
        {
            Target = Companion.WaitAt;
            const double Off = FVector::Dist2D(Companion.Location, Target);
            Speed = Off < 30.0 ? 0.0f : Companion.Mode == ETNWKCompanionMode::Withdraw ? Companion.WithdrawSpeed : static_cast<float>(FMath::Clamp(Off * 1.6, 70.0, static_cast<double>(WalkSpeed)));
        }

        if (Speed > 0.0f)
        {
            Target = ThroughDoorways(Leader, Companion, Target, Speed);
            if (Companion.bQueued && FVector::Dist2D(Companion.Location, Target) < 25.0)
            {
                Speed = 0.0f;
            }
        }
        Companion.Target = Target;
        Companion.Speed = FMath::Min(Speed, Top);
        Companion.Gait = GaitFor(Companion.Speed);
        Companion.FaceYaw = Companion.Speed > 0.0f ? CompYaw(Target - Companion.Location)
            : Companion.Mode == ETNWKCompanionMode::Follow ? CompYaw(Leader.Location - Companion.Location)
            : Companion.WaitYaw;
    }
}

// ---- Remarks -------------------------------------------------------------------------------------

void FTNWKRemarkScheduler::SetRules(TConstArrayView<FTNWKRemarkRule> InRules)
{
    Rules.Reset();
    Rest.Reset();
    Said.Reset();
    for (const FTNWKRemarkRule& Rule : InRules)
    {
        AddRule(Rule);
    }
}

void FTNWKRemarkScheduler::AddRule(const FTNWKRemarkRule& Rule)
{
    Rules.Add(Rule);
    Rest.Add(0.0f);
    Said.Add(false);
}

void FTNWKRemarkScheduler::Signal(FName Name)
{
    if (Signals.Num() < 4)
    {
        Signals.AddUnique(Name);
    }
}

bool FTNWKRemarkScheduler::IsDue(const FTNWKRemarkRule& Rule, const FTNWKCompanionLeader& Leader, const FTNWKCompanion& Speaker) const
{
    switch (Rule.When)
    {
    case ETNWKRemarkWhen::NearPlace: return FVector::DistSquared2D(Leader.Location, Rule.Place) < FMath::Square(static_cast<double>(Rule.Radius));
    case ETNWKRemarkWhen::PlayerIdle: return IdleFor > Rule.Seconds;
    case ETNWKRemarkWhen::PlayerHurrying: return HurryFor > Rule.Seconds;
    case ETNWKRemarkWhen::Riding: return RideFor > Rule.Seconds;
    case ETNWKRemarkWhen::AfterFight: return SinceFight > Rule.Seconds && SinceFight < Rule.Seconds + 30.0f;
    case ETNWKRemarkWhen::CaughtUp: return Speaker.bCaughtUp;
    case ETNWKRemarkWhen::Signal: return Signals.Contains(Rule.Signal);
    }
    return false;
}

int32 FTNWKRemarkScheduler::Update(float DeltaSeconds, const FTNWKCompanionLeader& Leader, const FTNWKCompanionPlanner& Planner, bool bTalking)
{
    const double Pace = Leader.Velocity.Size2D();
    IdleFor = Pace < 20.0 ? IdleFor + DeltaSeconds : 0.0f;
    HurryFor = Pace > 420.0 && !Leader.bMounted ? HurryFor + DeltaSeconds : 0.0f;
    RideFor = Leader.bMounted && Pace > 100.0 ? RideFor + DeltaSeconds : RideFor * (Leader.bMounted ? 1.0f : 0.0f);
    SinceFight = Leader.bFighting ? -1.0f : bWasFighting ? 0.0f : SinceFight >= 0.0f ? SinceFight + DeltaSeconds : -1.0f;
    bWasFighting = Leader.bFighting;
    for (float& Each : Rest)
    {
        Each -= DeltaSeconds;
    }
    Quiet = bTalking || Leader.bFighting ? 0.0f : Quiet + DeltaSeconds;

    int32 Due = INDEX_NONE;
    for (int32 Index = 0; Index < Rules.Num() && Due == INDEX_NONE; ++Index)
    {
        const FTNWKRemarkRule& Rule = Rules[Index];
        const FTNWKCompanion* Speaker = Planner.Find(Rule.CompanionId);
        // Close enough to say it without shouting. A signal does not wait for a lull, only for the talking to stop.
        const bool bLull = Quiet >= Gap || (Rule.When == ETNWKRemarkWhen::Signal && Quiet > 0.0f);
        if (bLull && Speaker != nullptr && Speaker->Mode == ETNWKCompanionMode::Follow && !(Said[Index] && (Rule.RepeatAfter <= 0.0f || Rest[Index] > 0.0f))
            && FVector::DistSquared2D(Speaker->Location, Leader.Location) < FMath::Square(1200.0) && IsDue(Rule, Leader, *Speaker))
        {
            Due = Index;
        }
    }
    if (!bTalking && !Leader.bFighting)
    {
        Signals.Reset();
    }
    if (Due != INDEX_NONE)
    {
        Said[Due] = true;
        Rest[Due] = Rules[Due].RepeatAfter;
        Quiet = 0.0f;
        IdleFor = 0.0f;
        HurryFor = 0.0f;
        RideFor = 0.0f;
    }
    return Due;
}
