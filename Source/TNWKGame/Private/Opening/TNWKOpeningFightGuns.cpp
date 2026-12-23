// The Names We Keep: unofficial fan concept. Gunfights in the early playable, and what one shot does to the world round it.
// The rules are FTNWKGunfight's; this moves the bodies, answers what can be seen from where, and draws it. See TNWKOpeningFight.h.
// Every shape and pose is TEMP. No slow motion, no blood, nothing counted.

#include "Opening/TNWKOpeningFight.h"

#include "Behaviour/TNWKHorseSenses.h"
#include "Camera/PlayerCameraManager.h"
#include "Combat/TNWKCombatComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Cover/TNWKCoverSubsystem.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "TextureResource.h"
#include "Engine/World.h"
#include "FrontEnd/TNWKFrontEndSubsystem.h"
#include "GameFramework/HUD.h"
#include "Horse/TNWKHorse.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Opening/TNWKGreybox.h"
#include "Opening/TNWKOpeningDirector.h"
#include "Opening/TNWKOpeningSound.h"
#include "Opening/TNWKOpeningValley.h"
#include "Opening/TNWKSolid.h"
#include "Play/TNWKPlayHudSubsystem.h"
#include "Player/TNWKGameplayCameraComponent.h"
#include "Player/TNWKPlayerCharacter.h"
#include "Player/TNWKPlayerController.h"
#include "Subtitles/TNWKSubtitleLayout.h"
#include "Wildlife/TNWKWildlifeDirector.h"

#define LOCTEXT_NAMESPACE "TNWKOpeningFightGuns"

namespace TNWKGunStage
{
    /** How high the gun is held, standing; and how high it still is over what he crouches behind. */
    constexpr double EyeHigh = 140.0;
    constexpr double ChestHigh = 118.0;
    constexpr double ChestLow = 58.0;
    constexpr int32 MostMarks = 20;
    constexpr int32 MostPuffs = 10;
}

// ---------------------------------------------------------------------------------------------------------------
// The step

FTNWKOpeningStep ATNWKOpeningFight::Gunfight(const FText& Objective, TArray<FTNWKGunman> With, FTNWKGunfightRules By)
{
    FTNWKOpeningStep Step;
    Step.Objective = Objective;
    Step.Begin = [this, With = MoveTemp(With), By = MoveTemp(By)]() { BeginGang(With, By); };
    Step.Tick = [this](float DeltaSeconds) { return StepGangStep(DeltaSeconds); };
    return Step;
}

#if !UE_BUILD_SHIPPING
void ATNWKOpeningFight::DebugGunfight(TArray<FTNWKGunman> With, FTNWKGunfightRules By)
{
    Director->ClearSteps();
    Director->Add(Gunfight(LOCTEXT("DebugObjective", "Get out of this"), MoveTemp(With), MoveTemp(By)));
}
#endif

void ATNWKOpeningFight::BeginGang(const TArray<FTNWKGunman>& With, const FTNWKGunfightRules& By)
{
    Past.Append(MoveTemp(Gang));
    Gang.Reset();
    for (const FFriend& One : Friends) { if (USceneComponent* Gun = Guns.IsValidIndex(One.Gun) ? Guns[One.Gun].Get() : nullptr) { Gun->SetHiddenInGame(true, true); } }
    Friends.Reset();
    for (const FTNWKGunman& Plan : With) { LetGo(Plan.Who); }
    Mode = EMode::Guns;
    Director->bScuffling = true;
    Rules = By;
    Gunplay.Reset(static_cast<int32>(FMath::Rand()));
    GangFor = AloneFor = SettledFor = QuietFor = 0.0f;
    bBrokeOff = false;
    for (const FTNWKGunman& Plan : With)
    {
        ATNWKGreyboxPerson* Man = PersonOf(Plan.Who);
        if (!Man)
        {
            Director->Problem(FString::Printf(TEXT("nobody called %s for the gunfight"), *Plan.Who.ToString()));
            continue;
        }
        FGang& One = Gang.AddDefaulted_GetRef();
        One.Plan = Plan;
        One.Keeps = One.Peek = Plan.Cover.IsEmpty() ? Plan.At : Plan.Cover[0];
        Enlist(Plan.Who, Plan.Class, true, FTNWKGunfight::ResolveOf(Plan.Nerve));
        One.Gun = MakeGun(*Man, Man->GetFigure()->GetForearm(1), Plan.bShotgun);
        Held.FindOrAdd(Plan.Who).bTouched = true;
    }
    for (const FName Who : By.Friends)
    {
        ATNWKGreyboxPerson* Someone = PersonOf(Who);
        if (!Someone) { continue; }
        FFriend& One = Friends.AddDefaulted_GetRef();
        One.Who = Who;
        One.Gun = MakeGun(*Someone, Someone->GetFigure()->GetForearm(1), false);
        Held.FindOrAdd(Who).bTouched = true;
    }
}

/** Taken off the board altogether, behind a cover. */
void ATNWKOpeningFight::ClearGang()
{
    for (const TArray<FGang>* Row : { &Gang, &Past })
    {
        for (const FGang& One : *Row) { if (TargetOf(One.Plan.Who)) { Enlist(One.Plan.Who, TEXT("resident"), false, 1.0f); } }
    }
    for (USceneComponent* Gun : Guns)
    {
        if (!Gun) { continue; }
        TArray<USceneComponent*> Parts_;
        Gun->GetChildrenComponents(true, Parts_);
        for (USceneComponent* Part : Parts_) { Part->DestroyComponent(); }
        Gun->DestroyComponent();
    }
    Guns.Reset();
    Gang.Reset();
    Past.Reset();
    Friends.Reset();
    Gunplay.Reset();
}

ATNWKOpeningFight::FGang* ATNWKOpeningFight::GangOf(int32 TargetId)
{
    return TargetId == INDEX_NONE ? nullptr : Gang.FindByPredicate([this, TargetId](const FGang& Each) { return IdOf(Each.Plan.Who) == TargetId; });
}

bool ATNWKOpeningFight::InGang(FName Who) const
{
    const auto Is = [Who](const FGang& Each) { return Each.Plan.Who == Who; };
    return Gang.ContainsByPredicate(Is) || Past.ContainsByPredicate(Is) || Friends.ContainsByPredicate([Who](const FFriend& Each) { return Each.Who == Who; });
}

bool ATNWKOpeningFight::StepGangStep(float DeltaSeconds)
{
    if (bLost) { return false; }
    if (Mode != EMode::Guns) { return true; }
    const bool bOver = Rules.Over && Rules.Over();
    const int32 Out = Gunplay.NumOut();
    const bool bKnown = Gunplay.GetHands().Num() == Gang.Num();
    if (!bBrokeOff && bKnown && !Gang.IsEmpty())
    {
        // Nobody chases him: leaving is a way to win.
        bool bLeft = true;
        for (const FTNWKGunHand& Hand : Gunplay.GetHands()) { bLeft &= Hand.IsOut() || Hand.Act == ETNWKGunAct::Running || (Hand.Act != ETNWKGunAct::Waiting && Hand.Away > 4800.0); }
        AloneFor = bLeft ? AloneFor + DeltaSeconds : 0.0f;
        const bool bEnough = Rules.Enough > 0 && Out >= Rules.Enough && Out < Gang.Num();
        // An automated run is never here for long, whoever it plays.
        const bool bLate = Director->AutoOption != INDEX_NONE && GangFor > 19.0f;
        if (bOver || bEnough || AloneFor > 4.0f || bLate)
        {
            bBrokeOff = true;
            Gunplay.BreakOff();
        }
    }
    const bool bAllOut = Gang.IsEmpty() || (bKnown && Out >= Gang.Num());
    if (bOver || (bAllOut && (SettledFor += DeltaSeconds) > 1.3f))
    {
        EndGang();
        return true;
    }
    if (Director->AutoOption != INDEX_NONE) { SetGoalInGunfight(); }
    return false;
}

void ATNWKOpeningFight::EndGang()
{
    Mode = EMode::None;
    Director->bScuffling = false;
    for (FGang& One : Gang)
    {
        // Whoever is still on his feet and going is nobody's target now.
        if (IsStillFighting(One.Plan.Who) && One.Last != ETNWKGunAct::Out) { Enlist(One.Plan.Who, TEXT("resident"), false, 1.0f); }
    }
}

/** What an automated run does: warns them, and shoots at whoever stands up. */
void ATNWKOpeningFight::SetGoalInGunfight()
{
    const FTNWKCombatMachine& Machine = Combat->GetMachine();
    const FVector Here = AmosFeet() + FVector(0, 0, TNWKGunStage::EyeHigh);
    const FTNWKGunHand* Best = nullptr;
    double BestScore = 1.0e9;
    for (const FTNWKGunHand& Hand : Gunplay.GetHands())
    {
        const FTNWKCombatTarget* Target = Machine.FindTarget(Hand.TargetId);
        if (!Target || Hand.IsOut() || Hand.Act == ETNWKGunAct::Running || Hand.Act == ETNWKGunAct::Waiting) { continue; }
        FHitResult Wall;
        const bool bSeen = !UTNWKCombatComponent::FindSolid(*GetWorld(), Here, Target->Location + FVector(0, 0, Target->bLow ? 80.0 : 122.0), Wall, Director->Player());
        const double Score = Hand.Away + (bSeen ? 0.0 : 20000.0);
        if (Score < BestScore) { BestScore = Score; Best = &Hand; }
    }
    if (!Best) { return; }
    const FTNWKCombatTarget* Target = Machine.FindTarget(Best->TargetId);
    Director->Goal.LookAt = Target->Location + FVector(0, 0, Target->bLow ? 80.0 : 122.0);
    Director->Goal.bAim = true;
    if (Machine.GetStance() != ETNWKWeaponStance::Aimed) { return; }
    if (Machine.GetLoaded() == 0) { Director->Goal.bTapAdjust = true; }
    else if (Machine.GetAimedAt() == Best->TargetId) { Director->Goal.bTapFire = true; }
    else { Director->Goal.bTapWarn = true; }
}

// ---------------------------------------------------------------------------------------------------------------
// Moving them

FVector ATNWKOpeningFight::AmosFeet() const { return Director->Player()->GetActorLocation() - FVector(0, 0, 88); }

FVector ATNWKOpeningFight::FindPeek(const FVector& Keeps) const
{
    const FVector Chest = AmosFeet() + FVector(0, 0, TNWKGunStage::ChestHigh);
    const FVector Across = FVector::CrossProduct(FVector::UpVector, (Chest - Keeps).GetSafeNormal2D());
    const double First = FMath::RandBool() ? 1.0 : -1.0;
    for (const double Out : { 0.0, 80.0 * First, -80.0 * First, 135.0 * First, -135.0 * First })
    {
        const FVector Try = Keeps + Across * Out;
        FHitResult Wall;
        if (Out != 0.0 && !TNWKSolid::IsClear(*GetWorld(), Try, 24.0)) { continue; }
        if (!UTNWKCombatComponent::FindSolid(*GetWorld(), Try + FVector(0, 0, TNWKGunStage::EyeHigh), Chest, Wall, Director->Player())) { return Try; }
    }
    return Keeps;
}

void ATNWKOpeningFight::MoveGang(FGang& One, FTNWKGunHand& Hand)
{
    ATNWKGreyboxPerson* Man = PersonOf(One.Plan.Who);
    const bool bNew = One.Last != Hand.Act;
    const FVector Here = Man->GetActorLocation();
    const auto Go = [Man, &Here](const FVector& To, float Pace, double Near)
    {
        if (FVector::Dist2D(Here, To) > Near) { Man->WalkTo(To, Pace); return false; }
        Man->StandStill();
        return true;
    };
    const float Yaw = static_cast<float>((AmosFeet() - Here).Rotation().Yaw);
    Man->LookAt(Hand.Act == ETNWKGunAct::Running || Hand.Act == ETNWKGunAct::Gone ? nullptr : Director->Player());
    switch (Hand.Act)
    {
    case ETNWKGunAct::Waiting:
        break;
    case ETNWKGunAct::Moving:
        if (bNew && One.Last == ETNWKGunAct::Waiting)
        {
            // Out of wherever he was. Someone already standing in the scene comes from where he stands.
            if (Man->IsHidden())
            {
                Man->SetActorHiddenInGame(false);
                Man->Place(One.Plan.At, static_cast<float>((AmosFeet() - One.Plan.At).Rotation().Yaw));
            }
            if (Man->IsOnHorse()) { Man->SetOnHorse(false); }
        }
        if (One.Plan.Cover.IsValidIndex(Hand.Place)) { One.Keeps = One.Plan.Cover[Hand.Place]; }
        Hand.bThere = Go(One.Keeps, 350.0f, 30.0);
        break;
    case ETNWKGunAct::Hiding:
    case ETNWKGunAct::Loading:
        Go(One.Keeps, 230.0f, 14.0);
        break;
    case ETNWKGunAct::Rising:
        if (bNew) { One.Peek = FindPeek(One.Keeps); }
        Hand.bThere = Go(One.Peek, 260.0f, 14.0);
        break;
    case ETNWKGunAct::Running:
        if (bNew)
        {
            const FVector Off = (Here - AmosFeet()).GetSafeNormal2D().RotateAngleAxis(FMath::FRandRange(-35.0f, 35.0f), FVector::UpVector);
            One.RunsTo = Here + Off * 6500.0;
            // The open valley has hills in it; the road and the pass are flat.
            if (FMath::Abs(One.RunsTo.X) < 79000.0 && FMath::Abs(One.RunsTo.Y) < 90000.0) { One.RunsTo = FTNWKValleyShape::Get().On(One.RunsTo.X, One.RunsTo.Y); }
            DropGun(One.Gun, Here, Yaw + 50.0);
            One.bGunDown = true;
            Man->WalkTo(One.RunsTo, 470.0f);
        }
        break;
    case ETNWKGunAct::Gone:
        // Out of sight, if nobody is looking.
        if (const APlayerCameraManager* Lens = Director->Controller()->PlayerCameraManager; Lens && FVector::DotProduct((Here - Lens->GetCameraLocation()).GetSafeNormal(), Lens->GetCameraRotation().Vector()) < 0.4) { Man->SetActorHiddenInGame(true); }
        break;
    default:
        Man->StandStill();
        break;
    }
    One.Last = Hand.Act;
}

void ATNWKOpeningFight::StepGang(float DeltaSeconds)
{
    FTNWKCombatMachine& Machine = Combat->GetMachine();
    if (Gunplay.GetHands().Num() < Gang.Num())
    {
        // Known to the kit a frame after they are told to it.
        for (const FGang& One : Gang) { if (!Machine.FindTarget(IdOf(One.Plan.Who))) { return; } }
        for (const FGang& One : Gang) { Gunplay.Add(IdOf(One.Plan.Who), One.Plan.Nerve, One.Plan.After, One.Plan.bShotgun, One.Plan.Cover.Num()); }
    }
    if (!Director->bHasControl || Director->CoverApi->GetPhase() != ETNWKCoverPhase::Clear) { return; }
    GangFor += DeltaSeconds;

    const ATNWKPlayerCharacter* Amos = Director->Player();
    const FVector Chest = AmosFeet() + FVector(0, 0, bAmosLow ? TNWKGunStage::ChestLow : TNWKGunStage::ChestHigh);
    for (FTNWKGunHand& Hand : Gunplay.GetHands())
    {
        FGang* One = GangOf(Hand.TargetId);
        const ATNWKGreyboxPerson* Man = One ? PersonOf(One->Plan.Who) : nullptr;
        if (!Man) { continue; }
        FHitResult Wall;
        Hand.Away = FVector::Dist2D(Man->GetActorLocation(), AmosFeet());
        Hand.bOpen = Hand.IsUp() && !UTNWKCombatComponent::FindSolid(*GetWorld(), Man->GetActorLocation() + FVector(0, 0, TNWKGunStage::EyeHigh), Chest, Wall, Amos);
        // Behind something, and not up: he is on his haunches.
        const bool bLow = !One->Plan.Cover.IsEmpty() && (Hand.Act == ETNWKGunAct::Hiding || Hand.Act == ETNWKGunAct::Loading) && FVector::Dist2D(Man->GetActorLocation(), One->Keeps) < 40.0;
        if (const TObjectPtr<UTNWKCombatTargetComponent>* Part = Parts.Find(One->Plan.Who); Part && *Part) { (*Part)->bLow = bLow; }
    }

    FTNWKGunInput Input;
    Input.DeltaSeconds = DeltaSeconds;
    Input.PlayerSpeed = Amos->GetHorse() ? Amos->GetHorse()->GetVelocity().Size2D() : Amos->GetVelocity().Size2D();
    Input.bPlayerLow = bAmosLow;
    Input.bSpared = Director->AutoOption != INDEX_NONE;
    Input.Friends = Friends.Num();
    Gunplay.Step(Machine, Input);
    for (FTNWKGunHand& Hand : Gunplay.GetHands()) { if (FGang* One = GangOf(Hand.TargetId)) { MoveGang(*One, Hand); } }

    const TArray<FTNWKGunEvent> Happened = MoveTemp(Gunplay.Events);
    Gunplay.Events.Reset();
    const FVector Here = Director->PlayerLocation() + FVector(0, 0, 40);
    for (const FTNWKGunEvent& Event : Happened)
    {
        const FGang* One = GangOf(Event.TargetId);
        switch (Event.Kind)
        {
        case ETNWKGunEventKind::CameIn:
            Mutter(LOCTEXT("CameIn", "[They have guns out.]"), 2.6f);
            break;
        case ETNWKGunEventKind::Levelled:
            if (One) { Director->Sound->PlayAt(ETNWKSynthSound::Click, PersonOf(One->Plan.Who)->GetActorLocation() + FVector(0, 0, 130), 0.9f, 0.8f); }
            break;
        case ETNWKGunEventKind::Shot:
        case ETNWKGunEventKind::FriendShot:
            GangShoots(Event);
            break;
        case ETNWKGunEventKind::PlayerHit:
            Mine.Reel = Amos->GetHorse() ? 0.0f : 0.9f;
            Sting = 1.0f;
            Director->Sound->PlayAt(ETNWKSynthSound::Hoof, Here, 1.0f, 0.6f);
            Rumble(1.0f, 0.25f);
            Mutter(LOCTEXT("Hit", "[He is hit. Get behind something.]"), 2.6f, true);
            break;
        case ETNWKGunEventKind::PlayerDown:
            bLostToGuns = true;
            Lose(Director->RunningMission, Rules.Failure);
            return;
        case ETNWKGunEventKind::Breath:
            Mutter(LOCTEXT("Breath", "[He has his breath back.]"), 2.0f);
            break;
        case ETNWKGunEventKind::Ran:
            Mutter(LOCTEXT("Ran", "[One of them drops his gun and runs.]"), 2.6f);
            break;
        case ETNWKGunEventKind::GaveUp:
        case ETNWKGunEventKind::Fell:
            if (FTNWKCombatTarget* Target = Machine.FindTarget(Event.TargetId); Target && One)
            {
                Target->bArmed = false;
                const AActor* Man = PersonOf(One->Plan.Who);
                DropGun(One->Gun, Man->GetActorLocation() + Man->GetActorRightVector() * 60.0 + Man->GetActorForwardVector() * 25.0, Man->GetActorRotation().Yaw + 65.0);
                GangOf(Event.TargetId)->bGunDown = true;
                Director->Sound->PlayAt(ETNWKSynthSound::Knock, Man->GetActorLocation(), 0.3f, 0.9f);
            }
            if (Event.Kind == ETNWKGunEventKind::GaveUp) { Mutter(LOCTEXT("GaveUp", "[\"All right. All right!\"]"), 2.4f, true); }
            break;
        default:
            break;
        }
    }
}

void ATNWKOpeningFight::GangShoots(const FTNWKGunEvent& Event)
{
    const FGang* One = GangOf(Event.TargetId);
    if (!One) { return; }
    const FVector Man = PersonOf(One->Plan.Who)->GetActorLocation();
    const bool bFriend = Event.Kind == ETNWKGunEventKind::FriendShot;
    if (bFriend && !Friends.IsValidIndex(Event.Friend)) { return; }
    const int32 GunIndex = bFriend ? Friends[Event.Friend].Gun : One->Gun;
    USceneComponent* Gun = Guns.IsValidIndex(GunIndex) ? Guns[GunIndex].Get() : nullptr;
    if (!Gun) { return; }
    const FVector Muzzle = Gun->GetComponentTransform().TransformPosition(FVector(4.6, 0, !bFriend && One->Plan.bShotgun ? -84 : -24));
    FVector To;
    if (bFriend)
    {
        Friends[Event.Friend].AimsAt = Man + FVector(0, 0, 120);
        Friends[Event.Friend].Aims = 0.7f;
        To = Man + FVector(FMath::FRandRange(-90.0f, 90.0f), FMath::FRandRange(-90.0f, 90.0f), Event.bHit ? 70.0 : FMath::FRandRange(20.0f, 210.0f));
    }
    else
    {
        // A miss goes past him, near enough to hear, never through him.
        To = AmosFeet() + FVector(0, 0, bAmosLow ? TNWKGunStage::ChestLow : TNWKGunStage::ChestHigh);
        const FVector Across = FVector::CrossProduct(FVector::UpVector, (To - Muzzle).GetSafeNormal2D());
        if (!Event.bHit) { To += Across * FMath::FRandRange(46.0f, 120.0f) * (FMath::RandBool() ? 1.0 : -1.0) + FVector(0, 0, FMath::FRandRange(-70.0f, 45.0f)); }
    }
    const FVector Along = (To - Muzzle).GetSafeNormal();
    Flash(Muzzle, Along);
    Director->Sound->PlayAt(ETNWKSynthSound::Shot, Muzzle, 1.0f, !bFriend && One->Plan.bShotgun ? 0.72f : 0.95f);
    Echoes.Add({ Muzzle, 0.42f, 0.22f });
    if (Event.bHit) { return; }
    const int32 Pellets = !bFriend && One->Plan.bShotgun ? 3 : 1;
    for (int32 Pellet = 0; Pellet < Pellets; ++Pellet)
    {
        const FVector Spread = Pellet == 0 ? FVector::ZeroVector : FMath::VRand() * 0.035;
        Strike(Muzzle, Muzzle + (Along + Spread).GetSafeNormal() * 5000.0);
    }
    if (!bFriend) { Director->Sound->PlayAt(ETNWKSynthSound::Paper, AmosFeet() + FVector(0, 0, 140), 0.5f, 2.0f); }
}

// ---------------------------------------------------------------------------------------------------------------
// Amos behind something

void ATNWKOpeningFight::WatchCover(float DeltaSeconds)
{
    const ATNWKPlayerCharacter* Amos = Director->Player();
    bool bWant = false;
    if (Mode == EMode::Guns && !bLost && !Amos->IsMounted() && !Director->Input().bAimActive && Amos->GetVelocity().Size2D() < 90.0 && Amos->GetVelocity().Z > -50.0)
    {
        // Close behind anything that would stop a bullet from the nearest of them, he gets down by himself.
        const FTNWKGunHand* Near = nullptr;
        for (const FTNWKGunHand& Hand : Gunplay.GetHands())
        {
            if (Hand.IsOut() || Hand.Act == ETNWKGunAct::Running || Hand.Act == ETNWKGunAct::Waiting) { continue; }
            if (!Near || (Hand.IsUp() && !Near->IsUp()) || (Hand.IsUp() == Near->IsUp() && Hand.Away < Near->Away)) { Near = &Hand; }
        }
        if (const FTNWKCombatTarget* Him = Near ? Combat->GetMachine().FindTarget(Near->TargetId) : nullptr)
        {
            const FVector From = AmosFeet() + FVector(0, 0, TNWKGunStage::ChestLow);
            const FVector Way = (Him->Location - AmosFeet()).GetSafeNormal2D();
            FHitResult Wall;
            bWant = UTNWKCombatComponent::FindSolid(*GetWorld(), From, From + Way * 165.0, Wall, Amos);
        }
    }
    LowFor = bWant ? 0.35f : LowFor - DeltaSeconds;
    bAmosLow = bWant || (bAmosLow && LowFor > 0.0f && !Director->Input().bAimActive && Mode == EMode::Guns);

    // From the saddle: the lens comes in over his shoulder, as it does on foot.
    const bool bSaddle = Combat->bEnabled && Combat->bMayDraw && Amos->GetHorse() && Director->Input().bAimActive;
    if (bSaddle != bSaddleAim)
    {
        bSaddleAim = bSaddle;
        Amos->GetGameplayCamera()->SetModeActive(ETNWKCameraMode::Aim, bSaddle);
    }

    // Raised a little to either side of what is in front of him, so he leans out from it.
    float Lean = 0.0f;
    if (Mode == EMode::Guns && Director->Input().bAimActive && !Amos->IsMounted())
    {
        const FVector From = AmosFeet() + FVector(0, 0, 100);
        const FVector Way = Amos->GetActorForwardVector().GetSafeNormal2D();
        FHitResult Wall;
        if (UTNWKCombatComponent::FindSolid(*GetWorld(), From, From + Way * 150.0, Wall, Amos)) { Lean = 1.0f; }
    }
    Mine.Lean = FMath::FInterpTo(Mine.Lean, Lean, DeltaSeconds, 8.0f);
    if (FMath::Abs(Mine.Lean) < 0.01f) { Mine.Lean = 0.0f; }
}

void ATNWKOpeningFight::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!Director || !Director->PlayerFigure) { return; }
    if (bAmosLow) { Director->PlayerFigure->SetPose(ETNWKGreyPose::Sit); }
    if (const APlayerController* PC = Director->Controller(); bSaddleAim && PC && PC->PlayerCameraManager)
    {
        // The lens is nearer in the saddle than the director lets it be on foot: he is still wanted in the picture.
        const double Near = FVector::Dist(PC->PlayerCameraManager->GetCameraLocation(), Director->PlayerFigure->GetComponentLocation() + FVector(0, 0, 150));
        Director->PlayerFigure->SetVisibility(Near > 80.0, true);
    }
}

// ---------------------------------------------------------------------------------------------------------------
// How it looks

int32 ATNWKOpeningFight::MakeGun(AActor& Body, USceneComponent* Parent, bool bLong)
{
    using namespace TNWKGreybox;
    if (!Parent) { return INDEX_NONE; }
    USceneComponent* Gun = NewObject<USceneComponent>(&Body);
    Gun->SetMobility(EComponentMobility::Movable);
    Gun->SetupAttachment(Parent);
    Gun->SetRelativeLocation(FVector(1.5, 0, -30));
    Gun->RegisterComponent();
    const FLinearColor Steel(0.045f, 0.047f, 0.052f);
    const auto Part = [&Body, Gun](EShape Shape, const FVector& At, const FVector& Size, const FLinearColor& Colour, const FRotator& Turn = FRotator::ZeroRotator)
    {
        TNWKGreybox::Add(Body, Gun, Shape, At, Size, Colour, Turn)->SetCullDistance(9000.0f);
    };
    // The barrel runs down -Z, the way the forearm does; +X is up when the arm is level.
    if (bLong)
    {
        for (const double Side : { -1.3, 1.3 }) { Part(EShape::Cylinder, FVector(3.0, Side, -48), FVector(2.4, 2.4, 70), Steel); }
        Part(EShape::Cube, FVector(0.6, 0, -31), FVector(3.2, 3.4, 26), DarkWood * 0.9f);
        Part(EShape::Cube, FVector(1.0, 0, -8), FVector(5.5, 3.4, 16), Steel);
        Part(EShape::Cube, FVector(-4.0, 0, 16), FVector(8.5, 3.6, 34), DarkWood * 0.9f, FRotator(-10, 0, 0));
    }
    else
    {
        Part(EShape::Cylinder, FVector(4.6, 0, -13), FVector(2.0, 2.0, 18), Steel);
        Part(EShape::Cube, FVector(3.0, 0, -1.5), FVector(5.0, 2.0, 7.5), Steel);
        Part(EShape::Cylinder, FVector(3.2, 0, -2.2), FVector(4.6, 4.6, 5.0), Steel * 1.25f);
        Part(EShape::Cube, FVector(-2.0, 0, 3.0), FVector(7.0, 2.6, 3.6), DarkWood * 0.9f, FRotator(-16, 0, 0));
    }
    return Guns.Add(Gun);
}

void ATNWKOpeningFight::LetGo(FName Who)
{
    const auto Is = [Who](const FGang& Each) { return Each.Plan.Who == Who; };
    TArray<FGang>& Row = Past.ContainsByPredicate(Is) ? Past : Gang;
    const int32 Index = Row.IndexOfByPredicate(Is);
    ATNWKGreyboxPerson* Man = PersonOf(Who);
    if (Index == INDEX_NONE || !Man) { return; }
    if (USceneComponent* Gun = Guns.IsValidIndex(Row[Index].Gun) ? Guns[Row[Index].Gun].Get() : nullptr; Gun && !Row[Index].bGunDown) { Gun->SetHiddenInGame(true, true); }
    Row.RemoveAt(Index);
    Held.Remove(Who);
    Enlist(Who, TEXT("resident"), false, 1.0f);
    UTNWKGreyboxFigure& Figure = *Man->GetFigure();
    Figure.SetHands({}, {});
    Figure.SetRelativeRotation(FRotator::ZeroRotator);
    if (Man->IsOnHorse() || Man->IsSeated()) { return; }
    Figure.SetRelativeLocation(FVector(-8, 0, 0));
    Figure.SetPose(ETNWKGreyPose::Stand);
}

void ATNWKOpeningFight::DropGun(int32 Index, const FVector& Beside, double Yaw)
{
    USceneComponent* Gun = Guns.IsValidIndex(Index) ? Guns[Index].Get() : nullptr;
    if (!Gun) { return; }
    Gun->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
    Gun->SetWorldLocationAndRotation(FVector(Beside.X, Beside.Y, Beside.Z + 4.0), FRotator(90, Yaw, 90).Quaternion());
}

void ATNWKOpeningFight::PoseGang(float DeltaSeconds)
{
    const FVector Chest = AmosFeet() + FVector(0, 0, bAmosLow ? 80.0 : 112.0);
    using FHands = TPair<TOptional<FVector>, TOptional<FVector>>;
    const auto Both = [](double X, double Y, double Z) { return FHands(FVector(X, -Y, Z), FVector(X, Y, Z)); };
    const auto Point = [this](int32 Index, const FVector& Along)
    {
        USceneComponent* Gun = Guns.IsValidIndex(Index) ? Guns[Index].Get() : nullptr;
        if (Gun && Gun->GetAttachParent()) { Gun->SetWorldRotation(FRotationMatrix::MakeFromZX(-Along, FVector::UpVector).ToQuat()); }
    };
    // Put somewhere else by the scene since the last frame: whole again, and nobody's enemy.
    TArray<FName, TInlineAllocator<8>> Moved;
    for (const TArray<FGang>* Row : { &Past, &Gang })
    {
        if (Row == &Gang && Mode == EMode::Guns) { continue; }
        for (const FGang& One : *Row)
        {
            const ATNWKGreyboxPerson* Man = PersonOf(One.Plan.Who);
            if (Man && !Man->IsHidden() && (Man->IsOnHorse() || Man->IsSeated() || FVector::Dist2D(Man->GetActorLocation(), One.Stood) > 260.0)) { Moved.Add(One.Plan.Who); }
        }
    }
    for (const FName Who : Moved) { LetGo(Who); }
    TArray<FGang*, TInlineAllocator<12>> Everyone;
    for (FGang& One : Past) { Everyone.Add(&One); }
    for (FGang& One : Gang) { Everyone.Add(&One); }
    for (FGang* Each : Everyone)
    {
        FGang& One = *Each;
        ATNWKGreyboxPerson* Man = PersonOf(One.Plan.Who);
        const FTNWKCombatTarget* Target = TargetOf(One.Plan.Who);
        if (Man) { One.Stood = Man->GetActorLocation(); }
        if (!Man || !Target || Man->IsHidden() || Man->IsOnHorse()) { continue; }
        // Someone on the ground stays there, whatever a scene asks of him next.
        if (Target->Posture == ETNWKPosture::Down || Target->Posture == ETNWKPosture::Dead) { Man->StandStill(); }
        FHeld& How = Held.FindOrAdd(One.Plan.Who);
        UTNWKGreyboxFigure& Figure = *Man->GetFigure();
        const bool bStands = Target->Posture == ETNWKPosture::Standing;
        const bool bLow = Target->bLow && bStands;
        const ETNWKGunAct Act = One.Last;
        const bool bUp = bStands && !One.bGunDown && (Act == ETNWKGunAct::Levelled || Act == ETNWKGunAct::After || (Act == ETNWKGunAct::Rising));
        if (Target->Posture == ETNWKPosture::Staggered && Target->PostureSeconds < 0.2f) { How.Reel = 1.0f; }
        How.Low = FMath::FInterpTo(How.Low, bLow ? 1.0f : 0.0f, DeltaSeconds, 9.0f);
        if (How.Low < 0.01f) { How.Low = 0.0f; }
        Figure.SetPose(bLow ? ETNWKGreyPose::Sit : ETNWKGreyPose::Stand);

        FHands Hands;
        const FTransform Body = Figure.GetComponentTransform();
        const FVector Look = Body.InverseTransformVectorNoScale((Chest - Body.TransformPosition(FVector(0, 17, 140))).GetSafeNormal());
        const float Jump = Act == ETNWKGunAct::After ? 7.0f : 0.0f;
        if (!bStands)
        {
            switch (Target->Posture)
            {
            case ETNWKPosture::HandsUp: Hands = Both(3, 31, 182); break;
            case ETNWKPosture::Restrained: Hands = Both(24, 4, 94); break;
            case ETNWKPosture::Staggered: Hands = Both(20, 40, 118); break;
            case ETNWKPosture::Held: Hands = Both(40, 17, 122); break;
            default: break;
            }
        }
        else if (bUp)
        {
            if (One.Plan.bShotgun)
            {
                const FVector Grip = FVector(6, 14, 126) + Look * 18.0;
                Hands.Value = Grip;
                Hands.Key = Grip + Look * 29.0 + FVector(0, 0, Jump * 0.6);
            }
            else { Hands.Value = FVector(0, 17, 140) + Look * 51.0 + FVector(0, 0, Jump); }
        }
        else if (!One.bGunDown && Act != ETNWKGunAct::Running && Act != ETNWKGunAct::Gone)
        {
            // Held ready against the chest; busy with it when he loads.
            Hands.Value = Act == ETNWKGunAct::Loading ? FVector(30, 8, 116) : FVector(24, 16, 122);
            if (One.Plan.bShotgun || Act == ETNWKGunAct::Loading) { Hands.Key = FVector(34, -6, 118 + (Act == ETNWKGunAct::Loading ? 4.0 * FMath::Sin(GetWorld()->GetTimeSeconds() * 9.0) : 0.0)); }
        }
        Hold(Figure, How, Hands.Key, Hands.Value, DeltaSeconds);
        Lay(Figure, How, Target->Posture == ETNWKPosture::Down || Target->Posture == ETNWKPosture::Dead, FVector(-8, 0, 0), DeltaSeconds);
        if (!One.bGunDown) { Point(One.Gun, bUp ? (Chest - Body.TransformPosition(FVector(0, 17, 140))).GetSafeNormal() + FVector(0, 0, Jump * 0.02) : Body.TransformVectorNoScale(FVector(0.35, -0.2, bLow ? 0.9 : 0.55)).GetSafeNormal()); }
    }
    for (FFriend& One : Friends)
    {
        ATNWKGreyboxPerson* Someone = PersonOf(One.Who);
        if (!Someone || Someone->IsHidden()) { continue; }
        FHeld& How = Held.FindOrAdd(One.Who);
        UTNWKGreyboxFigure& Figure = *Someone->GetFigure();
        const bool bFighting = Mode == EMode::Guns;
        const FGang* At = nullptr;
        for (const FGang& Each : Gang) { if (IsStillFighting(Each.Plan.Who) && Each.Last != ETNWKGunAct::Waiting && Each.Last != ETNWKGunAct::Running) { At = &Each; break; } }
        if ((One.Aims -= DeltaSeconds) <= 0.0f && At) { One.AimsAt = PersonOf(At->Plan.Who)->GetActorLocation() + FVector(0, 0, 115); }
        if (USceneComponent* Gun = Guns.IsValidIndex(One.Gun) ? Guns[One.Gun].Get() : nullptr; Gun && Gun->bHiddenInGame == bFighting) { Gun->SetHiddenInGame(!bFighting, true); }
        TOptional<FVector> Right;
        if (bFighting && At)
        {
            Someone->LookAt(PersonOf(At->Plan.Who));
            const FTransform Body = Figure.GetComponentTransform();
            const FVector Along = (One.AimsAt - Body.TransformPosition(FVector(0, 17, 140))).GetSafeNormal();
            Right = FVector(0, 17, 140) + Body.InverseTransformVectorNoScale(Along) * 51.0;
            Point(One.Gun, Along);
        }
        Hold(Figure, How, {}, Right, DeltaSeconds);
    }

    // The coach's driver wants no part of it: his hands are up from the start, and stay up.
    if (ATNWKGreyboxPerson* Driver = PersonOf(TEXT("driver")); Mode == EMode::Guard && Driver && !Driver->IsHidden() && Driver->IsSeated()) { bDriverMinds = true; }
    if (ATNWKGreyboxPerson* Driver = PersonOf(TEXT("driver")); bDriverMinds && Driver && !Driver->IsHidden())
    {
        const FHands Up = Both(10, 27, 170);
        Hold(*Driver->GetFigure(), Held.FindOrAdd(TEXT("driver")), Up.Key, Up.Value, DeltaSeconds);
    }

    // People with a shot gone off too near them.
    for (auto It = Ducks.CreateIterator(); It; ++It)
    {
        ATNWKGreyboxPerson* Someone = PersonOf(It.Key());
        if (!Someone || Someone->IsHidden() || InGang(It.Key())) { It.RemoveCurrent(); continue; }
        FHeld& How = Held.FindOrAdd(It.Key());
        const bool bDucks = (It.Value() -= DeltaSeconds) > 0.0f;
        How.Low = FMath::FInterpTo(How.Low, bDucks ? 1.0f : 0.0f, DeltaSeconds, bDucks ? 12.0f : 5.0f);
        Someone->GetFigure()->SetPose(bDucks ? ETNWKGreyPose::Sit : ETNWKGreyPose::Stand);
        const FHands Hands = bDucks ? Both(11, 13, 166) : FHands();
        Hold(*Someone->GetFigure(), How, Hands.Key, Hands.Value, DeltaSeconds);
        Lay(*Someone->GetFigure(), How, false, FVector(-8, 0, 0), DeltaSeconds);
        if (!bDucks && How.Low < 0.02f)
        {
            How.Low = 0.0f;
            Someone->GetFigure()->SetRelativeRotation(FRotator::ZeroRotator);
            Someone->GetFigure()->SetRelativeLocation(FVector(-8, 0, 0));
            It.RemoveCurrent();
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------
// One shot

void ATNWKOpeningFight::Smoke(const FVector& At, const FVector& Along, float Size)
{
    UMaterialInterface* const Look = SmokeCard;
    UStaticMesh* const Card = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
    if (!Look || !Card) { return; }
    if (!SmokeRound)
    {
        // A ragged round, thicker in the middle, made from arithmetic.
        constexpr int32 Wide = 64;
        SmokeRound = UTexture2D::CreateTransient(Wide, Wide, PF_B8G8R8A8);
        FTexture2DMipMap& Mip = SmokeRound->GetPlatformData()->Mips[0];
        FColor* Pixels = static_cast<FColor*>(Mip.BulkData.Lock(LOCK_READ_WRITE));
        for (int32 Y = 0; Y < Wide; ++Y)
        {
            for (int32 X = 0; X < Wide; ++X)
            {
                const FVector2D P((X + 0.5) / Wide * 2.0 - 1.0, (Y + 0.5) / Wide * 2.0 - 1.0);
                const float Cloud = 0.6f * FMath::PerlinNoise2D(P * 2.3 + FVector2D(7.3, 1.9)) + 0.4f * FMath::PerlinNoise2D(P * 5.1 + FVector2D(2.7, 9.1));
                const float Thick = FMath::SmoothStep(0.0f, 0.85f, static_cast<float>(1.0 - P.Size()) + 0.34f * Cloud * static_cast<float>(1.0 - P.SizeSquared()));
                Pixels[Y * Wide + X] = FColor(255, 255, 255, static_cast<uint8>(255.0f * FMath::Clamp(P.Size() >= 1.0 ? 0.0f : Thick, 0.0f, 1.0f)));
            }
        }
        Mip.BulkData.Unlock();
        SmokeRound->UpdateResource();
    }
    if (Puffs.Num() < TNWKGunStage::MostPuffs)
    {
        UStaticMeshComponent* Mesh = TNWKGreybox::Add(*this, RootComponent, TNWKGreybox::EShape::Cube, At, FVector(20), TNWKGreybox::Paper);
        Mesh->SetStaticMesh(Card);
        Mesh->SetCastShadow(false);
        Mesh->SetCullDistance(0.0f);
        UMaterialInstanceDynamic* Own = UMaterialInstanceDynamic::Create(Look, this);
        Own->SetTextureParameterValue(TEXT("SlateUI"), SmokeRound);
        Own->SetScalarParameterValue(TEXT("OpacityFromTexture"), 1.0f);
        Own->SetVectorParameterValue(TEXT("BackColor"), FLinearColor(0, 0, 0, 0));
        Mesh->SetMaterial(0, Own);
        Kept.Add(Own);
        Kept.Add(Mesh);
        NextPuff = Puffs.Num();
        FPuff& New = Puffs.AddDefaulted_GetRef();
        New.Card = Mesh;
        New.Look = Own;
    }
    else { NextPuff = (NextPuff + 1) % Puffs.Num(); }
    FPuff& Puff = Puffs[NextPuff];
    Puff.Age = 0.0f;
    Puff.Life = FMath::FRandRange(1.5f, 2.1f);
    Puff.Size = Size;
    // It jumps out of the barrel, then hangs.
    Puff.Drift = Along * 150.0 + FVector(FMath::FRandRange(-12.0f, 12.0f), FMath::FRandRange(-12.0f, 12.0f), 16.0);
    if (Puff.Card.IsValid())
    {
        Puff.Card->SetWorldLocation(At + Along * 8.0);
        Puff.Card->SetHiddenInGame(false);
    }
}

void ATNWKOpeningFight::Strike(const FVector& From, const FVector& To)
{
    using namespace TNWKGreybox;
    FHitResult Hit;
    if (!UTNWKCombatComponent::FindSolid(*GetWorld(), From, To, Hit, Director->Player())) { return; }
    const bool bGround = Hit.ImpactNormal.Z > 0.7;

    // The mark it leaves: a dark spot the size of a coin, flat on whatever it was. The oldest is used again.
    if (Marks.Num() < TNWKGunStage::MostMarks)
    {
        UStaticMeshComponent* Spot = Add(*this, RootComponent, EShape::Cylinder, FVector::ZeroVector, FVector(5, 5, 0.6), FLinearColor(0.018f, 0.014f, 0.011f));
        NextMark = Marks.Add(Spot);
    }
    else { NextMark = (NextMark + 1) % Marks.Num(); }
    Marks[NextMark]->SetWorldLocationAndRotation(Hit.ImpactPoint, FRotationMatrix::MakeFromZ(Hit.ImpactNormal).ToQuat());

    if (bGround)
    {
        Dust->SetWorldLocation(Hit.ImpactPoint);
        Dust->SetHiddenInGame(false);
        DustFor = 0.14f;
        Smoke(Hit.ImpactPoint + FVector(0, 0, 12), FVector(0, 0, 0.35), 42.0f);
    }
    else { Smoke(Hit.ImpactPoint + Hit.ImpactNormal * 6.0, Hit.ImpactNormal * 0.2, 26.0f); }
    Director->Sound->PlayAt(bGround ? ETNWKSynthSound::StepDirt : ETNWKSynthSound::Knock, Hit.ImpactPoint, 0.8f, bGround ? 1.2f : 1.5f);

    // Earth, or splinters.
    int32 Litter = 0;
    for (const FPiece& Each : Pieces) { Litter += Each.bLitter ? 1 : 0; }
    for (int32 Chip = 0; Chip < 6 && Litter + Chip < 48; ++Chip)
    {
        UStaticMeshComponent* Bit = Add(*this, RootComponent, EShape::Cube, Hit.ImpactPoint + Hit.ImpactNormal * 3.0,
            bGround ? FVector(2.6, 2.2, 1.8) : FVector(FMath::FRandRange(4.0f, 9.0f), 1.1, 0.9), bGround ? Road * 0.8f : PaleWood, FRotator(50.0 * Chip, 80.0 * Chip, 0));
        Kept.Add(Bit);
        FPiece& Piece = Pieces.AddDefaulted_GetRef();
        Piece.Part = Bit;
        Piece.bLitter = true;
        Piece.Floor = bGround ? Hit.ImpactPoint.Z + 0.8 : AmosFeet().Z + 1.0;
        Piece.Velocity = Hit.ImpactNormal * FMath::FRandRange(90.0f, 210.0f) + FVector(FMath::FRandRange(-90.0f, 90.0f), FMath::FRandRange(-90.0f, 90.0f), FMath::FRandRange(60.0f, 200.0f));
        Piece.Spin = FRotator(FMath::FRandRange(-600.0f, 600.0f), FMath::FRandRange(-600.0f, 600.0f), 0.0f);
    }
}

/** Who minds a shot: animals always, and on a free day anyone it went off near. */
void ATNWKOpeningFight::Startle(const FVector& Muzzle)
{
    if (UTNWKWildlifeDirector* Animals = UTNWKWildlifeDirector::Get(this)) { Animals->ReportNoise(ETNWKWildlifeNoise::Gunshot, Muzzle); }
    if (!Director->bRoaming) { return; }
    if (UTNWKHorseSenseSubsystem* Senses = UTNWKHorseSenseSubsystem::Get(this)) { Senses->ReportSudden(ETNWKHorseStimulus::Gunfire, Muzzle, 0.5f, 40.0f); }
    FName Nearest;
    double Best = 1300.0;
    for (const TPair<FName, TObjectPtr<ATNWKGreyboxPerson>>& Each : Director->People)
    {
        if (!Each.Value || Each.Value->IsHidden() || Each.Value->IsSeated() || Each.Value->IsOnHorse()) { continue; }
        const double Away = FVector::Dist2D(Each.Value->GetActorLocation(), Muzzle);
        if (Away > 1700.0) { continue; }
        Each.Value->StandStill();
        Ducks.Add(Each.Key, FMath::FRandRange(1.3f, 2.0f));
        if (Away < Best) { Best = Away; Nearest = Each.Key; }
    }
    if (Nearest.IsNone() || ComplainIn > 0.0f) { return; }
    // One of them says so. New words, for the writers.
    ComplainIn = 22.0f;
    static const TMap<FName, FText> Words = {
        { TEXT("rosa"), LOCTEXT("RosaMinds", "Not round my horses, Amos.") }, { TEXT("bea"), LOCTEXT("BeaMinds", "Those cost money. So do I, when I jump.") },
        { TEXT("tom"), LOCTEXT("TomMinds", "Lord, Amos. Warn a man.") }, { TEXT("nell"), LOCTEXT("NellMinds", "Do you have to?") },
        { TEXT("silas"), LOCTEXT("SilasMinds", "Take it down the fence, would you?") }, { TEXT("june"), LOCTEXT("JuneMinds", "There are people living here.") },
        { TEXT("nathan"), LOCTEXT("NathanMinds", "Point it at a hill.") } };
    const FText* Said = Words.Find(Nearest);
    Director->Caption(FText::Format(LOCTEXT("Minds", "{0}: \"{1}\""), PersonOf(Nearest)->GetDisplayName(), Said ? *Said : LOCTEXT("AnyoneMinds", "Hey! Mind where you're shooting.")), 3.2f);
}

void ATNWKOpeningFight::Mutter(const FText& Text, float Seconds, bool bInsist)
{
    if (QuietFor > 0.0f && !bInsist) { return; }
    QuietFor = Seconds + 1.2f;
    Director->Caption(Text, Seconds);
}

void ATNWKOpeningFight::TickShots(float DeltaSeconds)
{
    for (int32 Index = 0; Index < FlashFor.Num(); ++Index)
    {
        if (FlashFor[Index] > 0.0f && (FlashFor[Index] -= DeltaSeconds) <= 0.0f) { MuzzleGlow[Index]->SetHiddenInGame(true); }
    }
    const APlayerCameraManager* Lens = Director->Controller() ? Director->Controller()->PlayerCameraManager.Get() : nullptr;
    // It gives no light of its own, so it is as pale as the hour lets it be.
    const int32 Hour = Director->DressedHour;
    const float Tone = Hour >= 7 && Hour < 18 ? 0.62f : Hour == 6 || Hour == 18 ? 0.22f : 0.035f;
    for (FPuff& Puff : Puffs)
    {
        UStaticMeshComponent* Card = Puff.Card.Get();
        if (!Card || Puff.Age > Puff.Life || !Lens) { continue; }
        Puff.Age += DeltaSeconds;
        const float Part = Puff.Age / Puff.Life;
        if (Part >= 1.0f)
        {
            Card->SetHiddenInGame(true);
            continue;
        }
        Puff.Drift *= FMath::Exp(-4.5 * DeltaSeconds);
        const FVector At = Card->GetComponentLocation() + (Puff.Drift + FVector(0, 0, 14)) * DeltaSeconds;
        Card->SetWorldLocationAndRotation(At, FRotationMatrix::MakeFromZX(Lens->GetCameraLocation() - At, -FVector::UpVector).ToQuat());
        Card->SetWorldScale3D(FVector(Puff.Size * (0.3f + 0.7f * FMath::Sqrt(Part)) / 100.0f));
        if (Puff.Look.IsValid()) { Puff.Look->SetVectorParameterValue(TEXT("TintColorAndOpacity"), FLinearColor(Tone, Tone * 0.985f, Tone * 0.95f, 0.7f * FMath::Min(1.0f, Part * 14.0f) * FMath::Square(1.0f - Part))); }
    }
    for (int32 Index = Echoes.Num() - 1; Index >= 0; --Index)
    {
        if ((Echoes[Index].In -= DeltaSeconds) > 0.0f) { continue; }
        Director->Sound->PlayAt(ETNWKSynthSound::Shot, Echoes[Index].At, Echoes[Index].Gain, 0.58f); // Back off the hills, lower and late.
        Echoes.RemoveAt(Index);
    }
    Kept.RemoveAll([](const TObjectPtr<UObject>& Each) { return !IsValid(Each); });

    const float Up = FMath::Min(Climb, 30.0f * DeltaSeconds);
    const float Back = Climb <= 0.0f ? FMath::Min(Fall, 6.0f * DeltaSeconds) : 0.0f;
    if (Up > 0.0f || Back > 0.0f)
    {
        FTNWKPlayerInputFrame Turn;
        Turn.bInvertAlreadyApplied = true;
        Turn.LookMouseDegrees.Y = Up - Back;
        Director->Player()->GetGameplayCamera()->AddLookInput(Turn);
        Climb -= Up;
        Fall -= Back;
    }
    QuietFor = FMath::Max(0.0f, QuietFor - DeltaSeconds);
    ComplainIn = FMath::Max(0.0f, ComplainIn - DeltaSeconds);
    Sting = FMath::Max(0.0f, Sting - DeltaSeconds * 1.6f);
    Dim = FMath::FInterpTo(Dim, Mode == EMode::Guns ? Gunplay.GetHurt() : Mode == EMode::Road ? 0.8f * Foes.GetHurt() : 0.0f, DeltaSeconds, 5.0f);
}

// ---------------------------------------------------------------------------------------------------------------
// On the screen

void ATNWKOpeningFight::DrawGunfight(AHUD& Screen, float Wide, float ScreenHeight) const
{
    // Hurt: the edges of the picture close in, and open again as he gets his breath. Slow both ways: nothing flashes.
    if (const float Dark = FMath::Clamp(0.85f * Dim + 0.25f * Sting, 0.0f, 0.9f); Dark > 0.01f)
    {
        // Whole pixels, so that no seam shows between one band and the next.
        constexpr int32 Bands = 30;
        const float Step = FMath::Max(1.0f, FMath::RoundToFloat(ScreenHeight * 0.0125f));
        Wide = FMath::FloorToFloat(Wide);
        ScreenHeight = FMath::FloorToFloat(ScreenHeight);
        for (int32 Band = 0; Band < Bands; ++Band)
        {
            const FLinearColor Shade(0.03f, 0.012f, 0.008f, Dark * FMath::Square(1.0f - static_cast<float>(Band) / Bands));
            const float In = Step * Band;
            Screen.DrawRect(Shade, In, In, Wide - 2.0f * In, Step);
            Screen.DrawRect(Shade, In, ScreenHeight - In - Step, Wide - 2.0f * In, Step);
            Screen.DrawRect(Shade, In, In + Step, Step, ScreenHeight - 2.0f * (In + Step));
            Screen.DrawRect(Shade, Wide - In - Step, In + Step, Step, ScreenHeight - 2.0f * (In + Step));
        }
    }
    if (Mode != EMode::Guns) { return; }

    // Who is about to shoot: two short strokes over his head, or an arrow at the edge if he is out of the picture.
    const float Scale = ScreenHeight / 1080.0f;
    const FLinearColor Ink = TNWKSubtitleLayout::SpeakerColour(NAME_None);
    const FLinearColor Under(0.0f, 0.0f, 0.0f, 0.85f);
    const APlayerCameraManager* Lens = Director->Controller()->PlayerCameraManager;
    if (!Lens) { return; }
    for (const FTNWKGunHand& Hand : Gunplay.GetHands())
    {
        const FTNWKCombatTarget* Target = Hand.Act == ETNWKGunAct::Levelled ? Combat->GetMachine().FindTarget(Hand.TargetId) : nullptr;
        if (!Target) { continue; }
        const FVector Head = Target->Location + FVector(0, 0, 222);
        const FVector At = Screen.Project(Head);
        const bool bSeen = At.Z > 0.0 && At.X > Wide * 0.04 && At.X < Wide * 0.96 && At.Y > ScreenHeight * 0.04 && At.Y < ScreenHeight * 0.96;
        for (const TPair<FLinearColor, float>& Pass : { TPair<FLinearColor, float>(Under, 7.0f), TPair<FLinearColor, float>(Ink, 3.5f) })
        {
            const float Thick = Pass.Value * Scale;
            if (bSeen)
            {
                const float X = static_cast<float>(At.X);
                const float Y = static_cast<float>(At.Y);
                for (const float Side : { -6.0f, 6.0f }) { Screen.DrawLine(X + Side * Scale, Y - 20.0f * Scale, X + Side * Scale, Y, Pass.Key, Thick); }
                continue;
            }
            const FVector To = Lens->GetCameraRotation().UnrotateVector(Target->Location - Lens->GetCameraLocation());
            const FVector2f Way = FVector2f(static_cast<float>(To.Y), static_cast<float>(-To.X)).GetSafeNormal(); // Ahead is up, behind is down.
            const FVector2f Tip = FVector2f(Wide * 0.5f, ScreenHeight * 0.5f) + Way * ScreenHeight * 0.36f;
            const FVector2f Side(-Way.Y, Way.X);
            const FVector2f Left = Tip - Way * 18.0f * Scale + Side * 16.0f * Scale;
            const FVector2f Right = Tip - Way * 18.0f * Scale - Side * 16.0f * Scale;
            Screen.DrawLine(Left.X, Left.Y, Tip.X, Tip.Y, Pass.Key, Thick);
            Screen.DrawLine(Right.X, Right.Y, Tip.X, Tip.Y, Pass.Key, Thick);
        }
    }
}

#undef LOCTEXT_NAMESPACE
