#include "Cover/TNWKCoverStack.h"
#include "Cover/TNWKCoverStyle.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

namespace TNWKCoverTests
{
    static constexpr EAutomationTestFlags Flags =
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

    static constexpr double FrameSeconds = 1.0 / 30.0;

    /**
     * Drives the stack like the engine does at 30 fps: Advance, then a paint of the requested alpha, which the
     * swap chain presents before the next Advance.
     */
    struct FSim
    {
        FTNWKCoverStack Stack;
        double Now = 100.0;
        uint64 PaintSerial = 0;
        float PresentedAlpha = 0.0f;
        uint64 PresentedSerial = 0;
        TArray<FTNWKCoverEvent> Events;

        void Step(double Seconds = FrameSeconds)
        {
            Now += Seconds;
            FTNWKCoverFrame Frame;
            Frame.Now = Now;
            Frame.PresentedAlpha = PresentedAlpha;
            Frame.PresentedSerial = PresentedSerial;
            Frame.LatestPaintSerial = PaintSerial;
            Stack.Advance(Frame);
            Events.Append(Stack.ConsumeEvents());

            ++PaintSerial;
            PresentedAlpha = Stack.GetRequestedAlpha();
            PresentedSerial = PaintSerial;
        }

        /** Steps until covered; returns false if it takes more than MaxSeconds. */
        bool StepUntilCovered(double MaxSeconds = 2.0)
        {
            const double Until = Now + MaxSeconds;
            while (!Stack.IsCovered() && Now < Until)
            {
                Step();
            }
            return Stack.IsCovered();
        }

        bool StepUntilClear(double MaxSeconds = 30.0)
        {
            const double Until = Now + MaxSeconds;
            while (Stack.IsActive() && Now < Until)
            {
                Step();
            }
            return !Stack.IsActive();
        }

        int32 CountEvents(ETNWKCoverEventType Type, FTNWKCoverToken Token = FTNWKCoverToken()) const
        {
            int32 Count = 0;
            for (const FTNWKCoverEvent& Event : Events)
            {
                Count += (Event.Type == Type && (!Token.IsValid() || Event.Token == Token)) ? 1 : 0;
            }
            return Count;
        }

        const FTNWKCoverEvent* FindEvent(ETNWKCoverEventType Type, FTNWKCoverToken Token) const
        {
            return Events.FindByPredicate([Type, Token](const FTNWKCoverEvent& Event)
            {
                return Event.Type == Type && Event.Token == Token;
            });
        }
    };

    static FTNWKCoverTiming SwapTiming(float HoldLimit = 1.5f, float MinHold = 0.0f)
    {
        FTNWKCoverTiming Timing;
        Timing.FadeInSeconds = 0.3f;
        Timing.RevealSeconds = 0.3f;
        Timing.MinHoldSeconds = MinHold;
        Timing.HoldLimitSeconds = HoldLimit;
        Timing.StaleSeconds = 30.0f;
        return Timing;
    }

    static FTNWKCoverToken BeginFade(FSim& Sim, ETNWKCoverReason Reason = ETNWKCoverReason::MissionEndFade,
        const FTNWKCoverTiming& Timing = SwapTiming())
    {
        return Sim.Stack.Begin(Reason, FTNWKCoverCard(), FTNWKCoverOptions(), Timing, Sim.Now);
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKCoverTokenLifecycleTest, "TNWK.UI.Cover.TokenLifecycle", TNWKCoverTests::Flags)

bool FTNWKCoverTokenLifecycleTest::RunTest(const FString& Parameters)
{
    using namespace TNWKCoverTests;
    FSim Sim;

    TestFalse(TEXT("Starts clear"), Sim.Stack.IsActive());
    TestFalse(TEXT("Unknown token cannot end"), Sim.Stack.EndWhenReady(FTNWKCoverToken()));
    TestFalse(TEXT("Work on an unknown token is refused"), Sim.Stack.AddPendingWork(FTNWKCoverToken(), TEXT("X"), Sim.Now).IsValid());

    const FTNWKCoverToken Token = BeginFade(Sim);
    TestTrue(TEXT("Begin returns a valid token"), Token.IsValid());
    TestTrue(TEXT("Token is active"), Sim.Stack.IsTokenActive(Token));
    TestFalse(TEXT("Not covered on the frame it begins"), Sim.Stack.IsCovered());
    TestEqual(TEXT("Phase is Covering"), Sim.Stack.GetPhase(), ETNWKCoverPhase::Covering);

    const FTNWKCoverWorkHandle Work = Sim.Stack.AddPendingWork(Token, TEXT("L_Yard_C4_04"), Sim.Now);
    TestTrue(TEXT("Work handle is valid"), Work.IsValid());
    TestTrue(TEXT("End is accepted"), Sim.Stack.EndWhenReady(Token));

    TestTrue(TEXT("Covers within the 300 ms fade plus presentation"), Sim.StepUntilCovered(0.6));
    TestEqual(TEXT("One Covered event"), Sim.CountEvents(ETNWKCoverEventType::Covered, Token), 1);

    for (int32 Frame = 0; Frame < 10; ++Frame)
    {
        Sim.Step();
    }
    TestTrue(TEXT("Held while work is pending"), Sim.Stack.IsCovered());

    TestTrue(TEXT("Work completes once"), Sim.Stack.CompleteWork(Work, Sim.Now));
    TestFalse(TEXT("Work cannot complete twice"), Sim.Stack.CompleteWork(Work, Sim.Now));

    Sim.Step();
    TestFalse(TEXT("Token released after its work"), Sim.Stack.IsTokenActive(Token));
    TestEqual(TEXT("Revealing"), Sim.Stack.GetPhase(), ETNWKCoverPhase::Revealing);
    TestFalse(TEXT("IsCovered is false once the reveal starts"), Sim.Stack.IsCovered());
    TestFalse(TEXT("World rendering resumes before the reveal"), Sim.Stack.ShouldSuspendWorldRendering());

    TestTrue(TEXT("Clears"), Sim.StepUntilClear(1.0));
    TestEqual(TEXT("Alpha back to 0"), Sim.Stack.GetRequestedAlpha(), 0.0f);
    TestEqual(TEXT("One Revealed event"), Sim.CountEvents(ETNWKCoverEventType::Revealed), 1);
    TestFalse(TEXT("Released tokens refuse work"), Sim.Stack.AddPendingWork(Token, TEXT("Late"), Sim.Now).IsValid());
    TestFalse(TEXT("Released tokens refuse end"), Sim.Stack.EndWhenReady(Token));

    const TArray<FTNWKCoverRecord> Records = Sim.Stack.ConsumeRecords();
    if (TestEqual(TEXT("One telemetry record"), Records.Num(), 1))
    {
        TestEqual(TEXT("Record keeps the work"), Records[0].Work.Num(), 1);
        TestTrue(TEXT("Work recorded complete"), Records[0].Work[0].CompletedAt >= 0.0);
        TestFalse(TEXT("No overrun"), Records[0].bOverran);
    }

    const FTNWKCoverToken Next = BeginFade(Sim);
    TestTrue(TEXT("Token ids never repeat"), Next.Id > Token.Id);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKCoverHoldTest, "TNWK.UI.Cover.Hold", TNWKCoverTests::Flags)

bool FTNWKCoverHoldTest::RunTest(const FString& Parameters)
{
    using namespace TNWKCoverTests;

    // US-UI-04 test plan: seeded swaps of 0.2, 1.2 and 9 s.
    for (const double Seed : { 0.2, 1.2, 9.0 })
    {
        FSim Sim;
        const FTNWKCoverToken Token = BeginFade(Sim);
        const FTNWKCoverWorkHandle Work = Sim.Stack.AddPendingWork(Token, TEXT("SeededSwap"), Sim.Now);
        Sim.Stack.EndWhenReady(Token);

        if (!TestTrue(FString::Printf(TEXT("%.1fs: covers"), Seed), Sim.StepUntilCovered()))
        {
            continue;
        }
        const double CoveredAt = Sim.Now;

        bool bRevealedEarly = false;
        while (Sim.Now - CoveredAt < Seed)
        {
            Sim.Step();
            bRevealedEarly |= Sim.Stack.GetPhase() != ETNWKCoverPhase::Covered;
        }
        TestFalse(FString::Printf(TEXT("%.1fs: never reveals before the work completes"), Seed), bRevealedEarly);

        Sim.Stack.CompleteWork(Work, Sim.Now);
        Sim.Step();
        TestEqual(FString::Printf(TEXT("%.1fs: reveal starts the frame after completion"), Seed),
            Sim.Stack.GetPhase(), ETNWKCoverPhase::Revealing);

        const FTNWKCoverEvent* Released = Sim.FindEvent(ETNWKCoverEventType::Released, Token);
        if (TestNotNull(FString::Printf(TEXT("%.1fs: released"), Seed), Released))
        {
            TestTrue(FString::Printf(TEXT("%.1fs: covered at least the swap time"), Seed), Released->CoveredSeconds >= Seed);
        }

        const int32 Overruns = Sim.CountEvents(ETNWKCoverEventType::Overrun, Token);
        TestEqual(FString::Printf(TEXT("%.1fs: overruns"), Seed), Overruns, Seed > 1.5 ? 1 : 0);
        if (const FTNWKCoverEvent* Overrun = Sim.FindEvent(ETNWKCoverEventType::Overrun, Token))
        {
            TestTrue(TEXT("Overrun names the pending work"), Overrun->PendingWork.Contains(FName(TEXT("SeededSwap"))));
            TestTrue(TEXT("Overrun fires just past the limit"), Overrun->CoveredSeconds > 1.5 && Overrun->CoveredSeconds < 1.6);
        }

        // The prime frame keeps full opacity while world rendering resumes.
        TestEqual(TEXT("Prime frame stays opaque"), Sim.Stack.GetRequestedAlpha(), 1.0f);
        TestTrue(FString::Printf(TEXT("%.1fs: clears"), Seed), Sim.StepUntilClear(1.0));
    }

    // Minimum hold: a card stays up for its reading time even with no work.
    {
        FSim Sim;
        FTNWKCoverCard Card;
        Card.Kind = ETNWKCoverCardKind::Chapter;
        const FTNWKCoverToken Token = Sim.Stack.Begin(ETNWKCoverReason::ChapterCard, Card, FTNWKCoverOptions(),
            SwapTiming(8.0f, 3.5f), Sim.Now);
        Sim.Stack.EndWhenReady(Token);
        Sim.StepUntilCovered();
        const double CoveredAt = Sim.Now;
        while (Sim.Stack.IsCovered() && Sim.Now - CoveredAt < 10.0)
        {
            Sim.Step();
        }
        TestTrue(TEXT("Card holds its minimum time"), Sim.Now - CoveredAt >= 3.5);
        TestTrue(TEXT("Card releases soon after its minimum time"), Sim.Now - CoveredAt < 3.5 + 2.0 * FrameSeconds);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKCoverHoldLimitTest, "TNWK.UI.Cover.HoldLimit", TNWKCoverTests::Flags)

bool FTNWKCoverHoldLimitTest::RunTest(const FString& Parameters)
{
    using namespace TNWKCoverTests;

    // Limits come from the style defaults: 1.5 s swap, 8 s season change and dated card, 15 s load.
    const UTNWKCoverStyle* Style = GetDefault<UTNWKCoverStyle>();
    const FTNWKCoverCard None;
    FTNWKCoverOptions Season;
    Season.bSeasonChange = true;
    TestEqual(TEXT("Swap limit"), Style->ResolveTiming(ETNWKCoverReason::MissionEndFade, None, FTNWKCoverOptions(), false).HoldLimitSeconds, 1.5f);
    TestEqual(TEXT("Season change limit"), Style->ResolveTiming(ETNWKCoverReason::ChapterCard, None, Season, false).HoldLimitSeconds, 8.0f);
    TestEqual(TEXT("Dated card limit"), Style->ResolveTiming(ETNWKCoverReason::DatedCard, None, FTNWKCoverOptions(), false).HoldLimitSeconds, 8.0f);
    TestEqual(TEXT("Load limit"), Style->ResolveTiming(ETNWKCoverReason::Load, None, FTNWKCoverOptions(), false).HoldLimitSeconds, 15.0f);
    TestEqual(TEXT("Scrim fade 300 ms"), Style->ResolveTiming(ETNWKCoverReason::MissionStartFade, None, FTNWKCoverOptions(), false).FadeInSeconds, 0.3f);
    FTNWKCoverCard Chapter;
    Chapter.Kind = ETNWKCoverCardKind::Chapter;
    TestEqual(TEXT("Card fade 600 ms"), Style->ResolveTiming(ETNWKCoverReason::ChapterCard, Chapter, FTNWKCoverOptions(), false).FadeInSeconds, 0.6f);
    TestTrue(TEXT("Reduced motion shortens fades"),
        Style->ResolveTiming(ETNWKCoverReason::ChapterCard, Chapter, FTNWKCoverOptions(), true).FadeInSeconds <= Style->ReducedMotionFadeSeconds);

    // Past the limit the cover stays up, reports once, and still releases when the work finally completes.
    FSim Sim;
    const FTNWKCoverToken Token = BeginFade(Sim, ETNWKCoverReason::MissionEndFade, SwapTiming(1.5f));
    const FTNWKCoverWorkHandle A = Sim.Stack.AddPendingWork(Token, TEXT("SwapA"), Sim.Now);
    const FTNWKCoverWorkHandle B = Sim.Stack.AddPendingWork(Token, TEXT("SwapB"), Sim.Now);
    Sim.Stack.EndWhenReady(Token);
    Sim.StepUntilCovered();
    const double CoveredAt = Sim.Now;

    while (Sim.Now - CoveredAt < 1.4)
    {
        Sim.Step();
    }
    TestEqual(TEXT("No overrun before the limit"), Sim.CountEvents(ETNWKCoverEventType::Overrun), 0);

    Sim.Stack.CompleteWork(A, Sim.Now);
    while (Sim.Now - CoveredAt < 5.0)
    {
        Sim.Step();
    }
    TestEqual(TEXT("Exactly one overrun"), Sim.CountEvents(ETNWKCoverEventType::Overrun, Token), 1);
    if (const FTNWKCoverEvent* Overrun = Sim.FindEvent(ETNWKCoverEventType::Overrun, Token))
    {
        TestEqual(TEXT("Only the outstanding work is named"), Overrun->PendingWork.Num(), 1);
        TestTrue(TEXT("SwapB is named"), Overrun->PendingWork.Contains(FName(TEXT("SwapB"))));
    }
    TestTrue(TEXT("Never revealed early"), Sim.Stack.IsCovered());

    Sim.Stack.CompleteWork(B, Sim.Now);
    TestTrue(TEXT("Clears once the work completes"), Sim.StepUntilClear(1.0));
    const TArray<FTNWKCoverRecord> Records = Sim.Stack.ConsumeRecords();
    TestTrue(TEXT("Record marks the overrun"), Records.Num() == 1 && Records[0].bOverran);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKCoverOverlapTest, "TNWK.UI.Cover.Overlap", TNWKCoverTests::Flags)

bool FTNWKCoverOverlapTest::RunTest(const FString& Parameters)
{
    using namespace TNWKCoverTests;
    FSim Sim;

    // A mission-end fade and a chapter card overlap: no reveal between them.
    const FTNWKCoverToken Fade = BeginFade(Sim);
    FTNWKCoverCard Chapter;
    Chapter.Kind = ETNWKCoverCardKind::Chapter;
    Chapter.Title = FText::FromString(TEXT("Open the Door"));
    Sim.StepUntilCovered();

    const FTNWKCoverToken Card = Sim.Stack.Begin(ETNWKCoverReason::ChapterCard, Chapter, FTNWKCoverOptions(),
        SwapTiming(1.5f, 1.0f), Sim.Now);
    TestTrue(TEXT("Nested token begun while covered stays covered"), Sim.Stack.IsCovered());
    TestEqual(TEXT("The newest card is displayed"), Sim.Stack.GetDisplayedToken(), Card);
    Sim.Events.Append(Sim.Stack.ConsumeEvents());
    TestEqual(TEXT("CardShown fired once"), Sim.CountEvents(ETNWKCoverEventType::CardShown, Card), 1);

    Sim.Stack.EndWhenReady(Fade);
    Sim.Step();
    TestFalse(TEXT("The fade releases"), Sim.Stack.IsTokenActive(Fade));
    TestTrue(TEXT("Still covered while the card holds"), Sim.Stack.IsCovered());

    const FTNWKCoverWorkHandle Swap = Sim.Stack.AddPendingWork(Card, TEXT("Season"), Sim.Now);
    Sim.Stack.EndWhenReady(Card);
    for (int32 Frame = 0; Frame < 60; ++Frame)
    {
        Sim.Step();
        if (!TestTrue(TEXT("Never reveals while the card holds work"), Sim.Stack.IsCovered()))
        {
            break;
        }
    }
    Sim.Stack.CompleteWork(Swap, Sim.Now);
    Sim.Step();
    TestEqual(TEXT("Reveal starts once both are released"), Sim.Stack.GetPhase(), ETNWKCoverPhase::Revealing);
    TestEqual(TEXT("The card stays on screen while it fades"), Sim.Stack.GetDisplayedCard().Kind, ETNWKCoverCardKind::Chapter);

    // A new cover during the reveal turns the fade back and needs a new presented opaque frame.
    Sim.Step();
    Sim.Step();
    TestTrue(TEXT("Reveal is under way"), Sim.Stack.GetRequestedAlpha() < 1.0f);
    const FTNWKCoverToken Again = BeginFade(Sim, ETNWKCoverReason::Sleep);
    TestEqual(TEXT("Back to Covering"), Sim.Stack.GetPhase(), ETNWKCoverPhase::Covering);
    TestFalse(TEXT("Not covered until a new opaque frame"), Sim.Stack.IsCovered());
    TestTrue(TEXT("Covers again"), Sim.StepUntilCovered());
    Sim.Stack.EndWhenReady(Again);
    TestTrue(TEXT("Clears"), Sim.StepUntilClear());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKCoverPresentedOpacityTest, "TNWK.UI.Cover.PresentedOpacity", TNWKCoverTests::Flags)

bool FTNWKCoverPresentedOpacityTest::RunTest(const FString& Parameters)
{
    using namespace TNWKCoverTests;

    FTNWKCoverStack Stack;
    FTNWKCoverTiming Timing = SwapTiming();
    Timing.FadeInSeconds = 0.0f;
    Stack.Begin(ETNWKCoverReason::MissionStartFade, FTNWKCoverCard(), FTNWKCoverOptions(), Timing, 0.0);

    FTNWKCoverFrame Frame;
    Frame.Now = 0.1;
    Frame.LatestPaintSerial = 10;
    Frame.PresentedSerial = 10;
    Frame.PresentedAlpha = 1.0f;
    Stack.Advance(Frame);
    TestFalse(TEXT("A stale opaque frame painted before full alpha does not count"), Stack.IsCovered());

    Frame.Now = 0.2;
    Frame.PresentedSerial = 10;
    Frame.LatestPaintSerial = 11;
    Stack.Advance(Frame);
    TestFalse(TEXT("Nothing new presented yet"), Stack.IsCovered());

    Frame.Now = 0.3;
    Frame.PresentedSerial = 11;
    Frame.PresentedAlpha = 0.9f;
    Frame.LatestPaintSerial = 12;
    Stack.Advance(Frame);
    TestFalse(TEXT("A partly transparent presented frame does not count"), Stack.IsCovered());

    Frame.Now = 0.4;
    Frame.PresentedSerial = 12;
    Frame.PresentedAlpha = 1.0f;
    Frame.LatestPaintSerial = 13;
    Stack.Advance(Frame);
    TestTrue(TEXT("The first presented opaque frame covers"), Stack.IsCovered());
    TestTrue(TEXT("World rendering suspends when covered"), Stack.ShouldSuspendWorldRendering());

    // A token that needs rendered frames keeps the world rendering.
    FTNWKCoverOptions KeepRendering;
    KeepRendering.bKeepWorldRendering = true;
    Stack.Begin(ETNWKCoverReason::Load, FTNWKCoverCard(), KeepRendering, Timing, 0.5);
    TestFalse(TEXT("Per-token flag keeps the world rendering"), Stack.ShouldSuspendWorldRendering());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKCoverCapacityTest, "TNWK.UI.Cover.Capacity", TNWKCoverTests::Flags)

bool FTNWKCoverCapacityTest::RunTest(const FString& Parameters)
{
    using namespace TNWKCoverTests;
    FSim Sim;

    // Twice the design capacity, each with work: nothing is dropped and nothing reveals early.
    TArray<FTNWKCoverToken> Tokens;
    TArray<FTNWKCoverWorkHandle> Work;
    for (int32 Index = 0; Index < 2 * FTNWKCoverStack::DesignCapacity; ++Index)
    {
        const FTNWKCoverToken Token = BeginFade(Sim);
        Tokens.Add(Token);
        Work.Add(Sim.Stack.AddPendingWork(Token, FName(*FString::Printf(TEXT("Work%d"), Index)), Sim.Now));
        Sim.Stack.EndWhenReady(Token);
    }
    TestEqual(TEXT("All tokens active"), Sim.Stack.GetActiveTokenCount(), 2 * FTNWKCoverStack::DesignCapacity);
    Sim.StepUntilCovered();

    for (int32 Index = 0; Index < Work.Num() - 1; ++Index)
    {
        Sim.Stack.CompleteWork(Work[Index], Sim.Now);
    }
    Sim.Step();
    TestTrue(TEXT("Held by the last work item"), Sim.Stack.IsCovered());
    TestEqual(TEXT("One token left"), Sim.Stack.GetActiveTokenCount(), 1);

    Sim.Stack.CompleteWork(Work.Last(), Sim.Now);
    TestTrue(TEXT("Clears"), Sim.StepUntilClear());
    return true;
}

#endif
