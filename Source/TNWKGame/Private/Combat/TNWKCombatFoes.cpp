#include "Combat/TNWKCombatFoes.h"

void FTNWKCombatFoes::Reset()
{
    *this = FTNWKCombatFoes();
}

void FTNWKCombatFoes::Add(int32 TargetId, ETNWKFoeKind Kind, float FirstRest)
{
    FTNWKFoe& Foe = Foes.AddDefaulted_GetRef();
    Foe.TargetId = TargetId;
    Foe.Kind = Kind;
    Foe.Rest = FirstRest;
    if (Kind == ETNWKFoeKind::Fists && Turn == INDEX_NONE) { Turn = TargetId; }
}

const FTNWKFoe* FTNWKCombatFoes::Find(int32 TargetId) const
{
    return Foes.FindByPredicate([TargetId](const FTNWKFoe& Each) { return Each.TargetId == TargetId; });
}

void FTNWKCombatFoes::Say(ETNWKFoeEventKind Kind, int32 TargetId)
{
    Events.Add({ Kind, TargetId });
}

void FTNWKCombatFoes::Begin(FTNWKFoe& Foe, ETNWKFoeAct Act)
{
    if (Foe.Act == Act) { return; }
    Foe.Act = Act;
    Foe.Seconds = 0.0f;
}

void FTNWKCombatFoes::PutDown(int32 TargetId)
{
    if (bDown) { return; }
    bDown = true;
    Say(ETNWKFoeEventKind::PlayerDown, TargetId);
}

void FTNWKCombatFoes::PassTurn()
{
    // Whoever is next in the row and still has his hands free of the matter; the same man again if he is alone.
    const int32 Now = Foes.IndexOfByPredicate([this](const FTNWKFoe& Each) { return Each.TargetId == Turn; });
    for (int32 Step = 1; Step <= Foes.Num(); ++Step)
    {
        const FTNWKFoe& Next = Foes[(FMath::Max(Now, 0) + Step) % Foes.Num()];
        if (Next.Kind == ETNWKFoeKind::Fists)
        {
            Turn = Next.TargetId;
            return;
        }
    }
}

void FTNWKCombatFoes::Step(FTNWKCombatMachine& Machine, const FTNWKFoeInput& Input)
{
    if (bDown) { return; }
    Hurt = FMath::Max(0.0f, Hurt - Input.DeltaSeconds / BlowFadesIn);
    for (FTNWKFoe& Foe : Foes)
    {
        const FTNWKCombatTarget* Target = Machine.FindTarget(Foe.TargetId);
        if (!Target) { continue; }
        Foe.Seconds += Input.DeltaSeconds;
        if (Foe.Kind == ETNWKFoeKind::Fists) { StepFists(Machine, *Target, Foe, Input); }
        else { StepLongGun(Machine, *Target, Foe, Input); }
        if (bDown) { return; }
    }
}

void FTNWKCombatFoes::StepFists(FTNWKCombatMachine& Machine, const FTNWKCombatTarget& Target, FTNWKFoe& Foe, const FTNWKFoeInput& Input)
{
    if (Target.Posture != ETNWKPosture::Standing)
    {
        if (Foe.Act == ETNWKFoeAct::WindUp) { Say(ETNWKFoeEventKind::BlowBroken, Foe.TargetId); }
        Begin(Foe, ETNWKFoeAct::Idle);
        Foe.Rest = FMath::Max(Foe.Rest, 0.5f);
        if (Turn == Foe.TargetId) { PassTurn(); }
        return;
    }
    const FVector To = Target.Location - Input.Player;
    const double Away = To.Size2D();
    switch (Foe.Act)
    {
    case ETNWKFoeAct::WindUp:
        if (Foe.Seconds < WindUpSeconds) { return; }
        Begin(Foe, ETNWKFoeAct::Strike);
        if (Away > BlowReach) { Say(ETNWKFoeEventKind::BlowMissed, Foe.TargetId); }
        else if (Input.bGuardUp && FVector::DotProduct(Input.Facing.GetSafeNormal2D(), To.GetSafeNormal2D()) > 0.3)
        {
            Say(ETNWKFoeEventKind::BlowBlocked, Foe.TargetId);
            Machine.Shake(Foe.TargetId, BlockedCosts); // It hurt him more than it did Amos.
        }
        else
        {
            Hurt += 1.0f;
            Say(ETNWKFoeEventKind::BlowLanded, Foe.TargetId);
            if (Hurt > static_cast<float>(BlowsToFall) - 1.0f) { PutDown(Foe.TargetId); }
        }
        return;
    case ETNWKFoeAct::Strike:
        if (Foe.Seconds < StrikeSeconds) { return; }
        Begin(Foe, ETNWKFoeAct::Closing);
        PassTurn();
        for (FTNWKFoe& Each : Foes) { Each.Rest = FMath::Max(Each.Rest, BreathSeconds); }
        return;
    default:
        Begin(Foe, ETNWKFoeAct::Closing);
        Foe.Rest = FMath::Max(0.0f, Foe.Rest - Input.DeltaSeconds);
        if (Turn == Foe.TargetId && Foe.Rest <= 0.0f && Away < BlowRange)
        {
            Begin(Foe, ETNWKFoeAct::WindUp);
            Say(ETNWKFoeEventKind::BlowBegan, Foe.TargetId);
        }
        return;
    }
}

void FTNWKCombatFoes::StepLongGun(const FTNWKCombatMachine& Machine, const FTNWKCombatTarget& Target, FTNWKFoe& Foe, const FTNWKFoeInput& Input)
{
    if (!Target.bArmed || Target.Posture != ETNWKPosture::Standing)
    {
        Begin(Foe, ETNWKFoeAct::Idle);
        return;
    }
    if (Machine.GetStance() == ETNWKWeaponStance::Aimed && Machine.GetAimedAt() == Foe.TargetId)
    {
        Foe.Seconds -= Input.DeltaSeconds; // Looking down a barrel, nobody moves.
        return;
    }
    switch (Foe.Act)
    {
    case ETNWKFoeAct::Idle:
        Begin(Foe, ETNWKFoeAct::Thinking);
        return;
    case ETNWKFoeAct::Thinking:
        if (Foe.Seconds < ThinkSeconds) { return; }
        Begin(Foe, ETNWKFoeAct::Reaching);
        Say(ETNWKFoeEventKind::ReachBegan, Foe.TargetId);
        return;
    case ETNWKFoeAct::Reaching:
        if (Foe.Seconds >= ReachSeconds) { Begin(Foe, ETNWKFoeAct::Lifting); }
        return;
    case ETNWKFoeAct::Lifting:
        if (Foe.Seconds >= LiftSeconds) { Begin(Foe, ETNWKFoeAct::Levelled); }
        return;
    case ETNWKFoeAct::Levelled:
        if (Input.bSheltered)
        {
            // He waits for him to show himself, and needs a moment again when he does.
            Foe.Seconds = FMath::Min(Foe.Seconds, (Foe.Shots == 0 ? LevelSeconds : SecondShotSeconds) - 0.9f);
            return;
        }
        if (Foe.Seconds < (Foe.Shots == 0 ? LevelSeconds : SecondShotSeconds)) { return; }
        Foe.Seconds = 0.0f;
        if (++Foe.Shots == 1)
        {
            Say(ETNWKFoeEventKind::ShotWide, Foe.TargetId);
            return;
        }
        Say(ETNWKFoeEventKind::ShotStruck, Foe.TargetId);
        PutDown(Foe.TargetId);
        return;
    default:
        return;
    }
}
