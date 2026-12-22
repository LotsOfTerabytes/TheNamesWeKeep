// TNWK.Allocation.*: one write per commit, and no option dressed as the right one.

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Allocation/TNWKAllocation.h"
#include "Misc/AutomationTest.h"
#include "WorldState/StoryContent.h"
#include "WorldState/StoryContentLoader.h"

namespace TNWKAllocationTests
{
    constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

    struct FWrites
    {
        TArray<FTNWKAllocationResult> All;
        bool bAccept = true;

        FTNWKAllocationWriter Writer()
        {
            return [this](const FTNWKAllocationResult& Result)
            {
                All.Add(Result);
                return bAccept;
            };
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKAllocationSingleWriteTest, "TNWK.Allocation.SingleWrite", TNWKAllocationTests::Flags)

bool FTNWKAllocationSingleWriteTest::RunTest(const FString& Parameters)
{
    using namespace TNWKAllocationTests;
    using EHappened = FTNWKAllocationHand::EHappened;

    // The wages, by hand, both ways.
    struct FWay
    {
        const TCHAR* Place;
        const TCHAR* Option;
    };
    for (const FWay& Way : { FWay{ TEXT("satchel"), TEXT("returned") }, FWay{ TEXT("saddlebag"), TEXT("kept") } })
    {
        FWrites Writes;
        FTNWKAllocation Table;
        if (!TestTrue(TEXT("The wages can be set out"), Table.Configure(TNWKAllocationKit::WagePackets()))) { return false; }
        const FTNWKAllocationSpec& Spec = Table.GetSpec();
        const FTNWKAllocationPlace* Place = Spec.Places.FindByPredicate([&Way](const FTNWKAllocationPlace& Each) { return Each.Id == FName(Way.Place); });
        if (!TestNotNull(TEXT("The place"), Place)) { return false; }

        FTNWKAllocationHand Hand;
        FTNWKAllocationHandInput Input;
        Input.DeltaSeconds = 0.05f;
        Input.Hand = Spec.Items[0].Home;
        Input.bReadPressed = true;
        TestTrue(TEXT("Read the first"), Hand.Step(Table, Input, Writes.Writer()) == EHappened::Read);
        Input.bReadPressed = false;
        TestFalse(TEXT("Nothing moves while one is out"), Table.Put(Spec.Items[1].Id, Place->Id));
        Table.PutBack();

        Input.bPrimaryPressed = true;
        Input.bPrimaryDown = true;
        TestTrue(TEXT("Take the bundle"), Hand.Step(Table, Input, Writes.Writer()) == EHappened::Took);
        Input.bPrimaryPressed = false;
        Input.Hand = Place->Centre;
        TestTrue(TEXT("Carry it"), Hand.Step(Table, Input, Writes.Writer()) == EHappened::Nothing);
        Input.bPrimaryDown = false;
        TestTrue(TEXT("Put it down"), Hand.Step(Table, Input, Writes.Writer()) == EHappened::PutDown);
        TestEqual(TEXT("All four together"), Table.NumIn(Place->Id), 4);
        TestTrue(TEXT("The company cash stays"), Table.PlaceOf(TEXT("company_cash")).IsNone());
        TestEqual(TEXT("Nothing written yet"), Writes.All.Num(), 0);

        // A change of mind costs nothing.
        Input.bBackPressed = true;
        TestTrue(TEXT("Take it back"), Hand.Step(Table, Input, Writes.Writer()) == EHappened::Undone);
        Input.bBackPressed = false;
        TestEqual(TEXT("On the table again"), Table.NumIn(Place->Id), 0);
        TestTrue(TEXT("Put it down again"), Table.Put(Spec.Items[2].Id, Place->Id));

        // The write is refused once, then taken once, and then there is nothing more to write.
        const auto Tie = [&Hand, &Table, &Input, &Writes]()
        {
            Input.bPrimaryPressed = true;
            Input.bPrimaryDown = true;
            int32 Committed = 0;
            for (int32 Frame = 0; Frame < 60; ++Frame)
            {
                Committed += Hand.Step(Table, Input, Writes.Writer()) == EHappened::Committed ? 1 : 0;
                Input.bPrimaryPressed = false;
            }
            Input.bPrimaryDown = false;
            Hand.Step(Table, Input, Writes.Writer());
            return Committed;
        };
        Writes.bAccept = false;
        TestEqual(TEXT("Refused"), Tie(), 0);
        TestFalse(TEXT("Still open"), Table.IsCommitted());
        TestEqual(TEXT("Asked once for one hold"), Writes.All.Num(), 1);
        Writes.All.Reset();
        Writes.bAccept = true;
        TestEqual(TEXT("Committed once"), Tie(), 1);
        TestEqual(TEXT("A second hold does nothing"), Tie(), 0);
        TestFalse(TEXT("Nor a direct call"), Table.Commit(Writes.Writer()));
        TestFalse(TEXT("Nor an undo"), Table.Undo());
        if (TestEqual(TEXT("One write"), Writes.All.Num(), 1))
        {
            TestTrue(TEXT("To the choice"), Writes.All[0].Flag == FName(TEXT("c1_01.wage_packets")));
            TestEqual(TEXT("With its option"), Writes.All[0].Value.ToRecordString(), FString(Way.Option));
        }
    }

    // C5_02 at each band: everyone first, then what fits.
    for (int32 Slots = 1; Slots <= 3; ++Slots)
    {
        FWrites Writes;
        FTNWKAllocation Wagon;
        if (!TestTrue(TEXT("The cargo can be set out"), Wagon.Configure(TNWKAllocationKit::Cargo(Slots)))) { return false; }
        Wagon.SetPeople(9, 7);
        TestTrue(TEXT("A wagon short of seats gets more"), Wagon.GetSeats() >= 9);
        TestFalse(TEXT("Nothing is loaded before people"), Wagon.Put(TEXT("tools"), TEXT("wagon")));
        for (int32 Person = 0; Person < 9; ++Person) { Wagon.SeatOne(); }
        int32 Fitted = 0;
        for (const FTNWKAllocationItem& Pile : Wagon.GetSpec().Items) { Fitted += Wagon.Put(Pile.Id, TEXT("wagon")) ? 1 : 0; }
        TestEqual(TEXT("As many as there is room for"), Fitted, Slots);
        TestTrue(TEXT("Off they go"), Wagon.Commit(Writes.Writer()));
        if (TestEqual(TEXT("One write for the load"), Writes.All.Num(), 1)) { TestEqual(TEXT("Listing it"), Writes.All[0].Value.List.Num(), Slots); }
    }

    // The jar.
    FWrites Writes;
    FTNWKAllocation Jar;
    const FTNWKAllocationSpec Deposit = TNWKAllocationKit::FundEntry(TEXT("subscriptions"), 5, true, FText::FromString(TEXT("Subscription money")), FText::FromString(TEXT("Put in the jar")));
    TestTrue(TEXT("The jar can be set out"), Jar.Configure(Deposit) && Jar.Put(TEXT("money"), TEXT("there")) && Jar.Commit(Writes.Writer()));
    TestTrue(TEXT("One fund entry"), Writes.All.Num() == 1 && Writes.All[0].Fund.Kind == FName(TEXT("subscriptions")) && Writes.All[0].Fund.Amount == 5);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKAllocationNeutralityTest, "TNWK.Allocation.Neutrality", TNWKAllocationTests::Flags)

bool FTNWKAllocationNeutralityTest::RunTest(const FString& Parameters)
{
    const TSharedRef<FStoryContent> Content = MakeShared<FStoryContent>();
    TArray<FString> Errors;
    if (!FStoryContentLoader::LoadFromDirectory(FStoryContentLoader::DefaultDataDir(), *Content, Errors))
    {
        for (const FString& Error : Errors) { AddError(Error); }
        return false;
    }
    const FTNWKAllocationSpec Wages = TNWKAllocationKit::WagePackets();
    const FTNWKAllocationSpec Cargo = TNWKAllocationKit::Cargo(3);
    for (const FTNWKAllocationSpec* Spec : { &Wages, &Cargo })
    {
        for (const FString& Problem : Spec->FindProblems()) { AddError(Problem); }
        // Every option of the record can be reached by hand, and no other.
        const FStoryChoiceDef* Choice = nullptr;
        for (const FStoryMissionDef& Mission : Content->Missions)
        {
            for (const FStoryChoiceDef& Each : Mission.Choices)
            {
                if (Each.Id == Spec->Flag) { Choice = &Each; }
            }
        }
        if (!TestNotNull(TEXT("The record has this choice"), Choice)) { continue; }
        TArray<FString> Offered;
        if (Spec->Write == ETNWKAllocationWrite::Load)
        {
            for (const FTNWKAllocationItem& Item : Spec->Items) { Offered.Add(Item.Id.ToString()); }
        }
        else
        {
            for (const FTNWKAllocationPlace& Place : Spec->Places) { Offered.Add(Place.Option); }
        }
        TestEqual(TEXT("As many options as the record"), Offered.Num(), Choice->Options.Num());
        for (const FStoryCoreValue& Option : Choice->Options) { TestTrue(FString::Printf(TEXT("%s is offered"), *Option.ToJsString()), Offered.Contains(Option.ToJsString())); }
    }

    for (const TCHAR* Verb : { TEXT("Put in the satchel"), TEXT("Load"), TEXT("Tie the bundle"), TEXT("Close the lid") }) { TestTrue(Verb, FTNWKAllocationSpec::IsNeutralVerb(Verb)); }
    for (const TCHAR* Verb : { TEXT("Steal the wages"), TEXT("Return them (+3 restitution)"), TEXT("Do the right thing"), TEXT("") })
    {
        TestFalse(FString::Printf(TEXT("'%s' is refused"), Verb), FTNWKAllocationSpec::IsNeutralVerb(Verb));
    }

    // A person is never a thing to load.
    FTNWKAllocationSpec Wrong = Cargo;
    Wrong.Items[0].Id = TEXT("archie");
    FTNWKAllocation Wagon;
    TestFalse(TEXT("A child is not cargo"), Wagon.Configure(Wrong));

    // The hand lands where the eye looks.
    const FTransform Table(FRotator(0.0, 90.0, 0.0), FVector(100, 200, 80));
    const FVector Aim = Table.TransformPositionNoScale(FVector(12, -7, 0));
    const FVector Eye(60, 150, 160);
    const TOptional<FVector2D> At = FTNWKAllocationHand::OnPlane(Eye, Aim - Eye, Table, 75.0);
    TestTrue(TEXT("On the table"), At.IsSet() && At->Equals(FVector2D(12, -7), 0.01));
    TestFalse(TEXT("Looking up"), FTNWKAllocationHand::OnPlane(Eye, FVector(0, 0, 1), Table, 75.0).IsSet());
    return !HasAnyErrors();
}

#endif
