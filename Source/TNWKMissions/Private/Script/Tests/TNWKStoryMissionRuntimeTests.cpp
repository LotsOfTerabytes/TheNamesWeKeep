// The Names We Keep: unofficial fan concept. Mission runtime (US-NAR-04).
// TNWK.Missions.Runtime.*: the real runtime over the real content: a code beside every refusal, choices that cannot
// be made twice, restarts, and the writes that belong to no one mission.

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Conduct/StoryConductService.h"
#include "Misc/AutomationTest.h"
#include "Script/TNWKStoryMissionRuntime.h"
#include "WorldState/StoryContent.h"
#include "WorldState/StoryContentLoader.h"
#include "WorldState/StoryJournalState.h"

namespace TNWKStoryRuntimeTests
{
	constexpr EAutomationTestFlags RuntimeTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

	/** Null, with the reasons reported, if content or the replay fails. */
	static TUniquePtr<FStoryJournalState> StateAt(FAutomationTestBase& Test, const TCHAR* Mission, EStoryBeatPhase Phase, const TCHAR* Profile = TEXT("generous"))
	{
		const TSharedRef<FStoryContent> Content = MakeShared<FStoryContent>();
		TArray<FString> Errors;
		if (!FStoryContentLoader::LoadFromDirectory(FStoryContentLoader::DefaultDataDir(), *Content, Errors))
		{
			for (const FString& E : Errors) { Test.AddError(E); }
			return nullptr;
		}
		TUniquePtr<FStoryJournalState> State = MakeUnique<FStoryJournalState>(Content);
		FString Error;
		if (!State->DebugSetBeat(FName(Mission), Phase, Profile, TMap<FName, FStoryCoreValue>(), Error))
		{
			Test.AddError(Error);
			return nullptr;
		}
		return State;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKRuntimeRefusalTest, "TNWK.Missions.Runtime.Refusals", TNWKStoryRuntimeTests::RuntimeTestFlags)

bool FTNWKRuntimeRefusalTest::RunTest(const FString& Parameters)
{
	// Every mission, at a spread of beats: one code for each of Node's lines, in its order.
	for (const TCHAR* Mission : { TEXT("P01"), TEXT("C1_01"), TEXT("C2_05"), TEXT("C4_04"), TEXT("C5_05"), TEXT("E04") })
	{
		const TUniquePtr<FStoryJournalState> At = TNWKStoryRuntimeTests::StateAt(*this, Mission, EStoryBeatPhase::After);
		if (!At.IsValid())
		{
			return false;
		}
		const FTNWKStoryMissionRuntime Runtime(*At);
		for (const FStoryMissionDef& M : At->World().Content().Missions)
		{
			const TArray<FString> Lines = At->WhyNotStart(M.Id);
			const TArray<FTNWKStartRefusal> Refusals = Runtime.ExplainStart(M.Id);
			TestTrue(FString::Printf(TEXT("%s after %s"), *M.Id.ToString(), Mission), Refusals.Num() == Lines.Num());
		}
	}

	// Criterion 2: the narrowed sequence after C5_05.
	const TUniquePtr<FStoryJournalState> State = TNWKStoryRuntimeTests::StateAt(*this, TEXT("C5_05"), EStoryBeatPhase::After, TEXT("careless"));
	if (!State.IsValid())
	{
		return false;
	}
	FTNWKStoryMissionRuntime Runtime(*State);
	const TArray<FTNWKStartRefusal> Why = Runtime.ExplainStart(FName(TEXT("C6_05")));
	const FTNWKStartRefusal* Needs = Why.FindByPredicate([](const FTNWKStartRefusal& R) { return R.Code == TNWKRuntimeCodes::NeedsPrerequisites; });
	TestTrue(TEXT("C6_05 names what it needs"), Needs && Needs->Missions.Contains(FName(TEXT("C6_04"))) && Needs->Missions.Contains(FName(TEXT("C6_02"))));
	TestTrue(TEXT("no free-roam days"), Runtime.AdvanceDays(1).Code == TNWKRuntimeCodes::FreeRoamClosed);
	TestTrue(TEXT("no companion missions"), Runtime.ExplainStart(FName(TEXT("A_GRAVES_1"))).ContainsByPredicate(
		[](const FTNWKStartRefusal& R) { return R.Code == TNWKRuntimeCodes::FreeRoamClosed; }));
	TestTrue(TEXT("unknown mission"), Runtime.ExplainStart(FName(TEXT("Z9_99")))[0].Code == TNWKRuntimeCodes::UnknownMission);

	// Criterion 6: thirty free-roam days before C1_04 break the press-day promise.
	const TUniquePtr<FStoryJournalState> Late = TNWKStoryRuntimeTests::StateAt(*this, TEXT("C1_04"), EStoryBeatPhase::Running, TEXT("careless"));
	if (!Late.IsValid())
	{
		return false;
	}
	TestTrue(TEXT("the promise is late"), Late->World().Flag(FName(TEXT("c1_04.press_promise"))).String == TEXT("late"));
	TestEqual(TEXT("Nell remembers"), Late->World().Score(FStoryContent::TrustTrack, FName(TEXT("nell"))), -1);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKRuntimeMissionTest, "TNWK.Missions.Runtime.Mission", TNWKStoryRuntimeTests::RuntimeTestFlags)

bool FTNWKRuntimeMissionTest::RunTest(const FString& Parameters)
{
	const TUniquePtr<FStoryJournalState> State = TNWKStoryRuntimeTests::StateAt(*this, TEXT("P02"), EStoryBeatPhase::After);
	if (!State.IsValid())
	{
		return false;
	}
	FStoryConductService Conduct(*State);
	FTNWKStoryMissionRuntime Runtime(*State, &Conduct);
	TArray<FName> Rewound;
	Runtime.OnStateReplaced.AddLambda([&Rewound](FName, FName Stage) { Rewound.Add(Stage); });
	const FName Packets(TEXT("c1_01.wage_packets"));
	const FTNWKMissionWriteScope Scope(TEXT("RuntimeTest")); // stands in for the mission director's

	TestTrue(TEXT("no mission to fail"), Runtime.FailMission(TNWKMissionNames::AmosIncapacitated).Result.Code == TNWKRuntimeCodes::NoMission);
	TestTrue(TEXT("no mission to choose in"), Runtime.Choose(Packets, FTNWKChoiceValue::MakeString(TEXT("kept"))).Code == TNWKRuntimeCodes::WrongMission);
	TestTrue(TEXT("C1_01 starts"), Runtime.StartMission(FName(TEXT("C1_01"))).bOk);
	TestTrue(TEXT("one mission at a time"), Runtime.StartMission(FName(TEXT("C1_02"))).Code == TNWKRuntimeCodes::MissionRunning);
	TestTrue(TEXT("mission time is authored"), Runtime.AdvanceDays(1).Code == TNWKRuntimeCodes::MissionRunning);
	TestTrue(TEXT("arriving"), Runtime.EnterZone(FName(TEXT("valley"))).bOk);
	TestTrue(TEXT("nowhere"), Runtime.EnterZone(FName(TEXT("atlantis"))).Code == TNWKRuntimeCodes::UnknownZone);
	TestTrue(TEXT("unknown stage"), Runtime.ReachStage(FName(TEXT("moon"))).Code == TNWKRuntimeCodes::UnknownStage);
	TestTrue(TEXT("unknown approach"), Runtime.ChooseApproach(FName(TEXT("balloon"))).Code == TNWKRuntimeCodes::NotAnOption);
	TestTrue(TEXT("approach"), Runtime.ChooseApproach(FName(TEXT("switchback"))).bOk);
	TestTrue(TEXT("one approach"), Runtime.ChooseApproach(FName(TEXT("roadblock"))).Code == TNWKRuntimeCodes::AlreadyChosen);
	for (const TCHAR* Stage : { TEXT("plan"), TEXT("ride"), TEXT("stop_coach") })
	{
		TestTrue(Stage, Runtime.ReachStage(FName(Stage)).bOk);
	}

	// Criterion 5: a killing after the checkpoint is gone with the restart.
	FTNWKConductReport Killing;
	Killing.Act = TEXT("kill");
	Killing.VictimClass = TEXT("civilian");
	Killing.Zone = TEXT("valley");
	Killing.Witnesses = { FName(TEXT("rosa")) };
	Killing.Identified = TEXT("named");
	TestTrue(TEXT("recorded"), Runtime.RecordConduct(Killing).Result.bOk && Conduct.NumActs() == 1);
	Killing.Zone = TEXT("atlantis");
	TestTrue(TEXT("a malformed report is refused"), !Runtime.RecordConduct(Killing).Result.bOk && Conduct.NumActs() == 1);
	TestTrue(TEXT("not a way this mission fails"), Runtime.FailMission(TNWKMissionNames::NellIncapacitated).Result.Code == TNWKRuntimeCodes::BadReason);
	const FTNWKRestartResult Restart = Runtime.FailMission(TNWKMissionNames::AmosIncapacitated);
	TestTrue(TEXT("back to the coach"), Restart.Result.bOk && Restart.RestartStage == FName(TEXT("stop_coach")));
	TestTrue(TEXT("raised once"), Rewound.Num() == 1 && Rewound[0] == Restart.RestartStage);
	TestEqual(TEXT("it never happened"), Conduct.NumActs(), 0);

	// Criterion 3: made once, from the list, in its own mission, and required.
	TestTrue(TEXT("a choice left unmade"), Runtime.CompleteMission().Code == TNWKRuntimeCodes::ChoiceMissing);
	TestTrue(TEXT("not an option"), Runtime.Choose(Packets, FTNWKChoiceValue::MakeString(TEXT("burned"))).Code == TNWKRuntimeCodes::NotAnOption);
	TestTrue(TEXT("not a choice"), Runtime.Choose(FName(TEXT("c4_03.injuries")), FTNWKChoiceValue::MakeString(TEXT("few"))).Code == TNWKRuntimeCodes::NotAChoice);
	TestTrue(TEXT("kept"), Runtime.Choose(Packets, FTNWKChoiceValue::MakeString(TEXT("kept"))).bOk);
	TestTrue(TEXT("irreversible"), Runtime.Choose(Packets, FTNWKChoiceValue::MakeString(TEXT("returned"))).Code == TNWKRuntimeCodes::AlreadyChosen);
	TestTrue(TEXT("unchanged"), State->Outcome(Packets).IsSet() && State->Outcome(Packets)->String == TEXT("kept"));
	TestTrue(TEXT("required"), Runtime.AbandonMission().Code == TNWKRuntimeCodes::CannotAbandon);
	TestTrue(TEXT("completes"), Runtime.CompleteMission().bOk);
	TestTrue(TEXT("free-roam days"), Runtime.AdvanceDays(1).bOk);

	// Ledgers and the fund say why they refuse.
	FStoryLedgerSpec Entry;
	Entry.Track = FStoryContent::RestitutionTrack;
	Entry.Kind = FName(TEXT("donation"));
	Entry.Amount = 1;
	TestTrue(TEXT("not a way to repay"), Runtime.AddLedger(Entry).Code == TNWKRuntimeCodes::BadEntry);
	FStoryFundSpec Fund;
	Fund.Kind = FName(TEXT("treasure"));
	TestTrue(TEXT("not a fund entry"), Runtime.AddFund(Fund).Code == TNWKRuntimeCodes::BadEntry);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKRuntimeResumeTest, "TNWK.Missions.Runtime.Resume", TNWKStoryRuntimeTests::RuntimeTestFlags)

bool FTNWKRuntimeResumeTest::RunTest(const FString& Parameters)
{
	// Every required mission, stopped at every stage: picked up, it is exactly as it was at its latest checkpoint.
	const TUniquePtr<FStoryJournalState> Any = TNWKStoryRuntimeTests::StateAt(*this, TEXT("P01"), EStoryBeatPhase::Running);
	if (!Any.IsValid())
	{
		return false;
	}
	const FTNWKMissionWriteScope Scope(TEXT("RuntimeTest"));
	int32 Stops = 0;
	for (const FStoryMissionDef& Mission : Any->World().Content().Missions)
	{
		if (!Mission.bRequired) { continue; }
		const TUniquePtr<FStoryJournalState> State = TNWKStoryRuntimeTests::StateAt(*this, *Mission.Id.ToString(), EStoryBeatPhase::Running);
		if (!State.IsValid()) { continue; }
		FName Checkpoint = State->World().State().Checkpoint.IsSet() ? State->World().State().Checkpoint->Stage : FName();
		int32 Length = State->World().State().Checkpoint.IsSet() ? State->World().State().Checkpoint->JournalLength : 0;
		for (const FStoryStage& Stage : Mission.Stages)
		{
			FTNWKStoryMissionRuntime Playing(*State);
			Playing.ReachStage(Stage.Id);
			if (Stage.bCheckpoint)
			{
				Checkpoint = Stage.Id;
				Length = State->World().Journal().Num();
			}
			FStoryJournalState Loaded(State->World().ContentShared());
			Loaded.Replace(FStoryWorld(State->World()));
			FTNWKStoryMissionRuntime Runtime(Loaded);
			const FTNWKRestartResult Back = Runtime.ReturnToCheckpoint();
			TestTrue(FString::Printf(TEXT("%s.%s: back to %s (%s)"), *Mission.Id.ToString(), *Stage.Id.ToString(), *Checkpoint.ToString(), *Back.Result.Message),
				Back.Result.bOk && Back.RestartStage == Checkpoint && Loaded.World().Journal().Num() == Length && Loaded.World().State().Active == Mission.Id);
			++Stops;
		}
	}
	TestTrue(FString::Printf(TEXT("all of them (%d)"), Stops), Stops > 100);

	const TUniquePtr<FStoryJournalState> Between = TNWKStoryRuntimeTests::StateAt(*this, TEXT("P02"), EStoryBeatPhase::After);
	TestTrue(TEXT("nothing to pick up between missions"), Between.IsValid() && FTNWKStoryMissionRuntime(*Between).ReturnToCheckpoint().Result.Code == TNWKRuntimeCodes::NoMission);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKRuntimeCargoTest, "TNWK.Missions.Runtime.Cargo", TNWKStoryRuntimeTests::RuntimeTestFlags)

bool FTNWKRuntimeCargoTest::RunTest(const FString& Parameters)
{
	// Criterion 3: the evacuation wagons hold only what their slots allow.
	const TUniquePtr<FStoryJournalState> State = TNWKStoryRuntimeTests::StateAt(*this, TEXT("C5_02"), EStoryBeatPhase::Running, TEXT("careless"));
	if (!State.IsValid())
	{
		return false;
	}
	FTNWKStoryMissionRuntime Runtime(*State);
	const FTNWKMissionWriteScope Scope(TEXT("RuntimeTest"));
	const FName Cargo(TEXT("c5_02.cargo"));
	const FStoryFlagDef* Def = State->World().Content().FindFlag(Cargo);
	const TOptional<FStoryCoreValue> Slots = State->Outcome(FName(TEXT("c5_02.cargo_slots")));
	if (!TestTrue(TEXT("slots are frozen at the start"), Def && Slots.IsSet()))
	{
		return false;
	}
	TArray<FString> Everything;
	for (const FStoryCoreValue& Option : Def->Options)
	{
		Everything.Add(Option.ToJsString());
	}
	const int32 Room = static_cast<int32>(Slots->Number);
	if (TestTrue(TEXT("not room for everything"), Room < Everything.Num()))
	{
		TestTrue(TEXT("too much"), Runtime.Choose(Cargo, FTNWKChoiceValue::MakeList(Everything)).Code == TNWKRuntimeCodes::TooMany);
	}
	TArray<FString> Fits = Everything;
	Fits.SetNum(FMath::Min(Room, Fits.Num()));
	TestTrue(TEXT("what fits"), Runtime.Choose(Cargo, FTNWKChoiceValue::MakeList(Fits)).bOk);
	return !HasAnyErrors();
}

#endif // WITH_DEV_AUTOMATION_TESTS
