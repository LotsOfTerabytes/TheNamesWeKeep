// The Names We Keep: unofficial fan concept. Headless test rig for the conversation director (US-AUD-03).
// Line IDs here are synthetic `test_` fixtures with no text: they carry timing only, never draft dialogue.
#pragma once

#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Conversation/TNWKConversationScheduler.h"
#include "Conversation/TNWKStubVoiceBackend.h"

namespace TNWKConversationTests
{
    /** 30 fps, the reference laptop's frame. */
    constexpr float FrameSeconds = 1.f / 30.f;

    inline FName Amos() { return FName(TEXT("amos")); }
    inline FName Nell() { return FName(TEXT("nell")); }
    inline FName Tom() { return FName(TEXT("tom")); }
    inline FName Bertha() { return FName(TEXT("bertha")); }
    inline FName RiderA() { return FName(TEXT("test_rider_a")); }
    inline FName RiderB() { return FName(TEXT("test_rider_b")); }

    /** A timed line with a word boundary every 0.25 s and one phrase mark at the midpoint. */
    inline FTNWKLineRecord MakeLine(const TCHAR* LineId, FName Speaker, float Duration = 2.f)
    {
        FTNWKLineRecord Line;
        Line.LineId = FName(LineId);
        Line.Speaker = Speaker;
        Line.TextKey = Line.LineId;
        Line.DurationSeconds = Duration;
        for (float Time = 0.25f; Time < Duration - 0.05f; Time += 0.25f)
        {
            Line.WordBoundaries.Add(Time);
        }
        Line.PhraseMarks.Add(Duration * 0.5f);
        return Line;
    }

    struct FTestLocator final : public ITNWKParticipantLocator
    {
        TMap<FName, FVector> Positions;

        virtual bool GetParticipantLocation(FName Participant, FVector& OutLocation) const override
        {
            if (const FVector* Location = Positions.Find(Participant))
            {
                OutLocation = *Location;
                return true;
            }
            return false;
        }
    };

    struct FTimedLine
    {
        FTNWKLineEvent Event;
        double Time = 0.0;
    };

    struct FTimedResume
    {
        FTNWKResumeEvent Event;
        double Time = 0.0;
    };

    struct FTimedEnd
    {
        FTNWKConversationEndEvent Event;
        double Time = 0.0;
    };

    /** Owns a line table, a stub backend, a locator and a scheduler, and records every event with its time. */
    struct FRig
    {
        FTNWKLineTable Lines;
        TSharedRef<FTNWKStubVoiceBackend> Backend;
        FTestLocator Locator;
        FTNWKConversationScheduler Director;

        TArray<FTimedLine> Started;
        TArray<FTimedLine> Ended;
        TArray<FTNWKInterruptEvent> Interrupts;
        TArray<FTimedResume> Resumes;
        TArray<FTimedEnd> Ends;
        TArray<FTNWKChoiceOfferedEvent> Offers;
        TArray<FTNWKChoiceResolvedEvent> Resolutions;
        TArray<FTNWKGazeRequest> Gazes;

        FRig()
            : Backend(MakeShared<FTNWKStubVoiceBackend>())
        {
            Director.SetBackend(Backend);
            Director.SetLineSource(&Lines);
            Director.SetParticipantLocator(&Locator);

            Director.OnLineStarted.AddLambda([this](const FTNWKLineEvent& Event) { Started.Add({ Event, Director.GetTime() }); });
            Director.OnLineEnded.AddLambda([this](const FTNWKLineEvent& Event) { Ended.Add({ Event, Director.GetTime() }); });
            Director.OnInterrupted.AddLambda([this](const FTNWKInterruptEvent& Event) { Interrupts.Add(Event); });
            Director.OnResumed.AddLambda([this](const FTNWKResumeEvent& Event) { Resumes.Add({ Event, Director.GetTime() }); });
            Director.OnEnded.AddLambda([this](const FTNWKConversationEndEvent& Event) { Ends.Add({ Event, Director.GetTime() }); });
            Director.OnChoiceOffered.AddLambda([this](const FTNWKChoiceOfferedEvent& Event) { Offers.Add(Event); });
            Director.OnChoiceResolved.AddLambda([this](const FTNWKChoiceResolvedEvent& Event) { Resolutions.Add(Event); });
            Director.OnGazeRequested.AddLambda([this](const FTNWKGazeRequest& Event) { Gazes.Add(Event); });
        }

        FRig(const FRig&) = delete;
        FRig& operator=(const FRig&) = delete;

        void AddLine(const FTNWKLineRecord& Line) { Lines.Add(Line); }

        void Run(float Seconds)
        {
            const int32 Frames = FMath::CeilToInt(Seconds / FrameSeconds);
            for (int32 Frame = 0; Frame < Frames; ++Frame)
            {
                Director.Tick(FrameSeconds);
            }
        }

        /** Ticks until `Done` holds or `MaxSeconds` pass. */
        bool RunUntil(TFunctionRef<bool()> Done, float MaxSeconds)
        {
            const double Limit = Director.GetTime() + MaxSeconds;
            while (!Done())
            {
                if (Director.GetTime() >= Limit)
                {
                    return false;
                }
                Director.Tick(FrameSeconds);
            }
            return true;
        }

        /** The audible, unfinished voice for this line, if any. */
        const FTNWKStubVoiceRecord* Playing(FName LineId) const
        {
            const TArray<FTNWKStubVoiceRecord>& History = Backend->GetHistory();
            for (int32 Index = History.Num() - 1; Index >= 0; --Index)
            {
                const FTNWKStubVoiceRecord& Record = History[Index];
                if (Record.LineId == LineId && Record.StartTime >= 0.0 && !Record.bFinished)
                {
                    return &Record;
                }
            }
            return nullptr;
        }

        float PositionOf(FName LineId) const
        {
            const FTNWKStubVoiceRecord* Record = Playing(LineId);
            return Record ? Backend->GetPlaybackPosition(Record->Voice) : -1.f;
        }

        bool RunUntilPlaying(FName LineId, float AtLeastSeconds, float MaxSeconds)
        {
            return RunUntil([this, LineId, AtLeastSeconds]() { return PositionOf(LineId) >= AtLeastSeconds; }, MaxSeconds);
        }

        FName SpeakerOf(FName LineId) const
        {
            const FTNWKLineRecord* Line = Lines.FindLine(LineId);
            return Line ? Line->Speaker : NAME_None;
        }

        const FTimedEnd* EndOf(FTNWKConversationHandle Handle) const
        {
            return Ends.FindByPredicate([Handle](const FTimedEnd& End) { return End.Event.Handle == Handle; });
        }

        /** True if any speaker voiced two lines at once across all conversations. */
        bool AnySpeakerOverlap() const
        {
            const TArray<FTNWKStubVoiceRecord>& History = Backend->GetHistory();
            for (int32 A = 0; A < History.Num(); ++A)
            {
                for (int32 B = A + 1; B < History.Num(); ++B)
                {
                    const FTNWKStubVoiceRecord& First = History[A];
                    const FTNWKStubVoiceRecord& Second = History[B];
                    if (First.Speaker != Second.Speaker || First.StartTime < 0.0 || Second.StartTime < 0.0)
                    {
                        continue;
                    }
                    const double FirstEnd = First.bFinished ? First.EndTime : TNumericLimits<double>::Max();
                    const double SecondEnd = Second.bFinished ? Second.EndTime : TNumericLimits<double>::Max();
                    if (First.StartTime < SecondEnd - 1.0e-6 && Second.StartTime < FirstEnd - 1.0e-6)
                    {
                        return true;
                    }
                }
            }
            return false;
        }
    };

    /**
     * A stand-in for P01's `conv_p01_doorway_bicker`: three beats between Amos and Nell (CHARACTER_PIPELINE
     * section 6 shape) and three bridge lines each. Registers its lines with the rig.
     */
    inline TSharedRef<FTNWKConversationDefinition> MakeBicker(FRig& Rig, ETNWKPriorityClass Priority = ETNWKPriorityClass::Story)
    {
        const TCHAR* const Beat0[] = { TEXT("test_nell_010"), TEXT("test_amos_011"), TEXT("test_nell_012") };
        const TCHAR* const Beat1[] = { TEXT("test_amos_020"), TEXT("test_nell_021") };
        const TCHAR* const Beat2[] = { TEXT("test_nell_030"), TEXT("test_amos_031"), TEXT("test_nell_032") };

        TSharedRef<FTNWKConversationDefinition> Definition = MakeShared<FTNWKConversationDefinition>();
        Definition->ConversationId = FName(TEXT("conv_test_doorway_bicker"));
        Definition->MissionId = FName(TEXT("P01"));
        Definition->ConversationType = FName(TEXT("Working"));
        Definition->Priority = Priority;
        Definition->Participants = { Amos(), Nell() };
        Definition->RangeCm = 1200.f;

        auto AddBeat = [&Rig, &Definition](const TCHAR* const* Ids, int32 Count)
        {
            FTNWKConversationBeat& Beat = Definition->Beats.AddDefaulted_GetRef();
            for (int32 Index = 0; Index < Count; ++Index)
            {
                const FString Id(Ids[Index]);
                const FName Speaker = Id.Contains(TEXT("_amos_")) ? Amos() : Nell();
                Rig.AddLine(MakeLine(Ids[Index], Speaker));
                Beat.Lines.Add(FName(Ids[Index]));
            }
        };
        AddBeat(Beat0, UE_ARRAY_COUNT(Beat0));
        AddBeat(Beat1, UE_ARRAY_COUNT(Beat1));
        AddBeat(Beat2, UE_ARRAY_COUNT(Beat2));

        FTNWKBridgePool& AmosPool = Definition->BridgePools.AddDefaulted_GetRef();
        AmosPool.Speaker = Amos();
        FTNWKBridgePool& NellPool = Definition->BridgePools.AddDefaulted_GetRef();
        NellPool.Speaker = Nell();
        for (int32 Index = 1; Index <= 3; ++Index)
        {
            const FString AmosId = FString::Printf(TEXT("test_amos_bridge_%02d"), Index);
            const FString NellId = FString::Printf(TEXT("test_nell_bridge_%02d"), Index);
            Rig.AddLine(MakeLine(*AmosId, Amos(), 1.f));
            Rig.AddLine(MakeLine(*NellId, Nell(), 1.f));
            AmosPool.Lines.Add(FName(*AmosId));
            NellPool.Lines.Add(FName(*NellId));
        }
        return Definition;
    }

    /** A single-beat conversation; each line is spoken by the participant named in its ID's second field. */
    inline TSharedRef<FTNWKConversationDefinition> MakeSimple(FRig& Rig, const TCHAR* ConversationId, ETNWKPriorityClass Priority,
        const TArray<FName>& Participants, const TArray<TPair<FString, FName>>& LineSpeakers, float Duration = 2.f)
    {
        TSharedRef<FTNWKConversationDefinition> Definition = MakeShared<FTNWKConversationDefinition>();
        Definition->ConversationId = FName(ConversationId);
        Definition->Priority = Priority;
        Definition->Participants = Participants;
        if (Priority == ETNWKPriorityClass::Scene)
        {
            Definition->InterruptPolicy = ETNWKInterruptPolicy::Uninterruptible;
        }
        if (Priority == ETNWKPriorityClass::Bark)
        {
            Definition->ResumeRule = ETNWKResumeRule::Abandon;
        }
        FTNWKConversationBeat& Beat = Definition->Beats.AddDefaulted_GetRef();
        for (const TPair<FString, FName>& LineSpeaker : LineSpeakers)
        {
            Rig.AddLine(MakeLine(*LineSpeaker.Key, LineSpeaker.Value, Duration));
            Beat.Lines.Add(FName(*LineSpeaker.Key));
        }
        return Definition;
    }
}

#endif // WITH_DEV_AUTOMATION_TESTS
