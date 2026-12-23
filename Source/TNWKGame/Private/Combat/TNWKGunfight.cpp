#include "Combat/TNWKGunfight.h"

void FTNWKGunfight::Reset(int32 Seed)
{
    *this = FTNWKGunfight();
    Chance.Initialize(Seed);
}

void FTNWKGunfight::Add(int32 TargetId, float Nerve, float After, bool bShotgun, int32 Places)
{
    FTNWKGunHand& Hand = Hands.AddDefaulted_GetRef();
    Hand.TargetId = TargetId;
    Hand.Nerve = FMath::Clamp(Nerve, 0.0f, 1.0f);
    Hand.After = After;
    Hand.bShotgun = bShotgun;
    Hand.Places = Places;
    Hand.InGun = FTNWKGunHand::Holds(bShotgun);
}

int32 FTNWKGunfight::NumOut() const
{
    int32 Total = 0;
    for (const FTNWKGunHand& Each : Hands) { Total += Each.IsOut() || Each.Act == ETNWKGunAct::Running ? 1 : 0; }
    return Total;
}

void FTNWKGunfight::Say(ETNWKGunEventKind Kind, int32 TargetId, bool bHit, int32 Friend)
{
    FTNWKGunEvent& Event = Events.AddDefaulted_GetRef();
    Event.Kind = Kind;
    Event.TargetId = TargetId;
    Event.bHit = bHit;
    Event.Friend = Friend;
}

void FTNWKGunfight::Begin(FTNWKGunHand& Hand, ETNWKGunAct Act)
{
    if (Hand.Act == Act) { return; }
    Hand.Act = Act;
    Hand.Seconds = 0.0f;
    Hand.Blocked = 0.0f;
}

void FTNWKGunfight::Settle(FTNWKGunHand& Hand, float Least)
{
    // The bold come up sooner.
    Hand.Rest = Least + Chance.FRandRange(0.2f, 1.5f) * (1.3f - 0.6f * Hand.Nerve);
    Begin(Hand, ETNWKGunAct::Hiding);
}

void FTNWKGunfight::BreakOff()
{
    for (FTNWKGunHand& Each : Hands)
    {
        if (Each.IsOut() || Each.Act == ETNWKGunAct::Running) { continue; }
        Begin(Each, ETNWKGunAct::Running);
        Say(ETNWKGunEventKind::Ran, Each.TargetId);
    }
}

float FTNWKGunfight::ChanceOf(const FTNWKGunHand& Hand, const FTNWKGunInput& Input)
{
    if (Hand.Fired == 0 || !Hand.bOpen) { return 0.0f; }
    float Out = Hand.bShotgun
        ? static_cast<float>(FMath::GetMappedRangeValueClamped(FVector2D(700.0, 2600.0), FVector2D(0.8, 0.08), Hand.Away))
        : static_cast<float>(FMath::GetMappedRangeValueClamped(FVector2D(800.0, 4000.0), FVector2D(0.6, 0.2), Hand.Away));
    if (Input.PlayerSpeed > 240.0) { Out *= 0.5f; }
    if (Input.PlayerSpeed > 700.0) { Out *= 0.6f; }
    if (Input.bPlayerLow) { Out *= 0.4f; }
    return Out;
}

void FTNWKGunfight::Step(FTNWKCombatMachine& Machine, const FTNWKGunInput& Input)
{
    if (bDown) { return; }
    SinceHit += Input.DeltaSeconds;
    if (SinceHit > BreathAfter) { Hurt = FMath::Max(0.0f, Hurt - Input.DeltaSeconds * (Input.bPlayerLow ? 0.8f : 0.22f)); }
    if (bWinded && Hurt < 0.5f)
    {
        bWinded = false;
        Say(ETNWKGunEventKind::Breath, INDEX_NONE);
    }
    for (FTNWKGunHand& Hand : Hands)
    {
        StepHand(Machine, Hand, Input);
        if (bDown) { return; }
    }
    StepFriends(Machine, Input);
}

void FTNWKGunfight::StepHand(FTNWKCombatMachine& Machine, FTNWKGunHand& Hand, const FTNWKGunInput& Input)
{
    Hand.Seconds += Input.DeltaSeconds;
    if (Hand.IsOut()) { return; }
    FTNWKCombatTarget* Target = Machine.FindTarget(Hand.TargetId);
    if (!Target) { return; }

    if (Hand.Act == ETNWKGunAct::Running)
    {
        // The caller takes him away; far enough off, or long enough, and he is no longer anybody's business.
        if (Hand.Seconds > 1.0f && (Hand.Away > 5000.0 || Hand.Seconds > 6.0f)) { Begin(Hand, ETNWKGunAct::Gone); }
        return;
    }
    if (Target->HasGivenUp() || Target->Posture == ETNWKPosture::Dead || (Target->Posture == ETNWKPosture::Down && Target->bWounded))
    {
        Say(Target->HasGivenUp() ? ETNWKGunEventKind::GaveUp : ETNWKGunEventKind::Fell, Hand.TargetId);
        Begin(Hand, ETNWKGunAct::Out);
        return;
    }
    if (Target->Posture != ETNWKPosture::Standing)
    {
        Begin(Hand, ETNWKGunAct::Upset);
        return;
    }
    if (!Target->bArmed)
    {
        // Nothing to fight with.
        if (Hand.Act != ETNWKGunAct::Upset) { Begin(Hand, ETNWKGunAct::Upset); }
        else if (Hand.Seconds > 0.6f) { Machine.SetPosture(Hand.TargetId, ETNWKPosture::HandsUp); }
        return;
    }
    if (Hand.Act == ETNWKGunAct::Upset) { Settle(Hand, 0.6f); }

    const bool bAtGunpoint = Machine.GetStance() == ETNWKWeaponStance::Aimed && Machine.GetAimedAt() == Hand.TargetId;
    if (Target->Nerve < 0.45f && !Hand.bAsked && Hand.Act != ETNWKGunAct::Waiting)
    {
        // His nerve goes. Looking down a barrel he puts his hands up; otherwise he may well just leave.
        Hand.bAsked = true;
        if (!bAtGunpoint && Chance.FRand() < 0.5f)
        {
            Begin(Hand, ETNWKGunAct::Running);
            Say(ETNWKGunEventKind::Ran, Hand.TargetId);
            return;
        }
    }

    switch (Hand.Act)
    {
    case ETNWKGunAct::Waiting:
        if (Hand.Seconds < Hand.After) { return; }
        Begin(Hand, ETNWKGunAct::Moving);
        Say(ETNWKGunEventKind::CameIn, Hand.TargetId);
        return;
    case ETNWKGunAct::Moving:
        if (Hand.bThere || Hand.Seconds > 9.0f) { Settle(Hand, 0.3f); }
        return;
    case ETNWKGunAct::Hiding:
    {
        Hand.Rest -= Input.DeltaSeconds;
        int32 Up = 0;
        for (const FTNWKGunHand& Each : Hands) { Up += Each.Act == ETNWKGunAct::Rising || Each.Act == ETNWKGunAct::Levelled ? 1 : 0; }
        if (Hand.Rest <= 0.0f && Up < AtOnce) { Begin(Hand, ETNWKGunAct::Rising); }
        return;
    }
    case ETNWKGunAct::Rising:
        if (Hand.Seconds < RiseSeconds) { return; }
        if (Hand.bOpen && Hand.bThere)
        {
            Begin(Hand, ETNWKGunAct::Levelled);
            Say(ETNWKGunEventKind::Levelled, Hand.TargetId);
        }
        else if (Hand.Seconds > 1.8f)
        {
            // He can't see Amos from here: another place, if he has one.
            if (Hand.Places > 1)
            {
                Hand.Place = (Hand.Place + 1) % Hand.Places;
                Begin(Hand, ETNWKGunAct::Moving);
            }
            else { Settle(Hand, 0.4f); }
        }
        return;
    case ETNWKGunAct::Levelled:
        if (bAtGunpoint) { Hand.Seconds -= Input.DeltaSeconds * 0.65f; } // Both looking down a barrel: he is slower to pull.
        Hand.Blocked = Hand.bOpen ? 0.0f : Hand.Blocked + Input.DeltaSeconds;
        if (Hand.Seconds < (Hand.Fired == 0 ? FirstLevelSeconds : LevelSeconds)) { return; }
        if (Hand.Blocked > 0.7f && Chance.FRand() < 0.6f)
        {
            Settle(Hand, 0.5f); // Nothing to shoot at.
            return;
        }
        {
            const bool bLands = !Input.bSpared && SinceHit > MercySeconds && Chance.FRand() < ChanceOf(Hand, Input);
            ++Hand.Fired;
            --Hand.InGun;
            Begin(Hand, ETNWKGunAct::After);
            Say(ETNWKGunEventKind::Shot, Hand.TargetId, bLands);
            if (!bLands) { return; }
            Hurt += Hand.bShotgun && Hand.Away < 900.0 ? 2.0f : 1.0f;
            SinceHit = 0.0f;
            bWinded = true;
            Say(ETNWKGunEventKind::PlayerHit, Hand.TargetId);
            if (Hurt > HitsToFall - 0.5f)
            {
                bDown = true;
                Say(ETNWKGunEventKind::PlayerDown, Hand.TargetId);
            }
        }
        return;
    case ETNWKGunAct::After:
        if (Hand.Seconds < AfterSeconds) { return; }
        if (Hand.InGun <= 0)
        {
            Begin(Hand, ETNWKGunAct::Loading);
            return;
        }
        if (Hand.Places > 1 && Hand.Fired % 3 == 0)
        {
            Hand.Place = (Hand.Place + 1) % Hand.Places;
            Begin(Hand, ETNWKGunAct::Moving);
            return;
        }
        Settle(Hand, Hand.Places > 0 ? 0.8f : 1.1f);
        return;
    case ETNWKGunAct::Loading:
        if (Hand.Seconds < LoadSeconds) { return; }
        Hand.InGun = FTNWKGunHand::Holds(Hand.bShotgun);
        Settle(Hand, 0.2f);
        return;
    default:
        return;
    }
}

void FTNWKGunfight::StepFriends(FTNWKCombatMachine& Machine, const FTNWKGunInput& Input)
{
    while (FriendRest.Num() < Input.Friends) { FriendRest.Add(Chance.FRandRange(1.8f, 3.6f)); }
    for (int32 Index = 0; Index < Input.Friends; ++Index)
    {
        if ((FriendRest[Index] -= Input.DeltaSeconds) > 0.0f) { continue; }
        FriendRest[Index] = Chance.FRandRange(2.6f, 4.6f);
        TArray<const FTNWKGunHand*, TInlineAllocator<8>> Seen;
        for (const FTNWKGunHand& Each : Hands) { if (Each.IsUp() || Each.Act == ETNWKGunAct::Moving) { Seen.Add(&Each); } }
        if (Seen.IsEmpty())
        {
            FriendRest[Index] = 0.4f;
            continue;
        }
        const int32 Id = Seen[Chance.RandHelper(Seen.Num())]->TargetId;
        const bool bHit = Chance.FRand() < 0.18f;
        // It is their shot, not Amos's: nothing goes on his record.
        if (bHit) { Machine.WoundByOther(Id); }
        else { Machine.Shake(Id, 0.12f); }
        Say(ETNWKGunEventKind::FriendShot, Id, bHit, Index);
    }
}
