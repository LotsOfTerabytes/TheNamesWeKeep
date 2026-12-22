#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ChangePolicy/TNWKWorldChangeQueue.h"
#include "ChangePolicy/TNWKWorldView.h"
#include "Misc/AutomationTest.h"

#define TNWK_CHANGE_TEST_FLAGS (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

namespace TNWKChangeTests
{
    FTNWKWorldView Look(double Yaw)
    {
        return FTNWKWorldView::Make(FVector(0.0, 0.0, 170.0), FRotator(0.0, Yaw, 0.0), 90.0, 16.0 / 9.0);
    }

    FBox BoxAhead(double Distance)
    {
        return FBox::BuildAABB(FVector(Distance, 0.0, 100.0), FVector(50.0));
    }

    FTNWKWorldChange MakeChange(const TCHAR* Id, ETNWKChangeTrigger Trigger, const FBox& Bounds, int32& Applied)
    {
        FTNWKWorldChange Change;
        Change.Id = FName(Id);
        Change.Trigger = Trigger;
        Change.Bounds = Bounds;
        Change.Apply = [&Applied]() { ++Applied; };
        return Change;
    }

    void Watch(FTNWKWorldChangeQueue& Queue, const FTNWKWorldView& View, float Seconds)
    {
        const int32 Checks = FMath::RoundToInt32(Seconds * 10.0f);
        for (int32 Check = 0; Check < Checks; ++Check)
        {
            Queue.AdvanceOutOfSight(0.1f, MakeArrayView(&View, 1), false);
        }
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKOutOfSightTest, "TNWK.World.OutOfSight", TNWK_CHANGE_TEST_FLAGS)
bool FTNWKOutOfSightTest::RunTest(const FString& Parameters)
{
    using namespace TNWKChangeTests;
    const FTNWKWorldView Ahead = Look(0.0);
    const FTNWKWorldView Away = Look(180.0);
    int32 Applied = 0;
    FTNWKWorldChangeQueue Queue;

    Queue.Submit(MakeChange(TEXT("Jar"), ETNWKChangeTrigger::OutOfSight, BoxAhead(2000.0), Applied));
    Watch(Queue, Ahead, 60.0f);
    TestEqual(TEXT("Looked at from 20 m for a minute, nothing changes"), Applied, 0);
    Watch(Queue, Away, 1.5f);
    TestEqual(TEXT("A glance away isn't enough"), Applied, 0);
    Watch(Queue, Ahead, 0.2f);
    Watch(Queue, Away, 1.5f);
    TestEqual(TEXT("Looking back starts the wait again"), Applied, 0);
    Watch(Queue, Away, 1.0f);
    TestEqual(TEXT("Two seconds away and it changes"), Applied, 1);

    Queue.Submit(MakeChange(TEXT("Jar"), ETNWKChangeTrigger::OutOfSight, BoxAhead(8000.0), Applied));
    Watch(Queue, Ahead, 2.5f);
    TestEqual(TEXT("Beyond 60 m counts as unseen"), Applied, 2);

    Queue.Submit(MakeChange(TEXT("Jar"), ETNWKChangeTrigger::OutOfSight, BoxAhead(2000.0), Applied));
    Watch(Queue, Away, 1.8f);
    Queue.AdvanceOutOfSight(0.1f, MakeArrayView(&Away, 1), true);
    Watch(Queue, Away, 1.5f);
    TestEqual(TEXT("A camera cut starts the wait again"), Applied, 2);
    Watch(Queue, Away, 1.0f);
    TestEqual(TEXT("And then it changes"), Applied, 3);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKChangeQueueTest, "TNWK.World.ChangeQueue", TNWK_CHANGE_TEST_FLAGS)
bool FTNWKChangeQueueTest::RunTest(const FString& Parameters)
{
    using namespace TNWKChangeTests;
    const FTNWKWorldView Away = Look(180.0);
    int32 First = 0;
    int32 Second = 0;
    bool bSeason = false;
    FTNWKWorldChangeQueue Queue;

    Queue.Submit(MakeChange(TEXT("Unplaced"), ETNWKChangeTrigger::OutOfSight, FBox(ForceInit), First));
    Watch(Queue, Away, 10.0f);
    TestEqual(TEXT("A change nobody can place waits for a cover"), First, 0);
    TestFalse(TEXT("But doesn't raise one"), Queue.WantsCover(bSeason));

    Queue.Submit(MakeChange(TEXT("Layers"), ETNWKChangeTrigger::RequestCover, FBox(ForceInit), First));
    TestTrue(TEXT("A beat change raises one"), Queue.WantsCover(bSeason));
    Queue.Submit(MakeChange(TEXT("Layers"), ETNWKChangeTrigger::OutOfSight, BoxAhead(2000.0), Second));
    TestEqual(TEXT("The same id replaces"), Queue.Num(), 2);
    Watch(Queue, Away, 5.0f);
    TestEqual(TEXT("And keeps the stricter rule"), Second, 0);

    TestEqual(TEXT("A cover applies everything"), Queue.ApplyAll(), 2);
    TestEqual(TEXT("The replaced change never ran"), First, 1);
    TestEqual(TEXT("The newer one did"), Second, 1);

    Queue.Submit(MakeChange(TEXT("Jar"), ETNWKChangeTrigger::NextCover, FBox(ForceInit), First));
    TestTrue(TEXT("Cancelled"), Queue.Cancel(FName(TEXT("jar"))));
    TestEqual(TEXT("Nothing left"), Queue.ApplyAll(), 0);
    return true;
}

#endif
