// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-02).
// TNWK.Story.Core.Conditions: IStoryState's compiled conditions and mission views give the Node reference
// build's answers. Expected values come from condition-golden.json beside this file, written by
//   node Source/TNWKStory/Private/WorldState/Tests/make-condition-fixture.js
// Every `when` in objects.json and reactions.json, conditions built from missions.json and hand-written cases
// covering every condition kind are evaluated before each required mission of the three profiles, at the end
// of each, and inside C1_01 at its checkpoint.

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "WorldState/StoryCampaign.h"
#include "WorldState/StoryContent.h"
#include "WorldState/StoryContentLoader.h"
#include "WorldState/StoryJournalState.h"
#include "WorldState/StoryJson.h"

namespace StoryConditionTestPrivate
{
	using FJsonObjectPtr = TSharedPtr<FJsonObject>;
	using FJsonValuePtr = TSharedPtr<FJsonValue>;

	static constexpr int32 MaxReported = 25;

	struct FCompiled
	{
		FString Source;
		FStoryConditionHandle Handle;
	};

	static FString Evaluate(const IStoryState& State, const TArray<FCompiled>& Conditions)
	{
		FString Out;
		Out.Reserve(Conditions.Num());
		for (const FCompiled& C : Conditions)
		{
			Out.AppendChar(State.EvaluateCondition(C.Handle) ? TEXT('1') : TEXT('0'));
		}
		return Out;
	}

	static void CompareResults(FAutomationTestBase& Test, const FString& Where, const FString& Expected, const FString& Actual,
		const TArray<FCompiled>& Conditions, int32& Reported, int32& Mismatches)
	{
		for (int32 I = 0; I < Conditions.Num(); ++I)
		{
			const TCHAR E = Expected.IsValidIndex(I) ? Expected[I] : TEXT('?');
			const TCHAR A = Actual.IsValidIndex(I) ? Actual[I] : TEXT('?');
			if (E != A)
			{
				++Mismatches;
				if (Reported++ < MaxReported)
				{
					Test.AddError(FString::Printf(TEXT("%s: condition %d (%s) is %c in C++, %c in Node"), *Where, I, *Conditions[I].Source, A, E));
				}
			}
		}
	}

	static FJsonObjectPtr MissionViewJson(const FStoryMissionView& View)
	{
		const FJsonObjectPtr O = MakeShared<FJsonObject>();
		O->SetStringField(TEXT("status"), StoryCoreNames::MissionStatusName(View.Status));
		if (View.Stage.IsNone()) { O->SetField(TEXT("stage"), MakeShared<FJsonValueNull>()); }
		else { O->SetStringField(TEXT("stage"), View.Stage.ToString()); }
		const FJsonObjectPtr Outcomes = MakeShared<FJsonObject>();
		for (const TPair<FName, FStoryCoreValue>& KV : View.Outcomes)
		{
			Outcomes->SetField(KV.Key.ToString(), FStoryJson::ValueToJson(KV.Value));
		}
		O->SetObjectField(TEXT("outcomes"), Outcomes);
		return O;
	}

	static void CompareMissions(FAutomationTestBase& Test, const FString& Where, const FJsonObjectPtr& Expected, const IStoryState& State,
		const FStoryContent& Content, int32& Reported, int32& Mismatches)
	{
		for (const FStoryMissionDef& M : Content.Missions)
		{
			FStoryMissionView View;
			if (!State.GetMission(M.Id, View))
			{
				++Mismatches;
				Test.AddError(FString::Printf(TEXT("%s: GetMission(%s) failed"), *Where, *M.Id.ToString()));
				continue;
			}
			const FJsonObjectPtr* Node = nullptr;
			const FString E = Expected.IsValid() && Expected->TryGetObjectField(M.Id.ToString(), Node) ? FStoryJson::Canonical(*Node) : FString();
			const FString A = FStoryJson::Canonical(MissionViewJson(View));
			if (!E.Equals(A, ESearchCase::CaseSensitive))
			{
				++Mismatches;
				if (Reported++ < MaxReported)
				{
					Test.AddError(FString::Printf(TEXT("%s: mission %s is %s in C++, %s in Node"), *Where, *M.Id.ToString(), *A, *E));
				}
			}
		}
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FTNWKStoryCoreConditionsTest,
	"TNWK.Story.Core.Conditions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FTNWKStoryCoreConditionsTest::RunTest(const FString& Parameters)
{
	using namespace StoryConditionTestPrivate;

	const TSharedRef<FStoryContent> Loaded = MakeShared<FStoryContent>();
	TArray<FString> LoadErrors;
	if (!FStoryContentLoader::LoadFromDirectory(FStoryContentLoader::DefaultDataDir(), *Loaded, LoadErrors))
	{
		for (const FString& E : LoadErrors) { AddError(E); }
		return false;
	}
	const TSharedRef<const FStoryContent> Content = Loaded;

	const FString FixturePath = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(),
		TEXT("Source/TNWKStory/Private/WorldState/Tests/condition-golden.json")));
	FString Text;
	FJsonObjectPtr Fixture;
	if (!FFileHelper::LoadFileToString(Text, *FixturePath)
		|| !FJsonSerializer::Deserialize(TJsonReaderFactory<TCHAR>::Create(Text), Fixture) || !Fixture.IsValid())
	{
		AddError(FString::Printf(TEXT("Cannot read %s. Run: node Source/TNWKStory/Private/WorldState/Tests/make-condition-fixture.js"), *FixturePath));
		return false;
	}
	if (Fixture->GetStringField(TEXT("contentVersion")) != Content->Version)
	{
		AddError(TEXT("condition-golden.json is for other content. Run: node Source/TNWKStory/Private/WorldState/Tests/make-condition-fixture.js"));
		return false;
	}

	// Compile every sample through IStoryState: all must compile, and the same text gives the same handle.
	FStoryJournalState Probe(Content);
	TArray<FCompiled> Conditions;
	for (const FJsonValuePtr& V : Fixture->GetArrayField(TEXT("conditions")))
	{
		const FJsonObjectPtr Entry = V->AsObject();
		FCompiled C;
		C.Source = Entry->GetStringField(TEXT("source"));
		const FString Json = FStoryJson::Canonical(Entry->TryGetField(TEXT("cond")));
		FString Error;
		C.Handle = static_cast<const IStoryState&>(Probe).CompileCondition(Json, &Error);
		if (!C.Handle.IsValid())
		{
			AddError(FString::Printf(TEXT("%s does not compile: %s"), *C.Source, *Error));
		}
		else if (Probe.CompileCondition(Json) != C.Handle)
		{
			AddError(FString::Printf(TEXT("%s: compiling the same text twice gave two handles"), *C.Source));
		}
		Conditions.Add(C);
	}

	// Compile errors name the problem (content.js:checkCondition) and give an invalid handle.
	{
		FString Error;
		TestFalse(TEXT("unknown fact is refused"), Probe.CompileCondition(TEXT("{\"fact\":\"nell.middle_name\"}"), &Error).IsValid());
		TestTrue(TEXT("unknown fact is named"), Error.Contains(TEXT("nell.middle_name")));
		TestFalse(TEXT("impossible flag value is refused"), Probe.CompileCondition(TEXT("{\"flag\":\"c1_01.wage_packets\",\"eq\":\"stolen\"}"), &Error).IsValid());
		TestTrue(TEXT("impossible flag value is named"), Error.Contains(TEXT("can never be")));
		TestFalse(TEXT("trust without a person is refused"), Probe.CompileCondition(TEXT("{\"band\":\"trust\",\"is\":\"high\"}")).IsValid());
		TestFalse(TEXT("unknown kind is refused"), Probe.CompileCondition(TEXT("{\"weather\":\"snow\"}")).IsValid());
		TestFalse(TEXT("bad JSON is refused"), Probe.CompileCondition(TEXT("{\"fact\":")).IsValid());
		TestFalse(TEXT("an invalid handle evaluates false"), Probe.EvaluateCondition(FStoryConditionHandle()));
		TestTrue(TEXT("`true` compiles and holds"), Probe.EvaluateCondition(Probe.CompileCondition(TEXT("true"))));
	}

	const FJsonObjectPtr Profiles = Fixture->GetObjectField(TEXT("profiles"));
	for (const FStoryCampaignProfile& Profile : { FStoryCampaign::Generous(), FStoryCampaign::Middling(), FStoryCampaign::Careless() })
	{
		const FJsonObjectPtr Expected = Profiles->GetObjectField(Profile.Name);
		const TArray<FJsonValuePtr>& Steps = Expected->GetArrayField(TEXT("steps"));
		int32 Reported = 0;
		int32 Mismatches = 0;
		int32 StepIndex = 0;

		// Handles from Probe are indices into Probe's registry; compile the same texts here in the same order.
		FStoryJournalState State(Content);
		for (const FJsonValuePtr& V : Fixture->GetArrayField(TEXT("conditions")))
		{
			State.CompileCondition(FStoryJson::Canonical(V->AsObject()->TryGetField(TEXT("cond"))));
		}

		FString RunError;
		bool bRan = false;
		State.Mutate([&](FStoryWorld& World)
		{
			bRan = FStoryCampaign::Run(World, Profile, [&](FName Before)
			{
				const FString Where = FString::Printf(TEXT("%s, before %s"), *Profile.Name, *Before.ToString());
				const FString E = Steps.IsValidIndex(StepIndex) ? Steps[StepIndex]->AsObject()->GetStringField(TEXT("results")) : FString();
				++StepIndex;
				CompareResults(*this, Where, E, Evaluate(State, Conditions), Conditions, Reported, Mismatches);
			}, RunError);
		});
		if (!bRan)
		{
			AddError(FString::Printf(TEXT("%s: the campaign stopped: %s"), *Profile.Name, *RunError));
			continue;
		}
		TestEqual(FString::Printf(TEXT("%s: steps"), *Profile.Name), StepIndex, Steps.Num());
		CompareResults(*this, Profile.Name + TEXT(", final"), Expected->GetStringField(TEXT("final")), Evaluate(State, Conditions), Conditions, Reported, Mismatches);
		CompareMissions(*this, Profile.Name + TEXT(", final"), Expected->GetObjectField(TEXT("missions")), State, *Content, Reported, Mismatches);
		TestEqual(FString::Printf(TEXT("%s: mismatches"), *Profile.Name), Mismatches, 0);
	}

	// Inside a running mission: after P02, start C1_01, arrive, choose the approach, reach its checkpoint.
	{
		FStoryJournalState State(Content);
		for (const FJsonValuePtr& V : Fixture->GetArrayField(TEXT("conditions")))
		{
			State.CompileCondition(FStoryJson::Canonical(V->AsObject()->TryGetField(TEXT("cond"))));
		}
		FStoryCampaignProfile Default;
		Default.Name = TEXT("default");
		Default.StopAfter = FName(TEXT("P02"));
		const FName C1_01(TEXT("C1_01"));
		FString RunError;
		bool bRan = false;
		State.Mutate([&](FStoryWorld& World)
		{
			bRan = FStoryCampaign::Run(World, Default, [](FName) {}, RunError)
				&& World.StartMission(C1_01).bOk
				&& World.EnterZone(FName(TEXT("valley"))).bOk
				&& World.ChooseApproach(FName(TEXT("switchback"))).bOk;
			for (const FStoryStage& St : World.Content().FindMission(C1_01)->Stages)
			{
				bRan &= World.ReachStage(St.Id).bOk;
				if (St.bCheckpoint)
				{
					break;
				}
			}
		});
		TestTrue(TEXT("C1_01 started and reached its checkpoint"), bRan);
		const FJsonObjectPtr Expected = Fixture->GetObjectField(TEXT("insideC1_01"));
		int32 Reported = 0;
		int32 Mismatches = 0;
		CompareResults(*this, TEXT("inside C1_01"), Expected->GetStringField(TEXT("results")), Evaluate(State, Conditions), Conditions, Reported, Mismatches);
		CompareMissions(*this, TEXT("inside C1_01"), Expected->GetObjectField(TEXT("missions")), State, *Content, Reported, Mismatches);
		FStoryMissionView View;
		TestTrue(TEXT("C1_01 view"), State.GetMission(C1_01, View) && View.IsRunning() && View.Stage == FName(TEXT("stop_coach")));
		TestFalse(TEXT("unknown mission has no view"), State.GetMission(FName(TEXT("C9_09")), View));
		TestEqual(TEXT("inside C1_01: mismatches"), Mismatches, 0);
	}
	return !HasAnyErrors();
}

#endif // WITH_DEV_AUTOMATION_TESTS
