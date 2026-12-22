// The Names We Keep: unofficial fan concept. Mission scripting toolkit tests (US-GPL-01).
// TNWK.Missions.*: stage order, checkpoint restart, failure conditions, the continuous-sequence gate, the write
// guard and lint, all against fakes of the mission runtime, the cover and the world bridge.

#include "TNWKMissionTestFakes.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"
#include "Script/TNWKEncounterAsset.h"
#include "Script/TNWKMissionDirector.h"
#include "Script/TNWKMissionScriptAsset.h"
#include "Script/TNWKMissionScriptLint.h"
#include "Script/TNWKMissionTriggers.h"
#include "UObject/Package.h"

namespace TNWKMissionTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

	/** Stages written as "id" or "id*" for a checkpoint. */
	FTNWKMissionRecordView MakeRecord(const TCHAR* Id, std::initializer_list<const TCHAR*> Stages, std::initializer_list<const TCHAR*> Conditions,
		const TCHAR* RestartFrom, std::initializer_list<const TCHAR*> Approaches = {}, std::initializer_list<const TCHAR*> Prerequisites = {})
	{
		FTNWKMissionRecordView R;
		R.Id = Id;
		R.bRequired = true;
		for (const TCHAR* Stage : Stages)
		{
			FString S(Stage);
			FTNWKMissionStageRecord& Out = R.Stages.AddDefaulted_GetRef();
			Out.bCheckpoint = S.RemoveFromEnd(TEXT("*"));
			Out.Id = FName(*S);
		}
		for (const TCHAR* C : Conditions)
		{
			R.FailureConditions.Add(C);
		}
		R.RestartFrom = RestartFrom;
		for (const TCHAR* A : Approaches)
		{
			R.Approaches.Add(A);
		}
		for (const TCHAR* P : Prerequisites)
		{
			R.Prerequisites.Add(P);
		}
		return R;
	}

	FTNWKRestartAnchorScript Anchor(const TCHAR* Id)
	{
		FTNWKRestartAnchorScript Out;
		Out.AnchorId = Id;
		return Out;
	}

	FTNWKExpiringArcView Arc(const TCHAR* Id, const TCHAR* Title)
	{
		FTNWKExpiringArcView Out;
		Out.ArcId = Id;
		Out.Title = Title;
		return Out;
	}

	UTNWKTrigger_Named* Named(UObject* Outer, const TCHAR* Name)
	{
		UTNWKTrigger_Named* T = NewObject<UTNWKTrigger_Named>(Outer);
		T->TriggerName = Name;
		return T;
	}

	UTNWKTrigger_ActorState* ActorTrigger(UObject* Outer, const TCHAR* Role, ETNWKActorState State)
	{
		UTNWKTrigger_ActorState* T = NewObject<UTNWKTrigger_ActorState>(Outer);
		T->RoleId = Role;
		T->State = State;
		return T;
	}

	UTNWKTrigger_StoryCondition* StoryCondition(UObject* Outer, const TCHAR* Json)
	{
		UTNWKTrigger_StoryCondition* T = NewObject<UTNWKTrigger_StoryCondition>(Outer);
		T->ConditionJson = Json;
		return T;
	}

	UTNWKTrigger_Timer* Timer(UObject* Outer, float Seconds)
	{
		UTNWKTrigger_Timer* T = NewObject<UTNWKTrigger_Timer>(Outer);
		T->Seconds = Seconds;
		return T;
	}

	/** One stage per record stage, each completed by the named trigger "<stage>_done". */
	UTNWKMissionScriptAsset* MakeScript(const FTNWKMissionRecordView& Record)
	{
		UTNWKMissionScriptAsset* Script = NewObject<UTNWKMissionScriptAsset>(GetTransientPackage());
		Script->MissionId = Record.Id;
		for (const FTNWKMissionStageRecord& Stage : Record.Stages)
		{
			FTNWKStageScript& Out = Script->Stages.AddDefaulted_GetRef();
			Out.StageId = Stage.Id;
			Out.TextKey = FName(*FString::Printf(TEXT("journal.%s.%s"), *Record.Id.ToString(), *Stage.Id.ToString()));
			FTNWKObjectiveScript& Objective = Out.Objectives.AddDefaulted_GetRef();
			Objective.ObjectiveId = FName(*(Stage.Id.ToString() + TEXT("_objective")));
			Objective.CompleteWhen = Named(Script, *(Stage.Id.ToString() + TEXT("_done")));
		}
		return Script;
	}

	/** The C2_04 escort: the clerk is essential and raises witness_lost; approaches by named triggers. */
	FTNWKMissionRecordView ClerkRecord()
	{
		return MakeRecord(TEXT("C2_04"), { TEXT("find_clerk*"), TEXT("obtain"), TEXT("roster") },
			{ TEXT("witness_lost"), TEXT("amos_incapacitated"), TEXT("protected_harmed") }, TEXT("find_clerk"),
			{ TEXT("social"), TEXT("burglary"), TEXT("interception") });
	}

	UTNWKMissionScriptAsset* ClerkScript(const FTNWKMissionRecordView& Record)
	{
		UTNWKMissionScriptAsset* Script = MakeScript(Record);
		const TCHAR* Approaches[][2] = { { TEXT("social"), TEXT("talk") }, { TEXT("burglary"), TEXT("night") }, { TEXT("interception"), TEXT("wagon") } };
		for (const auto& Pair : Approaches)
		{
			FTNWKApproachBinding& Binding = Script->Approaches.AddDefaulted_GetRef();
			Binding.ApproachId = Pair[0];
			Binding.When = Named(Script, Pair[1]);
		}
		FTNWKFailRule& Rule = Script->FailRules.AddDefaulted_GetRef();
		Rule.Condition = TNWKMissionNames::AmosIncapacitated;
		Rule.Detector = ActorTrigger(Script, TEXT("amos"), ETNWKActorState::Incapacitated);

		UTNWKEncounterAsset* Escort = NewObject<UTNWKEncounterAsset>(GetTransientPackage());
		Escort->EncounterId = TEXT("clerk_escort");
		FTNWKSpawnGroup& Group = Escort->Groups.AddDefaulted_GetRef();
		FTNWKEncounterRole& Clerk = Group.Roles.AddDefaulted_GetRef();
		Clerk.RoleId = TEXT("clerk");
		Clerk.CharacterId = TEXT("old_clerk");
		Clerk.bEssential = true;
		Clerk.LossCondition = TNWKMissionNames::WitnessLost;

		FTNWKStageScript& FindClerk = Script->Stages[0];
		FindClerk.Encounters.Add(Escort);
		FindClerk.SnapshotTags.Add(TEXT("C2_04.escort"));
		FindClerk.RestartAnchors.Add(Anchor(TEXT("anchor_lane")));
		FindClerk.RestartAnchors.Add(Anchor(TEXT("anchor_bridge")));
		Script->Stages[1].RestartAnchors.Add(Anchor(TEXT("anchor_obtain")));
		return Script;
	}

	struct FHarness
	{
		TSharedRef<FFakeStory> Story = MakeShared<FFakeStory>();
		TSharedRef<FFakeCover> Cover = MakeShared<FFakeCover>();
		TSharedRef<FFakeWorld> World = MakeShared<FFakeWorld>();
		UGameInstance* Instance = nullptr;
		UTNWKMissionDirector* Director = nullptr;
		TArray<FTNWKMissionEvent> Events;

		FHarness()
		{
			World->Cover = Cover;
			Instance = NewObject<UGameInstance>(GetTransientPackage());
			Director = NewObject<UTNWKMissionDirector>(Instance);
			FTNWKMissionServices Services;
			Services.Runtime = Story;
			Services.Reader = Story;
			Services.Cover = Cover;
			Services.World = World;
			Director->BindServices(Services);
			Director->OnMissionEvent.AddLambda([this](const FTNWKMissionEvent& Event) { Events.Add(Event); });
		}

		void Add(const FTNWKMissionRecordView& Record, UTNWKMissionScriptAsset* Script)
		{
			Story->AddRecord(Record);
			Director->RegisterScript(Script);
		}

		void Fire(const TCHAR* Name) { Director->FireNamedTrigger(Name); }

		int32 CountEvents(ETNWKMissionEventType Type) const
		{
			int32 N = 0;
			for (const FTNWKMissionEvent& E : Events)
			{
				N += E.Type == Type ? 1 : 0;
			}
			return N;
		}
	};

// -----------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKMissionStageOrderTest, "TNWK.Missions.Director.StageOrder", TNWKMissionTests::TestFlags)

bool FTNWKMissionStageOrderTest::RunTest(const FString& Parameters)
{
	FHarness H;
	const FTNWKMissionRecordView Record = ClerkRecord();
	H.Add(Record, ClerkScript(Record));

	TestEqual(TEXT("Start is accepted"), H.Director->RequestStart(TEXT("C2_04")), ETNWKStartRequestResult::Started);
	TestEqual(TEXT("The first stage is reached on start"), H.Director->GetCurrentStage(), FName(TEXT("find_clerk")));
	TestTrue(TEXT("The start happened behind a cover that has ended"), H.Cover->CoversBegun == 1 && !H.Cover->bCovered);

	const int32 Before = H.Story->Journal.Num();
	H.Fire(TEXT("roster_done"));
	H.Fire(TEXT("obtain_done"));
	TestEqual(TEXT("Objectives of later stages do nothing out of order"), H.Story->Journal.Num(), Before);
	TestEqual(TEXT("Still at find_clerk"), H.Director->GetCurrentStage(), FName(TEXT("find_clerk")));

	H.Fire(TEXT("talk"));
	TestEqual(TEXT("Approach chosen through the runtime"), H.Director->GetChosenApproach(), FName(TEXT("social")));

	H.Fire(TEXT("find_clerk_done"));
	TestEqual(TEXT("Advanced to obtain"), H.Director->GetCurrentStage(), FName(TEXT("obtain")));
	H.Fire(TEXT("find_clerk_done"));
	TestEqual(TEXT("A finished stage's trigger does not advance again"), H.Director->GetCurrentStage(), FName(TEXT("obtain")));
	H.Fire(TEXT("obtain_done"));
	H.Fire(TEXT("roster_done"));

	const TArray<FName> Expected = { TNWKMissionNames::MissionStart, FName(TEXT("find_clerk")), FName(TEXT("obtain")), FName(TEXT("roster")) };
	TestEqual(TEXT("Stages are written in record order"), H.Story->StagesOf(TEXT("C2_04")), Expected);
	TestTrue(TEXT("The mission completed"), H.Story->IsComplete(TEXT("C2_04")));
	TestEqual(TEXT("No mission is active"), H.Director->GetActiveMission(), FName());
	TestEqual(TEXT("StageReached raised once per stage"), H.CountEvents(ETNWKMissionEventType::StageReached), 3);
	TestEqual(TEXT("MissionCompleted raised once"), H.CountEvents(ETNWKMissionEventType::MissionCompleted), 1);
	TestTrue(TEXT("Encounters were released at the end"), H.World->Releases == H.World->Spawns && H.World->Spawns == 1);
	return true;
}

// -----------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKMissionCheckpointRestartTest, "TNWK.Missions.Director.CheckpointRestart", TNWKMissionTests::TestFlags)

bool FTNWKMissionCheckpointRestartTest::RunTest(const FString& Parameters)
{
	FHarness H;
	const FTNWKMissionRecordView Record = ClerkRecord();
	H.Add(Record, ClerkScript(Record));
	H.Director->RequestStart(TEXT("C2_04"));

	const FTransform Lane(FVector(100.f, 0.f, 0.f));
	const FTransform Bridge(FVector(200.f, 0.f, 0.f));
	TestTrue(TEXT("An anchor declared in the checkpoint stage is accepted"), H.Director->RegisterRestartAnchor(TEXT("anchor_lane"), Lane));
	TestFalse(TEXT("An undeclared anchor is refused"), H.Director->RegisterRestartAnchor(TEXT("anchor_elsewhere"), Bridge));

	const int32 JournalAtCheckpoint = H.Story->Journal.Num();
	H.Fire(TEXT("talk"));
	TestFalse(TEXT("An anchor after a runtime write in the same stage is refused"), H.Director->RegisterRestartAnchor(TEXT("anchor_bridge"), Bridge));

	H.Fire(TEXT("find_clerk_done"));
	TestEqual(TEXT("At obtain"), H.Director->GetCurrentStage(), FName(TEXT("obtain")));
	TestFalse(TEXT("Anchors outside checkpoint stages are refused"), H.Director->RegisterRestartAnchor(TEXT("anchor_obtain"), Bridge));

	const int32 SpawnsBefore = H.World->Spawns;
	const int32 CoversBefore = H.Cover->CoversBegun;
	H.Director->NotifySignal(FTNWKMissionSignal::Actor(TEXT("clerk"), ETNWKActorState::Lost));

	TestEqual(TEXT("witness_lost reached the runtime"), H.Story->FailReasons, TArray<FName>{ TNWKMissionNames::WitnessLost });
	TestEqual(TEXT("The journal is back at the checkpoint"), H.Story->Journal.Num(), JournalAtCheckpoint);
	TestEqual(TEXT("The director is back at find_clerk"), H.Director->GetCurrentStage(), FName(TEXT("find_clerk")));
	TestFalse(TEXT("The restart finished"), H.Director->IsRestarting());
	TestEqual(TEXT("The approach after the checkpoint never happened"), H.Director->GetChosenApproach(), FName());

	TestEqual(TEXT("One cover for the restart"), H.Cover->CoversBegun, CoversBefore + 1);
	TestFalse(TEXT("The cover ended"), H.Cover->bCovered);
	if (TestEqual(TEXT("One physical restore"), H.World->Restores.Num(), 1))
	{
		const FTNWKRestoreRequest& Restore = H.World->Restores[0];
		TestEqual(TEXT("Restored at find_clerk"), Restore.StageId, FName(TEXT("find_clerk")));
		TestTrue(TEXT("The player goes to the last valid anchor"), Restore.PlayerAnchor.IsSet() && Restore.PlayerAnchor->GetLocation().Equals(Lane.GetLocation()));
	}
	TestEqual(TEXT("Nothing was restored in view"), H.World->RestoresInView, 0);
	TestEqual(TEXT("The escort encounter was respawned"), H.World->Spawns, SpawnsBefore + 1);
	TestEqual(TEXT("Restarting raised"), H.CountEvents(ETNWKMissionEventType::Restarting), 1);
	TestEqual(TEXT("Restarted raised"), H.CountEvents(ETNWKMissionEventType::Restarted), 1);

	TestTrue(TEXT("A fresh anchor is accepted again after the restart"), H.Director->RegisterRestartAnchor(TEXT("anchor_bridge"), Bridge));
	H.Fire(TEXT("find_clerk_done"));
	H.Fire(TEXT("obtain_done"));
	H.Fire(TEXT("roster_done"));
	TestTrue(TEXT("The mission still completes after a restart"), H.Story->IsComplete(TEXT("C2_04")));
	return true;
}

// -----------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKMissionResumeTest, "TNWK.Missions.Director.Resume", TNWKMissionTests::TestFlags)

bool FTNWKMissionResumeTest::RunTest(const FString& Parameters)
{
	// Saved past the checkpoint, with an approach chosen: a second game picks it up at the checkpoint, before the choice.
	using namespace TNWKMissionTests;
	FHarness First;
	const FTNWKMissionRecordView Record = ClerkRecord();
	First.Add(Record, ClerkScript(Record));
	First.Director->RequestStart(TEXT("C2_04"));
	First.Fire(TEXT("talk"));
	First.Fire(TEXT("find_clerk_done"));
	TestEqual(TEXT("one stage on"), First.Director->GetCurrentStage(), FName(TEXT("obtain")));

	FHarness Second;
	Second.Story->Journal = First.Story->Journal;
	Second.Add(Record, ClerkScript(Record));
	TestFalse(TEXT("only the mission that is running"), Second.Director->ResumeMission(TEXT("P01")));
	TestEqual(TEXT("a refusal writes nothing"), Second.Story->Writes, 0);
	TestTrue(TEXT("picked up"), Second.Director->ResumeMission(TEXT("C2_04")));
	TestEqual(TEXT("at the checkpoint"), Second.Director->GetCurrentStage(), FName(TEXT("find_clerk")));
	TestTrue(TEXT("the approach is to be chosen again"), Second.Director->GetChosenApproach().IsNone());
	TestEqual(TEXT("said once"), Second.CountEvents(ETNWKMissionEventType::Resumed), 1);
	TestEqual(TEXT("not as a failure"), Second.CountEvents(ETNWKMissionEventType::Restarted), 0);
	TestEqual(TEXT("the stage is entered once"), Second.CountEvents(ETNWKMissionEventType::StageReached), 1);
	TestEqual(TEXT("without a second start"), Second.Story->CountType(TEXT("MissionStarted")), 1);
	TestEqual(TEXT("one write, through the runtime"), Second.Story->Writes, 1);
	TestEqual(TEXT("and guarded"), Second.Story->UnguardedWrites, 0);
	TestFalse(TEXT("not twice"), Second.Director->ResumeMission(TEXT("C2_04")));
	for (const TCHAR* Trigger : { TEXT("night"), TEXT("find_clerk_done"), TEXT("obtain_done"), TEXT("roster_done") }) { Second.Fire(Trigger); }
	TestTrue(TEXT("and it plays to its end"), Second.Story->IsComplete(TEXT("C2_04")));
	return !HasAnyErrors();
}

// -----------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKMissionFailureConditionTest, "TNWK.Missions.Director.FailureCondition", TNWKMissionTests::TestFlags)

bool FTNWKMissionFailureConditionTest::RunTest(const FString& Parameters)
{
	{
		FHarness H;
		const FTNWKMissionRecordView Record = ClerkRecord();
		H.Add(Record, ClerkScript(Record));
		H.Director->RequestStart(TEXT("C2_04"));

		TestFalse(TEXT("A condition the record does not list is refused"), H.Director->RaiseFailure(TNWKMissionNames::CoachEscapes));
		TestEqual(TEXT("...and never reaches the runtime"), H.Story->FailReasons.Num(), 0);

		H.Director->NotifySignal(FTNWKMissionSignal::Actor(TEXT("amos"), ETNWKActorState::Incapacitated));
		TestEqual(TEXT("A detector raises its condition"), H.Story->FailReasons, TArray<FName>{ TNWKMissionNames::AmosIncapacitated });

		FTNWKConductReport Attack;
		Attack.Act = TEXT("assault");
		Attack.VictimId = TEXT("bertha");
		Attack.VictimClass = TEXT("resident");
		const FTNWKConductResult Result = H.Director->ReportConduct(Attack);
		TestTrue(TEXT("An attack on a protected resident fails"), Result.bFail);
		TestEqual(TEXT("...and nothing is recorded"), H.Story->CountType(TEXT("ConductRecorded")), 0);
		TestEqual(TEXT("...and the mission restarts with protected_harmed"), H.Story->FailReasons.Last(), TNWKMissionNames::ProtectedHarmed);
	}

	{
		// INT-13: C5_04 never fails by timing, even if a script wrongly sets the timer allow list.
		FHarness H;
		H.Story->SeedComplete(TEXT("C5_03"));
		FTNWKMissionRecordView Record = MakeRecord(TEXT("C5_04"), { TEXT("arrive"), TEXT("doors*"), TEXT("lift_bar"), TEXT("brace"), TEXT("carry") },
			{ TEXT("amos_incapacitated") }, TEXT("doors"), {}, { TEXT("C5_03") });
		Record.bContinuous = true;
		Record.bWarnBefore = true;
		UTNWKMissionScriptAsset* Script = MakeScript(Record);
		Script->bTimersAllowed = true;
		for (FTNWKStageScript& Stage : Script->Stages)
		{
			Stage.bRescue = true;
		}
		FTNWKFailRule& Timed = Script->FailRules.AddDefaulted_GetRef();
		Timed.Condition = TNWKMissionNames::AmosIncapacitated;
		Timed.Detector = Timer(Script, 5.f);
		FTNWKObjectiveScript& TimedObjective = Script->Stages[1].Objectives.AddDefaulted_GetRef();
		TimedObjective.ObjectiveId = TEXT("doors_timed");
		TimedObjective.CompleteWhen = Timer(Script, 1.f);
		FTNWKFailRule& Down = Script->FailRules.AddDefaulted_GetRef();
		Down.Condition = TNWKMissionNames::AmosIncapacitated;
		Down.Detector = ActorTrigger(Script, TEXT("amos"), ETNWKActorState::Incapacitated);
		H.Add(Record, Script);

		H.Director->RequestStart(TEXT("C5_04"));
		H.Director->ConfirmPendingStart();
		H.Fire(TEXT("arrive_done"));
		TestEqual(TEXT("At the doors"), H.Director->GetCurrentStage(), FName(TEXT("doors")));

		H.Director->AdvanceMissionTime(60.f, true);
		TestEqual(TEXT("No timed failure in the rescue"), H.Story->FailReasons.Num(), 0);
		TestFalse(TEXT("No timer objective runs in C5_04"), H.Director->IsObjectiveComplete(TEXT("doors_timed")));
		TestFalse(TEXT("A direct timed failure is refused too"), H.Director->RaiseFailure(TNWKMissionNames::AmosIncapacitated, ETNWKFailureSource::Timer));

		H.Director->NotifySignal(FTNWKMissionSignal::Actor(TEXT("amos"), ETNWKActorState::Incapacitated));
		TestEqual(TEXT("A non-timed failure still restarts"), H.Story->FailReasons.Num(), 1);
		TestEqual(TEXT("...from the doors checkpoint"), H.Director->GetCurrentStage(), FName(TEXT("doors")));
	}
	return true;
}

// -----------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKMissionContinuousGateTest, "TNWK.Missions.Director.ContinuousGate", TNWKMissionTests::TestFlags)

bool FTNWKMissionContinuousGateTest::RunTest(const FString& Parameters)
{
	FHarness H;
	H.Story->SeedComplete(TEXT("C5_03"));
	FTNWKMissionRecordView Doors = MakeRecord(TEXT("C5_04"), { TEXT("arrive"), TEXT("doors*"), TEXT("lift_bar"), TEXT("brace"), TEXT("carry") },
		{ TEXT("amos_incapacitated") }, TEXT("doors"), {}, { TEXT("C5_03") });
	Doors.bContinuous = true;
	Doors.bWarnBefore = true;
	FTNWKMissionRecordView Dawn = MakeRecord(TEXT("C5_05"), { TEXT("dawn"), TEXT("belongings"), TEXT("walk"), TEXT("table") },
		{}, TEXT("missionStart"), {}, { TEXT("C5_04") });
	Dawn.bContinuous = true;
	UTNWKMissionScriptAsset* DoorsScript = MakeScript(Doors);
	DoorsScript->ContinuesInto = TEXT("C5_05");
	H.Add(Doors, DoorsScript);
	H.Add(Dawn, MakeScript(Dawn));
	FTNWKMissionRecordView Rosa = MakeRecord(TEXT("A_ROSA_2"), { TEXT("contract") }, {}, TEXT("missionStart"));
	Rosa.bRequired = false;
	H.Add(Rosa, MakeScript(Rosa));
	TArray<FTNWKExpiringArcView> Arcs;
	Arcs.Add(Arc(TEXT("arc.rosa_tariff"), TEXT("Rosa's tariff book")));
	Arcs.Add(Arc(TEXT("arc.price_house"), TEXT("The Price house")));
	H.Story->ArcsBefore.Add(TEXT("C5_04"), Arcs);

	const int32 Journal0 = H.Story->Journal.Num();
	TestEqual(TEXT("C5_04 asks first"), H.Director->RequestStart(TEXT("C5_04")), ETNWKStartRequestResult::NeedsConfirmation);
	const FTNWKMissionEvent* Ask = H.Events.FindByPredicate([](const FTNWKMissionEvent& E) { return E.Type == ETNWKMissionEventType::StartNeedsConfirmation; });
	if (TestNotNull(TEXT("The warning event was raised"), Ask))
	{
		TestEqual(TEXT("It names both expiring arcs"), Ask->Arcs.Num(), 2);
		TestEqual(TEXT("By title"), Ask->Arcs[0].Title, FString(TEXT("Rosa's tariff book")));
	}
	TestEqual(TEXT("Nothing written while waiting"), H.Story->Writes, 0);
	TestEqual(TEXT("No cover while waiting"), H.Cover->CoversBegun, 0);
	TestEqual(TEXT("A second request waits too"), H.Director->RequestStart(TEXT("A_ROSA_2")), ETNWKStartRequestResult::Refused);

	H.Director->DeclinePendingStart();
	TestEqual(TEXT("Declining leaves the journal unchanged"), H.Story->Journal.Num(), Journal0);
	TestEqual(TEXT("...with no write"), H.Story->Writes, 0);
	TestEqual(TEXT("...and no cover"), H.Cover->CoversBegun, 0);
	TestEqual(TEXT("...and nothing pending"), H.Director->GetPendingStart(), FName());
	TestFalse(TEXT("...and no sequence"), H.Director->IsInContinuousSequence());

	TestEqual(TEXT("Asked again"), H.Director->RequestStart(TEXT("C5_04")), ETNWKStartRequestResult::NeedsConfirmation);
	TestTrue(TEXT("Confirmed"), H.Director->ConfirmPendingStart());
	TestEqual(TEXT("C5_04 runs"), H.Director->GetActiveMission(), FName(TEXT("C5_04")));
	TestEqual(TEXT("Both arcs expired at the start"), H.Story->CountType(TEXT("ArcExpired")), 2);
	TestTrue(TEXT("The continuous sequence is on"), H.Director->IsInContinuousSequence());

	for (const TCHAR* Stage : { TEXT("arrive_done"), TEXT("doors_done"), TEXT("lift_bar_done"), TEXT("brace_done"), TEXT("carry_done") })
	{
		H.Fire(Stage);
	}
	TestTrue(TEXT("C5_04 completed"), H.Story->IsComplete(TEXT("C5_04")));
	TestEqual(TEXT("C5_05 started with no free roam between"), H.Director->GetActiveMission(), FName(TEXT("C5_05")));
	TestEqual(TEXT("...at its first stage"), H.Director->GetCurrentStage(), FName(TEXT("dawn")));
	TestFalse(TEXT("The chain ran behind a cover that has ended"), H.Cover->bCovered);

	for (const TCHAR* Stage : { TEXT("dawn_done"), TEXT("belongings_done"), TEXT("walk_done"), TEXT("table_done") })
	{
		H.Fire(Stage);
	}
	TestTrue(TEXT("C5_05 completed"), H.Story->IsComplete(TEXT("C5_05")));
	TestFalse(TEXT("The sequence ended"), H.Director->IsInContinuousSequence());
	TestEqual(TEXT("ContinuousSequenceEnded raised"), H.CountEvents(ETNWKMissionEventType::ContinuousSequenceEnded), 1);
	return true;
}

// -----------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKMissionWriteGuardTest, "TNWK.Missions.WriteGuard", TNWKMissionTests::TestFlags)

bool FTNWKMissionWriteGuardTest::RunTest(const FString& Parameters)
{
	FHarness H;
	const FTNWKMissionRecordView Record = ClerkRecord();
	UTNWKMissionScriptAsset* Script = ClerkScript(Record);
	FTNWKObjectiveScript& Optional = Script->Stages[0].Objectives.AddDefaulted_GetRef();
	Optional.ObjectiveId = TEXT("look_around");
	Optional.bOptional = true;
	Optional.CompleteWhen = Named(Script, TEXT("looked"));
	H.Add(Record, Script);

	H.Director->RequestStart(TEXT("C2_04"));
	const int32 Journal0 = H.Story->Journal.Num();
	const int32 Writes0 = H.Story->Writes;

	// Physical-only and interface-only work: none of this may touch story state.
	H.Director->RegisterRestartAnchor(TEXT("anchor_lane"), FTransform::Identity);
	H.Director->AdvanceMissionTime(10.f, true);
	H.Fire(TEXT("nothing_listens"));
	H.Director->NotifySignal(FTNWKMissionSignal::Volume(TEXT("clerk_door"), TEXT("player")));
	H.Fire(TEXT("looked"));
	TestTrue(TEXT("The optional objective completed"), H.Director->IsObjectiveComplete(TEXT("look_around")));
	TestEqual(TEXT("No write from physical-only work"), H.Story->Writes, Writes0);
	TestEqual(TEXT("Journal unchanged by physical-only work"), H.Story->Journal.Num(), Journal0);

	H.Fire(TEXT("wagon"));
	H.Fire(TEXT("find_clerk_done"));
	H.Director->NotifySignal(FTNWKMissionSignal::Actor(TEXT("clerk"), ETNWKActorState::Lost));
	H.Fire(TEXT("find_clerk_done"));
	H.Fire(TEXT("obtain_done"));
	H.Fire(TEXT("roster_done"));
	TestTrue(TEXT("The mission completed"), H.Story->IsComplete(TEXT("C2_04")));

	TestEqual(TEXT("Every runtime call came from the director"), H.Story->Writes, H.Director->GetRuntimeCallCount());
	TestEqual(TEXT("Every runtime call was inside the write scope"), H.Story->UnguardedWrites, 0);

	// The guard itself: a call outside the director's scope is caught.
	H.Story->ReachStage(TEXT("roster"));
	TestEqual(TEXT("A write outside the director is reported"), H.Story->UnguardedWrites, 1);
	return true;
}

// -----------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKMissionStoryConditionTest, "TNWK.Missions.Director.StoryCondition", TNWKMissionTests::TestFlags)

bool FTNWKMissionStoryConditionTest::RunTest(const FString& Parameters)
{
	AddExpectedError(TEXT("story condition does not compile: unknown name")); // The bad condition is deliberate.
	FHarness H;
	const FTNWKMissionRecordView Record = ClerkRecord();
	UTNWKMissionScriptAsset* Script = ClerkScript(Record);
	const TCHAR* Json = TEXT("{\"fact\":\"nell.found_roster\"}");
	Script->Stages[2].Objectives[0].CompleteWhen = StoryCondition(Script, Json);
	FTNWKObjectiveScript& Bad = Script->Stages[2].Objectives.AddDefaulted_GetRef();
	Bad.ObjectiveId = TEXT("never");
	Bad.bOptional = true;
	Bad.CompleteWhen = StoryCondition(Script, TEXT("{\"fact\":\"no.such_fact\"}"));
	H.Story->BadConditions.Add(TEXT("{\"fact\":\"no.such_fact\"}"));
	H.Add(Record, Script);

	TestEqual(TEXT("Both conditions compiled once, at registration"), H.Story->CompileCalls, 2);
	H.Director->RequestStart(TEXT("C2_04"));
	H.Fire(TEXT("find_clerk_done"));
	H.Fire(TEXT("obtain_done"));
	TestEqual(TEXT("At roster"), H.Director->GetCurrentStage(), FName(TEXT("roster")));

	for (int32 i = 0; i < 4; ++i)
	{
		H.Director->AdvanceMissionTime(1.f, true);
	}
	TestFalse(TEXT("Not complete while the condition is false"), H.Director->IsObjectiveComplete(TEXT("roster_objective")));
	TestTrue(TEXT("Evaluated by handle on each poll"), H.Story->EvaluateCalls >= 4);
	TestEqual(TEXT("Never recompiled on poll or start"), H.Story->CompileCalls, 2);

	H.Story->TrueConditions.Add(Json);
	H.Director->AdvanceMissionTime(1.f, true);
	TestTrue(TEXT("The mission completed once the condition held"), H.Story->IsComplete(TEXT("C2_04")));
	TestFalse(TEXT("A condition that does not compile never fires"), H.Director->IsObjectiveComplete(TEXT("never")));
	TestEqual(TEXT("Still compiled only once"), H.Story->CompileCalls, 2);
	return true;
}

// -----------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKMissionLintTest, "TNWK.Missions.Lint", TNWKMissionTests::TestFlags)

bool FTNWKMissionLintTest::RunTest(const FString& Parameters)
{
	{
		const FTNWKMissionRecordView Record = ClerkRecord();
		UTNWKMissionScriptAsset* Script = ClerkScript(Record);
		Script->Stages[1].RestartAnchors.Reset();
		TArray<FTNWKScriptIssue> Issues;
		TestTrue(TEXT("The clean C2_04 script passes"), FTNWKMissionScriptLint::Run(*Script, Record, Issues));
		for (const FTNWKScriptIssue& Issue : Issues)
		{
			TestFalse(*FString::Printf(TEXT("No error: %s"), *Issue.ToString()), Issue.Severity == ETNWKLintSeverity::Error);
		}

		Issues.Reset();
		TestFalse(TEXT("An anchor outside a checkpoint stage fails"), FTNWKMissionScriptLint::Run(*ClerkScript(Record), Record, Issues));
		TestTrue(TEXT("AnchorOutsideCheckpointStage"), FTNWKMissionScriptLint::HasRule(Issues, TNWKMissionLintRules::AnchorOutsideCheckpointStage));
	}
	{
		const FTNWKMissionRecordView Record = ClerkRecord();
		UTNWKMissionScriptAsset* Script = ClerkScript(Record);
		Script->Stages.RemoveAt(2);
		Script->Approaches.RemoveAt(2);
		UTNWKEncounterAsset* Fight = NewObject<UTNWKEncounterAsset>(GetTransientPackage());
		Fight->EncounterId = TEXT("bad_fight");
		Fight->bCombatSpace = true;
		FTNWKEncounterRole& Archie = Fight->Groups.AddDefaulted_GetRef().Roles.AddDefaulted_GetRef();
		Archie.RoleId = TEXT("archie");
		Archie.CharacterId = TNWKMissionNames::Archie;
		Script->Stages[1].Encounters.Add(Fight);
		FTNWKFailRule& Timed = Script->FailRules.AddDefaulted_GetRef();
		Timed.Condition = TNWKMissionNames::WitnessLost;
		Timed.Detector = Timer(Script, 30.f);

		TArray<FTNWKScriptIssue> Issues;
		TestFalse(TEXT("The broken script fails"), FTNWKMissionScriptLint::Run(*Script, Record, Issues));
		TestTrue(TEXT("UnboundStage"), FTNWKMissionScriptLint::HasRule(Issues, TNWKMissionLintRules::UnboundStage));
		TestTrue(TEXT("UnboundApproach"), FTNWKMissionScriptLint::HasRule(Issues, TNWKMissionLintRules::UnboundApproach));
		TestTrue(TEXT("ArchieInCombatEncounter"), FTNWKMissionScriptLint::HasRule(Issues, TNWKMissionLintRules::ArchieInCombatEncounter));
		TestTrue(TEXT("TimerNotAllowed"), FTNWKMissionScriptLint::HasRule(Issues, TNWKMissionLintRules::TimerNotAllowed));
	}
	{
		FTNWKMissionRecordView Record = MakeRecord(TEXT("C5_04"), { TEXT("arrive"), TEXT("doors*") }, { TEXT("amos_incapacitated") }, TEXT("doors"));
		UTNWKMissionScriptAsset* Script = MakeScript(Record);
		Script->bTimersAllowed = true;
		Script->ContinuesInto = TEXT("C5_05");
		FTNWKFailRule& Timed = Script->FailRules.AddDefaulted_GetRef();
		Timed.Condition = TNWKMissionNames::AmosIncapacitated;
		Timed.Detector = Timer(Script, 30.f);

		TArray<FTNWKScriptIssue> Issues;
		FTNWKMissionScriptLint::Run(*Script, Record, Issues);
		TestTrue(TEXT("TimerInProtectedMission"), FTNWKMissionScriptLint::HasRule(Issues, TNWKMissionLintRules::TimerInProtectedMission));
		TestTrue(TEXT("TimedFailInRescue"), FTNWKMissionScriptLint::HasRule(Issues, TNWKMissionLintRules::TimedFailInRescue));
		TestTrue(TEXT("ContinuesIntoInvalid on a record that is not continuous"), FTNWKMissionScriptLint::HasRule(Issues, TNWKMissionLintRules::ContinuesIntoInvalid));
	}
	{
		FTNWKMissionRecordView Record = MakeRecord(TEXT("C2_05"), { TEXT("table"), TEXT("answer"), TEXT("after") }, {}, TEXT("missionStart"));
		FTNWKMissionChoiceRecord& Manner = Record.Choices.AddDefaulted_GetRef();
		Manner.Flag = TEXT("c2_05.manner");
		Manner.Options = { TEXT("plain"), TEXT("hedging") };
		UTNWKMissionScriptAsset* Script = MakeScript(Record);
		FTNWKChoiceBinding& Binding = Script->Choices.AddDefaulted_GetRef();
		Binding.Flag = Manner.Flag;
		FTNWKChoiceOptionBinding& Option = Binding.Options.AddDefaulted_GetRef();
		Option.Value = FTNWKChoiceValue::MakeString(TEXT("hedging"));
		Option.When = Timer(Script, 8.f);

		TArray<FTNWKScriptIssue> Issues;
		FTNWKMissionScriptLint::Run(*Script, Record, Issues);
		TestTrue(TEXT("TimedChoice in C2_05"), FTNWKMissionScriptLint::HasRule(Issues, TNWKMissionLintRules::TimedChoice));
	}
	{
		FTNWKMissionRecordView Record = MakeRecord(TEXT("C1_01"), { TEXT("plan"), TEXT("ride"), TEXT("stop_coach*"), TEXT("allocate"), TEXT("supper") },
			{ TEXT("coach_escapes"), TEXT("amos_incapacitated"), TEXT("protected_harmed") }, TEXT("stop_coach"), { TEXT("switchback"), TEXT("roadblock") });
		FTNWKMissionChoiceRecord& Packets = Record.Choices.AddDefaulted_GetRef();
		Packets.Flag = TEXT("c1_01.wage_packets");
		UTNWKMissionScriptAsset* Script = MakeScript(Record);

		TArray<FTNWKScriptIssue> Issues;
		TestFalse(TEXT("Coverage fails an empty binding set"), FTNWKMissionScriptLint::Run(*Script, Record, Issues));
		TestTrue(TEXT("UnboundChoice"), FTNWKMissionScriptLint::HasRule(Issues, TNWKMissionLintRules::UnboundChoice));
		TestTrue(TEXT("UnboundFailureCondition"), FTNWKMissionScriptLint::HasRule(Issues, TNWKMissionLintRules::UnboundFailureCondition));
		TestTrue(TEXT("UnboundApproach"), FTNWKMissionScriptLint::HasRule(Issues, TNWKMissionLintRules::UnboundApproach));
	}
	{
		const FTNWKMissionRecordView Record = ClerkRecord();
		UTNWKMissionScriptAsset* Script = ClerkScript(Record);
		Script->Stages[1].RestartAnchors.Reset();
		Script->Stages[2].Objectives[0].CompleteWhen = StoryCondition(Script, TEXT("{\"fact\":\"no.such_fact\"}"));
		FFakeStory Reader;
		Reader.BadConditions.Add(TEXT("{\"fact\":\"no.such_fact\"}"));

		TArray<FTNWKScriptIssue> Issues;
		TestTrue(TEXT("Without a reader the condition is not compiled"), FTNWKMissionScriptLint::Run(*Script, Record, Issues));
		Issues.Reset();
		TestFalse(TEXT("With a reader the compile error fails lint"), FTNWKMissionScriptLint::Run(*Script, Record, Issues, &Reader));
		TestTrue(TEXT("ConditionCompileError"), FTNWKMissionScriptLint::HasRule(Issues, TNWKMissionLintRules::ConditionCompileError));

		Script->Stages[2].Objectives[0].CompleteWhen = StoryCondition(Script, TEXT(""));
		Issues.Reset();
		TestFalse(TEXT("An empty condition fails even without a reader"), FTNWKMissionScriptLint::Run(*Script, Record, Issues));
		TestTrue(TEXT("ConditionCompileError for empty"), FTNWKMissionScriptLint::HasRule(Issues, TNWKMissionLintRules::ConditionCompileError));
	}
	return true;
}

} // namespace TNWKMissionTests

#endif // WITH_DEV_AUTOMATION_TESTS
