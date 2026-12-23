// Staging for the combat kit in the early playable. See TNWKOpeningFight.h.

#include "Opening/TNWKOpeningFight.h"

#include "Camera/PlayerCameraManager.h"
#include "Combat/TNWKCombatComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Cover/TNWKCoverSubsystem.h"
#include "Behaviour/TNWKHorseSenses.h"
#include "Horse/TNWKHorse.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "FreeRoam/TNWKFreeRoamDirector.h"
#include "FrontEnd/TNWKFrontEndSubsystem.h"
#include "GameFramework/HUD.h"
#include "Opening/TNWKGreybox.h"
#include "Opening/TNWKOpeningDirector.h"
#include "Opening/TNWKOpeningPlaces.h"
#include "Opening/TNWKOpeningSound.h"
#include "Play/TNWKPlayHudSubsystem.h"
#include "Player/TNWKFocusTargetComponent.h"
#include "Player/TNWKGameplayCameraComponent.h"
#include "Player/TNWKInteractionFocusComponent.h"
#include "Player/TNWKPlayerCharacter.h"
#include "Player/TNWKPlayerController.h"
#include "Script/TNWKMissionDirector.h"
#include "Materials/MaterialInterface.h"
#include "Subtitles/TNWKSubtitleLayout.h"
#include "UObject/ConstructorHelpers.h"
#include "Subtitles/TNWKSubtitleSubsystem.h"
#include "TNWKInputActionRegistry.h"
#include "TNWKInputGlyphs.h"
#include "TNWKInputSubsystem.h"
#include "Wildlife/TNWKWildlifeDirector.h"
#include "Wiring/TNWKInputBindingList.h"

#define LOCTEXT_NAMESPACE "TNWKOpeningFight"

namespace TNWKFightStage
{
    const FName RoadMen[2] = { TEXT("road_man"), TEXT("road_man_2") };
    const FName Guard(TEXT("guard"));
    const FName Protected(TEXT("resident"));
    /** The corral's south rail: Mercy and everyone in it are the other way. */
    const FVector Rail(-3690, -2600, 0);
    constexpr double RailTop = 122.0;
    constexpr int32 NumBottles = 5;
    const double BottleX[NumBottles] = { -290.0, -205.0, -8.0, 95.0, 290.0 };
    constexpr float GivenResolve = 0.6f;

    FVector Eased(const FVector& From, const FVector& To, float DeltaSeconds, float Speed) { return FMath::VInterpTo(From, To, DeltaSeconds, Speed); }
}

ATNWKOpeningFight::ATNWKOpeningFight()
{
    // The director calls Follow, so the two never argue about who went first. Tick only has the last word on how Amos crouches.
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PostUpdateWork;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    RootComponent->SetMobility(EComponentMobility::Movable);
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Card(TEXT("/Engine/EngineMaterials/Widget3DPassThrough_Translucent.Widget3DPassThrough_Translucent"));
    SmokeCard = Card.Object; // Held from here, so that a packaged build has it.
}

// ---------------------------------------------------------------------------------------------------------------
// Setup

void ATNWKOpeningFight::Setup(ATNWKOpeningDirector& InDirector)
{
    using namespace TNWKGreybox;
    Director = &InDirector;
    ATNWKPlayerCharacter* Amos = Director->Player();
    if (!Amos || !Director->PlayerFigure) { return; }
    Combat = NewObject<UTNWKCombatComponent>(Amos);
    Combat->bHoldFireAtProtected = true; // Nobody is yanked back to a checkpoint for a slip of the finger: the trigger is dead.
    Combat->bEnabled = false;
    Combat->RegisterComponent();
    Combat->OnCombatEvent.AddUObject(this, &ATNWKOpeningFight::HandleCombat);

    for (const TPair<FName, TObjectPtr<ATNWKGreyboxPerson>>& Each : Director->People) { Enlist(Each.Key, TNWKFightStage::Protected, false, 1.0f); }
    BuildRevolver();
    BuildLongGun();
    // Pale, small, a twentieth of a second and lighting nothing: fire's colour and fire's light are the Fire System's.
    UMaterialInterface* const Pale = GlowMaterial(FLinearColor(0.93f, 0.93f, 0.88f), 1.6f);
    for (int32 Index = 0; Index < 4; ++Index)
    {
        UStaticMeshComponent* Glow = Add(*this, RootComponent, EShape::Sphere, FVector::ZeroVector, FVector(15, 3.6, 3.6), Paper);
        Glow->SetMaterial(0, Pale);
        Glow->SetHiddenInGame(true);
        MuzzleGlow.Add(Glow);
        FlashFor.Add(0.0f);
    }
    Dust = Add(*this, RootComponent, EShape::Sphere, FVector::ZeroVector, FVector(16, 16, 10), Road);
    Dust->SetCastShadow(false);
    Dust->SetHiddenInGame(true);
    SetupPractice();
}

ATNWKGreyboxPerson* ATNWKOpeningFight::PersonOf(FName Who) const { return Director->Person(Who); }

void ATNWKOpeningFight::Enlist(FName Who, FName VictimClass, bool bArmed, float Resolve)
{
    ATNWKGreyboxPerson* Someone = PersonOf(Who);
    if (!Someone) { return; }
    if (TObjectPtr<UTNWKCombatTargetComponent>* Old = Parts.Find(Who); Old && *Old) { (*Old)->DestroyComponent(); }
    UTNWKCombatTargetComponent* Part = NewObject<UTNWKCombatTargetComponent>(Someone);
    Part->VictimClass = VictimClass;
    Part->bArmed = bArmed;
    Part->Resolve = Resolve;
    Part->bChild = Who == FName(TEXT("archie"));
    Part->bOriginAtFeet = true;
    Part->RegisterComponent();
    Parts.Add(Who, Part);
}

int32 ATNWKOpeningFight::IdOf(FName Who) const
{
    const TObjectPtr<UTNWKCombatTargetComponent>* Part = Parts.Find(Who);
    return Part && *Part ? (*Part)->GetCombatId() : INDEX_NONE;
}

const FTNWKCombatTarget* ATNWKOpeningFight::TargetOf(FName Who) const { return Combat ? Combat->GetMachine().FindTarget(IdOf(Who)) : nullptr; }

ETNWKPosture ATNWKOpeningFight::GetPosture(FName Who) const
{
    const FTNWKCombatTarget* Target = TargetOf(Who);
    return Target ? Target->Posture : ETNWKPosture::Standing;
}

bool ATNWKOpeningFight::IsStillFighting(FName Who) const
{
    const FTNWKCombatTarget* Target = TargetOf(Who);
    return Target && !Target->IsProtected() && Target->IsFighting();
}

void ATNWKOpeningFight::BuildRevolver()
{
    using namespace TNWKGreybox;
    AActor& Amos = *Director->Player();
    Revolver = NewObject<USceneComponent>(&Amos, TEXT("TEMP_Revolver"));
    Revolver->SetMobility(EComponentMobility::Movable);
    Revolver->SetupAttachment(Director->PlayerFigure->GetTrunk());
    Revolver->RegisterComponent();
    // The barrel runs down -Z, the way the forearm does; +X is up when the arm is level.
    const auto Part = [this, &Amos](EShape Shape, const FVector& At, const FVector& Size, const FLinearColor& Colour, const FRotator& Turn = FRotator::ZeroRotator)
    {
        TNWKGreybox::Add(Amos, Revolver, Shape, At, Size, Colour, Turn);
    };
    const FLinearColor Steel(0.045f, 0.047f, 0.052f);
    Part(EShape::Cylinder, FVector(4.6, 0, -13), FVector(2.0, 2.0, 18), Steel);
    Part(EShape::Cylinder, FVector(2.6, 0, -11), FVector(1.2, 1.2, 13), Steel);
    Part(EShape::Cube, FVector(3.0, 0, -1.5), FVector(5.0, 2.0, 7.5), Steel);
    Part(EShape::Cylinder, FVector(3.2, 0, -2.2), FVector(4.6, 4.6, 5.0), Steel * 1.25f);
    Part(EShape::Cube, FVector(5.6, 0, 3.0), FVector(3.0, 1.0, 1.6), Steel);
    Part(EShape::Cube, FVector(6.0, 0, -21), FVector(1.6, 0.5, 1.4), Steel);
    Part(EShape::Cube, FVector(-2.0, 0, 3.0), FVector(7.0, 2.6, 3.6), DarkWood * 0.9f, FRotator(-16, 0, 0));
    Revolver->SetHiddenInGame(true, true);
}

void ATNWKOpeningFight::BuildLongGun()
{
    using namespace TNWKGreybox;
    // Held at its wrist; the barrels run along +X.
    LongGun = GetWorld()->SpawnActor<ATNWKGreyboxSet>();
    const FLinearColor Steel(0.045f, 0.047f, 0.052f);
    for (const double Side : { -1.3, 1.3 }) { LongGun->Add(EShape::Cylinder, FVector(46, Side, 2.5), FVector(2.4, 2.4, 70), Steel, FRotator(90, 0, 0)); }
    LongGun->Add(EShape::Cube, FVector(30, 0, 0), FVector(26, 3.4, 3.2), DarkWood * 0.9f);
    LongGun->Add(EShape::Cube, FVector(7, 0, 0.5), FVector(16, 3.4, 5.5), Steel);
    LongGun->Add(EShape::Cube, FVector(-17, 0, -4.5), FVector(34, 3.6, 8.5), DarkWood * 0.9f, FRotator(10, 0, 0));
    LongGun->SetActorHiddenInGame(true);
}

// ---------------------------------------------------------------------------------------------------------------
// When there is a weapon at all

void ATNWKOpeningFight::StandDown()
{
    for (const TPair<FName, TObjectPtr<ATNWKGreyboxPerson>>& Each : Director->People)
    {
        const FTNWKCombatTarget* Target = TargetOf(Each.Key);
        if (Target && Target->Class != TNWKFightStage::Protected) { Enlist(Each.Key, TNWKFightStage::Protected, false, 1.0f); }
        if (FHeld* How = Held.Find(Each.Key); How && How->bTouched)
        {
            Each.Value->GetFigure()->SetHands({}, {});
            Each.Value->GetFigure()->SetRelativeRotation(FRotator::ZeroRotator);
            if (!Each.Value->IsOnHorse() && !Each.Value->IsSeated()) { Each.Value->GetFigure()->SetPose(ETNWKGreyPose::Stand); }
            if (!Each.Value->IsOnHorse()) { Each.Value->GetFigure()->SetRelativeLocation(FVector(-8, 0, 0)); }
        }
    }
    ClearGang();
    Held.Reset();
    Ducks.Reset();
    Mine = FHeld();
    Director->PlayerFigure->SetHands({}, {});
    Director->PlayerFigure->SetRelativeRotation(FRotator::ZeroRotator);
    Director->PlayerFigure->SetRelativeLocation(FVector(0, 0, -88));
    Foes.Reset();
    Combat->Restart();
    LongGun->SetActorHiddenInGame(true);
    bGunLies = false;
    bLost = false;
    Kick = LandedFor = Climb = Fall = Dim = Sting = 0.0f;
    bAmosLow = bDriverMinds = false;
    ClearBottles();
    LineFor = 0.0f;
}

/** Holstered unless this is a place and a moment for it. Never at supper, in the memory, under a cover, in talk or in a menu. */
void ATNWKOpeningFight::Permit()
{
    const ATNWKPlayerCharacter* Amos = Director->Player();
    const FVector At = Director->PlayerLocation();
    const bool bIndoors = FMath::Abs(At.X) < 420.0 && FMath::Abs(At.Y - 1200.0) < 340.0;
    // Mission stages that let a weapon out are named here, one by one.
    const bool bStage = Director->bGunAllowed || (Director->RunningMission == TEXT("C1_01") && Director->RunningStage == TEXT("stop_coach"));
    bGunFits = Director->Lead == FName(TEXT("amos")) && ((Director->bRoaming && Director->RunningMission.IsNone() && !bIndoors) || bStage || Mode == EMode::Guns);

    const UTNWKFreeRoamDirector* Roam = Director->Roam.Get();
    const bool bBusy = Director->bPlayerSeated || Director->bCarrying || (Roam && (!Roam->GetActiveActivity().IsNone() || !Roam->GetCarrying().IsNone()));
    // In a gunfight people shout over it; anywhere else he puts it away to talk.
    const bool bTalking = Mode != EMode::Guns && (!Director->ChatWith.IsNone() || Director->IsTalking(Director->LatestTalk) || Director->Subtitles->IsChoiceOpen());
    const bool bFree = Director->bHasControl && Director->CoverApi->GetPhase() == ETNWKCoverPhase::Clear && !Director->Hud->IsMenuOpen() && !Director->FrontEnd->IsOpen()
        && !Director->IsReading() && !bBusy && !bTalking && !bLost && Amos && (!Amos->IsMounted() || Amos->GetHorse());
    Combat->bEnabled = bFree && (bGunFits || Mode != EMode::None);
    Combat->bMayDraw = bGunFits && Mode != EMode::Road;
    Combat->bWithoutFight = Combat->bMayDraw;
    Combat->bMayTie = Mode != EMode::Road; // These two are only wanted off the road.
    Combat->bFromSaddle = true;
    const ATNWKHorse* Under = Amos ? Amos->GetHorse() : nullptr;
    Combat->bMayLoad = !Under || Under->GetVelocity().Size2D() < 520.0; // Not at a gallop.
    if (const UTNWKInputSubsystem* Layer = Under ? UTNWKInputSubsystem::Get(Director->Controller()) : nullptr)
    {
        // The riding map has no Fire of its own: the key it has on foot is asked for directly.
        for (const FKey& Each : FTNWKInputBindingList::AllKeysOf(Layer->GetBindings(), ETNWKInputAction::Fire)) { Combat->bSaddleFire |= Director->Controller()->WasInputKeyJustPressed(Each); }
    }

    const FTNWKPlayerInputFrame& Input = Director->Input();
    if (Combat->bEnabled && Combat->bMayDraw && (Input.bAimActive || Input.bDrawPressed) && Combat->GetMachine().IsPeaceKept(At))
    {
        Say(LOCTEXT("NearArchie", "Not with Archie so near."), 1.6f);
    }
    if (ATNWKPlayerController* PC = Director->Controller()) { PC->SetStickLookScale(Combat->GetLookScale()); }
    if (Mode == EMode::Road && Amos) { Amos->GetGameplayCamera()->SetModeActive(ETNWKCameraMode::Aim, false); } // The raise button is a guard here; the view stays wide enough for two men.
}

void ATNWKOpeningFight::Follow(float DeltaSeconds)
{
    if (!Combat || !Director->Player()) { return; }
    const bool bCovered = Director->CoverApi->IsCovered();
    if (bCovered && !bWasCovered) { StandDown(); }
    bWasCovered = bCovered;
    if (Mode != EMode::None && !Director->bScuffling) { Mode = EMode::None; } // Its steps were dropped.
    Permit();
    WatchCover(DeltaSeconds);
    if (Mode == EMode::Guns && !bLost) { StepGang(DeltaSeconds); }
    else if (Mode != EMode::None && !bLost) { StepFoes(DeltaSeconds); }
    PosePeople(DeltaSeconds);
    PoseGang(DeltaSeconds);
    PoseGuardsGun(DeltaSeconds);
    PoseAmos(DeltaSeconds);
    TickPractice(DeltaSeconds);

    TickShots(DeltaSeconds);
    if (DustFor > 0.0f && (DustFor -= DeltaSeconds) <= 0.0f) { Dust->SetHiddenInGame(true); }
    LineFor = FMath::Max(0.0f, LineFor - DeltaSeconds);
    LandedFor = FMath::Max(0.0f, LandedFor - DeltaSeconds);
    Kick = FMath::FInterpTo(Kick, 0.0f, DeltaSeconds, 9.0f);
}

// ---------------------------------------------------------------------------------------------------------------
// The other side

void ATNWKOpeningFight::StepFoes(float DeltaSeconds)
{
    using namespace TNWKFightStage;
    FTNWKCombatMachine& Machine = Combat->GetMachine();
    TArray<FName, TInlineAllocator<2>> Row;
    if (Mode == EMode::Road) { Row = { RoadMen[0], RoadMen[1] }; }
    else { Row = { Guard }; }
    for (const FName Who : Row)
    {
        const int32 Id = IdOf(Who);
        const FTNWKCombatTarget* Target = Machine.FindTarget(Id);
        if (Target && !Target->IsProtected() && !Foes.Find(Id)) { Foes.Add(Id, Mode == EMode::Road ? ETNWKFoeKind::Fists : ETNWKFoeKind::LongGun); }
    }
    // Nobody swings at a man who is reading a menu, or before the cover is gone.
    if (Director->bHasControl && Director->CoverApi->GetPhase() == ETNWKCoverPhase::Clear)
    {
        FTNWKFoeInput Input;
        Input.DeltaSeconds = DeltaSeconds;
        Input.Player = Director->Player()->GetActorLocation() - FVector(0, 0, 88);
        Input.Facing = Director->Player()->GetActorForwardVector();
        if (Mode == EMode::Guard)
        {
            const ATNWKGreyboxPerson* Man = PersonOf(Guard);
            FHitResult Wall;
            Input.bSheltered = UTNWKCombatComponent::FindSolid(*GetWorld(), Man->GetActorLocation() + FVector(0, 0, 140), Director->Player()->GetActorLocation() + FVector(0, 0, 25), Wall, Director->Player());
        }
        Input.bGuardUp = Mode == EMode::Road && Director->Input().bAimActive && Machine.GetMove() == ETNWKCombatMove::None;
        Foes.Step(Machine, Input);
    }
    UTNWKOpeningSound* Sound = Director->Sound;
    const FVector Here = Director->PlayerLocation() + FVector(0, 0, 50);
    const TArray<FTNWKFoeEvent> Happened = MoveTemp(Foes.Events);
    Foes.Events.Reset();
    for (const FTNWKFoeEvent& Event : Happened)
    {
        switch (Event.Kind)
        {
        case ETNWKFoeEventKind::BlowBegan:
            // A boot set down hard: he can be heard starting it.
            if (const ATNWKGreyboxPerson* Man = Row.ContainsByPredicate([this, &Event](FName Who) { return IdOf(Who) == Event.TargetId; }) ? PersonOf(*Row.FindByPredicate([this, &Event](FName Who) { return IdOf(Who) == Event.TargetId; })) : nullptr)
            {
                Sound->PlayAt(ETNWKSynthSound::StepDirt, Man->GetActorLocation(), 1.0f, 0.7f);
                Sound->PlayAt(ETNWKSynthSound::Scrape, Man->GetActorLocation(), 0.35f, 1.7f);
            }
            break;
        case ETNWKFoeEventKind::BlowLanded:
            Mine.Reel = 1.0f;
            Sting = 0.8f;
            ++Blows.Y;
            Sound->PlayAt(ETNWKSynthSound::Hoof, Here, 0.8f, 0.7f);
            Rumble(0.7f, 0.18f);
            break;
        case ETNWKFoeEventKind::BlowBlocked:
            Mine.Reel = 0.3f;
            LandedFor = 0.0f;
            ++Blows.X;
            Sound->PlayAt(ETNWKSynthSound::StepDirt, Here, 0.9f, 0.8f);
            Rumble(0.3f, 0.1f);
            break;
        case ETNWKFoeEventKind::BlowMissed:
            Sound->PlayAt(ETNWKSynthSound::Paper, Here, 0.2f, 0.7f);
            break;
        case ETNWKFoeEventKind::ReachBegan:
            Director->Caption(LOCTEXT("GuardReaches", "[The guard reaches for his shotgun.]"), 3.0f);
            break;
        case ETNWKFoeEventKind::ShotWide:
        case ETNWKFoeEventKind::ShotStruck:
            Flash(GunNow.TransformPosition(FVector(86, 0, 2.5)), GunNow.GetUnitAxis(EAxis::X));
            Sound->PlayAt(ETNWKSynthSound::Shot, GunNow.GetLocation(), 1.0f, 0.8f);
            Rumble(Event.Kind == ETNWKFoeEventKind::ShotStruck ? 1.0f : 0.4f, 0.25f);
            break;
        case ETNWKFoeEventKind::PlayerDown:
            Sound->PlayAt(ETNWKSynthSound::Hoof, Here, 0.9f, 0.55f);
            Lose(Director->RunningMission);
            return;
        default:
            break;
        }
    }
    if (Mode == EMode::Road) { MoveRoadMen(DeltaSeconds); }
}

void ATNWKOpeningFight::MoveRoadMen(float DeltaSeconds)
{
    using namespace TNWKFightStage;
    const FVector Amos(Director->PlayerLocation().X, Director->PlayerLocation().Y, 0);
    // It never goes on for ever: past a minute they tire of it, and a man who has walked off has won.
    RoadFor += DeltaSeconds;
    const bool bLeft = FVector::Dist2D(Amos, FTNWKOpeningPlaces::Road + FVector(0, FTNWKOpeningPlaces::LogY, 0)) > 4500.0;
    for (int32 Index = 0; Index < 2; ++Index)
    {
        if (!bRan[Index] && (RoadFor > 60.0f || bLeft)) { Combat->GetMachine().Shake(IdOf(RoadMen[Index]), (bLeft ? 0.6f : 0.05f) * DeltaSeconds); }
        ATNWKGreyboxPerson* Man = PersonOf(RoadMen[Index]);
        const FTNWKCombatTarget* Target = TargetOf(RoadMen[Index]);
        if (bRan[Index] || !Man || !Target) { continue; }
        if (Target->Posture != ETNWKPosture::Standing)
        {
            Man->StandStill();
            if (Target->HasGivenUp() && (UpFor[Index] += DeltaSeconds) > 0.9f)
            {
                // He has had enough. Nobody can touch him now, and he goes.
                bRan[Index] = true;
                Enlist(RoadMen[Index], Protected, false, 1.0f);
                const FVector Log = FTNWKOpeningPlaces::Road + FVector(0, FTNWKOpeningPlaces::LogY, 0);
                Man->LookAt(nullptr);
                Man->WalkTo(Log + (Index == 0 ? FVector(3600, 900, 0) : FVector(3900, 300, 0)), Index == 0 ? 430.0f : 460.0f);
            }
            continue;
        }
        Man->LookAt(Director->Player());
        const FTNWKFoe* Foe = Foes.Find(Target->Id);
        if (!Foe || Foe->Act != ETNWKFoeAct::Closing)
        {
            Man->StandStill();
            continue;
        }
        // The one whose turn it is comes in; the other keeps off to his own side.
        const FVector Away = (Man->GetActorLocation() - Amos).GetSafeNormal2D();
        const bool bTurn = Foes.GetTurn() == Target->Id;
        const FVector Want = Amos + Away * (bTurn ? 104.0 : 215.0) + (bTurn ? FVector::ZeroVector : FVector(Index == 0 ? -60.0 : 60.0, 0, 0));
        if (FVector::Dist2D(Want, Man->GetActorLocation()) > (bTurn ? 14.0 : 45.0)) { Man->WalkTo(FVector(Want.X, Want.Y, 0), bTurn ? 150.0f : 95.0f); }
        else { Man->StandStill(); }
    }
}

void ATNWKOpeningFight::Lose(FName Mission, FName Condition)
{
    if (bLost) { return; }
    bLost = true;
    LostIn = Mission;
    Director->Player()->LocomotionIntentHandler.BindLambda([](const FTNWKLocomotionIntent&) {}); // Down: his legs don't answer. ClearSteps lets go.
    if (!Director->Missions->RaiseFailure(Condition)) { Director->Problem(TEXT("Amos went down and the mission did not start again")); }
}

FText ATNWKOpeningFight::RestartLine(const FText& Otherwise)
{
    if (LostIn.IsNone()) { return Otherwise; }
    if (bLostToGuns)
    {
        bLostToGuns = false;
        LostIn = NAME_None;
        return LOCTEXT("LostGuns", "Too many guns, and nothing to stand behind. Back to before the shooting.");
    }
    const bool bRoad = LostIn == TEXT("P02");
    LostIn = NAME_None;
    return bRoad ? LOCTEXT("LostRoad", "They put you on your back in the road. Again, before the log.") : LOCTEXT("LostCoach", "The guard's shot found you. Back to the pass, before the coach came.");
}

FTNWKOpeningStep ATNWKOpeningFight::RoadFight(const FText& Objective)
{
    FTNWKOpeningStep Step;
    Step.Objective = Objective;
    Step.Begin = [this]()
    {
        Director->bScuffling = true;
        Mode = EMode::Road;
        Foes.Reset();
        Blows = FIntPoint::ZeroValue;
        RoadFor = 0.0f;
        for (int32 Index = 0; Index < 2; ++Index)
        {
            bRan[Index] = false;
            UpFor[Index] = 0.0f;
            Enlist(TNWKFightStage::RoadMen[Index], TEXT("hostile"), false, TNWKFightStage::GivenResolve);
        }
    };
    Step.Tick = [this](float)
    {
        if (bRan[0] && bRan[1])
        {
            Mode = EMode::None;
            Director->bScuffling = false;
            return true;
        }
        // An automated run goes for whoever is nearest and shoves.
        const FVector Here = Director->PlayerLocation();
        const ATNWKGreyboxPerson* Nearest = nullptr;
        for (int32 Index = 0; Index < 2; ++Index)
        {
            const FTNWKCombatTarget* Target = TargetOf(TNWKFightStage::RoadMen[Index]);
            const ATNWKGreyboxPerson* Man = PersonOf(TNWKFightStage::RoadMen[Index]);
            if (bRan[Index] || !Target || Target->HasGivenUp()) { continue; }
            if (!Nearest || FVector::Dist2D(Man->GetActorLocation(), Here) < FVector::Dist2D(Nearest->GetActorLocation(), Here)) { Nearest = Man; }
        }
        if (Nearest)
        {
            Director->Goal.MoveTo = Nearest->GetActorLocation();
            Director->Goal.StopWithin = 105.0f;
            Director->Goal.LookAt = Nearest->GetActorLocation() + FVector(0, 0, 125);
            Director->Goal.bTapHands = FVector::Dist2D(Nearest->GetActorLocation(), Here) < 145.0;
        }
        return false;
    };
    return Step;
}

FTNWKOpeningStep ATNWKOpeningFight::FaceGuard(const FText& Objective)
{
    FTNWKOpeningStep Step;
    Step.Objective = Objective;
    Step.Begin = [this]()
    {
        Director->bScuffling = true;
        Mode = EMode::Guard;
        Foes.Reset();
        SettledFor = 0.0f;
        bGunLies = false;
        // Down on the side Amos is on, his gun against the wheel within reach.
        const FVector Coach = Director->Coach->GetActorLocation();
        const double Side = Director->PlayerLocation().X < Coach.X ? -1.0 : 1.0;
        const FVector Stand(Coach.X + Side * 175.0, Coach.Y - 105.0, 0);
        ATNWKGreyboxPerson* Man = PersonOf(TNWKFightStage::Guard);
        Man->WalkTo(Stand, 260.0f);
        Man->LookAt(Director->Player());
        GunLeans = FTransform(FRotator(74, Side > 0 ? 180 : 0, 0), FVector(Coach.X + Side * 118.0, Stand.Y + 22.0, 42)); // Its butt on the ground and its barrels on the wheel.
        GunNow = GunLeans;
        LongGun->SetActorTransform(GunNow);
        LongGun->SetActorHiddenInGame(false);
        Enlist(TNWKFightStage::Guard, TEXT("security"), true, TNWKFightStage::GivenResolve);
    };
    Step.Tick = [this](float DeltaSeconds)
    {
        FTNWKCombatMachine& Machine = Combat->GetMachine();
        FTNWKCombatTarget* Target = Machine.FindTarget(IdOf(TNWKFightStage::Guard));
        const ATNWKGreyboxPerson* Man = PersonOf(TNWKFightStage::Guard);
        if (!Target || bLost) { return false; }
        const bool bOut = Target->HasGivenUp() || Target->Posture == ETNWKPosture::Dead || (Target->Posture == ETNWKPosture::Down && Target->bWounded);
        if (bOut)
        {
            if (Target->bArmed)
            {
                Target->bArmed = false; // He lets go of it himself.
                Director->Sound->PlayAt(ETNWKSynthSound::Knock, Man->GetActorLocation(), 0.35f, 0.8f);
            }
            if ((SettledFor += DeltaSeconds) < 1.2f) { return false; }
            Mode = EMode::None;
            Director->bScuffling = false;
            return true;
        }
        // Nothing to fight with, and on his feet: he thinks about it for a moment, no longer.
        SettledFor = !Target->bArmed && Target->Posture == ETNWKPosture::Standing ? SettledFor + DeltaSeconds : 0.0f;
        if (SettledFor > 0.8f) { Machine.SetPosture(Target->Id, ETNWKPosture::HandsUp); SettledFor = 0.0f; }
        const double Away = FVector::Dist2D(Man->GetActorLocation(), Director->PlayerLocation());
        Director->Goal.LookAt = Man->GetActorLocation() + FVector(0, 0, 122);
        if (Director->AutoOption == 1)
        {
            // Second answers: walk up and take it off him.
            Director->Goal.MoveTo = Man->GetActorLocation();
            Director->Goal.StopWithin = 105.0f;
            Director->Goal.bTapAdjust = Away < 135.0;
        }
        else
        {
            Director->Goal.bAim = true;
            Director->Goal.bTapWarn = Combat->GetMachine().GetStance() == ETNWKWeaponStance::Aimed;
        }
        return false;
    };
    return Step;
}

// ---------------------------------------------------------------------------------------------------------------
// What Amos does

void ATNWKOpeningFight::Rumble(float Strength, float Seconds) const
{
    ATNWKPlayerController* PC = Director->Controller();
    const float Wanted = Strength * Director->FrontEnd->GetSettings().Rumble;
    if (PC && Wanted > 0.0f) { PC->PlayDynamicForceFeedback(FMath::Min(Wanted, 1.0f), Seconds, true, true, true, true); }
}

void ATNWKOpeningFight::Flash(const FVector& Muzzle, const FVector& Along)
{
    NextGlow = (NextGlow + 1) % MuzzleGlow.Num();
    MuzzleGlow[NextGlow]->SetWorldLocationAndRotation(Muzzle, Along.Rotation());
    MuzzleGlow[NextGlow]->SetWorldScale3D(FVector(FMath::FRandRange(0.10f, 0.17f), FMath::FRandRange(0.030f, 0.045f), FMath::FRandRange(0.030f, 0.045f)));
    MuzzleGlow[NextGlow]->SetHiddenInGame(false);
    FlashFor[NextGlow] = 0.05f;
    Smoke(Muzzle, Along, 58.0f);
}

void ATNWKOpeningFight::HandleCombat(const FTNWKCombatEvent& Event)
{
    UTNWKOpeningSound* Sound = Director->Sound;
    if (!Sound || !Director->Player()) { return; }
    const FVector Here = Director->PlayerLocation() + FVector(0, 0, 40);
    switch (Event.Kind)
    {
    case ETNWKCombatEventKind::ShotFired:
        Shot();
        break;
    case ETNWKCombatEventKind::DryFire:
        Sound->PlayFlat(ETNWKSynthSound::Click, 0.5f);
        break;
    case ETNWKCombatEventKind::RoundLoaded:
        Sound->PlayFlat(ETNWKSynthSound::Click, 0.32f);
        break;
    case ETNWKCombatEventKind::Drawn:
    case ETNWKCombatEventKind::Holstered:
        Sound->PlayFlat(ETNWKSynthSound::Paper, 0.12f);
        break;
    case ETNWKCombatEventKind::MoveLanded:
        if (Event.Move != ETNWKCombatMove::Intimidate)
        {
            LandedFor = 0.22f;
            Sound->PlayAt(ETNWKSynthSound::StepDirt, Here, 0.9f, 0.75f);
            Rumble(0.45f, 0.12f);
        }
        break;
    case ETNWKCombatEventKind::PostureChanged:
        if (Event.Posture == ETNWKPosture::Down || Event.Posture == ETNWKPosture::Dead) { Sound->PlayAt(ETNWKSynthSound::Hoof, Here + Event.Direction * 100.0, 0.6f, 0.6f); }
        break;
    default:
        break;
    }
}

void ATNWKOpeningFight::Shot()
{
    FVector Eye;
    FRotator Facing;
    Director->Controller()->GetPlayerViewPoint(Eye, Facing);
    const FVector Look = Facing.Vector();
    const FVector Muzzle = Revolver->GetComponentTransform().TransformPosition(FVector(4.6, 0, -24));
    Flash(Muzzle, Look);
    Kick = 1.0f;
    if (!Director->FrontEnd->GetSettings().bReducedMotion)
    {
        // The muzzle climbs and he brings it most of the way back; the rest is the player's.
        const float Much = FMath::Clamp(Director->FrontEnd->GetSettings().CameraShake, 0.0f, 1.0f);
        Climb += 1.5f * Much;
        Fall += 1.1f * Much;
    }
    Director->Sound->PlayFlat(ETNWKSynthSound::Shot, 0.85f);
    Director->Sound->PlayFlat(ETNWKSynthSound::Hoof, 0.55f); // The push of it, under the crack.
    Director->Sound->PlayAt(ETNWKSynthSound::Hoof, Muzzle, 1.0f, 0.5f);
    Echoes.Add({ Muzzle + Look * 900.0, 0.30f, 0.20f });
    Echoes.Add({ Muzzle - Look * 700.0, 0.74f, 0.09f });
    Rumble(0.9f, 0.16f);
    Startle(Muzzle);
    // The nearest of: somebody (the kit's business), a bottle, the ground.
    double Reach = 12000.0;
    if (const FTNWKCombatTarget* Someone = Combat->GetAimedAt()) { Reach = FVector::Dist(Someone->Location, Eye); }
    int32 Struck = INDEX_NONE;
    for (int32 Index = 0; Index < Bottles.Num(); ++Index)
    {
        if (!Bottles[Index].bStands) { continue; }
        // A little more than the glass itself, so that what looks like a hit is one.
        const FVector Foot = Bottles[Index].Foot;
        FVector OnRay;
        FVector OnBottle;
        FMath::SegmentDistToSegmentSafe(Eye, Eye + Look * Reach, Foot + FVector(0, 0, 3), Foot + FVector(0, 0, 21), OnRay, OnBottle);
        if (FVector::Dist(OnRay, OnBottle) < 7.0) { Struck = Index; Reach = FVector::Dist(Eye, OnRay); }
    }
    if (Struck != INDEX_NONE)
    {
        KnockOff(Struck, Look);
        return;
    }
    if (Mode == EMode::Guns)
    {
        // It went close by: he feels that.
        const int32 Hit = Combat->GetAimedAt() ? Combat->GetAimedAt()->Id : INDEX_NONE;
        for (const FTNWKGunHand& Hand : Gunplay.GetHands())
        {
            const FTNWKCombatTarget* Near = Combat->GetMachine().FindTarget(Hand.TargetId);
            if (Hand.IsOut() || Hand.TargetId == Hit || !Near) { continue; }
            if (FMath::PointDistToSegment(Near->Location + FVector(0, 0, 110), Eye, Eye + Look * 6000.0) < 120.0) { Combat->GetMachine().Shake(Hand.TargetId, 0.16f); }
        }
    }
    if (Combat->GetAimedAt()) { return; }
    // From beside him on, not from behind his back where the lens is.
    const double Beside = FMath::Max(0.0, FVector::DotProduct(Director->Player()->GetActorLocation() - Eye, Look));
    Strike(Eye + Look * Beside, Eye + Look * Reach);
}

// ---------------------------------------------------------------------------------------------------------------
// How it looks

void ATNWKOpeningFight::Hold(UTNWKGreyboxFigure& Figure, FHeld& How, const TOptional<FVector>& Left, const TOptional<FVector>& Right, float DeltaSeconds) const
{
    const TOptional<FVector>* Want[2] = { &Left, &Right };
    TOptional<FVector> Out[2];
    const FTransform Place = Figure.GetComponentTransform();
    for (int32 Side = 0; Side < 2; ++Side)
    {
        if (Want[Side]->IsSet() && How.Lying < 0.05f)
        {
            How.Hand[Side] = How.bHand[Side] ? TNWKFightStage::Eased(How.Hand[Side], Want[Side]->GetValue(), DeltaSeconds, 16.0f) : Want[Side]->GetValue();
            How.bHand[Side] = true;
            How.bTouched = true;
            Out[Side] = Place.TransformPosition(How.Hand[Side]);
        }
        else { How.bHand[Side] = false; }
    }
    if (How.bTouched) { Figure.SetHands(Out[0], Out[1]); }
}

void ATNWKOpeningFight::Lay(UTNWKGreyboxFigure& Figure, FHeld& How, bool bLying, const FVector& Stands, float DeltaSeconds) const
{
    const float Before = How.Lying + How.Reel + How.Low + FMath::Abs(How.Lean) + FMath::Abs(How.Swing);
    How.Lying = FMath::FInterpConstantTo(How.Lying, bLying ? 1.0f : 0.0f, DeltaSeconds, bLying ? 2.2f : 1.5f);
    How.Reel = FMath::FInterpConstantTo(How.Reel, 0.0f, DeltaSeconds, 2.0f);
    if (Before + How.Lying + How.Reel + How.Low + FMath::Abs(How.Lean) + FMath::Abs(How.Swing) <= 0.0f) { return; }
    How.bTouched = true;
    const float Fallen = FMath::Square(How.Lying) * (3.0f - 2.0f * How.Lying);
    const float Low = How.Low * (1.0f - Fallen);
    const float Lean = How.Lean * (1.0f - Fallen);
    Figure.SetRelativeRotation(FRotator(84.0f * Fallen + 13.0f * How.Reel - 9.0f * Low - (How.Swing > 0.0f ? 13.0f : 9.0f) * How.Swing * (1.0f - Fallen), How.Swing < 0.0f ? -20.0f * How.Swing : -12.0f * How.Swing, 13.0f * Lean)); // Backwards, off his heels; or forward, on his haunches.
    Figure.SetRelativeLocation(Stands + FVector((How.Swing > 0.0f ? 30.0f : 12.0f) * How.Swing, 16.0f * Lean, 13.0f * Fallen - 46.0f * Low));
}

void ATNWKOpeningFight::PosePeople(float DeltaSeconds)
{
    const auto Both = [](double X, double Y, double Z) { return TPair<TOptional<FVector>, TOptional<FVector>>(FVector(X, -Y, Z), FVector(X, Y, Z)); };
    for (const TPair<FName, TObjectPtr<ATNWKGreyboxPerson>>& Each : Director->People)
    {
        const FTNWKCombatTarget* Target = TargetOf(Each.Key);
        FHeld* Known = Held.Find(Each.Key);
        if (!Target || (Target->IsProtected() && !Known) || Each.Value->IsHidden() || InGang(Each.Key)) { continue; }
        FHeld& How = Known ? *Known : Held.Add(Each.Key);
        UTNWKGreyboxFigure& Figure = *Each.Value->GetFigure();
        const FTNWKFoe* Foe = Mode != EMode::None ? Foes.Find(Target->Id) : nullptr;
        if (Target->Posture == ETNWKPosture::Staggered && Target->PostureSeconds < 0.2f) { How.Reel = 1.0f; }
        // The whole man goes back with the arm, and then comes in behind it.
        const float Wants = Foe && Target->Posture == ETNWKPosture::Standing ? (Foe->Act == ETNWKFoeAct::WindUp ? -FMath::Min(1.0f, Foe->Seconds / 0.45f) : Foe->Act == ETNWKFoeAct::Strike ? 1.0f : 0.0f) : 0.0f;
        How.Swing = FMath::FInterpTo(How.Swing, Wants, DeltaSeconds, Wants > 0.0f ? 24.0f : 9.0f);
        if (FMath::Abs(How.Swing) < 0.01f) { How.Swing = 0.0f; }

        TPair<TOptional<FVector>, TOptional<FVector>> Hands;
        switch (Target->Posture)
        {
        case ETNWKPosture::HandsUp: Hands = Both(3, 31, 182); break;
        case ETNWKPosture::Restrained: Hands = Both(24, 4, 94); break;
        case ETNWKPosture::Staggered: Hands = Both(20, 40, 118); break;
        case ETNWKPosture::Held: Hands = Both(40, 17, 122); break;
        case ETNWKPosture::Standing:
            if (Foe && Foe->Kind == ETNWKFoeKind::Fists)
            {
                Hands = Both(28, 13, 128);
                if (Foe->Act == ETNWKFoeAct::WindUp) { Hands.Value = FVector(-24, 38, 158); Hands.Key = FVector(38, -10, 136); }
                else if (Foe->Act == ETNWKFoeAct::Strike) { Hands.Value = FVector(58, 2, 148); Hands.Key = FVector(6, -24, 120); }
            }
            break;
        default: break;
        }
        if (Each.Key != TNWKFightStage::Guard || Target->Posture != ETNWKPosture::Standing) { Hold(Figure, How, Hands.Key, Hands.Value, DeltaSeconds); }
        Lay(Figure, How, Target->Posture == ETNWKPosture::Down || Target->Posture == ETNWKPosture::Dead, FVector(-8, 0, 0), DeltaSeconds);
    }
}

void ATNWKOpeningFight::PoseGuardsGun(float DeltaSeconds)
{
    if (LongGun->IsHidden()) { return; }
    ATNWKGreyboxPerson* Man = PersonOf(TNWKFightStage::Guard);
    const FTNWKCombatTarget* Target = TargetOf(TNWKFightStage::Guard);
    if (!Man || !Target) { return; }
    const FTNWKFoe* Foe = Foes.Find(Target->Id);
    FHeld& How = Held.FindOrAdd(TNWKFightStage::Guard);
    UTNWKGreyboxFigure& Figure = *Man->GetFigure();
    if (!Target->bArmed || Target->Posture != ETNWKPosture::Standing)
    {
        // Out of his hands: it drops where he is, unless he never picked it up.
        if (!bGunLies)
        {
            bGunLies = true;
            if (!GunNow.Equals(GunLeans, 1.0) || Target->Posture == ETNWKPosture::Down || Target->Posture == ETNWKPosture::Dead)
            {
                const FVector At = Man->GetActorLocation() + Man->GetActorRightVector() * 62.0 + Man->GetActorForwardVector() * 25.0;
                GunLeans = FTransform(FRotator(0, Man->GetActorRotation().Yaw + 68.0, 90), FVector(At.X, At.Y, Man->GetActorLocation().Z + 4.0));
            }
        }
        GunNow.Blend(GunNow, GunLeans, 1.0f - FMath::Exp(-11.0f * DeltaSeconds));
        LongGun->SetActorTransform(GunNow);
        if (Target->Posture == ETNWKPosture::Standing) { Hold(Figure, How, {}, {}, DeltaSeconds); }
        return;
    }
    if (bGunLies && Target->bArmed) { return; }
    const float Part = !Foe ? 0.0f : FMath::Clamp(Foe->Seconds / FMath::Max(Foe->Act == ETNWKFoeAct::Reaching ? FTNWKCombatFoes::ReachSeconds : FTNWKCombatFoes::LiftSeconds, 0.1f), 0.0f, 1.0f);
    const FTransform Body = Figure.GetComponentTransform();
    const FVector Amos = Director->PlayerLocation() + FVector(0, 0, 30);
    const FVector Shoulder = Body.TransformPosition(FVector(20, 13, 128));
    const FTransform Level((Amos - Shoulder).Rotation(), Shoulder);
    if (!Foe || Foe->Act == ETNWKFoeAct::Idle || Foe->Act == ETNWKFoeAct::Thinking)
    {
        Hold(Figure, How, {}, {}, DeltaSeconds);
        return;
    }
    const float Lift = Foe->Act == ETNWKFoeAct::Reaching ? 0.0f : Foe->Act == ETNWKFoeAct::Lifting ? FMath::SmoothStep(0.0f, 1.0f, Part) : 1.0f;
    GunNow.Blend(GunLeans, Level, Lift);
    LongGun->SetActorTransform(GunNow);
    const FVector Grip = Body.InverseTransformPosition(GunNow.TransformPosition(FVector(-2, 0, 0)));
    const FVector Fore = Body.InverseTransformPosition(GunNow.TransformPosition(FVector(27, 0, -1)));
    const FVector Hangs(6, 24, 84);
    Hold(Figure, How, Lift > 0.15f ? TOptional<FVector>(Fore) : TOptional<FVector>(), FMath::Lerp(Hangs, Grip, Foe->Act == ETNWKFoeAct::Reaching ? FMath::SmoothStep(0.0f, 1.0f, Part) : 1.0f), DeltaSeconds);
}

void ATNWKOpeningFight::PoseAmos(float DeltaSeconds)
{
    UTNWKGreyboxFigure& Figure = *Director->PlayerFigure;
    const FTNWKCombatMachine& Machine = Combat->GetMachine();
    const ETNWKWeaponStance Stance = Machine.GetStance();
    const bool bRides = Director->Player()->GetHorse() != nullptr;
    Mine.Swing = FMath::FInterpTo(Mine.Swing, LandedFor > 0.0f && !bRides ? 0.9f : 0.0f, DeltaSeconds, LandedFor > 0.0f ? 26.0f : 8.0f);
    if (Mine.Swing < 0.01f) { Mine.Swing = 0.0f; }
    Mine.Low = FMath::FInterpTo(Mine.Low, bAmosLow ? 1.0f : 0.0f, DeltaSeconds, 11.0f);
    if (Mine.Low < 0.01f) { Mine.Low = 0.0f; }
    if (!bRides) { Lay(Figure, Mine, bLost, FVector(0, 0, -88), DeltaSeconds); }

    TOptional<FVector> Left;
    TOptional<FVector> Right;
    const auto Both = [&Left, &Right](double X, double Y, double Z) { Left = FVector(X, -Y, Z); Right = FVector(X, Y, Z); };
    const ETNWKCombatMove Move = Machine.GetMove();
    if (Mode == EMode::Road && Combat->bEnabled)
    {
        if (Director->Input().bAimActive) { Both(27, 11, 146); }
        else { Both(27, 15, 118); }
    }
    if (Stance != ETNWKWeaponStance::Holstered)
    {
        Right = FVector(26, 21, 99);
        if (Machine.IsLoading() && Stance == ETNWKWeaponStance::Lowered)
        {
            // Gate open, one at a time, off the belt: the free hand goes down for each and up again.
            const float Trip = 0.5f - 0.5f * FMath::Cos(GetWorld()->GetTimeSeconds() * 2.0f * PI / FTNWKCombatMachine::LoadSeconds);
            Right = FVector(31, 9, 116);
            Left = FMath::Lerp(FVector(30, -1, 118), FVector(12, -21, 97), Trip);
        }
        if (Stance == ETNWKWeaponStance::Drawing) { Right = FVector(3, 23, 86); }
        else if (Stance == ETNWKWeaponStance::Aimed && Director->Controller()->PlayerCameraManager)
        {
            const FVector Look = Figure.GetComponentTransform().InverseTransformVectorNoScale(Director->Controller()->PlayerCameraManager->GetCameraRotation().Vector());
            Right = FVector(0, 17, 141) + Look * (52.0 - 6.0 * Kick) + FVector(0, 0, 7.0 * Kick);
        }
    }
    if (LandedFor > 0.0f) { Both(53, 11, 128); }
    else if (Move != ETNWKCombatMove::None && Move != ETNWKCombatMove::Intimidate)
    {
        if (Machine.GetPhase() == ETNWKMovePhase::Holding) { Both(46, 16, 128); }
        else if (Machine.GetPhase() == ETNWKMovePhase::Anticipation) { Move == ETNWKCombatMove::Restrain ? Both(44, 7, 98) : Both(16, 15, 122); }
    }
    if (bLost || !Director->bHasControl) { Left.Reset(); Right.Reset(); }
    Hold(Figure, Mine, Left, Right, DeltaSeconds);

    // On his hip, or in his hand once it is out.
    const bool bInHand = Stance != ETNWKWeaponStance::Holstered && Stance != ETNWKWeaponStance::Drawing;
    if (bInHand != bRevolverInHand || Revolver->GetAttachParent() == nullptr)
    {
        bRevolverInHand = bInHand;
        Revolver->AttachToComponent(bInHand ? Figure.GetForearm(1) : Figure.GetTrunk(), FAttachmentTransformRules::KeepRelativeTransform);
        Revolver->SetRelativeLocationAndRotation(bInHand ? FVector(1.5, 0, -30) : FVector(3, 27.5, -6), bInHand ? FRotator::ZeroRotator : FRotator(0, 180, 0));
    }
    if (bInHand && Stance == ETNWKWeaponStance::Aimed && Director->Controller()->PlayerCameraManager)
    {
        // The wrist does what the elbow can't: the barrel lies along the way he is looking, and jumps with the shot.
        const FQuat Along = FRotationMatrix::MakeFromZX(-Director->Controller()->PlayerCameraManager->GetCameraRotation().Vector(), FVector::UpVector).ToQuat();
        Revolver->SetWorldRotation(FQuat(Along.GetAxisY(), FMath::DegreesToRadians(24.0f * Kick)) * Along);
    }
    else if (bInHand) { Revolver->SetRelativeRotation(FRotator::ZeroRotator); }
    const bool bShown = bGunFits && Machine.HasWeapon();
    if (Revolver->bHiddenInGame == bShown) { Revolver->SetHiddenInGame(!bShown, true); }
}

// ---------------------------------------------------------------------------------------------------------------
// Tins on the corral fence

FVector ATNWKOpeningFight::BottlePlace() { return TNWKFightStage::Rail; }

FVector ATNWKOpeningFight::GetBottle(int32 Index) const { return Bottles.IsValidIndex(Index) && Bottles[Index].bStands ? Bottles[Index].Foot + FVector(0, 0, 12) : FVector::ZeroVector; }

int32 ATNWKOpeningFight::NumStandingBottles() const
{
    int32 Total = 0;
    for (const FBottle& Each : Bottles) { Total += Each.bStands ? 1 : 0; }
    return Total;
}

void ATNWKOpeningFight::SetupPractice()
{
    RailFocus = NewObject<UTNWKFocusTargetComponent>(this);
    RailFocus->InteractableId = TEXT("fence_bottles");
    RailFocus->Range = 230.0f;
    RailFocus->ConeHalfAngleDeg = 180.0f;
    RailFocus->Priority = -0.4f;
    RailFocus->SetupAttachment(RootComponent);
    RailFocus->SetRelativeLocation(TNWKFightStage::Rail + FVector(0, 0, 100));
    RailFocus->SetFocusEnabled(false);
    RailFocus->RegisterComponent();
}

void ATNWKOpeningFight::ClearBottles()
{
    for (UStaticMeshComponent* Part : BottleParts)
    {
        if (Part) { Part->DestroyComponent(); }
    }
    for (const FPiece& Each : Pieces) { if (Each.bLitter && Each.Part.IsValid()) { Each.Part->DestroyComponent(); } }
    BottleParts.Reset();
    Bottles.Reset();
    Pieces.Reset();
    Down = 0;
}

void ATNWKOpeningFight::SetOutBottles()
{
    using namespace TNWKGreybox;
    ClearBottles();
    const FLinearColor Glass(0.07f, 0.12f, 0.075f);
    const FLinearColor Tin(0.40f, 0.40f, 0.385f);
    for (int32 Index = 0; Index < TNWKFightStage::NumBottles; ++Index)
    {
        FBottle& Next = Bottles.AddDefaulted_GetRef();
        Next.Foot = TNWKFightStage::Rail + FVector(TNWKFightStage::BottleX[Index], 0, TNWKFightStage::RailTop);
        Next.bTin = Index % 2 == 1;
        Next.bStands = true;
        // Two parts each, so a number finds them.
        BottleParts.Add(Next.bTin ? Add(*this, RootComponent, EShape::Cylinder, Next.Foot + FVector(0, 0, 6), FVector(9, 9, 12), Tin) : Add(*this, RootComponent, EShape::Cylinder, Next.Foot + FVector(0, 0, 7.5), FVector(8, 8, 15), Glass));
        BottleParts.Add(Next.bTin ? Add(*this, RootComponent, EShape::Cylinder, Next.Foot + FVector(0, 0, 6), FVector(9.3, 9.3, 5), FLinearColor(0.30f, 0.17f, 0.13f)) : Add(*this, RootComponent, EShape::Cylinder, Next.Foot + FVector(0, 0, 18), FVector(3, 3, 9), Glass));
    }
    Combat->GetMachine().AddRounds(FTNWKCombatMachine::MaxSpare); // From the box he keeps for this.
    Director->Sound->PlayAt(ETNWKSynthSound::Knock, TNWKFightStage::Rail + FVector(0, 0, 120), 0.3f, 1.4f);
}

void ATNWKOpeningFight::KnockOff(int32 Index, const FVector& Along)
{
    using namespace TNWKGreybox;
    FBottle& Hit = Bottles[Index];
    Hit.bStands = false;
    ++Down;
    const auto Throw = [this, &Along](UStaticMeshComponent* Part, float Hard, float Wild)
    {
        FPiece& Piece = Pieces.AddDefaulted_GetRef();
        Piece.Part = Part;
        Piece.Velocity = Along.GetSafeNormal2D() * Hard + FVector(FMath::FRandRange(-Wild, Wild), FMath::FRandRange(-Wild, Wild), FMath::FRandRange(90.0f, 230.0f));
        Piece.Spin = FRotator(FMath::FRandRange(-700.0f, 700.0f), FMath::FRandRange(-300.0f, 300.0f), FMath::FRandRange(-700.0f, 700.0f));
    };
    if (Hit.bTin)
    {
        // Both parts go over as one: the band rides on the tin.
        BottleParts[Index * 2 + 1]->AttachToComponent(BottleParts[Index * 2], FAttachmentTransformRules::KeepWorldTransform);
        Throw(BottleParts[Index * 2], 330.0f, 40.0f);
        Director->Sound->PlayAt(ETNWKSynthSound::Bell, Hit.Foot, 0.35f, 0.55f);
    }
    else
    {
        for (int32 Part = 0; Part < 2; ++Part) { BottleParts[Index * 2 + Part]->SetHiddenInGame(true); }
        for (int32 Shard = 0; Shard < 7; ++Shard)
        {
            UStaticMeshComponent* Piece = Add(*this, RootComponent, EShape::Cube, Hit.Foot + FVector(0, 0, 3 + 2.4 * Shard), FVector(FMath::FRandRange(2.0f, 5.0f), FMath::FRandRange(2.0f, 4.0f), 0.8), FLinearColor(0.09f, 0.15f, 0.095f), FRotator(40.0 * Shard, 70.0 * Shard, 0));
            BottleParts.Add(Piece);
            Throw(Piece, 160.0f, 130.0f);
        }
        Director->Sound->PlayAt(ETNWKSynthSound::Bell, Hit.Foot, 0.4f, 1.7f);
        Director->Sound->PlayAt(ETNWKSynthSound::Paper, Hit.Foot, 0.5f, 1.8f);
    }
    // What is down, said once. Nothing keeps it.
    static const FText Numbers[] = { LOCTEXT("One", "One"), LOCTEXT("Two", "Two"), LOCTEXT("Three", "Three"), LOCTEXT("Four", "Four"), LOCTEXT("Five", "Five") };
    Say(FText::Format(LOCTEXT("SoMany", "{0} of five."), Numbers[FMath::Clamp(Down - 1, 0, 4)]), 3.0f);
}

void ATNWKOpeningFight::TickPractice(float DeltaSeconds)
{
    for (FPiece& Piece : Pieces)
    {
        UStaticMeshComponent* Part = Piece.Part.Get();
        Piece.Age += DeltaSeconds;
        if (Part && Piece.bLitter && Piece.Age > 7.0f) { Part->DestroyComponent(); continue; }
        if (!Part || Piece.bRests) { continue; }
        Piece.Velocity.Z -= 980.0 * DeltaSeconds;
        FVector At = Part->GetComponentLocation() + Piece.Velocity * DeltaSeconds;
        if (At.Z < Piece.Floor || Piece.Age > 4.0f)
        {
            At.Z = Piece.Floor;
            Piece.bRests = true;
        }
        Part->SetWorldLocationAndRotation(At, Part->GetComponentRotation() + Piece.Spin * DeltaSeconds);
    }

    Pieces.RemoveAll([](const FPiece& Each) { return !Each.Part.IsValid(); });

    // Whoever minds Archie keeps him by the houses while there is shooting: he doesn't set off again until the tins are down.
    const bool bShooting = NumStandingBottles() > 0 && FVector::Dist2D(Director->PlayerLocation(), TNWKFightStage::Rail) < 2500.0;
    if (const ATNWKGreyboxPerson* Archie = PersonOf(TEXT("archie")); bShooting && Archie && !Director->DayWaits.IsEmpty() && FVector::Dist2D(Archie->GetActorLocation(), Director->PlayerLocation()) > 3400.0)
    {
        Director->DayWaits.Last() = FMath::Max(Director->DayWaits.Last(), 2.0f);
    }

    const bool bOffer = Director->bRoaming && Director->bHasControl && (NumStandingBottles() == 0 || Combat->GetMachine().GetLoaded() + Combat->GetMachine().GetSpare() == 0) && Combat->bEnabled; // Out of rounds counts too: there are more in the box.
    RailFocus->SetFocusEnabled(bOffer);
    const FText Verb = Bottles.IsEmpty() ? LOCTEXT("SetOut", "Stand some bottles on the rail") : LOCTEXT("SetAgain", "Set them up again");
    const TOptional<FTNWKPlayPrompt>& Up = Director->Hud->GetPrompt();
    const bool bMine = bMyPrompt && Up.IsSet() && (Up->Verb.EqualTo(LOCTEXT("SetOut", "Stand some bottles on the rail")) || Up->Verb.EqualTo(LOCTEXT("SetAgain", "Set them up again")));
    if (bOffer && Director->Player()->GetFocus()->GetFocusedTarget() == RailFocus && (!Up.IsSet() || bMine))
    {
        if (Director->Input().bPrimaryPressed)
        {
            SetOutBottles();
            Director->Hud->ClearPrompt();
            bMyPrompt = false;
            return;
        }
        FTNWKPlayPrompt Prompt;
        Prompt.Verb = Verb;
        Director->Hud->SetPrompt(Prompt);
        bMyPrompt = true;
    }
    else if (bMyPrompt)
    {
        if (bMine) { Director->Hud->ClearPrompt(); }
        bMyPrompt = false;
    }
}

// ---------------------------------------------------------------------------------------------------------------
// On the screen

void ATNWKOpeningFight::Say(const FText& Text, float Seconds)
{
    Line = Text;
    LineFor = Seconds;
}

FText ATNWKOpeningFight::KeyName(ETNWKInputAction Action) const
{
    const UTNWKInputSubsystem* Layer = UTNWKInputSubsystem::Get(Director->Controller());
    if (!Layer) { return FText::GetEmpty(); }
    const FKey Key = FTNWKInputBindingList::KeyOf(Layer->GetBindings(), Action, Director->Hud->IsUsingGamepad());
    if (Key == EKeys::LeftMouseButton) { return LOCTEXT("LeftMouse", "Left mouse"); }
    if (Key == EKeys::RightMouseButton) { return LOCTEXT("RightMouse", "Right mouse"); }
    return FTNWKInputGlyphs::Find(Key, ETNWKGlyphStyle::DualShock4).Label;
}

void ATNWKOpeningFight::DrawSights(AHUD& Screen, float Wide, float ScreenHeight) const
{
    if (!Combat || !Director || Director->CoverApi->GetPhase() != ETNWKCoverPhase::Clear || Director->Hud->IsMenuOpen() || Director->FrontEnd->IsOpen() || Director->IsReading()) { return; }
    const float Scale = ScreenHeight / 1080.0f;
    const FLinearColor Ink = TNWKSubtitleLayout::SpeakerColour(NAME_None);
    const FLinearColor Shade(0.0f, 0.0f, 0.0f, 0.8f);
    UFont* Font = GEngine->GetMediumFont();
    const auto Write = [&](const FString& Text, float CentreX, float Y, float Size)
    {
        float TextWide = 0.0f;
        float TextHigh = 0.0f;
        Screen.GetTextSize(Text, TextWide, TextHigh, Font, Size * Scale);
        const float X = CentreX - TextWide * 0.5f;
        for (const FVector2f& Off : { FVector2f(-2, 0), FVector2f(2, 0), FVector2f(0, -2), FVector2f(0, 2), FVector2f(-1.5f, -1.5f), FVector2f(1.5f, 1.5f), FVector2f(-1.5f, 1.5f), FVector2f(1.5f, -1.5f) })
        {
            Screen.DrawText(Text, Shade, X + Off.X * Scale, Y + Off.Y * Scale, Font, Size * Scale);
        }
        Screen.DrawText(Text, Ink, X, Y, Font, Size * Scale);
    };

    const FTNWKCombatMachine& Machine = Combat->GetMachine();
    const ETNWKWeaponStance Stance = Machine.GetStance();
    if (Mode == EMode::Road || Mode == EMode::Guard)
    {
        // Two short strokes over whoever is about to: the same sign for a fist and for a gun.
        for (const TPair<FName, TObjectPtr<UTNWKCombatTargetComponent>>& Each : Parts)
        {
            const FTNWKFoe* Foe = Foes.Find(IdOf(Each.Key));
            if (!Foe || (Foe->Act != ETNWKFoeAct::WindUp && Foe->Act != ETNWKFoeAct::Levelled)) { continue; }
            const FVector At = Screen.Project(PersonOf(Each.Key)->GetActorLocation() + FVector(0, 0, 226));
            if (At.Z <= 0.0) { continue; }
            for (const TPair<FLinearColor, float>& Pass : { TPair<FLinearColor, float>(Shade, 8.0f), TPair<FLinearColor, float>(Ink, 4.0f) })
            {
                for (const float Side : { -7.0f, 7.0f }) { Screen.DrawLine(static_cast<float>(At.X) + Side * Scale, static_cast<float>(At.Y) - 24.0f * Scale, static_cast<float>(At.X) + Side * Scale, static_cast<float>(At.Y), Pass.Key, Pass.Value * Scale); }
            }
        }
    }
    if (Combat->bEnabled && Combat->bMayDraw && Director->Input().bAimActive && Stance != ETNWKWeaponStance::Holstered)
    {
        const float X = Wide * 0.5f;
        const float Y = ScreenHeight * 0.5f;
        for (const TPair<FLinearColor, float>& Pass : { TPair<FLinearColor, float>(Shade, 4.5f), TPair<FLinearColor, float>(Ink, 2.0f) })
        {
            const float Thick = Pass.Value * Scale;
            if (Combat->IsOnProtected())
            {
                // Not at them: an empty ring with a bar through it, and the muzzle goes down.
                constexpr int32 Sides = 20;
                for (int32 Side = 0; Side < Sides; ++Side)
                {
                    const float A = 2.0f * PI * Side / Sides;
                    const float B = 2.0f * PI * (Side + 1) / Sides;
                    Screen.DrawLine(X + 13 * Scale * FMath::Cos(A), Y + 13 * Scale * FMath::Sin(A), X + 13 * Scale * FMath::Cos(B), Y + 13 * Scale * FMath::Sin(B), Pass.Key, Thick);
                }
                Screen.DrawLine(X - 9 * Scale, Y + 9 * Scale, X + 9 * Scale, Y - 9 * Scale, Pass.Key, Thick);
                continue;
            }
            if (Stance == ETNWKWeaponStance::Drawing) { continue; }
            const float Dot = (Pass.Value * 0.5f + 0.6f) * Scale;
            Screen.DrawRect(Pass.Key, X - Dot, Y - Dot, Dot * 2.0f, Dot * 2.0f);
            const float Outer = 0.5f * (Pass.Value - 2.0f);
            const float Open = 8.0f + 13.0f * Kick; // Thrown open by the shot, and closing as he steadies.
            for (const FVector2f& Way : { FVector2f(1, 0), FVector2f(-1, 0), FVector2f(0, 1) })
            {
                Screen.DrawLine(X + Way.X * (Open - Outer) * Scale, Y + Way.Y * (Open - Outer) * Scale, X + Way.X * (Open + 7 + Outer) * Scale, Y + Way.Y * (Open + 7 + Outer) * Scale, Pass.Key, Thick);
            }
        }
    }
    if (Stance != ETNWKWeaponStance::Holstered && Machine.HasWeapon())
    {
        // Small and out of the way: one stroke for each chamber, and how many are left on the belt.
        const float Y = ScreenHeight - 96.0f * Scale;
        float X = Wide - 200.0f * Scale;
        for (int32 Chamber = 0; Chamber < FTNWKCombatMachine::Chambers; ++Chamber, X += 13.0f * Scale)
        {
            const bool bLoaded = Chamber < Machine.GetLoaded();
            Screen.DrawRect(Shade, X - 1.5f * Scale, Y - 1.5f * Scale, 9.0f * Scale, 23.0f * Scale);
            Screen.DrawRect(bLoaded ? Ink : FLinearColor(Ink.R * 0.22f, Ink.G * 0.22f, Ink.B * 0.22f, 0.9f), X, Y, 6.0f * Scale, 20.0f * Scale);
        }
        Write(FString::FromInt(Machine.GetSpare()), X + 22.0f * Scale, Y - 6.0f * Scale, 1.7f);
    }
    DrawGunfight(Screen, Wide, ScreenHeight);
    if (LineFor > 0.0f) { Write(Line.ToString(), Wide * 0.5f, ScreenHeight * 0.70f, 2.0f); }

    if ((Mode == EMode::Road || (Mode == EMode::Guard && IsStillFighting(TNWKFightStage::Guard))) && Combat->bEnabled)
    {
        // The keys for this, as the player has them. It goes when the fight does.
        const FText Hands = Director->Hud->IsUsingGamepad() ? KeyName(ETNWKInputAction::Hands) : KeyName(ETNWKInputAction::Fire);
        const FText Keys = Mode == EMode::Road
            ? FText::Format(LOCTEXT("RoadKeys", "{0}: shove, hold to take hold     {1}: guard     {2}: warn them"), Hands, KeyName(ETNWKInputAction::Aim), KeyName(ETNWKInputAction::Warn))
            : FText::Format(LOCTEXT("GuardKeys", "{0}: aim     {1}: warn him     {2}, close to: take his gun"), KeyName(ETNWKInputAction::Aim), KeyName(ETNWKInputAction::Warn), KeyName(ETNWKInputAction::Adjust));
        Write(Keys.ToString(), Wide * 0.5f, ScreenHeight * 0.115f, 1.7f);
    }
    if (Mode == EMode::Guns && GangFor < 14.0f && Combat->bEnabled && bGunFits)
    {
        const FText Keys = FText::Format(LOCTEXT("GunKeys", "{0}: aim     {1}: fire     {2}: warn them     {3}: reload     Stand close behind something to get down"),
            KeyName(ETNWKInputAction::Aim), KeyName(ETNWKInputAction::Fire), KeyName(ETNWKInputAction::Warn), KeyName(ETNWKInputAction::Adjust));
        Write(Keys.ToString(), Wide * 0.5f, ScreenHeight * 0.115f, 1.6f);
    }
}

#undef LOCTEXT_NAMESPACE
