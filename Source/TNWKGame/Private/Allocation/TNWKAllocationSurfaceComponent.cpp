#include "Allocation/TNWKAllocationSurfaceComponent.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Play/TNWKPlayHudSubsystem.h"
#include "Player/TNWKPlayerCharacter.h"
#include "Player/TNWKPlayerController.h"

#define LOCTEXT_NAMESPACE "TNWKAllocation"

DEFINE_LOG_CATEGORY_STATIC(LogTNWKAllocation, Log, All);

UTNWKAllocationSurfaceComponent::UTNWKAllocationSurfaceComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false; // Nothing to do until it is opened.
    PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

bool UTNWKAllocationSurfaceComponent::Open(const FTNWKAllocationSpec& Spec)
{
    TArray<FString> Problems;
    if (!Allocation.Configure(Spec, &Problems))
    {
        for (const FString& Problem : Problems) { UE_LOG(LogTNWKAllocation, Error, TEXT("%s"), *Problem); }
        return false;
    }
    if (!Writer)
    {
        const UWorld* World = GetWorld();
        Writer = FTNWKAllocation::MakeGameWriter(World ? World->GetGameInstance() : nullptr);
    }
    AlreadyRead.Reset();
    Hand.LetGo();
    bOpen = true;
    SetComponentTickEnabled(true);
    return true;
}

void UTNWKAllocationSurfaceComponent::Close()
{
    bOpen = false;
    Hand.LetGo();
    SetComponentTickEnabled(false);
    const UWorld* World = GetWorld();
    const UGameInstance* Game = World ? World->GetGameInstance() : nullptr;
    ForgetPrompt(Game ? Game->GetSubsystem<UTNWKPlayHudSubsystem>() : nullptr);
}

void UTNWKAllocationSurfaceComponent::Restart()
{
    Allocation.Restart();
    Hand.LetGo();
}

void UTNWKAllocationSurfaceComponent::BindItem(FName Item, USceneComponent* Thing)
{
    Things.Add(Item, Thing);
}

void UTNWKAllocationSurfaceComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    const UWorld* World = GetWorld();
    const UGameInstance* Game = World ? World->GetGameInstance() : nullptr;
    const ATNWKPlayerController* Player = World ? Cast<ATNWKPlayerController>(World->GetFirstPlayerController()) : nullptr;
    const ATNWKPlayerCharacter* Character = Player ? Player->GetPlayerCharacter() : nullptr;
    UTNWKPlayHudSubsystem* Hud = Game ? Game->GetSubsystem<UTNWKPlayHudSubsystem>() : nullptr;
    if (!bOpen || !Character || !Hud) { return; }
    if (Hud->IsMenuOpen()) { return; } // Reading one.
    Allocation.PutBack(); // The page is closed: the envelope goes back in the bundle.

    const bool bHere = Player->HasGameplayControl() && FVector::Dist2D(Character->GetActorLocation(), GetComponentLocation()) <= StandWithin;
    TOptional<FVector2D> At;
    if (bHere)
    {
        FVector Eye = FVector::ZeroVector;
        FRotator Look = FRotator::ZeroRotator;
        Player->GetPlayerViewPoint(Eye, Look);
        At = FTNWKAllocationHand::OnPlane(Eye, Look.Vector(), GetComponentTransform(), HandReach);
    }
    else if (!Hand.GetHolding().IsNone())
    {
        Hand.LetGo(); // Walking off puts it back; nothing is lost by looking up.
    }

    const FTNWKPlayerInputFrame& Frame = Player->GetLastInputFrame();
    const FTNWKHoldSettings Hold = Character->GetHoldSettings();
    Hand.HoldSeconds = Hold.HoldSeconds;
    Hand.bToggleHolds = Hold.bToggle;
    FTNWKAllocationHandInput Input;
    Input.DeltaSeconds = DeltaTime;
    Input.Hand = At;
    if (bHere)
    {
        Input.bPrimaryPressed = Frame.bPrimaryPressed;
        Input.bPrimaryDown = Frame.bPrimaryDown;
        Input.bReadPressed = Frame.bAdjustPressed;
        Input.bBackPressed = Frame.bBackPressed;
    }
    const FTNWKAllocationHand::EHappened What = Hand.Step(Allocation, Input, Writer);
    MoveThings(DeltaTime, At);
    if (bHere) { ShowPrompt(*Hud); }
    else { ForgetPrompt(Hud); }

    if (What == FTNWKAllocationHand::EHappened::Read) { ShowPage(*Hud); }
    if (What == FTNWKAllocationHand::EHappened::Committed) { ForgetPrompt(Hud); }
    if (What != FTNWKAllocationHand::EHappened::Nothing)
    {
        const FTNWKAllocationSpec& Spec = Allocation.GetSpec();
        const FName Sound = What == FTNWKAllocationHand::EHappened::Committed ? Spec.CommitSound
            : What == FTNWKAllocationHand::EHappened::Took || What == FTNWKAllocationHand::EHappened::Read ? Spec.TakeSound : Spec.PutSound;
        OnHappened.Broadcast(What, Sound); // Last: the listener may close this.
    }
}

void UTNWKAllocationSurfaceComponent::MoveThings(float DeltaSeconds, const TOptional<FVector2D>& HandAt)
{
    const FTNWKAllocationSpec& Spec = Allocation.GetSpec();
    const FName HeldItem = Hand.GetHolding();
    const FTNWKAllocationItem* Held = Spec.Items.FindByPredicate([HeldItem](const FTNWKAllocationItem& Each) { return !HeldItem.IsNone() && Each.Id == HeldItem; });
    const double Ease = 1.0 - FMath::Exp(-14.0 * DeltaSeconds);
    for (int32 Index = 0; Index < Spec.Items.Num(); ++Index)
    {
        const FTNWKAllocationItem& Item = Spec.Items[Index];
        USceneComponent* Thing = Things.FindRef(Item.Id).Get();
        if (!Thing) { continue; }
        // A thing in a place lies there in a neat stack; a thing in the hand goes with the hand, and its bundle too.
        const double Stack = 0.6 * Index;
        FVector Want(Item.Home.X, Item.Home.Y, 0.0);
        const FName In = Allocation.PlaceOf(Item.Id);
        if (const FTNWKAllocationPlace* Place = Spec.Places.FindByPredicate([In](const FTNWKAllocationPlace& Each) { return !In.IsNone() && Each.Id == In; }))
        {
            Want = FVector(Place->Centre.X, Place->Centre.Y, Stack);
        }
        else if (Held && HandAt.IsSet() && (Item.Id == Held->Id || (!Held->Bundle.IsNone() && Item.Bundle == Held->Bundle)))
        {
            Want = FVector(HandAt->X, HandAt->Y, LiftCm + Stack);
        }
        const FVector Now = GetComponentTransform().InverseTransformPositionNoScale(Thing->GetComponentLocation());
        if (Now.Equals(Want, 0.05)) { continue; }
        Thing->SetWorldLocation(GetComponentTransform().TransformPositionNoScale(FMath::Lerp(Now, Want, Ease)));
    }
}

void UTNWKAllocationSurfaceComponent::ForgetPrompt(UTNWKPlayHudSubsystem* Hud)
{
    if (bMyPrompt && Hud && Hud->GetPrompt().IsSet() && Hud->GetPrompt()->Verb.EqualTo(MyVerb)) { Hud->ClearPrompt(); }
    bMyPrompt = false;
}

void UTNWKAllocationSurfaceComponent::ShowPrompt(UTNWKPlayHudSubsystem& Hud)
{
    // Every option gets the same button, the same ring and the same words' weight.
    const FTNWKAllocationSpec& Spec = Allocation.GetSpec();
    const FName OverPlace = Hand.GetOverPlace();
    const FName OverItem = Hand.GetOverItem();
    FTNWKPlayPrompt Next;
    if (!Hand.GetHolding().IsNone())
    {
        const FTNWKAllocationPlace* Place = Spec.Places.FindByPredicate([OverPlace](const FTNWKAllocationPlace& Each) { return Each.Id == OverPlace; });
        if (Place && !Allocation.IsFull()) { Next.Verb = Place->Verb; }
    }
    else if (!OverPlace.IsNone() && Allocation.NumIn(OverPlace) > 0 && Allocation.CanCommit())
    {
        Next.Verb = Spec.CommitVerb;
        Next.bHold = true;
        Next.Progress = Hand.GetCommitProgress();
    }
    else if (!OverItem.IsNone())
    {
        const FTNWKAllocationItem* Item = Spec.Items.FindByPredicate([OverItem](const FTNWKAllocationItem& Each) { return Each.Id == OverItem; });
        if (Item && !Item->Detail.IsEmpty() && !AlreadyRead.Contains(OverItem))
        {
            Next.Verb = LOCTEXT("Read", "Read");
            Next.Button = ETNWKPromptButton::Adjust;
        }
        else if (Allocation.CanTake(OverItem)) { Next.Verb = LOCTEXT("PickUp", "Pick up"); }
    }
    if (Next.Verb.IsEmpty())
    {
        ForgetPrompt(&Hud);
        return;
    }
    Hud.SetPrompt(Next);
    MyVerb = Next.Verb;
    bMyPrompt = true;
}

void UTNWKAllocationSurfaceComponent::ShowPage(UTNWKPlayHudSubsystem& Hud)
{
    const FName Reading = Allocation.GetReading();
    const FTNWKAllocationItem* Item = Allocation.GetSpec().Items.FindByPredicate([Reading](const FTNWKAllocationItem& Each) { return Each.Id == Reading; });
    if (!Item) { return; }
    AlreadyRead.Add(Reading);
    FTNWKPlayMenu Page;
    Page.Title = Item->Label;
    Page.Body.Add(Item->Detail);
    Page.Buttons.Add(LOCTEXT("PutBack", "Put it back"));
    Page.bFullScreen = false;
    Page.BackButton = 0;
    Hud.OpenMenu(Page, FTNWKOnMenuChosen());
}

#undef LOCTEXT_NAMESPACE
