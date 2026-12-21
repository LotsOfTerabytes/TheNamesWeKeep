// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-01 tests, ported to the US-NAR-02 core).
// Checks FStoryJournalState against world-state/exports/beat-snapshots.json, which Node generates
// (node world-state/tools/export-beats.js). The M0 snapshot backend these tests were written for is gone.

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && !UE_BUILD_SHIPPING

#include "Dom/JsonObject.h"
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "WorldState/StoryContent.h"
#include "WorldState/StoryContentLoader.h"
#include "WorldState/StoryJournalState.h"

namespace TNWKStorySnapshotTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter;

	TSharedPtr<FStoryContent> LoadContent(FAutomationTestBase& Test)
	{
		const TSharedRef<FStoryContent> Content = MakeShared<FStoryContent>();
		TArray<FString> Errors;
		if (!FStoryContentLoader::LoadFromDirectory(FStoryContentLoader::DefaultDataDir(), *Content, Errors))
		{
			for (const FString& Error : Errors) { Test.AddError(Error); }
			return nullptr;
		}
		return Content;
	}

	TSharedPtr<FJsonObject> LoadSnapshots(FAutomationTestBase& Test)
	{
		FString Text;
		const FString Path = FPaths::ProjectDir() / TEXT("world-state/exports/beat-snapshots.json");
		TSharedPtr<FJsonObject> Root;
		const TSharedPtr<FJsonObject>* Records = nullptr;
		if (!FFileHelper::LoadFileToString(Text, *Path) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) ||
			!Root.IsValid() || !Root->TryGetObjectField(TEXT("snapshots"), Records))
		{
			Test.AddError(FString::Printf(TEXT("Cannot read %s. Run node world-state/tools/export-beats.js"), *Path));
			return nullptr;
		}
		return *Records;
	}

	EStoryBeatPhase PhaseOf(const FString& Name) { return Name == TEXT("After") ? EStoryBeatPhase::After : EStoryBeatPhase::Running; }

	/** Replays a snapshot selector. bSupported is false for the one fixture that needs a conduct hook mid-mission. */
	bool Select(FStoryJournalState& State, const FString& Selector, bool& bSupported, FString& Error)
	{
		bSupported = true;
		TArray<FString> Parts;
		Selector.ParseIntoArray(Parts, TEXT("/"));
		TMap<FName, FStoryCoreValue> Choices;
		if (Parts.Num() == 4 && Parts[0] == TEXT("profile"))
		{
			return State.DebugSetBeat(FName(*Parts[2]), PhaseOf(Parts[3]), Parts[1], Choices, Error);
		}
		if (Parts.Num() == 3 && Parts[1] == TEXT("c4_03.injuries"))
		{
			bSupported = Parts[2] != TEXT("many");
			return bSupported && State.DebugSetBeat(TEXT("C4_04"), EStoryBeatPhase::Running,
				Parts[2] == TEXT("few") ? TEXT("generous") : TEXT("careless"), Choices, Error);
		}
		if (Parts.Num() == 3 && Parts[0] == TEXT("outcome"))
		{
			const bool bBool = Parts[2] == TEXT("true") || Parts[2] == TEXT("false");
			Choices.Add(FName(*Parts[1]), bBool ? FStoryCoreValue::MakeBool(Parts[2] == TEXT("true")) : FStoryCoreValue::MakeString(Parts[2]));
			return State.DebugSetBeat(FName(*Parts[1].Left(5).ToUpper()), EStoryBeatPhase::After, TEXT("generous"), Choices, Error);
		}
		if (Parts.Num() == 2 && Parts[0] == TEXT("fixture"))
		{
			return State.DebugSetBeat(TEXT("C4_04"), EStoryBeatPhase::Running, Parts[1], Choices, Error);
		}
		Error = TEXT("unknown selector");
		return false;
	}

	bool Equal(const TOptional<FStoryCoreValue>& Actual, const FJsonValue& Json)
	{
		if (!Actual.IsSet()) { return false; }
		switch (Json.Type)
		{
		case EJson::Boolean: return Actual->Type == EStoryCoreValueType::Bool && Actual->bBool == Json.AsBool();
		case EJson::Number: return Actual->Type == EStoryCoreValueType::Number && Actual->Number == Json.AsNumber();
		case EJson::String: return Actual->Type == EStoryCoreValueType::String && Actual->String.Equals(Json.AsString(), ESearchCase::CaseSensitive);
		case EJson::Array:
		{
			const TArray<TSharedPtr<FJsonValue>>& Items = Json.AsArray();
			if (!Actual->IsList() || Actual->List.Num() != Items.Num()) { return false; }
			for (int32 Index = 0; Index < Items.Num(); ++Index)
			{
				if (!Actual->List[Index].Equals(Items[Index]->AsString(), ESearchCase::CaseSensitive)) { return false; }
			}
			return true;
		}
		default: return false;
		}
	}

	TArray<FString> Names(const TArray<FName>& In)
	{
		TArray<FString> Out;
		for (const FName Name : In) { Out.Add(Name.ToString().ToLower()); }
		return Out;
	}

	TArray<FString> Strings(const TArray<TSharedPtr<FJsonValue>>& In)
	{
		TArray<FString> Out;
		for (const TSharedPtr<FJsonValue>& Value : In) { Out.Add(Value->AsString().ToLower()); }
		return Out;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKStorySnapshotParityTest, "TNWK.Story.State.SnapshotParity", TNWKStorySnapshotTests::Flags)

bool FTNWKStorySnapshotParityTest::RunTest(const FString& Parameters)
{
	using namespace TNWKStorySnapshotTests;
	const TSharedPtr<FStoryContent> Content = LoadContent(*this);
	const TSharedPtr<FJsonObject> Records = Content.IsValid() ? LoadSnapshots(*this) : nullptr;
	if (!Records.IsValid()) { return false; }

	FStoryJournalState State(Content.ToSharedRef());
	int32 Checked = 0;
	int32 Skipped = 0;
	int32 Reported = 0;
	for (const auto& Pair : Records->Values)
	{
		const FString Selector(*Pair.Key);
		bool bSupported = true;
		FString Error;
		if (!Select(State, Selector, bSupported, Error))
		{
			if (bSupported) { AddError(FString::Printf(TEXT("%s: %s"), *Selector, *Error)); } else { ++Skipped; }
			continue;
		}
		++Checked;
		const TSharedPtr<FJsonObject> Expected = Pair.Value->AsObject();
		const auto Check = [&](bool bMatch, const FString& What)
		{
			if (!bMatch && ++Reported <= 40) { AddError(FString::Printf(TEXT("%s: %s differs from Node"), *Selector, *What)); }
		};
		Check(FStoryDay::Format(State.StoryDate()) == Expected->GetStringField(TEXT("date")), TEXT("date"));
		Check(State.CurrentBeat().Ordinal == static_cast<int32>(Expected->GetObjectField(TEXT("beat"))->GetNumberField(TEXT("ordinal"))), TEXT("beat ordinal"));
		Check(State.Chapter() == FName(*Expected->GetStringField(TEXT("chapter"))), TEXT("chapter"));
		Check(State.Protagonist() == FName(*Expected->GetStringField(TEXT("protagonist"))), TEXT("protagonist"));
		Check(Names(State.AvailableMissions()) == Strings(Expected->GetArrayField(TEXT("availableMissions"))), TEXT("available missions"));
		Check(Names(State.PendingAcks()) == Strings(Expected->GetArrayField(TEXT("pendingAcks"))), TEXT("pending acknowledgements"));
		Check(!State.Fact(TEXT("unknown.fact")).IsSet() && !State.Outcome(TEXT("unknown.outcome")).IsSet() && !State.Resolve(TEXT("unknown.object")), TEXT("unknown ids"));
		for (const auto& Entry : Expected->GetObjectField(TEXT("facts"))->Values)
		{
			Check(Equal(State.Fact(FName(*Entry.Key)), *Entry.Value), TEXT("fact ") + FString(*Entry.Key));
		}
		for (const auto& Entry : Expected->GetObjectField(TEXT("outcomes"))->Values)
		{
			Check(Equal(State.Outcome(FName(*Entry.Key)), *Entry.Value), TEXT("outcome ") + FString(*Entry.Key));
		}
		for (const auto& Entry : Expected->GetObjectField(TEXT("values"))->Values)
		{
			const TOptional<int32> Actual = State.Value(FName(*Entry.Key));
			Check(Actual.IsSet() && Actual.GetValue() == static_cast<int32>(Entry.Value->AsNumber()), TEXT("value ") + FString(*Entry.Key));
		}
		for (const auto& Entry : Expected->GetObjectField(TEXT("objects"))->Values)
		{
			const FStoryVariantDef* Actual = State.Resolve(FName(*Entry.Key));
			const TSharedPtr<FJsonObject> Want = Entry.Value->AsObject();
			Check(Actual && Actual->Id == FName(*Want->GetStringField(TEXT("variant"))) && Actual->Asset == Want->GetStringField(TEXT("asset")),
				TEXT("object ") + FString(*Entry.Key));
		}
		for (const auto& Entry : Expected->GetObjectField(TEXT("bands"))->Values)
		{
			const FName Track(*Entry.Key);
			if (Entry.Value->Type == EJson::Object)
			{
				for (const auto& Person : Entry.Value->AsObject()->Values)
				{
					Check(Person.Value->AsString() == StoryCoreNames::BandName(State.Band(Track, FName(*Person.Key))), TEXT("trust ") + FString(*Person.Key));
				}
			}
			else
			{
				Check(Entry.Value->AsString() == StoryCoreNames::BandName(State.Band(Track)), TEXT("band ") + FString(*Entry.Key));
			}
		}
	}
	TestEqual(TEXT("Every snapshot but the mid-mission conduct fixture was replayed"), Skipped, 1);
	TestEqual(TEXT("Snapshots checked"), Checked + Skipped, Records->Values.Num());
	TestEqual(TEXT("Mismatches with Node"), Reported, 0);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKStoryEventOrderTest, "TNWK.Story.State.EventOrder", TNWKStorySnapshotTests::Flags)

bool FTNWKStoryEventOrderTest::RunTest(const FString& Parameters)
{
	using namespace TNWKStorySnapshotTests;
	const TSharedPtr<FStoryContent> Content = LoadContent(*this);
	if (!Content.IsValid()) { return false; }
	FStoryJournalState State(Content.ToSharedRef());
	const TMap<FName, FStoryCoreValue> NoChoices;

	enum class EKind : uint8 { Date, Outcome, Beat };
	TArray<EKind> Events;
	State.OnDateChanged().AddLambda([&](int32, int32 NewDay)
	{
		TestEqual(TEXT("Date listener reads the published date"), State.StoryDate(), NewDay);
		Events.Add(EKind::Date);
	});
	State.OnOutcomeSet().AddLambda([&](FName, const FStoryCoreValue&) { Events.Add(EKind::Outcome); });
	State.OnBeatChanged().AddLambda([&](const FStoryBeat& Beat)
	{
		TestTrue(TEXT("Beat listener reads the published beat"), State.CurrentBeat() == Beat);
		Events.Add(EKind::Beat);
	});

	const TArray<FStoryBeat> Beats = FStoryJournalState::AllBeats(*Content);
	const auto Visit = [&](const FStoryBeat& To)
	{
		const FStoryBeat From = State.CurrentBeat();
		const int32 FromDay = State.StoryDate();
		Events.Reset();
		FString Error;
		if (!State.DebugSetBeat(To.Mission, To.Phase, TEXT("careless"), NoChoices, Error))
		{
			AddError(FString::Printf(TEXT("%s refused: %s"), *To.ToString(), *Error));
			return;
		}
		TestTrue(TEXT("Lands on the requested beat"), State.CurrentBeat() == To);
		TestEqual(TEXT("One date event exactly when the date moved"), Events.FilterByPredicate([](EKind K) { return K == EKind::Date; }).Num(), State.StoryDate() != FromDay ? 1 : 0);
		TestEqual(TEXT("One beat event exactly when the beat moved"), Events.FilterByPredicate([](EKind K) { return K == EKind::Beat; }).Num(), From == To ? 0 : 1);
		for (int32 Index = 1; Index < Events.Num(); ++Index)
		{
			TestTrue(TEXT("Date, then outcomes, then beat"), static_cast<uint8>(Events[Index - 1]) <= static_cast<uint8>(Events[Index]));
		}
	};
	for (const FStoryBeat& Beat : Beats) { Visit(Beat); }
	for (int32 Index = Beats.Num() - 1; Index >= 0; --Index) { Visit(Beats[Index]); }

	const FStoryBeat Before = State.CurrentBeat();
	FString Error;
	TestFalse(TEXT("An unknown profile is refused"), State.DebugSetBeat(TEXT("P01"), EStoryBeatPhase::After, TEXT("nobody"), NoChoices, Error));
	TestTrue(TEXT("A refusal changes nothing"), State.CurrentBeat() == Before);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKStoryQueryTimingTest, "TNWK.Story.State.QueryTiming", TNWKStorySnapshotTests::Flags)

bool FTNWKStoryQueryTimingTest::RunTest(const FString& Parameters)
{
	using namespace TNWKStorySnapshotTests;
	const TSharedPtr<FStoryContent> Content = LoadContent(*this);
	if (!Content.IsValid()) { return false; }
	FStoryJournalState State(Content.ToSharedRef());
	FString Error;
	if (!TestTrue(TEXT("Reach C4_04"), State.DebugSetBeat(TEXT("C4_04"), EStoryBeatPhase::Running, TEXT("qa.c4_04.low_fund"), {}, Error))) { return false; }

	// Diagnostic only: US-NAR-01's budget (1,000 mixed reads in 0.2 ms) is judged in a packaged build on the laptop.
	TArray<double> Samples;
	int32 Hits = 0;
	for (int32 Frame = 0; Frame < 60; ++Frame)
	{
		const uint64 Start = FPlatformTime::Cycles64();
		for (int32 Index = 0; Index < 334; ++Index)
		{
			Hits += State.Fact(Content->Facts[Index % Content->Facts.Num()].Id).IsSet();
			Hits += State.Outcome(TEXT("c1_01.wage_packets")).IsSet();
			Hits += State.Resolve(Content->Objects[Index % Content->Objects.Num()].Id) != nullptr;
		}
		Samples.Add(FPlatformTime::ToMilliseconds64(FPlatformTime::Cycles64() - Start));
	}
	Samples.Sort();
	TestTrue(TEXT("The queries found values"), Hits > 0);
	AddInfo(FString::Printf(TEXT("state=query_diagnostic queries_per_frame=1002 p50_ms=%.4f p95_ms=%.4f max_ms=%.4f"), Samples[30], Samples[56], Samples.Last()));
	return !HasAnyErrors();
}

#endif
