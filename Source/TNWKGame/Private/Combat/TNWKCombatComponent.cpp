#include "Combat/TNWKCombatComponent.h"

#include "CollisionQueryParams.h"
#include "Engine/GameInstance.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "FreeRoam/TNWKFreeRoamDirector.h"
#include "GameFramework/Actor.h"
#include "GameFramework/WorldSettings.h"
#include "Play/TNWKPlayHudSubsystem.h"
#include "Player/TNWKPlayerCharacter.h"
#include "Player/TNWKPlayerController.h"
#include "Script/TNWKMissionDirector.h"
#include "Script/TNWKMissionTypes.h"

#define LOCTEXT_NAMESPACE "TNWKCombat"

DEFINE_LOG_CATEGORY(LogTNWKCombat);

namespace TNWKCombatComponentPrivate
{
    constexpr double ShotRange = 12000.0;
    constexpr double ArmsLength = 72.0;
    constexpr float ShovePush = 330.0f;
    constexpr float TacklePush = 220.0f;
}

// ---------------------------------------------------------------------------------------------------------------
// Other people

UTNWKCombatTargetComponent::UTNWKCombatTargetComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

FVector UTNWKCombatTargetComponent::GetFeet() const
{
    const AActor* Body = GetOwner();
    return Body ? Body->GetActorLocation() - FVector(0.0, 0.0, bOriginAtFeet ? 0.0f : Body->GetSimpleCollisionHalfHeight()) : FVector::ZeroVector;
}

void UTNWKCombatTargetComponent::OnRegister()
{
    Super::OnRegister();
    const UWorld* World = GetWorld();
    if (UTNWKCombatRegistry* Registry = World && World->IsGameWorld() ? World->GetSubsystem<UTNWKCombatRegistry>() : nullptr)
    {
        Registry->People.AddUnique(this);
    }
}

void UTNWKCombatTargetComponent::OnUnregister()
{
    const UWorld* World = GetWorld();
    if (UTNWKCombatRegistry* Registry = World ? World->GetSubsystem<UTNWKCombatRegistry>() : nullptr)
    {
        Registry->People.Remove(this);
    }
    Super::OnUnregister();
}

// ---------------------------------------------------------------------------------------------------------------
// The player

UTNWKCombatComponent::UTNWKCombatComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PostUpdateWork; // After the camera, so the shot goes where the picture shows.
}

UTNWKCombatTargetComponent* UTNWKCombatComponent::FindPerson(int32 Id) const
{
    const UWorld* World = GetWorld();
    const UTNWKCombatRegistry* Registry = World && Id != INDEX_NONE ? World->GetSubsystem<UTNWKCombatRegistry>() : nullptr;
    if (!Registry) { return nullptr; }
    for (const TWeakObjectPtr<UTNWKCombatTargetComponent>& Each : Registry->People)
    {
        UTNWKCombatTargetComponent* Person = Each.Get();
        if (Person && Person->CombatId == Id) { return Person; }
    }
    return nullptr;
}

void UTNWKCombatComponent::Restart(bool bHasWeapon, int32 LoadedRounds, int32 SpareRounds)
{
    Machine.Reset(bHasWeapon, LoadedRounds, SpareRounds);
    AimedAt = INDEX_NONE;
    const UWorld* World = GetWorld();
    if (const UTNWKCombatRegistry* Registry = World ? World->GetSubsystem<UTNWKCombatRegistry>() : nullptr)
    {
        for (const TWeakObjectPtr<UTNWKCombatTargetComponent>& Each : Registry->People)
        {
            if (UTNWKCombatTargetComponent* Person = Each.Get())
            {
                Person->CombatId = INDEX_NONE;
                Person->Push = FVector::ZeroVector;
                if (USceneComponent* Body = Person->GreyBoxBody.Get()) { Body->SetRelativeRotation(FRotator::ZeroRotator); }
                Person->OnPosture.Broadcast(ETNWKPosture::Standing, FVector::ZeroVector);
            }
        }
    }
}

bool UTNWKCombatComponent::FindSolid(const UWorld& World, const FVector& From, const FVector& To, FHitResult& OutHit, const AActor* Ignored)
{
    FCollisionResponseParams Things;
    Things.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);
    return World.LineTraceSingleByChannel(OutHit, From, To, ECC_Pawn, FCollisionQueryParams(SCENE_QUERY_STAT(TNWKFindSolid), false, Ignored), Things);
}

void UTNWKCombatComponent::SyncPeople(const FVector& Player, const FVector& Eye, const FVector& Look)
{
    bAwake = false;
    AimedAt = INDEX_NONE;
    LookScale = 1.0f;
    const UWorld* World = GetWorld();
    const UTNWKCombatRegistry* Registry = World ? World->GetSubsystem<UTNWKCombatRegistry>() : nullptr;
    if (!Registry) { return; }

    // Someone gone from the world is gone from the fight.
    for (int32 Index = Machine.GetTargets().Num() - 1; Index >= 0; --Index)
    {
        const int32 Id = Machine.GetTargets()[Index].Id;
        if (!FindPerson(Id)) { Machine.RemoveTarget(Id); }
    }

    // Whoever stands between the lens and the player is beside him, not in front of the weapon.
    const double PastPlayer = FVector::DotProduct(Player + FVector(0.0, 0.0, 130.0) - Eye, Look) - 10.0;
    double Nearest = TNWKCombatComponentPrivate::ShotRange;
    for (const TWeakObjectPtr<UTNWKCombatTargetComponent>& Each : Registry->People)
    {
        UTNWKCombatTargetComponent* Person = Each.Get();
        if (!Person || Person->GetOwner() == GetOwner()) { continue; }
        if (Person->CombatId == INDEX_NONE)
        {
            FTNWKCombatTarget Added;
            Added.PersonId = Person->PersonId;
            Added.Class = Person->VictimClass;
            Added.bArmed = Person->bArmed;
            Added.bChild = Person->bChild;
            Added.Resolve = Person->Resolve;
            Person->CombatId = Machine.AddTarget(Added);
        }
        FTNWKCombatTarget* Target = Machine.FindTarget(Person->CombatId);
        if (!Target) { continue; }
        if (!Person->GetOwner() || Person->GetOwner()->IsHidden())
        {
            Target->Location = FVector(1.0e8); // Not in this scene: nobody to fight, and no child to mind.
            continue;
        }
        Target->Location = Person->GetFeet();
        Target->bLow = Person->bLow;
        const double Away = FVector::Dist(Target->Location, Player);
        if (!Target->IsProtected() && Target->Posture != ETNWKPosture::Dead && Away < WakeRange) { bAwake = true; }
        if (Target->Posture == ETNWKPosture::Dead) { continue; }

        double Along = 0.0;
        const bool bUpright = Target->Posture != ETNWKPosture::Down;
        if (FTNWKCombatMachine::RayHit(Eye, Look, Target->Location, bUpright, Along, Target->bLow) != ETNWKHitZone::None && Along < Nearest && Along > PastPlayer)
        {
            Nearest = Along;
            AimedAt = Target->Id;
        }
        if (AimAssist != ETNWKAimAssist::Off && !Target->IsProtected() && !Target->HasGivenUp())
        {
            // The chest, always: there is nothing for a head to win.
            const FVector Chest = Target->Location + FVector(0.0, 0.0, !bUpright ? 25.0 : Target->bLow ? 78.0 : 125.0);
            const double Off = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct((Chest - Eye).GetSafeNormal(), Look), -1.0, 1.0)));
            if (Off < 4.0) { LookScale = FMath::Min(LookScale, AimAssist == ETNWKAimAssist::Low ? 0.75f : 0.55f); }
        }
    }
    if (Machine.GetStance() != ETNWKWeaponStance::Aimed) { LookScale = 1.0f; }

    // A wall in between: nobody is at gunpoint through a wall.
    if (AimedAt != INDEX_NONE)
    {
        // From beside the player on: what is between him and the lens is behind the weapon.
        FHitResult Hit;
        const double From = FMath::Clamp(PastPlayer, 0.0, Nearest);
        const double Reach = FMath::Max(From, Nearest - 30.0);
        if (Reach > From && FindSolid(*World, Eye + Look * From, Eye + Look * Reach, Hit, GetOwner())) { AimedAt = INDEX_NONE; }
    }
}

void UTNWKCombatComponent::ReadButtons(const ATNWKPlayerController& PlayerController, FTNWKCombatInput& Input) const
{
    const FTNWKPlayerInputFrame& Frame = PlayerController.GetLastInputFrame();
    const bool bRaised = Frame.bAimActive && bMayDraw;
    Input.bAim = bRaised;
    Input.bRunning = Frame.bRunActive && !Frame.Move.IsNearlyZero();
    Input.bFirePressed = bRaised && Frame.bFirePressed && !(bHoldFireAtProtected && IsOnProtected());
    Input.bHandsPressed = Frame.bHandsPressed || (!bRaised && Frame.bFirePressed);
    Input.bHandsDown = Frame.bHandsDown || Frame.bFireDown;
    Input.bWarnPressed = Frame.bWarnPressed;
    // Raising draws. Back puts it away while it is lowered; on the pad, Back while it is raised lets it go.
    const bool bOut = Machine.GetStance() == ETNWKWeaponStance::Lowered || Machine.GetStance() == ETNWKWeaponStance::Aimed;
    Input.bDrawPressed = (Frame.bDrawPressed && bMayDraw) || (Frame.bBackPressed && bOut && !bRaised);
    Input.bDropPressed = bMayDrop && bRaised && Frame.bBackPressed;
    // One button, two uses: the man in reach first, the empty chambers otherwise.
    const bool bTakeIt = Machine.FindFor(ETNWKCombatMove::Disarm, Input.Player, Input.Forward) != INDEX_NONE;
    Input.bDisarmPressed = Frame.bAdjustPressed && bTakeIt;
    Input.bReloadPressed = Frame.bAdjustPressed && !bTakeIt && bMayLoad;
    Input.bNoLoading = !bMayLoad;
    // The same for the primary button: a prompt already up for something else has it.
    const UGameInstance* Game = PlayerController.GetGameInstance();
    const UTNWKPlayHudSubsystem* Hud = Game ? Game->GetSubsystem<UTNWKPlayHudSubsystem>() : nullptr;
    const bool bTaken = Hud && Hud->GetPrompt().IsSet() && Hud->GetPrompt()->Button == ETNWKPromptButton::Primary && !(bMyPrompt && Hud->GetPrompt()->Verb.EqualTo(MyVerb));
    Input.bRestrainPressed = bMayTie && !bTaken && Frame.bPrimaryPressed;
    Input.bRestrainDown = bMayTie && !bTaken && Frame.bPrimaryDown;
}

void UTNWKCombatComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    const ATNWKPlayerCharacter* Character = Cast<ATNWKPlayerCharacter>(GetOwner());
    const ATNWKPlayerController* PlayerController = Character ? Cast<ATNWKPlayerController>(Character->GetController()) : nullptr;
    if (!PlayerController) { return; }
    CheckTime();

    FVector Eye = FVector::ZeroVector;
    FRotator Facing = FRotator::ZeroRotator;
    PlayerController->GetPlayerViewPoint(Eye, Facing);
    const UGameInstance* Game = Character->GetGameInstance();
    const UTNWKPlayHudSubsystem* Hud = Game ? Game->GetSubsystem<UTNWKPlayHudSubsystem>() : nullptr;
    if (Hud && Hud->IsMenuOpen()) { return; } // Paused: nobody gets up, gives up or lets go meanwhile.
    const FVector Look = Facing.Vector();
    const FVector Feet = Character->GetActorLocation() - FVector(0.0, 0.0, Character->GetSimpleCollisionHalfHeight());
    SyncPeople(Feet, Eye, Look);

    const bool bRides = Character->IsMounted();
    const bool bCanAct = bEnabled && (bAwake || bWithoutFight) && PlayerController->HasGameplayControl() && (!bRides || (bFromSaddle && Character->GetHorse()));

    FTNWKCombatInput Input;
    Input.DeltaSeconds = DeltaTime;
    Input.Player = Feet;
    Input.Forward = Look;
    Input.AimedAt = AimedAt;
    if (bCanAct) { ReadButtons(*PlayerController, Input); }
    if (bCanAct && bRides)
    {
        // The reins are in the other hand.
        Input.bFirePressed = (Input.bFirePressed || (Input.bAim && bSaddleFire)) && !(bHoldFireAtProtected && IsOnProtected());
        Input.bHandsPressed = Input.bHandsDown = Input.bDisarmPressed = Input.bRestrainPressed = Input.bRestrainDown = false;
    }
    bSaddleFire = false;
    if ((!bCanAct || !bMayDraw) && Machine.GetStance() != ETNWKWeaponStance::Holstered) { Input.bDrawPressed = true; } // The weapon goes away with the fight.

    const FTNWKHoldSettings Hold = Character->GetHoldSettings();
    Machine.Settings.HoldSeconds = Hold.HoldSeconds;
    Machine.Settings.bToggleHolds = Hold.bToggle;
    Machine.Step(Input);
    for (int32 Index = 0; Index < Machine.Events.Num(); ++Index)
    {
        if (Machine.Events[Index].Kind == ETNWKCombatEventKind::ShotFired)
        {
            Shoot(Eye, Look);
            break; // One round a frame at most.
        }
    }
    Deliver();
    MoveBodies(DeltaTime, Feet, Look);
    ShowPrompt(Feet, Look);
}

void UTNWKCombatComponent::Shoot(const FVector& Eye, const FVector& Look)
{
    // SyncPeople found whom the reticle is on this frame, with nothing in between.
    const FTNWKCombatTarget* Target = Machine.FindTarget(AimedAt);
    if (!Target) { return; }
    double Along = 0.0;
    const ETNWKHitZone Where = FTNWKCombatMachine::RayHit(Eye, Look, Target->Location, Target->Posture != ETNWKPosture::Down, Along, Target->bLow);
    Machine.ResolveShot(AimedAt, Where);
}

void UTNWKCombatComponent::Deliver()
{
    // A listener may restart the mission, which empties the machine: work from a copy that keeps its memory.
    Delivering.Reset();
    Delivering.Append(Machine.Events);
    Machine.Events.Reset();
    for (const FTNWKCombatEvent& Event : Delivering)
    {
        if (Event.Kind == ETNWKCombatEventKind::Conduct || Event.Kind == ETNWKCombatEventKind::ProtectedHarm)
        {
            Record(Event);
        }
        else if (UTNWKCombatTargetComponent* Person = FindPerson(Event.Target))
        {
            if (Event.Kind == ETNWKCombatEventKind::PostureChanged)
            {
                const bool bLying = Event.Posture == ETNWKPosture::Down || Event.Posture == ETNWKPosture::Dead;
                if (USceneComponent* Body = Person->GreyBoxBody.Get()) { Body->SetRelativeRotation(FRotator(bLying ? 85.0 : 0.0, 0.0, 0.0)); }
                Person->OnPosture.Broadcast(Event.Posture, Event.Direction);
            }
            else if (Event.Kind == ETNWKCombatEventKind::MoveLanded && Event.Move != ETNWKCombatMove::Intimidate)
            {
                const float Speed = Event.Move == ETNWKCombatMove::Shove ? TNWKCombatComponentPrivate::ShovePush : Event.Move == ETNWKCombatMove::Tackle ? TNWKCombatComponentPrivate::TacklePush : 0.0f;
                Person->Push = Event.Direction * Speed;
            }
        }
        OnCombatEvent.Broadcast(Event);
    }
}

void UTNWKCombatComponent::Record(const FTNWKCombatEvent& Event)
{
    FTNWKConductReport Report;
    // Harming someone the story protects is told to the runtime as an assault; it records nothing and asks for a restart.
    Report.Act = Event.Kind == ETNWKCombatEventKind::ProtectedHarm ? FName(TEXT("assault")) : Event.Act;
    Report.VictimClass = Event.VictimClass;
    Report.Zone = Zone;
    if (const UTNWKCombatTargetComponent* Person = FindPerson(Event.Target))
    {
        Report.VictimId = Person->PersonId;
        if (FindWitnesses) { FindWitnesses(Person->GetFeet(), Report.Witnesses); }
    }
    if (ReportConduct)
    {
        ReportConduct(Report);
        return;
    }
    const AActor* Body = GetOwner();
    const UGameInstance* Game = Body ? Body->GetGameInstance() : nullptr;
    UTNWKMissionDirector* Missions = Game ? Game->GetSubsystem<UTNWKMissionDirector>() : nullptr;
    if (!Missions) { return; }
    const FTNWKConductResult Result = Missions->ReportConduct(Report);
    if (Result.bFail && Missions->GetActiveMission().IsNone())
    {
        // In a mission its director has already restarted. Between missions it is the last safe place.
        if (UTNWKFreeRoamDirector* Roam = Game->GetSubsystem<UTNWKFreeRoamDirector>()) { Roam->ReturnToSafe(); }
    }
    else if (!Result.bFail && !Result.Result.bOk)
    {
        UE_LOG(LogTNWKCombat, Warning, TEXT("%s against %s was not recorded: %s"), *Report.Act.ToString(), *Report.VictimClass.ToString(), *Result.Result.Message);
    }
}

void UTNWKCombatComponent::MoveBodies(float DeltaSeconds, const FVector& Player, const FVector& Look)
{
    const UWorld* World = GetWorld();
    const UTNWKCombatRegistry* Registry = World && bAwake ? World->GetSubsystem<UTNWKCombatRegistry>() : nullptr;
    if (!Registry) { return; }
    for (const TWeakObjectPtr<UTNWKCombatTargetComponent>& Each : Registry->People)
    {
        UTNWKCombatTargetComponent* Person = Each.Get();
        AActor* Body = Person && Person->bMoveOwner ? Person->GetOwner() : nullptr;
        const FTNWKCombatTarget* Target = Body ? Machine.FindTarget(Person->CombatId) : nullptr;
        if (!Target || Target->IsProtected()) { continue; }
        if (Target->Posture == ETNWKPosture::Held)
        {
            const FVector Want = Player + Look.GetSafeNormal2D() * TNWKCombatComponentPrivate::ArmsLength;
            FVector Step = (Want - Target->Location) * FMath::Min(1.0, 8.0 * DeltaSeconds);
            Step.Z = 0.0;
            Body->AddActorWorldOffset(Step, true);
        }
        else if (!Person->Push.IsNearlyZero(5.0))
        {
            Body->AddActorWorldOffset(Person->Push * DeltaSeconds, true);
            Person->Push *= FMath::Exp(-5.0 * DeltaSeconds);
        }
    }
}

void UTNWKCombatComponent::ShowPrompt(const FVector& Player, const FVector& Look)
{
    const AActor* Body = GetOwner();
    const UGameInstance* Game = Body ? Body->GetGameInstance() : nullptr;
    UTNWKPlayHudSubsystem* Hud = Game ? Game->GetSubsystem<UTNWKPlayHudSubsystem>() : nullptr;
    if (!Hud || (!bAwake && !bMyPrompt)) { return; }
    const TOptional<FTNWKPlayPrompt>& Up = Hud->GetPrompt();
    if (Up.IsSet() && !(bMyPrompt && Up->Verb.EqualTo(MyVerb)))
    {
        bMyPrompt = false;
        return;
    }
    FTNWKPlayPrompt Next;
    if (bAwake && bEnabled)
    {
        const bool bTying = Machine.GetMove() == ETNWKCombatMove::Restrain && Machine.GetPhase() == ETNWKMovePhase::Anticipation;
        if (bMayTie && (bTying || Machine.FindFor(ETNWKCombatMove::Restrain, Player, Look) != INDEX_NONE))
        {
            Next.Verb = LOCTEXT("TieHands", "Tie his hands");
            Next.Button = ETNWKPromptButton::Primary;
            Next.bHold = true;
            Next.Progress = bTying ? Machine.GetProgress() : 0.0f;
        }
        else if (Machine.FindFor(ETNWKCombatMove::Disarm, Player, Look) != INDEX_NONE)
        {
            Next.Verb = LOCTEXT("TakeGun", "Take his gun");
            Next.Button = ETNWKPromptButton::Adjust;
        }
    }
    if (Next.Verb.IsEmpty())
    {
        if (bMyPrompt) { Hud->ClearPrompt(); }
        bMyPrompt = false;
        return;
    }
    Hud->SetPrompt(Next);
    MyVerb = Next.Verb;
    bMyPrompt = true;
}

void UTNWKCombatComponent::CheckTime()
{
    UWorld* World = GetWorld();
    AWorldSettings* Settings = World ? World->GetWorldSettings() : nullptr;
    const AActor* Body = GetOwner();
    // Faster than life is only ever a test in a hurry; slower is what the game never does.
    if (!Settings || !Body || FTNWKTimeGuard::IsRealTime(FMath::Min(Settings->TimeDilation, 1.0f), FMath::Min(Body->CustomTimeDilation, 1.0f))) { return; }
#if UE_BUILD_SHIPPING
    Settings->SetTimeDilation(1.0f);
    GetOwner()->CustomTimeDilation = 1.0f;
#else
    if (!bTimeWarned)
    {
        bTimeWarned = true;
        UE_LOG(LogTNWKCombat, Error, TEXT("Time is running at %.2f, the player at %.2f. There is no slow motion in this game (DESIGN.md, D-CH-13)."), Settings->TimeDilation, Body->CustomTimeDilation);
    }
#endif
}

#undef LOCTEXT_NAMESPACE
