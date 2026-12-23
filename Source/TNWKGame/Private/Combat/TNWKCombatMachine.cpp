#include "Combat/TNWKCombatMachine.h"

namespace TNWKCombatPrivate
{
    const FName ActThreaten(TEXT("threaten"));
    const FName ActAssault(TEXT("assault"));
    const FName ActKill(TEXT("kill"));
    const FName ClassSurrendered(TEXT("surrendered"));
    const FName ClassHostile(TEXT("hostile"));
    const FName ClassSecurity(TEXT("security"));
    const FName ClassPlayer(TEXT("player"));
    const FName ClassPrincipal(TEXT("principal"));
    const FName ClassResident(TEXT("resident"));

    constexpr float StaggerSeconds = 1.3f;
    constexpr float FloorSeconds = 4.0f;
    /** A man disarmed gives up sooner than an armed one. */
    constexpr float UnarmedGivesUp = 0.3f;
    /** Hands have to have been up this long before a shove at him is a shove at a man who gave up, not the last of the fight. */
    constexpr float SeenSeconds = 0.9f;
}

bool FTNWKCombatTarget::IsProtected() const
{
    using namespace TNWKCombatPrivate;
    return bChild || Class == ClassPlayer || Class == ClassPrincipal || Class == ClassResident;
}

const FTNWKMoveSpec& FTNWKCombatMachine::SpecOf(ETNWKCombatMove Which)
{
    // Anticipation, recovery, range, half angle, calms. Never under 0.25 s of wind-up; none as slow as draw and aim.
    static const FTNWKMoveSpec Specs[] = {
        { 0.25f, 0.0f, 0.0f, 0.0f, 0.0f },      // None
        { 0.25f, 0.35f, 150.0f, 55.0f, 0.15f }, // Shove
        { 0.30f, 0.30f, 140.0f, 50.0f, 0.10f }, // Grapple
        { 0.35f, 0.40f, 140.0f, 45.0f, 0.45f }, // Disarm
        { 0.30f, 0.80f, 260.0f, 35.0f, 0.40f }, // Tackle
        { 0.40f, 0.40f, 160.0f, 60.0f, 0.0f },  // Restrain (its wind-up is the player's hold)
        { 0.25f, 0.45f, 1500.0f, 45.0f, 0.30f } // Intimidate
    };
    static_assert(static_cast<int32>(UE_ARRAY_COUNT(Specs)) == static_cast<int32>(ETNWKCombatMove::Count), "One spec for each move");
    return Specs[static_cast<int32>(Which)];
}

FName FTNWKCombatMachine::VictimClassOf(const FTNWKCombatTarget& Target)
{
    return Target.HasGivenUp() ? TNWKCombatPrivate::ClassSurrendered : Target.Class;
}

bool FTNWKCombatMachine::IsHandsAssault(FName VictimClass)
{
    return VictimClass != TNWKCombatPrivate::ClassHostile && VictimClass != TNWKCombatPrivate::ClassSecurity;
}

// ---------------------------------------------------------------------------------------------------------------
// Who is here

int32 FTNWKCombatMachine::AddTarget(const FTNWKCombatTarget& Target)
{
    FTNWKCombatTarget& Added = Targets.Add_GetRef(Target);
    Added.Id = NextId++;
    return Added.Id;
}

void FTNWKCombatMachine::RemoveTarget(int32 Id)
{
    if (MoveTarget == Id)
    {
        Move = ETNWKCombatMove::None;
        MoveTarget = INDEX_NONE;
    }
    Targets.RemoveAll([Id](const FTNWKCombatTarget& Each) { return Each.Id == Id; });
}

FTNWKCombatTarget* FTNWKCombatMachine::FindTarget(int32 Id)
{
    return Targets.FindByPredicate([Id](const FTNWKCombatTarget& Each) { return Each.Id == Id; });
}

const FTNWKCombatTarget* FTNWKCombatMachine::FindTarget(int32 Id) const
{
    return Targets.FindByPredicate([Id](const FTNWKCombatTarget& Each) { return Each.Id == Id; });
}

bool FTNWKCombatMachine::SetPosture(int32 Id, ETNWKPosture Posture)
{
    FTNWKCombatTarget* Target = FindTarget(Id);
    if (!Target || Target->Posture == ETNWKPosture::Dead || Target->IsProtected())
    {
        return false;
    }
    if (Target->HasGivenUp() && Posture != ETNWKPosture::HandsUp && Posture != ETNWKPosture::Restrained)
    {
        return false; // A surrender is accepted, and it holds.
    }
    ChangePosture(*Target, Posture, FVector::ZeroVector);
    return true;
}

void FTNWKCombatMachine::Shake(int32 Id, float Amount)
{
    FTNWKCombatTarget* Target = FindTarget(Id);
    if (Target && !Target->IsProtected() && Target->IsFighting()) { Unnerve(*Target, Amount); }
}

void FTNWKCombatMachine::WoundByOther(int32 Id)
{
    FTNWKCombatTarget* Target = FindTarget(Id);
    if (!Target || Target->IsProtected() || !Target->IsFighting()) { return; }
    Target->bWounded = true;
    ChangePosture(*Target, ETNWKPosture::Down, FVector::ZeroVector);
}

void FTNWKCombatMachine::Reset(bool bHasWeapon, int32 LoadedRounds, int32 SpareRounds)
{
    const FTNWKCombatSettings Kept = Settings;
    *this = FTNWKCombatMachine();
    Settings = Kept;
    bWeapon = bHasWeapon;
    Loaded = bHasWeapon ? FMath::Clamp(LoadedRounds, 0, Chambers) : 0;
    Spare = FMath::Clamp(SpareRounds, 0, MaxSpare);
}

int32 FTNWKCombatMachine::AddRounds(int32 Count)
{
    const int32 Taken = FMath::Clamp(Count, 0, MaxSpare - Spare);
    Spare += Taken;
    return Taken;
}

void FTNWKCombatMachine::GiveWeapon(int32 LoadedRounds)
{
    bWeapon = true;
    Loaded = FMath::Clamp(LoadedRounds, 0, Chambers);
    Stance = ETNWKWeaponStance::Holstered;
}

int32 FTNWKCombatMachine::NumFighting() const
{
    int32 Total = 0;
    for (const FTNWKCombatTarget& Each : Targets) { Total += !Each.IsProtected() && Each.bArmed && Each.IsFighting() ? 1 : 0; }
    return Total;
}

bool FTNWKCombatMachine::IsPeaceKept(const FVector& Player) const
{
    for (const FTNWKCombatTarget& Each : Targets)
    {
        if (Each.bChild && FVector::DistSquared2D(Each.Location, Player) < FMath::Square(static_cast<double>(PeaceRange))) { return true; }
    }
    return false;
}

bool FTNWKCombatMachine::Accepts(ETNWKCombatMove Wanted, const FTNWKCombatTarget& Target)
{
    if (Target.IsProtected()) { return false; }
    const ETNWKPosture Now = Target.Posture;
    const bool bUp = Now == ETNWKPosture::Standing || Now == ETNWKPosture::Staggered;
    switch (Wanted)
    {
    case ETNWKCombatMove::Shove: return bUp || (Now == ETNWKPosture::HandsUp && Target.PostureSeconds > TNWKCombatPrivate::SeenSeconds);
    case ETNWKCombatMove::Grapple: return bUp;
    case ETNWKCombatMove::Tackle: return bUp;
    case ETNWKCombatMove::Disarm: return Target.bArmed && (bUp || Now == ETNWKPosture::Held || Now == ETNWKPosture::HandsUp || Now == ETNWKPosture::Down);
    case ETNWKCombatMove::Restrain: return Now == ETNWKPosture::Held || Now == ETNWKPosture::HandsUp || Now == ETNWKPosture::Down;
    case ETNWKCombatMove::Intimidate: return bUp || Now == ETNWKPosture::Held;
    default: return false;
    }
}

int32 FTNWKCombatMachine::FindFor(ETNWKCombatMove Wanted, const FVector& Player, const FVector& Forward) const
{
    const FTNWKMoveSpec& Spec = SpecOf(Wanted);
    const FVector Ahead = Forward.GetSafeNormal2D();
    const double Narrowest = FMath::Cos(FMath::DegreesToRadians(static_cast<double>(Spec.HalfAngle)));
    int32 Best = INDEX_NONE;
    double BestScore = -10.0;
    for (const FTNWKCombatTarget& Each : Targets)
    {
        if (!Accepts(Wanted, Each)) { continue; }
        const FVector To = Each.Location - Player;
        const double Away = To.Size2D();
        if (Away > Spec.Range || FMath::Abs(To.Z) > 160.0) { continue; }
        const double Facing = Away < 30.0 ? 1.0 : FVector::DotProduct(Ahead, To.GetSafeNormal2D());
        if (Facing < Narrowest) { continue; }
        const double Score = Facing + 1.0 - Away / FMath::Max(Spec.Range, 1.0f) - (Wanted == ETNWKCombatMove::Shove && Each.HasGivenUp() ? 1.9 : 0.0); // Whoever is still fighting comes first.
        if (Score > BestScore)
        {
            BestScore = Score;
            Best = Each.Id;
        }
    }
    return Best;
}

float FTNWKCombatMachine::GetProgress() const
{
    return Move != ETNWKCombatMove::None && Phase == ETNWKMovePhase::Anticipation && MoveLength > 0.0f ? FMath::Clamp(MoveSeconds / MoveLength, 0.0f, 1.0f) : 0.0f;
}

// ---------------------------------------------------------------------------------------------------------------
// Events

void FTNWKCombatMachine::Emit(ETNWKCombatEventKind Kind, int32 Id, const FVector& Direction)
{
    FTNWKCombatEvent& Event = Events.AddDefaulted_GetRef();
    Event.Kind = Kind;
    Event.Move = Move;
    Event.Target = Id;
    Event.Direction = Direction;
}

void FTNWKCombatMachine::ChangePosture(FTNWKCombatTarget& Target, ETNWKPosture Posture, const FVector& Direction)
{
    if (Target.Posture == Posture)
    {
        Target.PostureSeconds = 0.0f;
        return;
    }
    Target.Posture = Posture;
    Target.PostureSeconds = 0.0f;
    if (MoveTarget == Target.Id && Phase == ETNWKMovePhase::Holding && Posture != ETNWKPosture::Held)
    {
        FinishMove(0.2f);
    }
    Emit(ETNWKCombatEventKind::PostureChanged, Target.Id, Direction);
    Events.Last().Posture = Posture;
}

void FTNWKCombatMachine::ReportAct(FTNWKCombatTarget& Target, FName Act)
{
    if (Target.IsProtected()) { return; }
    float* Since = Act == TNWKCombatPrivate::ActThreaten ? &Target.SinceThreatened : Act == TNWKCombatPrivate::ActAssault ? &Target.SinceAssaulted : nullptr;
    if (Since)
    {
        const bool bAgain = *Since < EngagementSeconds;
        *Since = 0.0f;
        if (bAgain) { return; }
    }
    Emit(ETNWKCombatEventKind::Conduct, Target.Id);
    Events.Last().Act = Act;
    Events.Last().VictimClass = VictimClassOf(Target);
}

void FTNWKCombatMachine::Unnerve(FTNWKCombatTarget& Target, float Amount)
{
    Target.Nerve = FMath::Max(0.0f, Target.Nerve - Amount / FMath::Max(Target.Resolve, 0.1f));
    Target.SinceUnnerved = 0.0f;
}

// ---------------------------------------------------------------------------------------------------------------
// Each frame

void FTNWKCombatMachine::Step(const FTNWKCombatInput& Input)
{
    LastAimedAt = Input.AimedAt;
    SinceShot += Input.DeltaSeconds;
    SinceWarned += Input.DeltaSeconds;
    StepTargets(Input.DeltaSeconds);
    if (IsPeaceKept(Input.Player))
    {
        bHandsWaiting = false;
        bLoading = false;
        if (Move != ETNWKCombatMove::None)
        {
            if (FTNWKCombatTarget* Grip = FindTarget(MoveTarget); Grip && Grip->Posture == ETNWKPosture::Held) { ChangePosture(*Grip, ETNWKPosture::Standing, FVector::ZeroVector); }
            Move = ETNWKCombatMove::None;
        }
        if (Stance != ETNWKWeaponStance::Holstered)
        {
            Stance = ETNWKWeaponStance::Holstered;
            Emit(ETNWKCombatEventKind::Holstered);
        }
        return;
    }
    StepWeapon(Input);
    StepMove(Input);
    StepButtons(Input);
}

void FTNWKCombatMachine::StepTargets(float DeltaSeconds)
{
    for (FTNWKCombatTarget& Each : Targets)
    {
        Each.PostureSeconds += DeltaSeconds;
        Each.SinceUnnerved += DeltaSeconds;
        Each.SinceThreatened += DeltaSeconds;
        Each.SinceAssaulted += DeltaSeconds;
        if (Each.IsProtected() || Each.HasGivenUp() || Each.Posture == ETNWKPosture::Dead) { continue; }

        if (Each.Nerve <= (Each.bArmed ? 0.0f : TNWKCombatPrivate::UnarmedGivesUp) && !Each.bWounded)
        {
            ChangePosture(Each, ETNWKPosture::HandsUp, FVector::ZeroVector);
            continue;
        }
        if (Each.Posture == ETNWKPosture::Staggered && Each.PostureSeconds > TNWKCombatPrivate::StaggerSeconds)
        {
            ChangePosture(Each, ETNWKPosture::Standing, FVector::ZeroVector);
        }
        else if (Each.Posture == ETNWKPosture::Down && !Each.bWounded && Each.PostureSeconds > TNWKCombatPrivate::FloorSeconds)
        {
            ChangePosture(Each, ETNWKPosture::Standing, FVector::ZeroVector);
        }
        if (Each.SinceUnnerved > 4.0f) { Each.Nerve = FMath::Min(1.0f, Each.Nerve + 0.03f * DeltaSeconds); }
    }
}

void FTNWKCombatMachine::StepWeapon(const FTNWKCombatInput& Input)
{
    if (!bWeapon) { return; }

    if (Input.bDropPressed && Stance != ETNWKWeaponStance::Holstered)
    {
        bWeapon = false;
        bLoading = false;
        Stance = ETNWKWeaponStance::Holstered;
        Emit(ETNWKCombatEventKind::WeaponDropped);
        Events.Last().Rounds = Loaded; // What was in it goes with it.
        Loaded = 0;
        return;
    }

    // Both hands are on a man: the weapon stays where it is.
    const bool bHandsFull = Move != ETNWKCombatMove::None && Move != ETNWKCombatMove::Intimidate;
    const FTNWKCombatTarget* Aimed = FindTarget(Input.AimedAt);
    const bool bAimAllowed = Input.bAim && !bHandsFull && !(Aimed && Aimed->IsProtected());

    switch (Stance)
    {
    case ETNWKWeaponStance::Holstered:
        if (!bHandsFull && (Input.bDrawPressed || Input.bAim))
        {
            Stance = ETNWKWeaponStance::Drawing;
            StanceSeconds = 0.0f;
        }
        return;
    case ETNWKWeaponStance::Drawing:
        StanceSeconds += Input.DeltaSeconds;
        if (StanceSeconds < DrawSeconds) { return; }
        Stance = ETNWKWeaponStance::Lowered;
        Emit(ETNWKCombatEventKind::Drawn);
        break;
    default:
        if (Input.bDrawPressed && !Input.bAim)
        {
            Stance = ETNWKWeaponStance::Holstered;
            bLoading = false;
            Emit(ETNWKCombatEventKind::Holstered);
            return;
        }
        break;
    }
    Stance = bAimAllowed ? ETNWKWeaponStance::Aimed : ETNWKWeaponStance::Lowered;

    // Holding a man at gunpoint works on him slowly: waiting is a way to win.
    if (Stance == ETNWKWeaponStance::Aimed && Aimed)
    {
        FTNWKCombatTarget& At = *FindTarget(Input.AimedAt);
        if (At.Posture != ETNWKPosture::Dead)
        {
            ReportAct(At, TNWKCombatPrivate::ActThreaten);
            if (!At.HasGivenUp()) { Unnerve(At, 0.12f * Input.DeltaSeconds); }
        }
    }

    // Firing, or the click of nothing under the hammer. A shot at a protected person is asked for with the weapon
    // lowered, so it is let through here and refused in ResolveShot, where the mission hears of it.
    const bool bAtProtected = Input.bAim && !bHandsFull && Aimed && Aimed->IsProtected();
    if (Input.bFirePressed && (Stance == ETNWKWeaponStance::Aimed || bAtProtected) && SinceShot >= ShotGapSeconds)
    {
        SinceShot = 0.0f;
        bLoading = false;
        if (Loaded > 0)
        {
            --Loaded;
            Emit(ETNWKCombatEventKind::ShotFired, Input.AimedAt, Input.Forward);
        }
        else
        {
            Emit(ETNWKCombatEventKind::DryFire);
        }
        return;
    }

    // One press loads until full; firing, hands or a second press stops it. Never a press per round.
    if (Input.bReloadPressed)
    {
        bLoading = !bLoading && Loaded < Chambers && Spare > 0;
        LoadingSeconds = 0.0f;
    }
    if (Input.bNoLoading) { bLoading = false; }
    if (bLoading)
    {
        LoadingSeconds += Input.DeltaSeconds;
        if (bHandsFull) { bLoading = false; }
        else if (LoadingSeconds >= LoadSeconds)
        {
            LoadingSeconds = 0.0f;
            ++Loaded;
            --Spare;
            Emit(ETNWKCombatEventKind::RoundLoaded);
            bLoading = Loaded < Chambers && Spare > 0;
        }
    }
}

void FTNWKCombatMachine::FinishMove(float RecoverySeconds)
{
    Phase = ETNWKMovePhase::Recovery;
    MoveSeconds = 0.0f;
    MoveLength = RecoverySeconds;
}

bool FTNWKCombatMachine::TryBegin(ETNWKCombatMove Wanted, const FTNWKCombatInput& Input)
{
    // Whoever is in the player's grip comes first.
    const int32 Id = Move == ETNWKCombatMove::Grapple && Phase == ETNWKMovePhase::Holding ? MoveTarget : FindFor(Wanted, Input.Player, Input.Forward);
    if (Id == INDEX_NONE) { return false; }
    const FTNWKCombatTarget* Target = FindTarget(Id);
    const float Hold = FMath::Clamp(Settings.HoldSeconds, 0.3f, 2.0f);
    Move = Wanted;
    Phase = ETNWKMovePhase::Anticipation;
    MoveTarget = Id;
    MoveSeconds = 0.0f;
    MoveLength = Wanted == ETNWKCombatMove::Restrain ? FMath::Max(Hold, SpecOf(Wanted).Anticipation) : SpecOf(Wanted).Anticipation;
    Emit(ETNWKCombatEventKind::MoveBegan, Id, (Target->Location - Input.Player).GetSafeNormal2D());
    return true;
}

void FTNWKCombatMachine::StepMove(const FTNWKCombatInput& Input)
{
    if (Move == ETNWKCombatMove::None) { return; }
    MoveSeconds += Input.DeltaSeconds;

    if (Phase == ETNWKMovePhase::Recovery)
    {
        if (MoveSeconds >= MoveLength)
        {
            Move = ETNWKCombatMove::None;
            MoveTarget = INDEX_NONE;
        }
        return;
    }

    if (Phase == ETNWKMovePhase::Holding)
    {
        FTNWKCombatTarget* Grip = FindTarget(MoveTarget);
        if (!Grip || Grip->Posture != ETNWKPosture::Held)
        {
            FinishMove(0.2f);
            return;
        }
        Unnerve(*Grip, 0.10f * Input.DeltaSeconds); // Held long enough, a man stops struggling.
        const bool bLetGo = Settings.bToggleHolds ? Input.bHandsPressed : !Input.bHandsDown;
        if (Input.bRestrainPressed)
        {
            TryBegin(ETNWKCombatMove::Restrain, Input);
        }
        else if (Input.bDisarmPressed && Grip->bArmed)
        {
            TryBegin(ETNWKCombatMove::Disarm, Input);
        }
        else if (bLetGo)
        {
            FinishMove(SpecOf(ETNWKCombatMove::Grapple).Recovery);
            ChangePosture(*Grip, ETNWKPosture::Staggered, (Grip->Location - Input.Player).GetSafeNormal2D());
        }
        return;
    }

    // Winding up. A hold let go of is a change of mind, and costs nothing.
    if (Move == ETNWKCombatMove::Restrain && !Settings.bToggleHolds && !Input.bRestrainDown)
    {
        const FTNWKCombatTarget* Tied = FindTarget(MoveTarget);
        if (Tied && Tied->Posture == ETNWKPosture::Held)
        {
            Move = ETNWKCombatMove::Grapple;
            Phase = ETNWKMovePhase::Holding;
            return;
        }
        FinishMove(0.0f);
        return;
    }
    if (MoveSeconds >= MoveLength) { Land(Input); }
}

void FTNWKCombatMachine::Land(const FTNWKCombatInput& Input)
{
    const FTNWKMoveSpec& Spec = SpecOf(Move);
    FTNWKCombatTarget* Target = FindTarget(MoveTarget);
    if (!Target || !Accepts(Move, *Target) || FVector::Dist2D(Target->Location, Input.Player) > Spec.Range * 1.35)
    {
        Emit(ETNWKCombatEventKind::MoveMissed, MoveTarget);
        FinishMove(Spec.Recovery + 0.2f);
        if (Target && Target->Posture == ETNWKPosture::Held) { ChangePosture(*Target, ETNWKPosture::Staggered, FVector::ZeroVector); }
        return;
    }
    const FVector Direction = (Target->Location - Input.Player).GetSafeNormal2D();
    const bool bWasHeld = Target->Posture == ETNWKPosture::Held;
    if ((Move == ETNWKCombatMove::Shove || Move == ETNWKCombatMove::Grapple || Move == ETNWKCombatMove::Tackle) && IsHandsAssault(VictimClassOf(*Target)))
    {
        ReportAct(*Target, TNWKCombatPrivate::ActAssault);
    }
    Emit(ETNWKCombatEventKind::MoveLanded, Target->Id, Direction);
    Unnerve(*Target, Spec.Calms);
    const ETNWKCombatMove Landed = Move;
    FinishMove(Spec.Recovery);
    switch (Landed)
    {
    case ETNWKCombatMove::Shove:
        if (!Target->HasGivenUp()) { ChangePosture(*Target, ETNWKPosture::Staggered, Direction); }
        break;
    case ETNWKCombatMove::Grapple:
        Phase = ETNWKMovePhase::Holding;
        ChangePosture(*Target, ETNWKPosture::Held, Direction);
        break;
    case ETNWKCombatMove::Tackle:
        ChangePosture(*Target, ETNWKPosture::Down, Direction);
        break;
    case ETNWKCombatMove::Disarm:
        Target->bArmed = false;
        Emit(ETNWKCombatEventKind::TargetDisarmed, Target->Id, Direction);
        if (bWasHeld)
        {
            Move = ETNWKCombatMove::Grapple; // Still in the player's grip.
            Phase = ETNWKMovePhase::Holding;
        }
        else if (Target->Posture == ETNWKPosture::Standing)
        {
            ChangePosture(*Target, ETNWKPosture::Staggered, Direction);
        }
        break;
    case ETNWKCombatMove::Restrain:
        if (Target->bArmed)
        {
            Target->bArmed = false;
            Emit(ETNWKCombatEventKind::TargetDisarmed, Target->Id, Direction);
        }
        ChangePosture(*Target, ETNWKPosture::Restrained, Direction);
        break;
    default:
        break;
    }
}

void FTNWKCombatMachine::Warn(const FTNWKCombatInput& Input)
{
    // One voice, everyone in front of it hears.
    const bool bArmedHand = Stance == ETNWKWeaponStance::Lowered || Stance == ETNWKWeaponStance::Aimed;
    const float Amount = SpecOf(ETNWKCombatMove::Intimidate).Calms * (bArmedHand ? 1.5f : 1.0f);
    const FVector Ahead = Input.Forward.GetSafeNormal2D();
    SinceWarned = 0.0f;
    Move = ETNWKCombatMove::Intimidate;
    MoveTarget = FindFor(ETNWKCombatMove::Intimidate, Input.Player, Input.Forward);
    Emit(ETNWKCombatEventKind::MoveBegan, MoveTarget, Ahead);
    for (FTNWKCombatTarget& Each : Targets)
    {
        const FVector To = Each.Location - Input.Player;
        if (!Accepts(ETNWKCombatMove::Intimidate, Each) || To.Size2D() > WarnRange || FVector::DotProduct(Ahead, To.GetSafeNormal2D()) < 0.5) { continue; }
        // Closer means it.
        Unnerve(Each, Amount * static_cast<float>(FMath::GetMappedRangeValueClamped(FVector2D(300.0, WarnRange), FVector2D(1.0, 0.5), To.Size2D())));
        Emit(ETNWKCombatEventKind::MoveLanded, Each.Id, To.GetSafeNormal2D());
    }
    FinishMove(SpecOf(ETNWKCombatMove::Intimidate).Recovery);
}

void FTNWKCombatMachine::StepButtons(const FTNWKCombatInput& Input)
{
    if (Move != ETNWKCombatMove::None)
    {
        bHandsWaiting = false;
        return;
    }
    if (Input.bWarnPressed && SinceWarned >= WarnGapSeconds)
    {
        Warn(Input);
        return;
    }
    if (Input.bRestrainPressed && TryBegin(ETNWKCombatMove::Restrain, Input)) { return; }
    if (Input.bDisarmPressed && TryBegin(ETNWKCombatMove::Disarm, Input)) { return; }
    if (Input.bHandsPressed)
    {
        if (Input.bRunning && TryBegin(ETNWKCombatMove::Tackle, Input)) { return; }
        bHandsWaiting = true;
        HandsSeconds = 0.0f;
        return;
    }
    if (!bHandsWaiting) { return; }
    HandsSeconds += Input.DeltaSeconds;
    if (!Input.bHandsDown)
    {
        bHandsWaiting = false;
        TryBegin(ETNWKCombatMove::Shove, Input);
    }
    else if (HandsSeconds >= FMath::Clamp(Settings.HoldSeconds, 0.3f, 2.0f))
    {
        bHandsWaiting = false;
        TryBegin(ETNWKCombatMove::Grapple, Input);
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Shots

void FTNWKCombatMachine::ResolveShot(int32 Id, ETNWKHitZone Zone)
{
    FTNWKCombatTarget* Target = FindTarget(Id);
    if (!Target || Zone == ETNWKHitZone::None || Target->Posture == ETNWKPosture::Dead) { return; }
    if (Target->IsProtected())
    {
        // Decided before anything plays: no wound, no fall, no sound of either.
        Emit(ETNWKCombatEventKind::ProtectedHarm, Id);
        Events.Last().VictimClass = Target->bChild ? TNWKCombatPrivate::ClassResident : Target->Class;
        return;
    }
    const bool bFatal = Zone == ETNWKHitZone::Head || (Zone == ETNWKHitZone::Body && Target->bWounded);
    // The class is read first: a man shot with his hands up was shot surrendered.
    if (bFatal)
    {
        ReportAct(*Target, TNWKCombatPrivate::ActKill);
        ChangePosture(*Target, ETNWKPosture::Dead, FVector::ZeroVector);
    }
    else
    {
        Target->SinceAssaulted = 1.0e6f; // Every wound is its own act.
        ReportAct(*Target, TNWKCombatPrivate::ActAssault);
        Target->bWounded = true;
        if (!Target->HasGivenUp()) { ChangePosture(*Target, ETNWKPosture::Down, FVector::ZeroVector); }
    }
    // Everyone who saw it thinks again.
    for (FTNWKCombatTarget& Each : Targets)
    {
        if (Each.Id != Id && !Each.IsProtected() && Each.IsFighting()) { Unnerve(Each, bFatal ? 0.35f : 0.25f); }
    }
}

ETNWKHitZone FTNWKCombatMachine::RayHit(const FVector& Origin, const FVector& Direction, const FVector& Feet, bool bStanding, double& OutDistance, bool bLow)
{
    const FVector Ray = Direction.GetSafeNormal();
    const double Height = !bStanding ? 45.0 : bLow ? 132.0 : 178.0;
    const double Radius = !bStanding ? 55.0 : bLow ? 30.0 : 26.0;
    // Nearest approach of the ray to the figure's upright axis, in the ground plane, then the height there.
    const FVector2D Flat(Ray.X, Ray.Y);
    const double FlatSquared = Flat.SizeSquared();
    if (FlatSquared < 1.0e-6) { return ETNWKHitZone::None; }
    const FVector2D To(Feet.X - Origin.X, Feet.Y - Origin.Y);
    const double Along = FVector2D::DotProduct(To, Flat) / FlatSquared;
    if (Along <= 0.0) { return ETNWKHitZone::None; }
    const double Miss = (To - Flat * Along).Size();
    const double Up = Origin.Z + Ray.Z * Along - Feet.Z;
    if (Miss > Radius || Up < 0.0 || Up > Height) { return ETNWKHitZone::None; }
    OutDistance = Along;
    if (!bStanding) { return ETNWKHitZone::Body; }
    if (bLow) { return Up > 106.0 ? (Miss < 13.0 ? ETNWKHitZone::Head : ETNWKHitZone::None) : Up > 52.0 && Miss < 18.0 ? ETNWKHitZone::Body : ETNWKHitZone::Limb; }
    if (Up > 152.0) { return Miss < 13.0 ? ETNWKHitZone::Head : ETNWKHitZone::None; }
    return Up > 92.0 && Miss < 17.0 ? ETNWKHitZone::Body : ETNWKHitZone::Limb;
}
