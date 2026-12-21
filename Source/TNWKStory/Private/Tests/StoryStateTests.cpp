#include "WorldState/StoryState.h"

#if WITH_DEV_AUTOMATION_TESTS && !UE_BUILD_SHIPPING
#include "CoreGlobals.h"
#include "Dom/JsonObject.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/AutomationTest.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Tests/AutomationCommon.h"

namespace
{
    UTNWKStorySubsystem* GetStorySubsystem()
    {
        if (const UWorld* World = AutomationCommon::GetAnyGameWorld())
        {
            if (UGameInstance* Instance = World->GetGameInstance())
            {
                return Instance->GetSubsystem<UTNWKStorySubsystem>();
            }
        }
        return nullptr;
    }

    TSharedPtr<FJsonObject> LoadSnapshotIndex(FAutomationTestBase& Test)
    {
        FString Text;
        const FString Path = FPaths::ProjectDir() / TEXT("world-state/exports/beat-snapshots.json");
        if (!Test.TestTrue(TEXT("Read staged Node export"), FFileHelper::LoadFileToString(Text, *Path))) return {};
        TSharedPtr<FJsonObject> Root;
        if (!Test.TestTrue(TEXT("Parse staged Node export"), FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root))) return {};
        const TSharedPtr<FJsonObject>* Records = nullptr;
        if (!Test.TestTrue(TEXT("Export has a snapshot index"), Root.IsValid() && Root->TryGetObjectField(TEXT("snapshots"), Records))) return {};
        return *Records;
    }

    bool EqualOutcomes(const FStoryValue* Left, const FStoryValue* Right)
    {
        if (!Left || !Right) return Left == Right;
        return Left->IsList() && Right->IsList() ? Left->List == Right->List : Left->StrictEquals(*Right);
    }

    class FStoryQueryTiming : public IAutomationLatentCommand
    {
    public:
        FStoryQueryTiming(FAutomationTestBase& InTest, UTNWKStorySubsystem& InStory)
            : Test(InTest), Story(&InStory)
        {
            const TSharedRef<const FStoryView> View = InStory.GetStoryView();
            View->Facts.GenerateKeyArray(Facts);
            View->Outcomes.GenerateKeyArray(Outcomes);
            View->Objects.GenerateKeyArray(Objects);
            Samples.Reserve(FrameCount);
        }

        bool Update() override
        {
            if (LastFrame == GFrameCounter) return false;
            LastFrame = GFrameCounter;
            UTNWKStorySubsystem* Current = Story.Get();
            if (!Test.TestNotNull(TEXT("Story subsystem still exists"), Current) ||
                !Test.TestTrue(TEXT("Populated C4_04 reference view"), !Facts.IsEmpty() && !Outcomes.IsEmpty() && !Objects.IsEmpty()))
            {
                return true;
            }

            const IStoryState& ReadOnly = *Current;
            int32 Hits = 0;
            const uint64 Start = FPlatformTime::Cycles64();
            for (int32 Index = 0; Index < QueryCount / 3; ++Index)
            {
                Hits += ReadOnly.Fact(Facts[Index % Facts.Num()]).IsSet();
                Hits += ReadOnly.Outcome(Outcomes[Index % Outcomes.Num()]).IsSet();
                Hits += ReadOnly.Resolve(Objects[Index % Objects.Num()]).IsSet();
            }
            Hits += ReadOnly.Resolve(Objects[0]).IsSet();
            const double Milliseconds = FPlatformTime::ToMilliseconds64(FPlatformTime::Cycles64() - Start);
            if (!Test.TestEqual(TEXT("Every timed query found its exported value"), Hits, QueryCount)) return true;
            Samples.Add(Milliseconds);
            if (Samples.Num() < FrameCount) return false;

            Samples.Sort();
            const int32 P95Index = FMath::CeilToInt(0.95 * FrameCount) - 1;
            const double Median = (Samples[(FrameCount - 1) / 2] + Samples[FrameCount / 2]) * 0.5;
            Test.AddInfo(FString::Printf(
                TEXT("state=query_diagnostic queries_per_frame=%d frames=%d p50_ms=%.6f p95_ms=%.6f max_ms=%.6f"),
                QueryCount, Samples.Num(), Median, Samples[P95Index], Samples.Last()));
            return true;
        }

    private:
        static constexpr int32 QueryCount = 1000;
        static constexpr int32 FrameCount = 60;
        FAutomationTestBase& Test;
        TWeakObjectPtr<UTNWKStorySubsystem> Story;
        uint64 LastFrame = MAX_uint64;
        TArray<FName> Facts;
        TArray<FName> Outcomes;
        TArray<FName> Objects;
        TArray<double> Samples;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKStoryQueryTimingTest, "TNWK.Story.Stub.QueryTiming",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTNWKStoryQueryTimingTest::RunTest(const FString& Parameters)
{
    UTNWKStorySubsystem* Story = GetStorySubsystem();
    if (!TestNotNull(TEXT("Standalone story subsystem"), Story) ||
        !TestTrue(TEXT("Load populated C4_04 reference view"), Story->SelectFixture(TEXT("qa.c4_04.low_fund"))))
    {
        return false;
    }
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FStoryQueryTiming>(*this, *Story));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKStoryFixtureTest, "TNWK.Story.Stub.YardFixture",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTNWKStoryFixtureTest::RunTest(const FString& Parameters)
{
    UTNWKStorySubsystem* Story = GetStorySubsystem();
    if (!TestNotNull(TEXT("Standalone story subsystem"), Story)) return false;

    const auto Check = [this, Story](const TCHAR* Date, const TCHAR* Peg, const TCHAR* Jar)
    {
        TestEqual(TEXT("Story date"), Story->StoryDate().ToString(), FString(Date));
        for (const TPair<FName, FName>& Expected : {
            TPair<FName, FName>(FName(TEXT("mercy.table.short_leg")), FName(TEXT("folded_card"))),
            TPair<FName, FName>(FName(TEXT("mercy.reading_room.bea_peg")), FName(Peg)),
            TPair<FName, FName>(FName(TEXT("mercy.fund_jar")), FName(Jar))
        })
        {
            const TOptional<FStoryVariant> Variant = Story->Resolve(Expected.Key);
            TestTrue(Expected.Key.ToString(), Variant.IsSet() && Variant->Variant == Expected.Value);
        }
    };

    if (!TestTrue(TEXT("Load canonical P01 After"), Story->SelectCanonical(FName(TEXT("careless")), FName(TEXT("P01")), EStoryBeatPhase::After))) return false;
    Check(TEXT("1903-04-18"), TEXT("empty"), TEXT("half"));
    if (!TestTrue(TEXT("Load named QA fixture"), Story->SelectFixture(FName(TEXT("qa.c4_04.low_fund"))))) return false;
    Check(TEXT("1903-09-02"), TEXT("bea_hat"), TEXT("low"));

    const TSharedRef<const FStoryView> Before = Story->GetStoryView();
    TestFalse(TEXT("Unknown outcome is refused"), Story->SelectOutcome(FName(TEXT("c4_03.injuries")), TEXT("impossible")));
    TestTrue(TEXT("Refused selection preserves the published view"), Before == Story->GetStoryView());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKStoryEventOrderTest, "TNWK.Story.Events.Order",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTNWKStoryEventOrderTest::RunTest(const FString& Parameters)
{
    UTNWKStorySubsystem* Story = GetStorySubsystem();
    if (!TestNotNull(TEXT("Standalone story subsystem"), Story)) return false;
    const TSharedPtr<FJsonObject> Records = LoadSnapshotIndex(*this);
    if (!Records) return false;

    constexpr int32 RequiredBeats = 42;
    TArray<FStoryBeat> Route;
    for (const auto& [Selector, Snapshot] : Records->Values)
    {
        if (!FStringView(*Selector).StartsWith(TEXT("profile/careless/"))) continue;
        const TSharedPtr<FJsonObject>& Beat = Snapshot->AsObject()->GetObjectField(TEXT("beat"));
        const int32 Ordinal = static_cast<int32>(Beat->GetNumberField(TEXT("ordinal")));
        if (Ordinal >= 0 && Ordinal < RequiredBeats)
        {
            Route.Add({ FName(*Beat->GetStringField(TEXT("mission"))),
                Beat->GetStringField(TEXT("phase")) == TEXT("After") ? EStoryBeatPhase::After : EStoryBeatPhase::Running,
                Ordinal });
        }
    }
    Route.Sort([](const FStoryBeat& A, const FStoryBeat& B) { return A.Ordinal < B.Ordinal; });
    if (!TestEqual(TEXT("Expected P01 through C4_04 beat states"), Route.Num(), RequiredBeats)) return false;
    for (int32 Index = 0; Index < Route.Num(); ++Index)
    {
        if (!TestEqual(TEXT("Contiguous beat ordinal"), Route[Index].Ordinal, Index)) return false;
    }
    const FName Profile(TEXT("careless"));
    if (!TestTrue(TEXT("Start at P01 Running"), Story->SelectCanonical(Profile, Route[0].Mission, Route[0].Phase))) return false;

    const FName DateEvent(TEXT("date"));
    const FName BeatEvent(TEXT("beat"));
    TArray<FName> Events;
    uint64 SelectionFrame = 0;
    FString Context;
    const FDelegateHandle DateHandle = Story->OnDateChanged().AddLambda([&](const FStoryDate& Date)
    {
        TestTrue(Context + TEXT(" date listener reads the published date"), Story->StoryDate() == Date);
        TestTrue(Context + TEXT(" date callback runs in the selecting game-thread frame"), IsInGameThread() && GFrameCounter == SelectionFrame);
        Events.Add(DateEvent);
    });
    const FDelegateHandle OutcomesHandle = Story->OnOutcomeSet().AddLambda([&](FName Id, const TOptional<FStoryValue>& Value)
    {
        const TOptional<FStoryValue> Published = Story->Outcome(Id);
        TestTrue(Context + TEXT(" outcome listener reads the published value"), EqualOutcomes(Published.GetPtrOrNull(), Value.GetPtrOrNull()));
        TestTrue(Context + TEXT(" outcome callback runs in the selecting game-thread frame"), IsInGameThread() && GFrameCounter == SelectionFrame);
        Events.Add(Id);
    });
    const FDelegateHandle BeatHandle = Story->OnBeatChanged().AddLambda([&](const FStoryBeat& Beat)
    {
        TestTrue(Context + TEXT(" beat listener reads the published beat"), Story->CurrentBeat() == Beat);
        TestTrue(Context + TEXT(" beat callback runs in the selecting game-thread frame"), IsInGameThread() && GFrameCounter == SelectionFrame);
        Events.Add(BeatEvent);
    });

    const auto CheckTransition = [&](const FStoryBeat& Destination)
    {
        const TSharedRef<const FStoryView> Before = Story->GetStoryView();
        Context = FString::Printf(TEXT("Beat %d to %d"), Before->Beat.Ordinal, Destination.Ordinal);
        Events.Reset();
        SelectionFrame = GFrameCounter;
        if (!TestTrue(Context + TEXT(" selected"), Story->SelectCanonical(Profile, Destination.Mission, Destination.Phase))) return;
        const TSharedRef<const FStoryView> After = Story->GetStoryView();
        TestTrue(Context + TEXT(" selected the intended beat"), After->Beat == Destination);
        TArray<FName> Changed;
        for (const auto& [Id, Value] : Before->Outcomes)
        {
            if (!EqualOutcomes(&Value, After->Outcomes.Find(Id))) Changed.Add(Id);
        }
        for (const auto& [Id, Value] : After->Outcomes)
        {
            if (!Before->Outcomes.Contains(Id)) Changed.Add(Id);
        }
        Changed.Sort(FNameLexicalLess());
        if (Before->Date != After->Date) Changed.Insert(DateEvent, 0);
        if (Before->Beat != After->Beat) Changed.Add(BeatEvent);
        TestTrue(Context + TEXT(" published exactly the changed date and outcomes, then the beat"), Events == Changed);
    };
    CheckTransition(Route[0]);
    for (int32 Index = 1; Index < Route.Num(); ++Index)
    {
        CheckTransition(Route[Index]);
    }
    for (int32 Index = Route.Num() - 2; Index >= 0; --Index)
    {
        CheckTransition(Route[Index]);
    }
    Story->OnBeatChanged().Remove(BeatHandle);
    Story->OnOutcomeSet().Remove(OutcomesHandle);
    Story->OnDateChanged().Remove(DateHandle);
    AddInfo(FString::Printf(TEXT("Checked %d story states in both directions with one repeated selection"), Route.Num()));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKStoryParityTest, "TNWK.Story.Stub.Parity",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTNWKStoryParityTest::RunTest(const FString& Parameters)
{
    UTNWKStorySubsystem* Story = GetStorySubsystem();
    if (!TestNotNull(TEXT("Standalone story subsystem"), Story)) return false;

    const TSharedPtr<FJsonObject> Records = LoadSnapshotIndex(*this);
    if (!Records) return false;

    int32 Checked = 0;
    int32 Mismatches = 0;
    for (const auto& [Selector, Record] : Records->Values)
    {
        TArray<FString> Parts;
        FString(*Selector).ParseIntoArray(Parts, TEXT("/"));
        bool bSelected = false;
        if (Parts.Num() == 4 && Parts[0] == TEXT("profile"))
        {
            bSelected = Story->SelectCanonical(FName(*Parts[1]), FName(*Parts[2]),
                Parts[3] == TEXT("After") ? EStoryBeatPhase::After : EStoryBeatPhase::Running);
        }
        else if (Parts.Num() == 3 && Parts[0] == TEXT("outcome"))
        {
            bSelected = Story->SelectOutcome(FName(*Parts[1]), Parts[2]);
        }
        else if (Parts.Num() == 2 && Parts[0] == TEXT("fixture"))
        {
            bSelected = Story->SelectFixture(FName(*Parts[1]));
        }

        if (!TestTrue(FString::Printf(TEXT("Imported %s"), *Selector), bSelected))
        {
            ++Mismatches;
            continue;
        }

        ++Checked;
        const TSharedPtr<FJsonObject>& Expected = Record->AsObject();
        const auto Count = [&Mismatches](bool bMatch) { if (!bMatch) ++Mismatches; };
        Count(Story->StoryDate().ToString() == Expected->GetStringField(TEXT("date")));
        Count(Story->CurrentBeat().Ordinal == Expected->GetObjectField(TEXT("beat"))->GetNumberField(TEXT("ordinal")));
        Count(Story->Chapter() == FName(*Expected->GetStringField(TEXT("chapter"))));
        Count(Story->Protagonist() == FName(*Expected->GetStringField(TEXT("protagonist"))));
        Count(!Story->Fact(FName(TEXT("unknown.fixture.fact"))).IsSet());
        Count(!Story->Outcome(FName(TEXT("unknown.fixture.outcome"))).IsSet());
        Count(!Story->Resolve(FName(TEXT("unknown.fixture.object"))).IsSet());

        const auto EqualValue = [](const TOptional<FStoryValue>& Actual, const FJsonValue& Json)
        {
            if (!Actual) return false;
            switch (Json.Type)
            {
                case EJson::Boolean: return Actual->Type == EStoryCoreValueType::Bool && Actual->bBool == Json.AsBool();
                case EJson::Number: return Actual->Type == EStoryCoreValueType::Number && Actual->Number == Json.AsNumber();
                case EJson::String: return Actual->Type == EStoryCoreValueType::String && Actual->String.Equals(Json.AsString(), ESearchCase::CaseSensitive);
                case EJson::Array:
                {
                    const TArray<TSharedPtr<FJsonValue>>& Items = Json.AsArray();
                    if (!Actual->IsList() || Actual->List.Num() != Items.Num()) return false;
                    for (int32 Index = 0; Index < Items.Num(); ++Index)
                    {
                        if (!Actual->List[Index].Equals(Items[Index]->AsString(), ESearchCase::CaseSensitive)) return false;
                    }
                    return true;
                }
                default: return false;
            }
        };
        for (const auto& [Id, Value] : Expected->GetObjectField(TEXT("facts"))->Values)
            Count(EqualValue(Story->Fact(FName(*Id)), *Value));
        for (const auto& [Id, Value] : Expected->GetObjectField(TEXT("outcomes"))->Values)
            Count(EqualValue(Story->Outcome(FName(*Id)), *Value));
        for (const auto& [Id, Value] : Expected->GetObjectField(TEXT("objects"))->Values)
        {
            const TOptional<FStoryVariant> Actual = Story->Resolve(FName(*Id));
            Count(Actual && Actual->Variant == FName(*Value->AsObject()->GetStringField(TEXT("variant"))) &&
                Actual->Asset == FName(*Value->AsObject()->GetStringField(TEXT("asset"))));
        }
        const auto CheckBand = [Story, &Count](FName Track, FName Person, const FJsonValue& Raw)
        {
            const TOptional<EStoryBand> Actual = Story->Band(Track, Person);
            Count(Actual && Raw.AsString() == StoryCoreNames::BandName(*Actual));
        };
        for (const auto& [Id, Value] : Expected->GetObjectField(TEXT("bands"))->Values)
        {
            const FName Track(*Id);
            if (Value->Type == EJson::Object)
            {
                for (const auto& [Person, Level] : Value->AsObject()->Values)
                    CheckBand(Track, FName(*Person), *Level);
            }
            else CheckBand(Track, NAME_None, *Value);
        }
    }

    TestEqual(TEXT("Loaded every exported selector"), Checked, Records->Values.Num());
    TestEqual(TEXT("Node query mismatches"), Mismatches, 0);
    return true;
}
#endif
