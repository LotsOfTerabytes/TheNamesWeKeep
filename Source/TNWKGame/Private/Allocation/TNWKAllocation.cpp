#include "Allocation/TNWKAllocation.h"

#include "Engine/GameInstance.h"
#include "Script/TNWKMissionDirector.h"
#include "WorldState/StoryJournalState.h"
#include "WorldState/StoryWorld.h"
#include "WorldState/TNWKStorySubsystem.h"

#define LOCTEXT_NAMESPACE "TNWKAllocation"

// ---------------------------------------------------------------------------------------------------------------
// The spec

bool FTNWKAllocationSpec::IsNeutralVerb(const FString& Verb)
{
    static const TCHAR* const Loaded[] = {
        TEXT("steal"), TEXT("honest"), TEXT("good"), TEXT("bad"), TEXT("right"), TEXT("wrong"), TEXT("selfish"), TEXT("generous"), TEXT("trust"),
        TEXT("readiness"), TEXT("restitution"), TEXT("honour"), TEXT("honor"), TEXT("lose"), TEXT("gain")
    };
    // Whole words: "Close the lid" loses nothing. Anything but letters ends a word; digits and signs are a count or a price.
    FString Spaced = TEXT(" ");
    for (const TCHAR Letter : Verb)
    {
        if (FChar::IsDigit(Letter) || Letter == TEXT('$') || Letter == TEXT('+') || Letter == TEXT('%')) { return false; }
        Spaced.AppendChar(FChar::IsAlpha(Letter) ? Letter : TEXT(' '));
    }
    Spaced.AppendChar(TEXT(' '));
    for (const TCHAR* Word : Loaded)
    {
        if (Spaced.Contains(FString::Printf(TEXT(" %s "), Word), ESearchCase::IgnoreCase)) { return false; }
    }
    return !Verb.IsEmpty();
}

TArray<FString> FTNWKAllocationSpec::FindProblems() const
{
    TArray<FString> Problems;
    const FString Name = Id.ToString();
    if (Items.Num() == 0 || Items.Num() > MaxItems) { Problems.Add(FString::Printf(TEXT("%s: %d things; 1 to %d fit"), *Name, Items.Num(), MaxItems)); }
    if (Places.Num() == 0 || Places.Num() > MaxPlaces) { Problems.Add(FString::Printf(TEXT("%s: %d places; 1 to %d fit"), *Name, Places.Num(), MaxPlaces)); }
    if (Write != ETNWKAllocationWrite::Fund && Flag.IsNone()) { Problems.Add(FString::Printf(TEXT("%s: no choice flag"), *Name)); }
    if (Write == ETNWKAllocationWrite::Fund && Fund.Kind.IsNone()) { Problems.Add(FString::Printf(TEXT("%s: no fund kind"), *Name)); }

    static const TCHAR* const People[] = { TEXT("archie"), TEXT("child"), TEXT("baby"), TEXT("person"), TEXT("resident"), TEXT("nell"), TEXT("bea"), TEXT("rosa"), TEXT("june"), TEXT("nathan"), TEXT("silas") };
    TSet<FName> Seen;
    for (const FTNWKAllocationItem& Item : Items)
    {
        const FString ItemName = Item.Id.ToString();
        if (Item.Id.IsNone() || Seen.Contains(Item.Id)) { Problems.Add(FString::Printf(TEXT("%s: '%s' is unnamed or there twice"), *Name, *ItemName)); }
        Seen.Add(Item.Id);
        for (const TCHAR* Person : People)
        {
            if (ItemName.Equals(Person, ESearchCase::IgnoreCase)) { Problems.Add(FString::Printf(TEXT("%s: '%s' is a person, not a thing to allocate"), *Name, *ItemName)); }
        }
    }
    if (!IsNeutralVerb(CommitVerb.ToString())) { Problems.Add(FString::Printf(TEXT("%s: the commit verb '%s' judges, counts or is empty"), *Name, *CommitVerb.ToString())); }
    for (const FTNWKAllocationPlace& Place : Places)
    {
        if (Place.Id.IsNone()) { Problems.Add(FString::Printf(TEXT("%s: a place has no name"), *Name)); }
        if (!IsNeutralVerb(Place.Verb.ToString())) { Problems.Add(FString::Printf(TEXT("%s: '%s' judges, counts or is empty"), *Name, *Place.Verb.ToString())); }
        if (Write == ETNWKAllocationWrite::WholeLot && Place.Option.IsEmpty()) { Problems.Add(FString::Printf(TEXT("%s: %s means nothing in the record"), *Name, *Place.Id.ToString())); }
        if (!FMath::IsNearlyEqual(Place.Radius, Places[0].Radius)) { Problems.Add(FString::Printf(TEXT("%s: %s is easier to reach than another place"), *Name, *Place.Id.ToString())); }
    }
    return Problems;
}

// ---------------------------------------------------------------------------------------------------------------
// The model

bool FTNWKAllocation::Configure(const FTNWKAllocationSpec& InSpec, TArray<FString>* OutProblems)
{
    const TArray<FString> Problems = InSpec.FindProblems();
    if (OutProblems) { *OutProblems = Problems; }
    if (Problems.Num() > 0) { return false; }
    Spec = InSpec;
    PeopleToSeat = 0;
    Seats = 0;
    Seated = 0;
    Restart();
    return true;
}

void FTNWKAllocation::Restart()
{
    Where.Init(FName(), Spec.Items.Num());
    Done.Reset();
    Reading = NAME_None;
    Seated = 0;
    bCommitted = false;
}

void FTNWKAllocation::SetPeople(int32 People, int32 SeatsFound)
{
    PeopleToSeat = FMath::Max(0, People);
    Seats = FMath::Max(SeatsFound, PeopleToSeat);
    Seated = FMath::Min(Seated, PeopleToSeat);
}

void FTNWKAllocation::SeatOne()
{
    Seated = FMath::Min(Seated + 1, PeopleToSeat);
}

int32 FTNWKAllocation::FindItem(FName Item) const
{
    return Spec.Items.IndexOfByPredicate([Item](const FTNWKAllocationItem& Each) { return Each.Id == Item; });
}

void FTNWKAllocation::Group(int32 Index, TArray<int32>& Out) const
{
    Out.Reset();
    const FName Bundle = Spec.Items[Index].Bundle;
    if (Bundle.IsNone())
    {
        Out.Add(Index);
        return;
    }
    for (int32 Each = 0; Each < Spec.Items.Num(); ++Each)
    {
        if (Spec.Items[Each].Bundle == Bundle) { Out.Add(Each); }
    }
}

bool FTNWKAllocation::Read(FName Item)
{
    const int32 Index = FindItem(Item);
    if (bCommitted || Index == INDEX_NONE || Spec.Items[Index].Detail.IsEmpty() || !Reading.IsNone()) { return false; }
    Reading = Item;
    return true;
}

bool FTNWKAllocation::CanTake(FName Item) const
{
    const int32 Index = FindItem(Item);
    return !bCommitted && Index != INDEX_NONE && !Spec.Items[Index].bFixed && Reading.IsNone() && IsEveryoneSeated();
}

FName FTNWKAllocation::PlaceOf(FName Item) const
{
    const int32 Index = FindItem(Item);
    return Index != INDEX_NONE ? Where[Index] : FName();
}

int32 FTNWKAllocation::NumIn(FName Place) const
{
    int32 Total = 0;
    for (const FName Each : Where) { Total += !Each.IsNone() && Each == Place ? 1 : 0; }
    return Total;
}

bool FTNWKAllocation::IsFull() const
{
    if (Spec.Write != ETNWKAllocationWrite::Load) { return false; }
    int32 Total = 0;
    for (const FName Each : Where) { Total += Each.IsNone() ? 0 : 1; }
    return Total >= Spec.Capacity;
}

bool FTNWKAllocation::Put(FName Item, FName Place)
{
    if (!CanTake(Item) || !Spec.Places.ContainsByPredicate([Place](const FTNWKAllocationPlace& Each) { return Each.Id == Place; })) { return false; }
    const int32 Index = FindItem(Item);
    if (Where[Index] == Place || (Where[Index].IsNone() && IsFull())) { return false; }
    FStepDone Step;
    Group(Index, Step.Moved);
    for (const int32 Each : Step.Moved)
    {
        Step.From.Add(Where[Each]);
        Where[Each] = Place;
    }
    Done.Add(MoveTemp(Step));
    return true;
}

bool FTNWKAllocation::Undo()
{
    if (!CanUndo()) { return false; }
    const FStepDone Step = Done.Pop();
    for (int32 Index = 0; Index < Step.Moved.Num(); ++Index) { Where[Step.Moved[Index]] = Step.From[Index]; }
    return true;
}

bool FTNWKAllocation::CanCommit() const
{
    if (bCommitted || !Reading.IsNone() || !IsEveryoneSeated()) { return false; }
    FName Together;
    int32 PutCount = 0;
    for (int32 Index = 0; Index < Where.Num(); ++Index)
    {
        if (Spec.Items[Index].bFixed) { continue; }
        if (Where[Index].IsNone())
        {
            if (Spec.Write != ETNWKAllocationWrite::Load) { return false; }
            continue;
        }
        if (PutCount > 0 && Where[Index] != Together && Spec.Write == ETNWKAllocationWrite::WholeLot) { return false; }
        Together = Where[Index];
        ++PutCount;
    }
    return PutCount > 0;
}

FTNWKAllocationResult FTNWKAllocation::MakeResult() const
{
    FTNWKAllocationResult Result;
    Result.Write = Spec.Write;
    Result.Flag = Spec.Flag;
    Result.Fund = Spec.Fund;
    if (Spec.Write == ETNWKAllocationWrite::Load)
    {
        TArray<FString> Loaded;
        for (int32 Index = 0; Index < Where.Num(); ++Index)
        {
            if (!Where[Index].IsNone()) { Loaded.Add(Spec.Items[Index].Id.ToString()); }
        }
        Result.Value = FTNWKChoiceValue::MakeList(Loaded);
    }
    else if (Spec.Write == ETNWKAllocationWrite::WholeLot)
    {
        for (int32 Index = 0; Index < Where.Num(); ++Index)
        {
            const FName In = Where[Index];
            if (In.IsNone()) { continue; }
            if (const FTNWKAllocationPlace* Place = Spec.Places.FindByPredicate([In](const FTNWKAllocationPlace& Each) { return Each.Id == In; }))
            {
                Result.Value = FTNWKChoiceValue::MakeString(Place->Option);
                break;
            }
        }
    }
    return Result;
}

bool FTNWKAllocation::Commit(const FTNWKAllocationWriter& Writer)
{
    if (!CanCommit() || !Writer) { return false; }
    bCommitted = true; // Before the write: whatever the write sets off cannot commit again.
    if (!Writer(MakeResult()))
    {
        bCommitted = false;
        return false;
    }
    return true;
}

FTNWKAllocationWriter FTNWKAllocation::MakeGameWriter(UGameInstance* Game)
{
    const TWeakObjectPtr<UGameInstance> WeakGame(Game);
    return [WeakGame](const FTNWKAllocationResult& Result)
    {
        const UGameInstance* Live = WeakGame.Get();
        if (!Live) { return false; }
        if (Result.Write != ETNWKAllocationWrite::Fund)
        {
            UTNWKMissionDirector* Missions = Live->GetSubsystem<UTNWKMissionDirector>();
            return Missions && Missions->CommitChoice(Result.Flag, Result.Value);
        }
        const UTNWKStorySubsystem* Story = Live->GetSubsystem<UTNWKStorySubsystem>();
        FStoryJournalState* Journal = Story ? Story->GetJournalState() : nullptr;
        if (!Journal) { return false; }
        bool bWritten = false;
        Journal->Mutate([&bWritten, &Result](FStoryWorld& World) { bWritten = World.AddFund(Result.Fund).bOk; });
        return bWritten;
    };
}

// ---------------------------------------------------------------------------------------------------------------
// The hand

TOptional<FVector2D> FTNWKAllocationHand::OnPlane(const FVector& RayOrigin, const FVector& RayDirection, const FTransform& Surface, double Reach)
{
    const FVector Origin = Surface.InverseTransformPositionNoScale(RayOrigin);
    const FVector Direction = Surface.InverseTransformVectorNoScale(RayDirection.GetSafeNormal());
    if (Origin.Z <= 0.0 || Direction.Z > -0.02) { return TOptional<FVector2D>(); } // From above, looking down at it.
    const double Along = -Origin.Z / Direction.Z;
    const FVector2D At(Origin.X + Direction.X * Along, Origin.Y + Direction.Y * Along);
    return At.Size() <= Reach ? TOptional<FVector2D>(At) : TOptional<FVector2D>();
}

FTNWKAllocationHand::EHappened FTNWKAllocationHand::Step(FTNWKAllocation& Surface, const FTNWKAllocationHandInput& Input, const FTNWKAllocationWriter& Writer)
{
    OverItem = NAME_None;
    OverPlace = NAME_None;
    if (Surface.IsCommitted())
    {
        LetGo();
        return EHappened::Nothing;
    }
    if (Input.Hand.IsSet())
    {
        const FVector2D Hand = Input.Hand.GetValue();
        double Nearest = ReachCm;
        for (const FTNWKAllocationItem& Item : Surface.GetSpec().Items)
        {
            const double Away = FVector2D::Distance(Item.Home, Hand);
            if (Away < Nearest && Surface.PlaceOf(Item.Id).IsNone())
            {
                Nearest = Away;
                OverItem = Item.Id;
            }
        }
        for (const FTNWKAllocationPlace& Place : Surface.GetSpec().Places)
        {
            if (FVector2D::Distance(Place.Centre, Hand) <= Place.Radius) { OverPlace = Place.Id; }
        }
    }

    if (!Holding.IsNone())
    {
        const bool bRelease = bToggleHolds ? Input.bPrimaryPressed : !Input.bPrimaryDown;
        if (Input.bBackPressed)
        {
            LetGo();
            return EHappened::Dropped;
        }
        if (!bRelease) { return EHappened::Nothing; }
        const FName Item = Holding;
        LetGo();
        return !OverPlace.IsNone() && Surface.Put(Item, OverPlace) ? EHappened::PutDown : EHappened::Dropped;
    }

    if (Input.bBackPressed && Surface.Undo())
    {
        LetGo();
        return EHappened::Undone;
    }
    if (Input.bReadPressed && !OverItem.IsNone() && Surface.Read(OverItem)) { return EHappened::Read; }
    if (Input.bPrimaryPressed && !OverItem.IsNone() && Surface.CanTake(OverItem))
    {
        LetGo();
        Holding = OverItem;
        return EHappened::Took;
    }

    // Tying it off: over the place it is in, a hold of the player's own length. Letting go changes nothing.
    const bool bCouldTie = !OverPlace.IsNone() && Surface.NumIn(OverPlace) > 0 && Surface.CanCommit();
    if (Input.bPrimaryPressed) { bTying = bCouldTie && !(bToggleHolds && bTying); }
    else if (!bCouldTie || (!bToggleHolds && !Input.bPrimaryDown)) { bTying = false; }
    CommitSeconds = bTying ? CommitSeconds + Input.DeltaSeconds : 0.0f;
    if (bTying && CommitSeconds >= FMath::Clamp(HoldSeconds, 0.3f, 2.0f))
    {
        LetGo();
        if (Surface.Commit(Writer)) { return EHappened::Committed; }
    }
    return EHappened::Nothing;
}

// ---------------------------------------------------------------------------------------------------------------
// The surfaces the story needs

FTNWKAllocationSpec TNWKAllocationKit::WagePackets()
{
    FTNWKAllocationSpec Spec;
    Spec.Id = TEXT("c1_01.wage_packets");
    Spec.Flag = TEXT("c1_01.wage_packets");
    Spec.CommitVerb = LOCTEXT("Tie", "Tie the bundle");
    const auto Envelope = [&Spec](const TCHAR* Id, const FText& Label, const FText& Detail, double X, double Y)
    {
        FTNWKAllocationItem& Item = Spec.Items.AddDefaulted_GetRef();
        Item.Id = Id;
        Item.Label = Label;
        Item.Detail = Detail;
        Item.Bundle = TEXT("wages");
        Item.Home = FVector2D(X, Y);
    };
    // DIALOGUE_DRAFT.md names M. Dorsey, and the forty-one dollars. New detail: the other three names and amounts, which
    // make up the forty-one with hers or his. The writers own them.
    Envelope(TEXT("envelope_dorsey"), LOCTEXT("Dorsey", "M. Dorsey"), LOCTEXT("DorseyPay", "Fourteen days. Eleven dollars twenty."), 0.0, -27.0);
    Envelope(TEXT("envelope_aldous"), LOCTEXT("Aldous", "C. Aldous"), LOCTEXT("AldousPay", "Fourteen days. Eleven dollars twenty."), 0.0, -9.0);
    Envelope(TEXT("envelope_pruitt"), LOCTEXT("Pruitt", "J. Pruitt"), LOCTEXT("PruittPay", "Twelve days. Nine dollars sixty."), 0.0, 9.0);
    Envelope(TEXT("envelope_finch"), LOCTEXT("Finch", "W. Finch"), LOCTEXT("FinchPay", "Twelve days. Nine dollars."), 0.0, 27.0);
    FTNWKAllocationItem& Cash = Spec.Items.AddDefaulted_GetRef();
    Cash.Id = TEXT("company_cash");
    Cash.Label = LOCTEXT("CompanyCash", "Company cash");
    Cash.bFixed = true;
    Cash.Home = FVector2D(26.0, 0.0);
    FTNWKAllocationPlace& Satchel = Spec.Places.AddDefaulted_GetRef();
    Satchel.Id = TEXT("satchel");
    Satchel.Verb = LOCTEXT("InSatchel", "Put in the satchel");
    Satchel.Option = TEXT("returned");
    Satchel.Centre = FVector2D(-34.0, -30.0);
    FTNWKAllocationPlace& Saddlebag = Spec.Places.AddDefaulted_GetRef();
    Saddlebag.Id = TEXT("saddlebag");
    Saddlebag.Verb = LOCTEXT("InSaddlebag", "Put in the saddlebag");
    Saddlebag.Option = TEXT("kept");
    Saddlebag.Centre = FVector2D(-34.0, 30.0);
    return Spec;
}

FTNWKAllocationSpec TNWKAllocationKit::Cargo(int32 Slots)
{
    FTNWKAllocationSpec Spec;
    Spec.Id = TEXT("c5_02.cargo");
    Spec.Flag = TEXT("c5_02.cargo");
    Spec.Write = ETNWKAllocationWrite::Load;
    Spec.Capacity = FMath::Clamp(Slots, 1, 3);
    Spec.CommitVerb = LOCTEXT("TieDown", "Tie down the load");
    Spec.TakeSound = TEXT("wood");
    Spec.PutSound = TEXT("wood");
    const auto Pile = [&Spec](const TCHAR* Id, const FText& Label, double Y)
    {
        FTNWKAllocationItem& Item = Spec.Items.AddDefaulted_GetRef();
        Item.Id = Id;
        Item.Label = Label;
        Item.Home = FVector2D(0.0, Y);
    };
    Pile(TEXT("tools"), LOCTEXT("Tools", "Tools"), -30.0);
    Pile(TEXT("household_goods"), LOCTEXT("Household", "Household goods"), 0.0);
    Pile(TEXT("provisions"), LOCTEXT("Provisions", "Provisions"), 30.0);
    FTNWKAllocationPlace& Bed = Spec.Places.AddDefaulted_GetRef();
    Bed.Id = TEXT("wagon");
    Bed.Verb = LOCTEXT("Load", "Load");
    Bed.Centre = FVector2D(-40.0, 0.0);
    return Spec;
}

FTNWKAllocationSpec TNWKAllocationKit::FundEntry(FName Kind, int32 Dollars, bool bLegitimate, const FText& Label, const FText& Verb)
{
    FTNWKAllocationSpec Spec;
    Spec.Id = FName(FString::Printf(TEXT("fund.%s"), *Kind.ToString()));
    Spec.Write = ETNWKAllocationWrite::Fund;
    Spec.Fund.Kind = Kind;
    Spec.Fund.Amount = Dollars;
    Spec.Fund.bLegitimate = bLegitimate;
    Spec.CommitVerb = LOCTEXT("CloseLid", "Close the lid");
    FTNWKAllocationItem& Money = Spec.Items.AddDefaulted_GetRef();
    Money.Id = TEXT("money");
    Money.Label = Label;
    FTNWKAllocationPlace& Place = Spec.Places.AddDefaulted_GetRef();
    Place.Id = TEXT("there");
    Place.Verb = Verb;
    Place.Centre = FVector2D(-34.0, 0.0);
    return Spec;
}

#undef LOCTEXT_NAMESPACE
