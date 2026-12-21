// The Names We Keep: unofficial fan concept. Automation `TNWK.Dialogue.Director` (US-AUD-03 test plan).
#include "Conversation/Tests/TNWKConversationTestRig.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Math/RandomStream.h"
#include "Misc/AutomationTest.h"

#define TNWK_DIRECTOR_TEST_FLAGS (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace TNWKConversationTests
{
    FTNWKConversationHandle InvalidHandle() { return FTNWKConversationHandle(); }

    int32 CountInterrupts(const FRig& Rig, FTNWKConversationHandle Handle, ETNWKInterruptSource Source)
    {
        int32 Count = 0;
        for (const FTNWKInterruptEvent& Event : Rig.Interrupts)
        {
            Count += (Event.Handle == Handle && Event.Source == Source) ? 1 : 0;
        }
        return Count;
    }

    const FTimedLine* FirstStartAfter(const FRig& Rig, FTNWKConversationHandle Handle, double Time)
    {
        return Rig.Started.FindByPredicate([Handle, Time](const FTimedLine& Line)
        {
            return Line.Event.Handle == Handle && Line.Time >= Time;
        });
    }
}

using namespace TNWKConversationTests;

// ---------------------------------------------------------------------------------------------------------------
// Priority: a higher class claiming a participant interrupts the lower one, one live line per speaker, equal
// classes queue, barks are refused while a participant is claimed, and the lower conversation resumes with its
// interrupted speaker's own bridge.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKDirectorPriorityTest, "TNWK.Dialogue.Director.Priority", TNWK_DIRECTOR_TEST_FLAGS)

bool FTNWKDirectorPriorityTest::RunTest(const FString& Parameters)
{
    FRig Rig;
    TSharedRef<FTNWKConversationDefinition> Ambient = MakeSimple(Rig, TEXT("conv_test_yard_ambient"), ETNWKPriorityClass::Ambient,
        { Tom(), Nell() }, { { TEXT("test_tom_100"), Tom() }, { TEXT("test_nell_101"), Nell() } });
    {
        FTNWKBridgePool& TomPool = Ambient->BridgePools.AddDefaulted_GetRef();
        TomPool.Speaker = Tom();
        TomPool.Lines.Add(FName(TEXT("test_tom_bridge_01")));
        Rig.AddLine(MakeLine(TEXT("test_tom_bridge_01"), Tom(), 1.f));
        FTNWKBridgePool& NellPool = Ambient->BridgePools.AddDefaulted_GetRef();
        NellPool.Speaker = Nell();
        NellPool.Lines.Add(FName(TEXT("test_nell_bridge_04")));
        Rig.AddLine(MakeLine(TEXT("test_nell_bridge_04"), Nell(), 1.f));
    }
    TSharedRef<FTNWKConversationDefinition> Bicker = MakeBicker(Rig);
    TSharedRef<FTNWKConversationDefinition> SameClass = MakeSimple(Rig, TEXT("conv_test_same_class"), ETNWKPriorityClass::Story,
        { Amos(), RiderA() }, { { TEXT("test_amos_200"), Amos() } });
    TSharedRef<FTNWKConversationDefinition> BarkNell = MakeSimple(Rig, TEXT("conv_test_bark_nell"), ETNWKPriorityClass::Bark,
        { Nell() }, { { TEXT("test_nell_bark_01"), Nell() } }, 1.f);
    TSharedRef<FTNWKConversationDefinition> BarkFree = MakeSimple(Rig, TEXT("conv_test_bark_free"), ETNWKPriorityClass::Bark,
        { Bertha() }, { { TEXT("test_bertha_bark_01"), Bertha() } }, 1.f);

    const FTNWKConversationHandle AmbientHandle = Rig.Director.Start(Ambient, FTNWKConversationStartParams());
    TestTrue(TEXT("Ambient conversation starts"), AmbientHandle.IsValid());
    TestTrue(TEXT("Nell's ambient line is playing"), Rig.RunUntilPlaying(FName(TEXT("test_nell_101")), 0.3f, 10.f));

    FTNWKConversationStartParams StoryParams;
    StoryParams.Listener = Amos();
    const FTNWKConversationHandle StoryHandle = Rig.Director.Start(Bicker, StoryParams);
    TestTrue(TEXT("Story conversation starts"), StoryHandle.IsValid());
    TestEqual(TEXT("Ambient is interrupted once by the higher class"),
        CountInterrupts(Rig, AmbientHandle, ETNWKInterruptSource::HigherPriorityConversation), 1);
    TestEqual(TEXT("Story conversation is not interrupted"), CountInterrupts(Rig, StoryHandle, ETNWKInterruptSource::HigherPriorityConversation), 0);

    const FTNWKConversationHandle SameClassHandle = Rig.Director.Start(SameClass, FTNWKConversationStartParams());
    TestTrue(TEXT("An equal-class conversation sharing Amos is accepted"), SameClassHandle.IsValid());
    TestEqual(TEXT("It waits behind the earlier one"),
        CountInterrupts(Rig, SameClassHandle, ETNWKInterruptSource::HigherPriorityConversation), 1);

    TestFalse(TEXT("A bark for a claimed participant is refused, not queued"),
        Rig.Director.Start(BarkNell, FTNWKConversationStartParams()).IsValid());
    TestTrue(TEXT("A bark for a free participant plays"), Rig.Director.Start(BarkFree, FTNWKConversationStartParams()).IsValid());

    TestTrue(TEXT("Story conversation completes"), Rig.RunUntil([&Rig, StoryHandle]() { return !Rig.Director.IsLive(StoryHandle); }, 60.f));
    TestTrue(TEXT("Ambient conversation completes after it"), Rig.RunUntil([&Rig, AmbientHandle]() { return !Rig.Director.IsLive(AmbientHandle); }, 30.f));
    TestTrue(TEXT("Equal-class conversation completes"), Rig.RunUntil([&Rig, SameClassHandle]() { return !Rig.Director.IsLive(SameClassHandle); }, 30.f));

    const FTimedEnd* StoryEnd = Rig.EndOf(StoryHandle);
    const FTimedEnd* AmbientEnd = Rig.EndOf(AmbientHandle);
    if (TestNotNull(TEXT("Story end event"), StoryEnd) && TestNotNull(TEXT("Ambient end event"), AmbientEnd))
    {
        TestTrue(TEXT("Story ended complete"), StoryEnd->Event.Reason == ETNWKConversationEndReason::Completed);
        TestTrue(TEXT("Ambient ended complete"), AmbientEnd->Event.Reason == ETNWKConversationEndReason::Completed);

        const FTimedLine* SameClassFirst = FirstStartAfter(Rig, SameClassHandle, 0.0);
        if (TestNotNull(TEXT("Equal-class line played"), SameClassFirst))
        {
            TestTrue(TEXT("Equal-class conversation spoke only after the story conversation ended"),
                SameClassFirst->Time >= StoryEnd->Time);
        }
    }

    TestFalse(TEXT("No speaker ever voiced two lines at once"), Rig.AnySpeakerOverlap());

    const FTimedResume* AmbientResume = Rig.Resumes.FindByPredicate([AmbientHandle](const FTimedResume& Resume)
    {
        return Resume.Event.Handle == AmbientHandle;
    });
    if (TestNotNull(TEXT("Ambient resumed"), AmbientResume))
    {
        TestTrue(TEXT("Ambient resumes with Nell's own bridge, as she was cut off"),
            Rig.SpeakerOf(AmbientResume->Event.BridgeLineId) == Nell());
    }
    return true;
}

// ---------------------------------------------------------------------------------------------------------------
// Interruption at a phrase mark (DLG-02): 200 random stop requests obey the rule, and the director stops a playing
// voice exactly where the rule says.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKDirectorPhraseMarkTest, "TNWK.Dialogue.Director.InterruptAtPhraseMark", TNWK_DIRECTOR_TEST_FLAGS)

bool FTNWKDirectorPhraseMarkTest::RunTest(const FString& Parameters)
{
    const float Window = FTNWKConversationDirectorTuning().StopWindowSeconds;
    {
        const TArray<float> Marks = { 0.9f, 1.7f, 2.6f };
        const TArray<float> Words = { 0.2f, 0.45f, 0.7f, 0.9f, 1.15f, 1.4f, 1.7f, 1.95f, 2.2f, 2.4f, 2.6f, 2.85f };
        const float Duration = 3.f;
        FRandomStream Random(1903);
        int32 Failures = 0;
        for (int32 Trial = 0; Trial < 200; ++Trial)
        {
            const float Position = Random.FRandRange(0.f, Duration);
            const float Stop = FTNWKConversationScheduler::FindStopPosition(Marks, Words, Duration, Position, Window);

            const float* Mark = Marks.FindByPredicate([Position, Window](float Value) { return Value >= Position && Value <= Position + Window; });
            const float* Word = Words.FindByPredicate([Position](float Value) { return Value >= Position; });
            const float Expected = Mark ? *Mark : (Word ? *Word : Duration);
            const bool bOnBoundary = Marks.Contains(Stop) || Words.Contains(Stop) || Stop == Duration;
            if (!FMath::IsNearlyEqual(Stop, Expected, 1.0e-4f) || !bOnBoundary || Stop < Position - 1.0e-4f)
            {
                ++Failures;
                AddError(FString::Printf(TEXT("Position %.4f stopped at %.4f, expected %.4f"), Position, Stop, Expected));
            }
        }
        TestEqual(TEXT("All 200 random stops land on the next phrase mark or word boundary"), Failures, 0);
        TestEqual(TEXT("An unaligned line finishes rather than cutting a word"),
            FTNWKConversationScheduler::FindStopPosition(TArray<float>(), TArray<float>(), 2.f, 0.6f, Window), 2.f);
    }

    FRig Rig;
    FTNWKConversationStartParams Params;
    Params.Listener = Amos();
    const FTNWKConversationHandle Handle = Rig.Director.Start(MakeBicker(Rig), Params);
    const FName FirstLine(TEXT("test_nell_010"));
    const FTNWKLineRecord* Line = Rig.Lines.FindLine(FirstLine);
    if (!TestNotNull(TEXT("Fixture line exists"), Line))
    {
        return false;
    }

    // A phrase mark (1.0 s) lies inside the window.
    TestTrue(TEXT("First line reaches 0.75 s"), Rig.RunUntilPlaying(FirstLine, 0.75f, 5.f));
    const FTNWKStubVoiceRecord* Voice = Rig.Playing(FirstLine);
    const FTNWKVoiceId FirstVoice = Voice ? Voice->Voice : TNWKInvalidVoiceId;
    const float Position = Rig.PositionOf(FirstLine);
    const float Expected = FTNWKConversationScheduler::FindStopPosition(Line->PhraseMarks, Line->WordBoundaries,
        Line->DurationSeconds, Position, Window);
    TestEqual(TEXT("The rule picks the phrase mark"), Expected, 1.f, 1.0e-4f);
    TestTrue(TEXT("Interrupt accepted"), Rig.Director.Interrupt(Handle, ETNWKInterruptSource::InteractionNeedsAttention));
    if (TestTrue(TEXT("Interrupt event sent"), Rig.Interrupts.Num() == 1))
    {
        TestEqual(TEXT("Planned stop is the phrase mark"), Rig.Interrupts[0].StopPositionSeconds, Expected, 1.0e-4f);
    }
    Rig.Run(1.f);
    const FTNWKStubVoiceRecord* Stopped = Rig.Backend->FindRecord(FirstVoice);
    if (TestNotNull(TEXT("Stopped voice recorded"), Stopped))
    {
        TestTrue(TEXT("Voice was stopped"), Stopped->bFinished && Stopped->Reason == ETNWKVoiceEndReason::Stopped);
        TestEqual(TEXT("Voice stopped at the phrase mark"), Stopped->EndPositionSeconds, Expected, 1.0e-4f);
        TestTrue(TEXT("Stop came within the window"), Stopped->EndPositionSeconds - Position <= Window + 1.0e-4f);
    }
    const FTimedLine* EndedEvent = Rig.Ended.FindByPredicate([FirstLine](const FTimedLine& Ended) { return Ended.Event.LineId == FirstLine; });
    if (TestNotNull(TEXT("Line ended event"), EndedEvent))
    {
        TestTrue(TEXT("Line ended as interrupted"), EndedEvent->Event.EndReason == ETNWKLineEndReason::Interrupted);
    }

    // No phrase mark in the window: the next word boundary (1.25 s) ends the line.
    TestTrue(TEXT("Resume accepted"), Rig.Director.Resume(Handle, ETNWKInterruptSource::InteractionNeedsAttention));
    TestTrue(TEXT("Replayed first line reaches 1.05 s"), Rig.RunUntilPlaying(FirstLine, 1.05f, 6.f));
    const FTNWKStubVoiceRecord* Replay = Rig.Playing(FirstLine);
    const FTNWKVoiceId ReplayVoice = Replay ? Replay->Voice : TNWKInvalidVoiceId;
    const float ReplayPosition = Rig.PositionOf(FirstLine);
    TestTrue(TEXT("Interrupt accepted again"), Rig.Director.Interrupt(Handle, ETNWKInterruptSource::SceneTrigger));
    Rig.Run(1.f);
    const FTNWKStubVoiceRecord* WordStop = Rig.Backend->FindRecord(ReplayVoice);
    if (TestNotNull(TEXT("Second stopped voice recorded"), WordStop))
    {
        TestEqual(TEXT("Voice stopped at the next word boundary"), WordStop->EndPositionSeconds, 1.25f, 1.0e-4f);
        TestTrue(TEXT("Word boundary was within the window"), WordStop->EndPositionSeconds - ReplayPosition <= Window + 1.0e-4f);
    }
    return true;
}

// ---------------------------------------------------------------------------------------------------------------
// Resumption with a bridge (DLG-03): three interruptions; every resume opens with the interrupted speaker's own,
// unused bridge within 1.5 s; completed beats never replay and no beat is skipped.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKDirectorResumeBridgeTest, "TNWK.Dialogue.Director.ResumeWithBridge", TNWK_DIRECTOR_TEST_FLAGS)

bool FTNWKDirectorResumeBridgeTest::RunTest(const FString& Parameters)
{
    FRig Rig;
    TSharedRef<FTNWKConversationDefinition> Bicker = MakeBicker(Rig);
    FTNWKConversationStartParams Params;
    Params.Listener = Amos();
    const FTNWKConversationHandle Handle = Rig.Director.Start(Bicker, Params);

    struct FCut
    {
        const TCHAR* LineId;
        float Position;
        ETNWKInterruptSource Source;
        FName ExpectedSpeaker;
        const TCHAR* ExpectedNextLine;
    };
    const FCut Cuts[] = {
        { TEXT("test_nell_021"), 0.4f, ETNWKInterruptSource::InteractionNeedsAttention, Nell(), TEXT("test_amos_020") },
        { TEXT("test_amos_031"), 0.5f, ETNWKInterruptSource::OutOfRange, Amos(), TEXT("test_nell_030") },
        { TEXT("test_nell_032"), 0.2f, ETNWKInterruptSource::SceneTrigger, Nell(), TEXT("test_nell_030") },
    };

    TSet<FName> BridgesHeard;
    for (const FCut& Cut : Cuts)
    {
        const FString Label(Cut.LineId);
        if (!TestTrue(*FString::Printf(TEXT("%s plays"), *Label), Rig.RunUntilPlaying(FName(Cut.LineId), Cut.Position, 30.f)))
        {
            return false;
        }
        TestTrue(TEXT("Interrupt accepted"), Rig.Director.Interrupt(Handle, Cut.Source));
        Rig.Run(0.8f);

        const int32 StartedBefore = Rig.Started.Num();
        const double ResumeCalledAt = Rig.Director.GetTime();
        TestTrue(TEXT("Resume accepted"), Rig.Director.Resume(Handle, Cut.Source));
        const bool bBridged = Rig.RunUntil([&Rig, StartedBefore]() { return Rig.Started.Num() > StartedBefore; }, 3.f);
        if (!TestTrue(*FString::Printf(TEXT("A line starts after resuming from %s"), *Label), bBridged))
        {
            return false;
        }

        const FTimedLine& Bridge = Rig.Started[StartedBefore];
        TestTrue(TEXT("Resume opens with a bridge line"), Bridge.Event.Kind == ETNWKLineKind::Bridge);
        TestTrue(*FString::Printf(TEXT("Bridge after %s is the interrupted speaker's own"), *Label), Bridge.Event.Speaker == Cut.ExpectedSpeaker);
        TestTrue(TEXT("Bridge starts within 1.5 s of the source clearing"), Bridge.Time - ResumeCalledAt <= 1.5);
        TestFalse(TEXT("Bridge was not used before in this conversation"), BridgesHeard.Contains(Bridge.Event.LineId));
        BridgesHeard.Add(Bridge.Event.LineId);

        const bool bNext = Rig.RunUntil([&Rig, StartedBefore]() { return Rig.Started.Num() > StartedBefore + 1; }, 4.f);
        if (TestTrue(TEXT("Conversation continues after the bridge"), bNext))
        {
            TestTrue(*FString::Printf(TEXT("After %s the unfinished beat replays from its first line"), *Label),
                Rig.Started[StartedBefore + 1].Event.LineId == FName(Cut.ExpectedNextLine));
        }
    }

    TestTrue(TEXT("Conversation completes"), Rig.RunUntil([&Rig, Handle]() { return !Rig.Director.IsLive(Handle); }, 60.f));
    const FTimedEnd* End = Rig.EndOf(Handle);
    if (TestNotNull(TEXT("End event"), End))
    {
        TestTrue(TEXT("Ended complete"), End->Event.Reason == ETNWKConversationEndReason::Completed);
        TestEqual(TEXT("Three bridges used"), End->Event.BridgesUsed, 3);
    }

    // Completed beat lines in order: beat indices never go back (no completed beat replays), every line completes.
    int32 HighestBeat = 0;
    bool bWentBack = false;
    TMap<FName, int32> Completions;
    for (const FTimedLine& Ended : Rig.Ended)
    {
        if (Ended.Event.Kind != ETNWKLineKind::Beat || Ended.Event.EndReason != ETNWKLineEndReason::Completed)
        {
            continue;
        }
        bWentBack |= Ended.Event.BeatIndex < HighestBeat;
        HighestBeat = FMath::Max(HighestBeat, Ended.Event.BeatIndex);
        Completions.FindOrAdd(Ended.Event.LineId)++;
    }
    TestFalse(TEXT("No completed beat replayed"), bWentBack);
    for (const FTNWKConversationBeat& Beat : Bicker->Beats)
    {
        for (const FName LineId : Beat.Lines)
        {
            TestTrue(*FString::Printf(TEXT("%s completed (nothing skipped)"), *LineId.ToString()), Completions.FindRef(LineId) >= 1);
        }
    }
    for (const FName LineId : Bicker->Beats[0].Lines)
    {
        TestEqual(*FString::Printf(TEXT("%s from the first completed beat played once"), *LineId.ToString()), Completions.FindRef(LineId), 1);
    }
    return true;
}

// ---------------------------------------------------------------------------------------------------------------
// Threat interruption from ai-behaviour: conversations stop at a phrase mark, scenes play on, conversations started
// during the threat wait, and resumption waits for the threat clear hold plus the resume delay.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKDirectorThreatTest, "TNWK.Dialogue.Director.ThreatInterruption", TNWK_DIRECTOR_TEST_FLAGS)

bool FTNWKDirectorThreatTest::RunTest(const FString& Parameters)
{
    const FTNWKConversationDirectorTuning Tuning;
    FRig Rig;
    FTNWKConversationStartParams Params;
    Params.Listener = Amos();
    const FTNWKConversationHandle Bicker = Rig.Director.Start(MakeBicker(Rig), Params);
    const FTNWKConversationHandle Scene = Rig.Director.Start(MakeSimple(Rig, TEXT("conv_test_scene"), ETNWKPriorityClass::Scene,
        { Tom(), Bertha() }, { { TEXT("test_tom_300"), Tom() }, { TEXT("test_bertha_301"), Bertha() } }, 4.f), FTNWKConversationStartParams());

    // The mark is at 1.0 s and the stop window is 0.3 s (DLG-02), so ask from inside the window.
    TestTrue(TEXT("Bicker is playing"), Rig.RunUntilPlaying(FName(TEXT("test_nell_010")), 0.75f, 5.f));

    // A threat near Rosa's riders only leaves the bicker alone.
    Rig.Director.BeginThreat(FName(TEXT("test_threat_far")), { RiderA() });
    TestEqual(TEXT("A threat elsewhere does not interrupt the bicker"), CountInterrupts(Rig, Bicker, ETNWKInterruptSource::Threat), 0);
    Rig.Director.EndThreat(FName(TEXT("test_threat_far")));

    const TArray<FName> Everyone;
    Rig.Director.BeginThreat(FName(TEXT("test_threat")), Everyone);
    TestEqual(TEXT("The threat interrupts the bicker"), CountInterrupts(Rig, Bicker, ETNWKInterruptSource::Threat), 1);
    TestEqual(TEXT("The scene is never interrupted"), CountInterrupts(Rig, Scene, ETNWKInterruptSource::Threat), 0);
    if (Rig.Interrupts.Num() > 0)
    {
        const FTNWKInterruptEvent& Event = Rig.Interrupts.Last();
        TestTrue(TEXT("Threat stop lands on the phrase mark at 1.0 s"), FMath::IsNearlyEqual(Event.StopPositionSeconds, 1.f, 1.0e-4f));
    }

    const FTNWKConversationHandle Late = Rig.Director.Start(MakeSimple(Rig, TEXT("conv_test_late"), ETNWKPriorityClass::Mission,
        { RiderA(), RiderB() }, { { TEXT("test_rider_a_400"), RiderA() } }), FTNWKConversationStartParams());
    TestEqual(TEXT("A conversation started during the threat waits"), CountInterrupts(Rig, Late, ETNWKInterruptSource::Threat), 1);

    const int32 SceneLinesBefore = Rig.Started.FilterByPredicate([Scene](const FTimedLine& Line) { return Line.Event.Handle == Scene; }).Num();
    Rig.Run(5.f);
    const int32 SceneLinesAfter = Rig.Started.FilterByPredicate([Scene](const FTimedLine& Line) { return Line.Event.Handle == Scene; }).Num();
    TestTrue(TEXT("The scene keeps playing through the threat"), SceneLinesAfter > SceneLinesBefore);

    const double ThreatEndedAt = Rig.Director.GetTime();
    Rig.Director.EndThreat(FName(TEXT("test_threat")));
    const double EarliestResume = ThreatEndedAt + Tuning.ThreatClearHoldSeconds + Tuning.ResumeDelaySeconds;

    TestTrue(TEXT("The bicker resumes"), Rig.RunUntil([&Rig, Bicker, ThreatEndedAt]()
    {
        return FirstStartAfter(Rig, Bicker, ThreatEndedAt) != nullptr;
    }, 8.f));
    const FTimedLine* BickerBridge = FirstStartAfter(Rig, Bicker, ThreatEndedAt);
    if (TestNotNull(TEXT("Bicker line after the threat"), BickerBridge))
    {
        TestTrue(TEXT("Bicker resumes with a bridge"), BickerBridge->Event.Kind == ETNWKLineKind::Bridge);
        TestTrue(TEXT("Bicker bridge is Nell's, who was cut off"), BickerBridge->Event.Speaker == Nell());
        TestTrue(TEXT("Nothing resumes before the threat clear hold and resume delay"), BickerBridge->Time >= EarliestResume - 1.0e-3);
        TestTrue(TEXT("Bridge starts within 1.5 s of the threat counting as clear"),
            BickerBridge->Time - (ThreatEndedAt + Tuning.ThreatClearHoldSeconds) <= 1.5);
    }

    TestTrue(TEXT("The late conversation completes"), Rig.RunUntil([&Rig, Late]() { return !Rig.Director.IsLive(Late); }, 20.f));
    const FTimedLine* LateFirst = FirstStartAfter(Rig, Late, 0.0);
    if (TestNotNull(TEXT("Late conversation spoke"), LateFirst))
    {
        TestTrue(TEXT("Late conversation waited for the threat to clear"), LateFirst->Time >= EarliestResume - 1.0e-3);
        TestTrue(TEXT("Late conversation needed no bridge (nothing had been heard)"), LateFirst->Event.Kind == ETNWKLineKind::Beat);
    }
    TestTrue(TEXT("The bicker completes"), Rig.RunUntil([&Rig, Bicker]() { return !Rig.Director.IsLive(Bicker); }, 60.f));
    TestFalse(TEXT("No speaker ever voiced two lines at once"), Rig.AnySpeakerOverlap());
    return true;
}

// ---------------------------------------------------------------------------------------------------------------
// Choices (DLG-11): at most three, no timer in C2_05 even if the data asks for one, the resolved event goes out for
// the mission script, and the chosen branch plays.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKDirectorChoiceTest, "TNWK.Dialogue.Director.Choices", TNWK_DIRECTOR_TEST_FLAGS)

bool FTNWKDirectorChoiceTest::RunTest(const FString& Parameters)
{
    AddExpectedError(TEXT("offers 4 options; at most 3 are allowed")); // Refusing it is what this test checks.
    auto MakeChoiceConversation = [](FRig& Rig, FName MissionId, int32 OptionCount)
    {
        TSharedRef<FTNWKConversationDefinition> Definition = MakeShared<FTNWKConversationDefinition>();
        Definition->ConversationId = FName(TEXT("conv_test_choice"));
        Definition->MissionId = MissionId;
        Definition->Participants = { Amos(), Nell() };
        FTNWKConversationBeat& Ask = Definition->Beats.AddDefaulted_GetRef();
        Rig.AddLine(MakeLine(TEXT("test_nell_500"), Nell()));
        Ask.Lines.Add(FName(TEXT("test_nell_500")));
        Ask.Choice.ChoiceId = FName(TEXT("test_choice"));
        Ask.Choice.TimeoutSeconds = 5.f;
        Ask.Choice.DefaultOption = 0;
        for (int32 Option = 0; Option < OptionCount; ++Option)
        {
            const FString OptionId = FString::Printf(TEXT("test_amos_50%d"), Option + 1);
            const FString ReplyId = FString::Printf(TEXT("test_nell_51%d"), Option + 1);
            Rig.AddLine(MakeLine(*OptionId, Amos()));
            Rig.AddLine(MakeLine(*ReplyId, Nell()));
            FTNWKChoiceOption& Choice = Ask.Choice.Options.AddDefaulted_GetRef();
            Choice.LineId = FName(*OptionId);
            Choice.ContinueAtBeat = Option + 1;
        }
        for (int32 Option = 0; Option < OptionCount; ++Option)
        {
            FTNWKConversationBeat& Reply = Definition->Beats.AddDefaulted_GetRef();
            Reply.Lines.Add(FName(*FString::Printf(TEXT("test_nell_51%d"), Option + 1)));
            Reply.bEndsConversation = true;
        }
        return Definition;
    };

    {
        FRig Rig;
        TestFalse(TEXT("A fourth option is refused"),
            Rig.Director.Start(MakeChoiceConversation(Rig, FName(TEXT("P01")), 4), FTNWKConversationStartParams()).IsValid());
    }

    {
        FRig Rig;
        const FTNWKConversationHandle Handle = Rig.Director.Start(MakeChoiceConversation(Rig, FName(TEXT("C2_05")), 3),
            FTNWKConversationStartParams());
        TestTrue(TEXT("Choice is offered"), Rig.RunUntil([&Rig]() { return Rig.Offers.Num() > 0; }, 5.f));
        if (Rig.Offers.Num() == 1)
        {
            TestEqual(TEXT("Three options"), Rig.Offers[0].Options.Num(), 3);
            TestEqual(TEXT("No timer in C2_05 even though the data set one"), Rig.Offers[0].TimeoutSeconds, 0.f);
        }
        Rig.Run(120.f);
        TestEqual(TEXT("The choice waits indefinitely"), Rig.Resolutions.Num(), 0);
        FTNWKConversationProgress Progress;
        TestTrue(TEXT("Still live"), Rig.Director.GetProgress(Handle, Progress));
        TestTrue(TEXT("Still awaiting the choice"), Progress.State == ETNWKConversationState::AwaitingChoice);

        TestFalse(TEXT("An option outside the offer is rejected"), Rig.Director.SelectChoice(Handle, 3));
        TestTrue(TEXT("Second option selected"), Rig.Director.SelectChoice(Handle, 1));
        if (TestEqual(TEXT("Resolved event sent"), Rig.Resolutions.Num(), 1))
        {
            TestEqual(TEXT("Resolved option index"), Rig.Resolutions[0].OptionIndex, 1);
            TestTrue(TEXT("Resolved option line"), Rig.Resolutions[0].OptionLineId == FName(TEXT("test_amos_502")));
            TestFalse(TEXT("Not timed out"), Rig.Resolutions[0].bTimedOut);
        }
        TestTrue(TEXT("Conversation completes"), Rig.RunUntil([&Rig, Handle]() { return !Rig.Director.IsLive(Handle); }, 10.f));
        const bool bOptionSpoken = Rig.Started.ContainsByPredicate([](const FTimedLine& Line)
        {
            return Line.Event.LineId == FName(TEXT("test_amos_502")) && Line.Event.Kind == ETNWKLineKind::ChoiceOption;
        });
        const bool bBranchPlayed = Rig.Started.ContainsByPredicate([](const FTimedLine& Line) { return Line.Event.LineId == FName(TEXT("test_nell_512")); });
        const bool bOtherBranch = Rig.Started.ContainsByPredicate([](const FTimedLine& Line)
        {
            return Line.Event.LineId == FName(TEXT("test_nell_511")) || Line.Event.LineId == FName(TEXT("test_nell_513"));
        });
        TestTrue(TEXT("Amos speaks the chosen option"), bOptionSpoken);
        TestTrue(TEXT("The chosen branch plays"), bBranchPlayed);
        TestFalse(TEXT("No other branch plays"), bOtherBranch);
    }

    {
        FRig Rig;
        Rig.Director.Start(MakeChoiceConversation(Rig, FName(TEXT("P01")), 2), FTNWKConversationStartParams());
        TestTrue(TEXT("Timed choice is offered"), Rig.RunUntil([&Rig]() { return Rig.Offers.Num() > 0; }, 5.f));
        if (Rig.Offers.Num() == 1)
        {
            TestEqual(TEXT("Timer kept outside the untimed missions"), Rig.Offers[0].TimeoutSeconds, 5.f);
        }
        Rig.Run(5.2f);
        if (TestEqual(TEXT("Timer resolved the choice"), Rig.Resolutions.Num(), 1))
        {
            TestTrue(TEXT("Resolved by timeout"), Rig.Resolutions[0].bTimedOut);
            TestEqual(TEXT("Default option taken"), Rig.Resolutions[0].OptionIndex, 0);
        }
    }
    return true;
}

// ---------------------------------------------------------------------------------------------------------------
// Range (DLG-04): walking 15 m away pauses the bicker; coming back inside 12 m resumes it with a bridge.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKDirectorRangeTest, "TNWK.Dialogue.Director.Range", TNWK_DIRECTOR_TEST_FLAGS)

bool FTNWKDirectorRangeTest::RunTest(const FString& Parameters)
{
    FRig Rig;
    Rig.Locator.Positions.Add(Amos(), FVector::ZeroVector);
    Rig.Locator.Positions.Add(Nell(), FVector(100.f, 0.f, 0.f));
    FTNWKConversationStartParams Params;
    Params.Listener = Amos();
    const FTNWKConversationHandle Handle = Rig.Director.Start(MakeBicker(Rig), Params);

    TestTrue(TEXT("Bicker is playing"), Rig.RunUntilPlaying(FName(TEXT("test_amos_011")), 0.3f, 10.f));
    Rig.Locator.Positions.Add(Amos(), FVector(1600.f, 0.f, 0.f)); // 15 m from Nell
    Rig.Run(0.2f);
    TestEqual(TEXT("Out of range interrupts"), CountInterrupts(Rig, Handle, ETNWKInterruptSource::OutOfRange), 1);

    Rig.Locator.Positions.Add(Amos(), FVector(1400.f, 0.f, 0.f)); // 13 m: inside the 12 to 14 m hold band, still held
    Rig.Run(2.f);
    FTNWKConversationProgress Progress;
    Rig.Director.GetProgress(Handle, Progress);
    TestTrue(TEXT("Hysteresis keeps it paused until inside 12 m"),
        (Progress.ActiveSourceMask & TNWKInterruptBit(ETNWKInterruptSource::OutOfRange)) != 0 && Progress.State == ETNWKConversationState::Interrupted);

    const int32 StartedBefore = Rig.Started.Num();
    Rig.Locator.Positions.Add(Amos(), FVector(1000.f, 0.f, 0.f)); // 9 m
    const double ReturnedAt = Rig.Director.GetTime();
    TestTrue(TEXT("Resumes after returning"), Rig.RunUntil([&Rig, StartedBefore]() { return Rig.Started.Num() > StartedBefore; }, 3.f));
    if (Rig.Started.Num() > StartedBefore)
    {
        const FTimedLine& Bridge = Rig.Started[StartedBefore];
        TestTrue(TEXT("Resume opens with Amos's bridge"), Bridge.Event.Kind == ETNWKLineKind::Bridge && Bridge.Event.Speaker == Amos());
        TestTrue(TEXT("Bridge within 1.5 s of returning"), Bridge.Time - ReturnedAt <= 1.5);
    }
    return true;
}

// ---------------------------------------------------------------------------------------------------------------
// Seek for skipped scenes: forward only, never past a choice, no bridge owed for skipped lines, held sources stay
// held, and an unfinished target beat replays from the seek line.

namespace TNWKConversationTests
{
    bool StartedAnywhere(const FRig& Rig, const TCHAR* LineId, int32 FromIndex = 0)
    {
        for (int32 Index = FromIndex; Index < Rig.Started.Num(); ++Index)
        {
            if (Rig.Started[Index].Event.LineId == FName(LineId))
            {
                return true;
            }
        }
        return false;
    }

    /** One question with two answers, each on its own ending beat. */
    TSharedRef<FTNWKConversationDefinition> MakeSeekChoice(FRig& Rig)
    {
        TSharedRef<FTNWKConversationDefinition> Definition = MakeShared<FTNWKConversationDefinition>();
        Definition->ConversationId = FName(TEXT("conv_test_seek_choice"));
        Definition->MissionId = FName(TEXT("P01"));
        Definition->Participants = { Amos(), Nell() };
        FTNWKConversationBeat& Ask = Definition->Beats.AddDefaulted_GetRef();
        Rig.AddLine(MakeLine(TEXT("test_nell_600"), Nell()));
        Rig.AddLine(MakeLine(TEXT("test_nell_601"), Nell()));
        Ask.Lines = { FName(TEXT("test_nell_600")), FName(TEXT("test_nell_601")) };
        Ask.Choice.ChoiceId = FName(TEXT("test_seek_choice"));
        for (int32 Option = 1; Option <= 2; ++Option)
        {
            const FString OptionId = FString::Printf(TEXT("test_amos_61%d"), Option);
            const FString ReplyId = FString::Printf(TEXT("test_nell_62%d"), Option);
            Rig.AddLine(MakeLine(*OptionId, Amos()));
            Rig.AddLine(MakeLine(*ReplyId, Nell()));
            FTNWKChoiceOption& Choice = Ask.Choice.Options.AddDefaulted_GetRef();
            Choice.LineId = FName(*OptionId);
            Choice.ContinueAtBeat = Option;
            FTNWKConversationBeat& Reply = Definition->Beats.AddDefaulted_GetRef();
            Reply.Lines.Add(FName(*ReplyId));
            Reply.bEndsConversation = true;
        }
        return Definition;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKDirectorSeekTest, "TNWK.Dialogue.Director.Seek", TNWK_DIRECTOR_TEST_FLAGS)

bool FTNWKDirectorSeekTest::RunTest(const FString& Parameters)
{
    // Forward seek while a line plays: the line is cut, no interruption, no bridge, the target plays next.
    {
        FRig Rig;
        FTNWKConversationStartParams Params;
        Params.Listener = Amos();
        const FTNWKConversationHandle Handle = Rig.Director.Start(MakeBicker(Rig), Params);
        TestTrue(TEXT("First line playing"), Rig.RunUntilPlaying(FName(TEXT("test_nell_010")), 0.5f, 5.f));

        TestFalse(TEXT("An unknown line is refused"), Rig.Director.SeekToLine(Handle, FName(TEXT("test_missing_line"))));
        const int32 StartedBefore = Rig.Started.Num();
        TestTrue(TEXT("Seek into the third beat"), Rig.Director.SeekToLine(Handle, FName(TEXT("test_amos_031"))));
        TestEqual(TEXT("A seek is not an interruption"), Rig.Interrupts.Num(), 0);
        const FTimedLine* Cut = Rig.Ended.FindByPredicate([](const FTimedLine& Line) { return Line.Event.LineId == FName(TEXT("test_nell_010")); });
        if (TestNotNull(TEXT("Cut line ended"), Cut))
        {
            TestTrue(TEXT("Cut line ends as stopped"), Cut->Event.EndReason == ETNWKLineEndReason::Stopped);
        }
        FTNWKConversationProgress Progress;
        Rig.Director.GetProgress(Handle, Progress);
        TestEqual(TEXT("Passed beats count as completed"), Progress.LastCompletedBeat, 1);
        TestFalse(TEXT("A completed beat is never replayed by a seek"), Rig.Director.SeekToLine(Handle, FName(TEXT("test_amos_020"))));

        TestTrue(TEXT("Target line starts"), Rig.RunUntil([&Rig, StartedBefore]() { return Rig.Started.Num() > StartedBefore; }, 2.f));
        if (Rig.Started.Num() > StartedBefore)
        {
            const FTimedLine& First = Rig.Started[StartedBefore];
            TestTrue(TEXT("The seek line plays next, as a beat line, with no bridge"),
                First.Event.LineId == FName(TEXT("test_amos_031")) && First.Event.Kind == ETNWKLineKind::Beat);
        }

        // An interruption after the seek owes a bridge and replays from the seek line, not the beat's first line.
        TestTrue(TEXT("Last line playing"), Rig.RunUntilPlaying(FName(TEXT("test_nell_032")), 0.4f, 6.f));
        TestTrue(TEXT("Interrupt accepted"), Rig.Director.Interrupt(Handle, ETNWKInterruptSource::InteractionNeedsAttention));
        Rig.Run(0.8f);
        const int32 BeforeResume = Rig.Started.Num();
        TestTrue(TEXT("Resume accepted"), Rig.Director.Resume(Handle, ETNWKInterruptSource::InteractionNeedsAttention));
        TestTrue(TEXT("Bridge and replay start"), Rig.RunUntil([&Rig, BeforeResume]() { return Rig.Started.Num() > BeforeResume + 1; }, 5.f));
        if (Rig.Started.Num() > BeforeResume + 1)
        {
            TestTrue(TEXT("Nell's own bridge opens the resume"),
                Rig.Started[BeforeResume].Event.Kind == ETNWKLineKind::Bridge && Rig.Started[BeforeResume].Event.Speaker == Nell());
            TestTrue(TEXT("The beat replays from the seek line"), Rig.Started[BeforeResume + 1].Event.LineId == FName(TEXT("test_amos_031")));
        }

        TestTrue(TEXT("Conversation completes"), Rig.RunUntil([&Rig, Handle]() { return !Rig.Director.IsLive(Handle); }, 30.f));
        TestFalse(TEXT("Skipped lines never played"), StartedAnywhere(Rig, TEXT("test_nell_030")) || StartedAnywhere(Rig, TEXT("test_amos_020")));
        const FTimedEnd* End = Rig.EndOf(Handle);
        if (TestNotNull(TEXT("End event"), End))
        {
            TestTrue(TEXT("Ended complete"), End->Event.Reason == ETNWKConversationEndReason::Completed);
        }
    }

    // Seek while held (a paused scene): the hold stays, and the conversation continues at the seek line without a
    // bridge once released, because nothing since the seek has been heard.
    {
        FRig Rig;
        const FTNWKConversationHandle Handle = Rig.Director.Start(MakeBicker(Rig), FTNWKConversationStartParams());
        TestTrue(TEXT("First line playing"), Rig.RunUntilPlaying(FName(TEXT("test_nell_010")), 0.3f, 5.f));
        TestTrue(TEXT("Scene pause holds it"), Rig.Director.Interrupt(Handle, ETNWKInterruptSource::SceneTrigger));
        Rig.Run(1.f);
        TestTrue(TEXT("Seek while held"), Rig.Director.SeekToLine(Handle, FName(TEXT("test_nell_030"))));
        FTNWKConversationProgress Progress;
        Rig.Director.GetProgress(Handle, Progress);
        TestTrue(TEXT("Still held after the seek"), Progress.State == ETNWKConversationState::Interrupted);
        const int32 StartedBefore = Rig.Started.Num();
        Rig.Run(1.f);
        TestEqual(TEXT("Nothing plays while held"), Rig.Started.Num(), StartedBefore);

        TestTrue(TEXT("Release the hold"), Rig.Director.Resume(Handle, ETNWKInterruptSource::SceneTrigger));
        TestTrue(TEXT("A line starts"), Rig.RunUntil([&Rig, StartedBefore]() { return Rig.Started.Num() > StartedBefore; }, 2.f));
        if (Rig.Started.Num() > StartedBefore)
        {
            TestTrue(TEXT("Continues at the seek line with no bridge"),
                Rig.Started[StartedBefore].Event.LineId == FName(TEXT("test_nell_030")) && Rig.Started[StartedBefore].Event.Kind == ETNWKLineKind::Beat);
        }
    }

    // A choice is never skipped: no seek past it or while it is offered; the choice beat itself is a valid target.
    {
        FRig Rig;
        const FTNWKConversationHandle Handle = Rig.Director.Start(MakeSeekChoice(Rig), FTNWKConversationStartParams());
        TestTrue(TEXT("Question playing"), Rig.RunUntilPlaying(FName(TEXT("test_nell_600")), 0.5f, 5.f));
        TestFalse(TEXT("No seek past an unresolved choice"), Rig.Director.SeekToLine(Handle, FName(TEXT("test_nell_621"))));
        TestTrue(TEXT("Seek to the choice beat's resume line"), Rig.Director.SeekToLine(Handle, FName(TEXT("test_nell_601"))));
        TestTrue(TEXT("Choice is still offered"), Rig.RunUntil([&Rig]() { return Rig.Offers.Num() > 0; }, 5.f));
        TestFalse(TEXT("No seek while the choice is offered"), Rig.Director.SeekToLine(Handle, FName(TEXT("test_nell_622"))));
        TestEqual(TEXT("The choice is not resolved by a seek"), Rig.Resolutions.Num(), 0);
        TestTrue(TEXT("Answer"), Rig.Director.SelectChoice(Handle, 1));
        TestTrue(TEXT("Conversation completes"), Rig.RunUntil([&Rig, Handle]() { return !Rig.Director.IsLive(Handle); }, 10.f));
        TestTrue(TEXT("The chosen reply plays"), StartedAnywhere(Rig, TEXT("test_nell_622")));
    }
    return true;
}

#undef TNWK_DIRECTOR_TEST_FLAGS

#endif // WITH_DEV_AUTOMATION_TESTS
