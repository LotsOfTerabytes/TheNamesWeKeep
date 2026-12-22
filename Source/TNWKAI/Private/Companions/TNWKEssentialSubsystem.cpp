// The Names We Keep: an unofficial fan concept. Original work.

#include "Companions/TNWKEssentialSubsystem.h"

#include "Camera/PlayerCameraManager.h"
#include "CollisionQueryParams.h"
#include "Companions/TNWKCompanionComponent.h"
#include "Companions/TNWKCompanionSubsystem.h"
#include "DailyLife/TNWKDailyLifeAdapters.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Stats/Stats.h"
#include "TNWKLog.h"
#include "WorldState/TNWKStorySubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogTNWKEssential, Log, All);
DECLARE_CYCLE_STAT(TEXT("AI Essential Tick"), STAT_TNWKEssentialTick, STATGROUP_TNWK);

UTNWKEssentialSubsystem* UTNWKEssentialSubsystem::Get(const UObject* WorldContext)
{
    const UWorld* World = GEngine != nullptr ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
    return World != nullptr ? World->GetSubsystem<UTNWKEssentialSubsystem>() : nullptr;
}

bool UTNWKEssentialSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UTNWKEssentialSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);
    if (const UGameInstance* GameInstance = InWorld.GetGameInstance())
    {
        if (UTNWKStorySubsystem* StorySubsystem = GameInstance->GetSubsystem<UTNWKStorySubsystem>())
        {
            Story = MakeShared<FTNWKStoryStateAdapter>(StorySubsystem);
        }
    }
}

void UTNWKEssentialSubsystem::Deinitialize()
{
    Story.Reset();
    Spaces.Clear();
    Super::Deinitialize();
}

TStatId UTNWKEssentialSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UTNWKEssentialSubsystem, STATGROUP_TNWK);
}

void UTNWKEssentialSubsystem::Tick(float DeltaTime)
{
    SCOPE_CYCLE_COUNTER(STAT_TNWKEssentialTick);
    Spaces.Tick(DeltaTime);
    StoryIn -= DeltaTime;
    if (StoryIn <= 0.0f)
    {
        StoryIn = 1.0f;
        static const FName Bea(TEXT("bea"));
        static const FName BeaDied(TEXT("bea.died"));
        if (Story.IsValid() && Rules.IsEssential(Bea) && Story->HasFact(BeaDied))
        {
            Rules.SetGone(Bea); // Her death is a scene's (C4_03), and it has played.
        }
    }
    WatchIn -= DeltaTime;
    if (WatchIn <= 0.0f)
    {
        WatchIn = 0.1f;
        WatchChild();
    }
}

void UTNWKEssentialSubsystem::WatchChild()
{
    AActor* Child = TheChild.Get();
    if (Child == nullptr)
    {
        return;
    }
    if (!Spaces.HasAny())
    {
        EndEvacuation();
        return;
    }
    const FVector Location = Child->GetActorLocation();
    if (bRestartAsked || Spaces.IsInShelter(Location) || Spaces.DistanceTo(Location) > FTNWKCombatSpaces::ChildAlarm)
    {
        return;
    }
    if (bEvacuating && Spaces.DistanceTo(EvacuateTo) > FTNWKCombatSpaces::ChildAlarm)
    {
        return; // On his way, and where he is going is still out of it.
    }

    TArray<FVector, TInlineAllocator<8>> Places;
    TArray<AActor*, TInlineAllocator<8>> Adults;
    for (const TWeakObjectPtr<AActor>& Weak : TheGuardians)
    {
        if (AActor* Adult = Weak.Get())
        {
            Places.Add(Adult->GetActorLocation());
            Adults.Add(Adult);
        }
    }
    const FTNWKEvacuation Plan = Spaces.PlanEvacuation(Location, Places);
    if (!Plan.bReachable)
    {
        // No way out in time: the restart comes before anything can happen to him.
        bRestartAsked = true;
        UE_LOG(LogTNWKEssential, Warning, TEXT("No way out of a combat space for Archie at %s: last-safe restart."), *Location.ToCompactString());
        OnRestart.Broadcast(ETNWKHarmOutcome::RestartLastSafe, FTNWKCombatSpaces::ChildId());
        return;
    }
    if (!bEvacuating || !EvacuateTo.Equals(Plan.Destination, 100.0))
    {
        bEvacuating = true;
        EvacuateTo = Plan.Destination;
        TheAdult = Adults[Plan.Guardian];
        if (UTNWKCompanionComponent* His = Child->FindComponentByClass<UTNWKCompanionComponent>())
        {
            His->WithdrawTo(Plan.Destination, FTNWKCombatSpaces::ChildSpeed);
        }
        if (UTNWKCompanionComponent* Theirs = Adults[Plan.Guardian]->FindComponentByClass<UTNWKCompanionComponent>())
        {
            // Just outside him, between him and the noise.
            const FVector Beside = (Location - Plan.Destination).GetSafeNormal2D() * 90.0;
            Theirs->WithdrawTo(Plan.Destination + Beside, FTNWKCombatSpaces::AdultSpeed);
        }
        OnChildEvacuated.Broadcast(Plan);
    }
}

void UTNWKEssentialSubsystem::EndEvacuation()
{
    if (bEvacuating)
    {
        for (const TWeakObjectPtr<AActor>& Weak : { TheChild, TheAdult })
        {
            const AActor* Person = Weak.Get();
            if (UTNWKCompanionComponent* Companion = Person != nullptr ? Person->FindComponentByClass<UTNWKCompanionComponent>() : nullptr)
            {
                Companion->EndWithdraw();
            }
        }
    }
    bEvacuating = false;
    bRestartAsked = false;
}

bool UTNWKEssentialSubsystem::IsHidden(const FVector& Point) const
{
    const UWorld* World = GetWorld();
    const APlayerController* Controller = World != nullptr ? World->GetFirstPlayerController() : nullptr;
    const APlayerCameraManager* Camera = Controller != nullptr ? Controller->PlayerCameraManager.Get() : nullptr;
    if (Camera == nullptr)
    {
        return true;
    }
    FTNWKCompanionLeader View;
    View.ViewLocation = Camera->GetCameraLocation();
    View.ViewForward = Camera->GetCameraRotation().Vector();
    View.ViewConeCos = FMath::Cos(FMath::DegreesToRadians(FMath::Min(Camera->GetFOVAngle() * 0.5f + 8.0f, 89.0f)));
    if (!View.CanSee(Point, 120.0))
    {
        return true;
    }
    // In front of the camera, but behind something solid.
    FHitResult Hit;
    const FCollisionQueryParams Params(SCENE_QUERY_STAT(TNWKEssentialHidden), false);
    return World->LineTraceSingleByObjectType(Hit, View.ViewLocation, Point + FVector(0.0, 0.0, 120.0), FCollisionObjectQueryParams(ECC_WorldStatic), Params);
}

ETNWKHarmOutcome UTNWKEssentialSubsystem::ReportHarm(const FTNWKHarm& Harm)
{
    FTNWKEscapeRoute Route;
    const ETNWKHarmOutcome Outcome = Rules.Decide(Harm, Spaces, [this](const FVector& Point) { return IsHidden(Point); }, Route);
    if (Outcome == ETNWKHarmOutcome::Escape)
    {
        if (const UTNWKCompanionSubsystem* Companions = UTNWKCompanionSubsystem::Get(this))
        {
            if (UTNWKCompanionComponent* Companion = Companions->FindCompanion(Harm.PersonId))
            {
                Companion->WithdrawTo(Route.Points.Last(), Route.bByHorse ? FTNWKEssentialRules::HorseSpeed : FTNWKEssentialRules::HelpedSpeed);
            }
        }
        OnEscape.Broadcast(Harm.PersonId, Route);
    }
    else if (Outcome == ETNWKHarmOutcome::RestartCheckpoint || Outcome == ETNWKHarmOutcome::RestartLastSafe)
    {
        UE_LOG(LogTNWKEssential, Log, TEXT("%s was struck down%s: restarting."), *Harm.PersonId.ToString(), Harm.bByPlayer ? TEXT(" by the player") : TEXT(""));
        OnRestart.Broadcast(Outcome, Harm.PersonId);
    }
    return Outcome;
}

bool UTNWKEssentialSubsystem::MayPlace(FName PersonId, FVector Location) const
{
    const bool bMay = Spaces.MayPlace(PersonId, Location);
    if (!bMay)
    {
        UE_LOG(LogTNWKEssential, Warning, TEXT("Refused to place %s at %s: a combat space is within 40 m (D-CH-15)."), *PersonId.ToString(), *Location.ToCompactString());
    }
    return bMay;
}

bool UTNWKEssentialSubsystem::CanStartCombatAt(FVector Location) const
{
    TOptional<FVector> Child;
    if (const AActor* Archie = TheChild.Get())
    {
        Child = Archie->GetActorLocation();
    }
    return Spaces.MayStartFight(Location, Child);
}

void UTNWKEssentialSubsystem::SetChild(AActor* Child)
{
    EndEvacuation();
    TheChild = Child;
}

void UTNWKEssentialSubsystem::AddGuardian(AActor* Guardian)
{
    if (Guardian != nullptr)
    {
        TheGuardians.AddUnique(Guardian);
    }
}

void UTNWKEssentialSubsystem::ResetCombat()
{
    Spaces.Clear();
    EndEvacuation();
}
