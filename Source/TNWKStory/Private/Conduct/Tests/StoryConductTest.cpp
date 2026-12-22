// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-05).
// TNWK.Conduct.*: the conduct rulebook, witnesses and owed acknowledgements against the Node reference build.
// Expected answers come from conduct-golden.json beside this file:
//   node world-state/tools/make-conduct-fixture.js

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Conduct/StoryConductService.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Save/StorySaveService.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "WorldState/StoryCampaign.h"
#include "WorldState/StoryContent.h"
#include "WorldState/StoryContentLoader.h"
#include "WorldState/StoryJournalState.h"
#include "WorldState/StoryJson.h"
#include "WorldState/StoryRules.h"
#include "WorldState/StoryWorld.h"

namespace StoryConductTestPrivate
{
	constexpr EAutomationTestFlags ConductTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

	static TSharedPtr<const FStoryContent> LoadConductContent(FAutomationTestBase& Test)
	{
		const TSharedRef<FStoryContent> Loaded = MakeShared<FStoryContent>();
		TArray<FString> Errors;
		if (!FStoryContentLoader::LoadFromDirectory(FStoryContentLoader::DefaultDataDir(), *Loaded, Errors))
		{
			for (const FString& E : Errors) { Test.AddError(E); }
			return nullptr;
		}
		return Loaded;
	}

	static TSharedPtr<FJsonObject> LoadGolden(FAutomationTestBase& Test, const FStoryContent& Content)
	{
		const FString Path = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), TEXT("Source/TNWKStory/Private/Conduct/Tests/conduct-golden.json")));
		FString Text;
		TSharedPtr<FJsonObject> Out;
		if (!FFileHelper::LoadFileToString(Text, *Path) || !FJsonSerializer::Deserialize(TJsonReaderFactory<TCHAR>::Create(Text), Out) || !Out.IsValid()
			|| Out->GetStringField(TEXT("contentVersion")) != Content.Version)
		{
			Test.AddError(TEXT("conduct-golden.json is missing or for other content. Run: node world-state/tools/make-conduct-fixture.js"));
			return nullptr;
		}
		return Out;
	}

	/** A state at the point after a required mission, played with the default choices of helpers.js. */
	static TUniquePtr<FStoryJournalState> StateAfter(FAutomationTestBase& Test, const TSharedRef<const FStoryContent>& Content, FName Mission,
		const TMap<FName, FName>& Approaches = TMap<FName, FName>())
	{
		FStoryCampaignProfile Profile;
		Profile.StopAfter = Mission;
		Profile.Approaches = Approaches;
		TUniquePtr<FStoryJournalState> State = MakeUnique<FStoryJournalState>(Content);
		FString RunError;
		bool bRan = false;
		State->Mutate([&](FStoryWorld& World) { bRan = FStoryCampaign::Run(World, Profile, [](FName) {}, RunError); });
		Test.TestTrue(FString::Printf(TEXT("played to %s: %s"), *Mission.ToString(), *RunError), bRan);
		return State;
	}

	static FStoryConductInput MakeInput(const TCHAR* Act, const TCHAR* Class, const TCHAR* Zone, std::initializer_list<const TCHAR*> Witnesses = {}, const TCHAR* Identified = TEXT("none"))
	{
		FStoryConductInput Input;
		Input.Act = FName(Act);
		Input.VictimClass = FName(Class);
		Input.Zone = FName(Zone);
		Input.Identified = FName(Identified);
		for (const TCHAR* Witness : Witnesses)
		{
			Input.Witnesses.Add(FName(Witness));
		}
		return Input;
	}

	static FName NameField(const FJsonObject& Object, const TCHAR* Key)
	{
		FString Text;
		return Object.TryGetStringField(Key, Text) ? FName(*Text) : NAME_None;
	}

	static TSharedPtr<FJsonValue> NamesJson(const TArray<FName>& Names)
	{
		TArray<TSharedPtr<FJsonValue>> Items;
		for (const FName Name : Names)
		{
			Items.Add(MakeShared<FJsonValueString>(Name.ToString()));
		}
		return MakeShared<FJsonValueArray>(Items);
	}

	static TSharedPtr<FJsonValue> ExpectedJson(const TArray<FStoryExpectedAcknowledgement>& Expected)
	{
		TArray<TSharedPtr<FJsonValue>> Items;
		for (const FStoryExpectedAcknowledgement& E : Expected)
		{
			const TSharedRef<FJsonObject> O = MakeShared<FJsonObject>();
			O->SetStringField(TEXT("reaction"), E.ReactionId.ToString());
			O->SetField(TEXT("items"), NamesJson(E.Items));
			Items.Add(MakeShared<FJsonValueObject>(O));
		}
		return MakeShared<FJsonValueArray>(Items);
	}

	/** answer() of make-conduct-fixture.js, added to what the call returned. */
	static void AddAnswer(const FStoryJournalState& State, const FStoryConductService& Conduct, const TSharedRef<FJsonObject>& Out)
	{
		const FStoryWorld& World = State.World();
		TArray<FStoryExpectedAcknowledgement> Expected;
		Out->SetNumberField(TEXT("journalLength"), World.Journal().Num());
		Out->SetField(TEXT("owed"), NamesJson(World.PendingAcks()));
		Conduct.PreviewArrival(FName(TEXT("mercy")), Expected);
		Out->SetField(TEXT("atMercy"), ExpectedJson(Expected));
		Conduct.PreviewMissionStart(Expected);
		Out->SetField(TEXT("atStart"), ExpectedJson(Expected));
		Out->SetNumberField(TEXT("warrants"), World.Value(EStoryValueName::WarrantsCount));
		Out->SetNumberField(TEXT("restitution"), World.Score(FStoryContent::RestitutionTrack));
		const TSharedRef<FJsonObject> Trust = MakeShared<FJsonObject>();
		for (const FName Person : World.Content().TrustPeople())
		{
			Trust->SetNumberField(Person.ToString(), World.Score(FStoryContent::TrustTrack, Person));
		}
		Out->SetObjectField(TEXT("trust"), Trust);
	}

	static uint32 Fold(uint32 Hash, int32 Value)
	{
		return (Hash ^ static_cast<uint32>(Value)) * 16777619u;
	}
}

// ---- criterion 1: every act, class, identification, jurisdiction and set of witnesses ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKConductAssessTest, "TNWK.Conduct.Assess", StoryConductTestPrivate::ConductTestFlags)

bool FTNWKConductAssessTest::RunTest(const FString& Parameters)
{
	using namespace StoryConductTestPrivate;
	const TSharedPtr<const FStoryContent> Content = LoadConductContent(*this);
	const TSharedPtr<FJsonObject> Golden = Content.IsValid() ? LoadGolden(*this, *Content) : nullptr;
	if (!Golden.IsValid())
	{
		return false;
	}
	TArray<FName> Witnesses;
	for (const TSharedPtr<FJsonValue>& W : Golden->GetArrayField(TEXT("witnesses")))
	{
		Witnesses.Add(FName(*W->AsString()));
	}
	const TArray<FName>& People = Content->TrustPeople();
	int32 Groups = 0;
	for (const TPair<FString, TSharedPtr<FJsonValue>>& Group : FStoryJson::Pairs(Golden->GetObjectField(TEXT("groups"))))
	{
		TArray<FString> Parts; // act/class/identified/zone
		Group.Key.ParseIntoArray(Parts, TEXT("/"), true);
		if (!TestEqual(TEXT("group key"), Parts.Num(), 4))
		{
			return false;
		}
		FStoryConductRecord Record;
		Record.Act = FName(*Parts[0]);
		Record.VictimClass = FName(*Parts[1]);
		Record.Identified = FName(*Parts[2]);
		Record.Zone = FName(*Parts[3]);
		uint32 Hash = 2166136261u;
		for (int32 Bits = 0; Bits < (1 << Witnesses.Num()); ++Bits)
		{
			Record.Witnesses.Reset();
			for (int32 I = 0; I < Witnesses.Num(); ++I)
			{
				if (Bits & (1 << I)) { Record.Witnesses.Add(Witnesses[I]); }
			}
			const FStoryConductAssessment A = FStoryRules::Assess(*Content, Record);
			Hash = Fold(Hash, A.bProtected ? 1 : 0);
			Hash = Fold(Hash, A.Severity);
			Hash = Fold(Hash, A.bWarrant ? 1 : 0);
			Hash = Fold(Hash, A.Harm);
			Hash = Fold(Hash, A.bNeedsAck ? 1 : 0);
			Hash = Fold(Hash, A.bUnknown ? 1 : 0);
			for (const FName Person : People)
			{
				const bool bChanged = A.Trust.ContainsByPredicate([Person](const TPair<FName, int32>& T) { return T.Key == Person; });
				Hash = Fold(Hash, bChanged ? 1 : 0);
				Hash = Fold(Hash, A.TrustFor(Person));
			}
		}
		const FString Actual = FString::Printf(TEXT("%08x"), Hash);
		if (Actual != Group.Value->AsString())
		{
			AddError(FString::Printf(TEXT("%s: the rulebook differs from Node's for some set of witnesses"), *Group.Key));
		}
		++Groups;
	}
	TestTrue(TEXT("every act was covered"), Groups >= Content->Conduct.Acts.Num() * Content->Conduct.VictimClasses.Num() * 3);

	// Criterion 5: the same act raises a warrant only where the county reaches.
	for (const TPair<FString, TSharedPtr<FJsonValue>>& Zone : FStoryJson::Pairs(Golden->GetObjectField(TEXT("zones"))))
	{
		FStoryConductRecord Record;
		Record.Act = FName(TEXT("rob"));
		Record.VictimClass = FName(TEXT("civilian"));
		Record.Identified = StoryConductNames::IdentifiedDescription;
		Record.Zone = FName(*Zone.Key);
		Record.Witnesses.Add(FName(TEXT("coach_guard")));
		TestTrue(FString::Printf(TEXT("warrant in %s"), *Zone.Key), FStoryRules::Assess(*Content, Record).bWarrant == Zone.Value->AsBool());
	}
	return !HasAnyErrors();
}

// ---- criteria 1 to 6: scripted acts, arrivals, restarts and repayments, compared after every call ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKConductScenariosTest, "TNWK.Conduct.Scenarios", StoryConductTestPrivate::ConductTestFlags)

bool FTNWKConductScenariosTest::RunTest(const FString& Parameters)
{
	using namespace StoryConductTestPrivate;
	const TSharedPtr<const FStoryContent> ContentPtr = LoadConductContent(*this);
	const TSharedPtr<FJsonObject> Golden = ContentPtr.IsValid() ? LoadGolden(*this, *ContentPtr) : nullptr;
	if (!Golden.IsValid())
	{
		return false;
	}
	const TSharedRef<const FStoryContent> Content = ContentPtr.ToSharedRef();
	for (const TSharedPtr<FJsonValue>& ScenarioValue : Golden->GetArrayField(TEXT("scenarios")))
	{
		const TSharedPtr<FJsonObject> Scenario = ScenarioValue->AsObject();
		const FString Name = Scenario->GetStringField(TEXT("name"));
		TMap<FName, FName> Approaches;
		for (const TPair<FString, TSharedPtr<FJsonValue>>& A : FStoryJson::Pairs(Scenario->GetObjectField(TEXT("approaches"))))
		{
			Approaches.Add(FName(*A.Key), FName(*A.Value->AsString()));
		}
		const TUniquePtr<FStoryJournalState> State = StateAfter(*this, Content, NameField(*Scenario, TEXT("stopAfter")), Approaches);
		FStoryConductService Conduct(*State);
		TArray<FName> Raised;
		Conduct.OnAcknowledgementDue.AddLambda([&Raised](const FStoryAcknowledgementDue& Due) { Raised.Add(Due.ReactionId); });

		const TSharedRef<FJsonObject> Before = MakeShared<FJsonObject>();
		AddAnswer(*State, Conduct, Before);
		TestTrue(FString::Printf(TEXT("%s: starting point"), *Name),
			FStoryJson::Canonical(TSharedPtr<FJsonObject>(Before)).Equals(FStoryJson::Canonical(Scenario->GetObjectField(TEXT("before"))), ESearchCase::IgnoreCase));

		int32 StepIndex = 0;
		for (const TSharedPtr<FJsonValue>& StepValue : Scenario->GetArrayField(TEXT("steps")))
		{
			const TSharedPtr<FJsonObject> Step = StepValue->AsObject();
			const FString Op = Step->GetStringField(TEXT("op"));
			const FString Where = FString::Printf(TEXT("%s step %d (%s)"), *Name, ++StepIndex, *Op);
			const TSharedRef<FJsonObject> Actual = MakeShared<FJsonObject>();
			TArray<FName> Played;
			FStoryCallResult Call;
			Raised.Reset();
			if (Op == TEXT("record"))
			{
				const TSharedPtr<FJsonObject> In = Step->GetObjectField(TEXT("input"));
				const TSharedPtr<FJsonObject> Victim = In->GetObjectField(TEXT("victim"));
				FStoryConductInput Input;
				Input.Act = NameField(*In, TEXT("act"));
				Input.VictimId = NameField(*Victim, TEXT("id"));
				Input.VictimClass = NameField(*Victim, TEXT("class"));
				Input.Zone = NameField(*In, TEXT("zone"));
				Input.Identified = NameField(*In, TEXT("identified"));
				const TArray<TSharedPtr<FJsonValue>>* Seen = nullptr;
				if (In->TryGetArrayField(TEXT("witnesses"), Seen))
				{
					for (const TSharedPtr<FJsonValue>& W : *Seen) { Input.Witnesses.Add(FName(*W->AsString())); }
				}
				const FStoryConductResult Result = Conduct.RecordConduct(Input);
				if (Result.Outcome == EStoryConductOutcome::ProtectedHarmed)
				{
					Actual->SetBoolField(TEXT("fail"), true);
					Actual->SetStringField(TEXT("restart"), Result.Restart.ToString());
				}
				else
				{
					Actual->SetStringField(TEXT("id"), Result.ConductId.ToString());
					const TSharedRef<FJsonObject> Assess = MakeShared<FJsonObject>();
					Assess->SetNumberField(TEXT("severity"), Result.Assess.Severity);
					Assess->SetBoolField(TEXT("warrant"), Result.Assess.bWarrant);
					Assess->SetNumberField(TEXT("harm"), Result.Assess.Harm);
					Assess->SetBoolField(TEXT("needsAck"), Result.Assess.bNeedsAck);
					const TSharedRef<FJsonObject> Trust = MakeShared<FJsonObject>();
					for (const TPair<FName, int32>& T : Result.Assess.Trust) { Trust->SetNumberField(T.Key.ToString(), T.Value); }
					Assess->SetObjectField(TEXT("trust"), Trust);
					Actual->SetObjectField(TEXT("assess"), Assess);
				}
			}
			else if (Op == TEXT("enter"))
			{
				Call = Conduct.EnterZone(NameField(*Step, TEXT("zone")));
				Played = Call.Reactions;
				Actual->SetField(TEXT("played"), NamesJson(Played));
			}
			else
			{
				State->Mutate([&](FStoryWorld& World)
				{
					if (Op == TEXT("start")) { Call = World.StartMission(NameField(*Step, TEXT("mission"))); }
					else if (Op == TEXT("stage")) { Call = World.ReachStage(NameField(*Step, TEXT("stage"))); }
					else if (Op == TEXT("approach")) { Call = World.ChooseApproach(NameField(*Step, TEXT("approach"))); }
					else if (Op == TEXT("complete")) { Call = World.CompleteMission(); }
					else if (Op == TEXT("fail")) { Call = World.FailMission(Step->GetStringField(TEXT("reason"))); }
					else if (Op == TEXT("choose"))
					{
						FStoryCoreValue Choice;
						FStoryJson::JsonToValue(Step->TryGetField(TEXT("value")), Choice);
						Call = World.Choose(NameField(*Step, TEXT("flag")), Choice);
					}
					else if (Op == TEXT("play"))
					{
						FString PlayError;
						Call.bOk = FStoryCampaign::PlayOne(World, NameField(*Step, TEXT("mission")), FStoryCampaignProfile(), PlayError);
						Call.Error = PlayError;
					}
					else if (Op == TEXT("ledger"))
					{
						const TSharedPtr<FJsonObject> In = Step->GetObjectField(TEXT("entry"));
						FStoryLedgerSpec Entry;
						Entry.Track = NameField(*In, TEXT("track"));
						Entry.Kind = NameField(*In, TEXT("kind"));
						Entry.Harm = NameField(*In, TEXT("harm"));
						Entry.Amount = static_cast<int32>(In->GetNumberField(TEXT("amount")));
						Call = World.AddLedger(Entry);
					}
					else
					{
						Call = FStoryCallResult::Fail(TEXT("unknown op"));
					}
				});
				Conduct.SyncJournal();
				if (Op == TEXT("start"))
				{
					Played = Call.Reactions;
					Actual->SetField(TEXT("played"), NamesJson(Played));
				}
				if (Op == TEXT("fail"))
				{
					Actual->SetStringField(TEXT("restartAt"), Call.RestartStage.ToString());
				}
			}
			TestTrue(FString::Printf(TEXT("%s accepted: %s"), *Where, *Call.Error), Call.bOk);
			TestTrue(FString::Printf(TEXT("%s: every acknowledgement played is raised, once"), *Where), Raised == Played);

			AddAnswer(*State, Conduct, Actual);
			const FString Got = FStoryJson::Canonical(TSharedPtr<FJsonObject>(Actual));
			const FString Want = FStoryJson::Canonical(Step->GetObjectField(TEXT("expect")));
			if (!Got.Equals(Want, ESearchCase::IgnoreCase))
			{
				AddError(FString::Printf(TEXT("%s\n  Node: %s\n  C++:  %s"), *Where, *Want, *Got));
				break; // later steps would only repeat the difference
			}
		}
		const TSharedPtr<FJsonObject> End = Scenario->GetObjectField(TEXT("end"));
		auto VariantOf = [&State](const TCHAR* Object)
		{
			const FStoryVariantDef* V = State->World().Resolve(FName(Object));
			return V ? V->Id : FName();
		};
		TestTrue(FString::Printf(TEXT("%s: Dane's board"), *Name), VariantOf(TEXT("county_seat.warrant_board")) == NameField(*End, TEXT("warrantBoard")));
		TestTrue(FString::Printf(TEXT("%s: the reading room's cots"), *Name), VariantOf(TEXT("mercy.reading_room.cots")) == NameField(*End, TEXT("cots")));
		const FStoryCoreValue Injuries = State->World().Flag(FName(TEXT("c4_03.injuries")));
		TestTrue(FString::Printf(TEXT("%s: injuries at the payroll"), *Name),
			(Injuries.IsSet() ? FName(*Injuries.String) : FName()) == NameField(*End, TEXT("injuries")));
	}
	return !HasAnyErrors();
}

// ---- restitution and caps (the ledger half of conduct.test.js) ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKConductRestitutionTest, "TNWK.Conduct.Restitution", StoryConductTestPrivate::ConductTestFlags)

bool FTNWKConductRestitutionTest::RunTest(const FString& Parameters)
{
	using namespace StoryConductTestPrivate;
	const TSharedPtr<const FStoryContent> Content = LoadConductContent(*this);
	if (!Content.IsValid())
	{
		return false;
	}
	const TUniquePtr<FStoryJournalState> State = StateAfter(*this, Content.ToSharedRef(), FName(TEXT("C2_02")));
	FStoryConductService Conduct(*State);
	auto Repay = [&State](const TCHAR* Kind, int32 Amount, FName Harm)
	{
		FStoryLedgerSpec Entry;
		Entry.Track = FStoryContent::RestitutionTrack;
		Entry.Kind = FName(Kind);
		Entry.Amount = Amount;
		Entry.Harm = Harm;
		FStoryCallResult Call;
		State->Mutate([&Call, &Entry](FStoryWorld& World) { Call = World.AddLedger(Entry); });
		return Call;
	};
	auto Score = [&State]() { return State->World().Score(FStoryContent::RestitutionTrack); };

	// Robbing someone and paying them back never comes out ahead.
	const int32 Base = Score();
	for (int32 I = 0; I < 5; ++I)
	{
		const FStoryConductResult Robbed = Conduct.RecordConduct(MakeInput(TEXT("rob"), TEXT("civilian"), TEXT("valley")));
		TestEqual(TEXT("restitution drops by what was taken"), Score(), Base - 3);
		TestTrue(TEXT("repaid"), Repay(TEXT("stolen_property_returned"), 10, FName(*FString::Printf(TEXT("harm.conduct_%s"), *Robbed.ConductId.ToString()))).bOk);
		TestEqual(TEXT("and never rises above where it was"), Score(), Base);
	}
	// It cannot be bought with unrelated good deeds.
	TestTrue(TEXT("no such harm"), Repay(TEXT("claim_funded"), 5, FName(TEXT("harm.fishing"))).Error.Contains(TEXT("active harm")));
	TestTrue(TEXT("no such kind"), Repay(TEXT("donation"), 5, FName(TEXT("harm.guard_injury"))).Error.Contains(TEXT("does not count")));
	TestTrue(TEXT("already repaid in C2_02"), Repay(TEXT("property_returned"), 9, FName(TEXT("harm.lindqvist_property"))).bOk);
	TestEqual(TEXT("capped at what was owed"), Score(), 6);
	return !HasAnyErrors();
}

// ---- the service: reports, awareness, delivery, saving ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKConductServiceTest, "TNWK.Conduct.Service", StoryConductTestPrivate::ConductTestFlags)

bool FTNWKConductServiceTest::RunTest(const FString& Parameters)
{
	using namespace StoryConductTestPrivate;
	const TSharedPtr<const FStoryContent> ContentPtr = LoadConductContent(*this);
	if (!ContentPtr.IsValid())
	{
		return false;
	}
	const TSharedRef<const FStoryContent> Content = ContentPtr.ToSharedRef();
	const FName Nell(TEXT("nell"));
	const FName Bea(TEXT("bea"));
	const FName Rosa(TEXT("rosa"));
	const FName Mercy(TEXT("mercy"));
	const TUniquePtr<FStoryJournalState> State = StateAfter(*this, Content, FName(TEXT("C1_01")));
	FStoryConductService Conduct(*State);
	TArray<FStoryAcknowledgementDue> Raised;
	TArray<FStoryProtectedHarm> Harms;
	Conduct.OnAcknowledgementDue.AddLambda([&Raised](const FStoryAcknowledgementDue& Due) { Raised.Add(Due); });
	Conduct.OnProtectedHarmed.AddLambda([&Harms](const FStoryProtectedHarm& Harm) { Harms.Add(Harm); });

	// A malformed report never reaches the journal.
	const int32 Start = State->World().Journal().Num();
	TestTrue(TEXT("unknown act"), Conduct.RecordConduct(MakeInput(TEXT("juggle"), TEXT("civilian"), TEXT("valley"))).Refusal == EStoryConductRefusal::UnknownAct);
	TestTrue(TEXT("unknown class"), Conduct.RecordConduct(MakeInput(TEXT("rob"), TEXT("ghost"), TEXT("valley"))).Refusal == EStoryConductRefusal::UnknownVictimClass);
	TestTrue(TEXT("unknown zone"), Conduct.RecordConduct(MakeInput(TEXT("rob"), TEXT("civilian"), TEXT("atlantis"))).Refusal == EStoryConductRefusal::UnknownZone);
	TestTrue(TEXT("unknown identification"), Conduct.RecordConduct(MakeInput(TEXT("rob"), TEXT("civilian"), TEXT("valley"), {}, TEXT("maybe"))).Refusal == EStoryConductRefusal::UnknownIdentification);
	TestTrue(TEXT("bad witness"), Conduct.RecordConduct(MakeInput(TEXT("rob"), TEXT("civilian"), TEXT("valley"), { TEXT("a man") })).Refusal == EStoryConductRefusal::BadWitness);
	TestEqual(TEXT("nothing journaled"), State->World().Journal().Num(), Start);

	// An attack on a protected person records nothing and asks for the last-safe save.
	FStoryConductInput Attack = MakeInput(TEXT("assault"), TEXT("civilian"), TEXT("mercy"));
	Attack.VictimId = Nell;
	TestTrue(TEXT("Nell is protected"), Conduct.RecordConduct(Attack).Outcome == EStoryConductOutcome::ProtectedHarmed);
	TestTrue(TEXT("raised once, for the last-safe save"), Harms.Num() == 1 && Harms[0].VictimId == Nell && Harms[0].Restart == StoryConductNames::RestartLastSafe);
	TestEqual(TEXT("still nothing journaled"), State->World().Journal().Num(), Start);

	// Only people the act reached are witnesses, and it is identified as well as the best of them could manage.
	FStoryConductReport Report;
	Report.Act = FName(TEXT("kill"));
	Report.VictimClass = FName(TEXT("civilian"));
	Report.Zone = FName(TEXT("valley"));
	Report.Observers = {
		{ Nell, true, StoryConductNames::IdentifiedNamed },
		{ FName(TEXT("coach_guard")), true, StoryConductNames::IdentifiedDescription },
		{ Bea, false, StoryConductNames::IdentifiedNamed }
	};
	const FStoryConductResult Killing = Conduct.ReportConduct(Report);
	TestTrue(TEXT("recorded"), Killing.WasRecorded());
	FStoryConductView View;
	TestTrue(TEXT("readable"), Conduct.GetAct(Killing.ConductId, View));
	TestTrue(TEXT("two witnesses"), View.Witnesses.Num() == 2 && !View.Witnesses.Contains(Bea));
	TestTrue(TEXT("named"), View.Identified == StoryConductNames::IdentifiedNamed);
	TestTrue(TEXT("free roam, wanted, unanswered"), View.Mission.IsNone() && View.bWarrant && View.bNeedsAnswer && !View.bAnswered);

	FStoryConductReport Unseen = Report;
	for (FStoryConductObserver& Observer : Unseen.Observers) { Observer.bReached = false; }
	TestTrue(TEXT("no witness, no name"), Unseen.ToInput().Witnesses.Num() == 0 && Unseen.ToInput().Identified == StoryConductNames::IdentifiedNone);

	// Who knows: Nell saw it, word reached Bea, and nobody can bring up what nobody saw.
	const FStoryConductResult Assault = Conduct.RecordConduct(MakeInput(TEXT("assault"), TEXT("worker"), TEXT("valley")));
	TestTrue(TEXT("Nell saw"), Conduct.AwarenessOf(Nell, Killing.ConductId) == EStoryConductAwareness::Saw && Conduct.HasWitnessedSeriousAct(Nell));
	TestTrue(TEXT("Bea heard"), Conduct.AwarenessOf(Bea, Killing.ConductId) == EStoryConductAwareness::Heard && !Conduct.HasWitnessedSeriousAct(Bea));
	TestTrue(TEXT("nobody knows of the other"), Conduct.AwarenessOf(Nell, Assault.ConductId) == EStoryConductAwareness::Unaware);
	TArray<FStoryConductView> Known;
	Conduct.GetActsKnownTo(Rosa, Known);
	TestTrue(TEXT("Rosa knows of one"), Known.Num() == 1 && Known[0].Id == Killing.ConductId);

	// Who still has to say something.
	TArray<FStoryOwedAcknowledgement> Owed;
	Conduct.GetOwed(Owed);
	TestTrue(TEXT("two acts owed, worst first"), Owed.Num() == 2 && Owed[0].ConductId == Killing.ConductId);
	TestTrue(TEXT("Nell owes words"), Conduct.OwesWords(Nell));
	TestFalse(TEXT("Rosa does not"), Conduct.OwesWords(Rosa));
	TestTrue(TEXT("a group is not a speaker"), Conduct.SpeakerOf(FName(TEXT("ack.mercy.talk"))).IsNone());

	// Arriving plays both, and they wait to be shown.
	Conduct.EnterZone(Mercy);
	TestTrue(TEXT("two raised, Nell first"), Raised.Num() == 2 && Raised[0].Speaker == Nell && Raised[0].Zone == Mercy && !Raised[0].Scene.IsEmpty());
	TestFalse(TEXT("nothing owed"), Conduct.IsAnythingOwed());
	Conduct.GetAct(Killing.ConductId, View);
	TestTrue(TEXT("answered by Nell"), View.bAnswered && View.AnsweredBy == FName(TEXT("ack.nell.names_it")));
	Conduct.SyncJournal();
	TestEqual(TEXT("raised only once"), Raised.Num(), 2);
	TestTrue(TEXT("Nell's scene played"), Raised.Num() == 2 && Conduct.MarkDelivered(Raised[0].Ordinal) && !Conduct.MarkDelivered(Raised[0].Ordinal));

	// A save made before the second one plays still knows, and does not raise it again.
	FStorySaveService Saves;
	Saves.RegisterContributor(&Conduct);
	const FString Text = Saves.Save(*State, FStorySaveWriteOptions());
	FStoryJournalState Restored(Content);
	FStoryConductService After(Restored);
	int32 RaisedAfterLoad = 0;
	After.OnAcknowledgementDue.AddLambda([&RaisedAfterLoad](const FStoryAcknowledgementDue&) { ++RaisedAfterLoad; });
	FStorySaveService Loads;
	Loads.RegisterContributor(&After);
	const FStorySaveLoadResult Loaded = Loads.Load(Restored, Text);
	TestTrue(FString::Printf(TEXT("loads: %s"), *Loaded.Message), Loaded.bOk && Loaded.Warnings.Num() == 0);
	After.SyncJournal();
	TestTrue(TEXT("one still waiting"), After.GetAwaitingDelivery().Num() == 1 && After.GetAwaitingDelivery()[0].ReactionId == FName(TEXT("ack.mercy.talk")));
	TestEqual(TEXT("a load raises nothing"), RaisedAfterLoad, 0);
	TestEqual(TEXT("the same acts"), After.NumActs(), Conduct.NumActs());

	// It belongs to that arrival: riding out drops it, and the next save has nothing to carry.
	After.EnterZone(FName(TEXT("valley")));
	TestEqual(TEXT("the moment passed"), After.GetAwaitingDelivery().Num(), 0);
	FStorySavePhysical Physical = Loads.GetCarried().Clone();
	After.SaveTo(Physical);
	TestFalse(TEXT("nothing carried"), Physical.Entities.HasEntity(FStoryConductService::SaveKey()));

	// A forged list points at nothing in the journal, so nothing plays.
	const TSharedRef<FJsonObject> Forged = MakeShared<FJsonObject>();
	Forged->SetNumberField(TEXT("v"), 1);
	Forged->SetArrayField(TEXT("ordinals"), TArray<TSharedPtr<FJsonValue>>{ MakeShared<FJsonValueNumber>(1), MakeShared<FJsonValueNumber>(99999) });
	Physical.Entities.WriteEntity(FStoryConductService::SaveKey(), Forged);
	After.LoadFrom(Physical);
	TestEqual(TEXT("a forged list is ignored"), After.GetAwaitingDelivery().Num(), 0);

	// A mission start raises its remark, and a restart forgets what no longer happened.
	After.RecordConduct(MakeInput(TEXT("assault"), TEXT("civilian"), TEXT("valley")));
	Restored.Mutate([](FStoryWorld& World) { World.StartMission(FName(TEXT("C1_02"))); });
	After.SyncJournal();
	TestEqual(TEXT("the companion's remark is raised"), RaisedAfterLoad, 1);
	const int32 ActsAtStart = After.NumActs();
	After.RecordConduct(MakeInput(TEXT("assault"), TEXT("civilian"), TEXT("valley")));
	After.EnterZone(Mercy);
	TestEqual(TEXT("Bea's tally is raised"), RaisedAfterLoad, 2);
	Restored.Mutate([](FStoryWorld& World) { World.FailMission(TEXT("protected_harmed")); });
	After.SyncJournal();
	TestEqual(TEXT("the act is gone"), After.NumActs(), ActsAtStart);
	TestTrue(TEXT("only the remark is left"), After.GetAwaitingDelivery().Num() == 1 && After.GetAwaitingDelivery()[0].Trigger == FName(TEXT("missionStart")));

	// Criterion 7's shape: a hundred acts in one transaction give the journal a hundred separate calls would.
	TArray<FStoryConductInput> Gunfight;
	Gunfight.Init(MakeInput(TEXT("kill"), TEXT("hostile"), TEXT("valley")), 100);
	const int32 BeforeFight = Restored.World().Journal().Num();
	const TArray<FStoryConductResult> Results = After.RecordConductBatch(Gunfight);
	TestEqual(TEXT("one event each"), Restored.World().Journal().Num(), BeforeFight + 100);
	TestTrue(TEXT("results by index"), Results.Num() == 100 && Results[99].ConductId == FName(*FString::Printf(TEXT("cd%d"), BeforeFight + 100)));
	return !HasAnyErrors();
}

#endif // WITH_DEV_AUTOMATION_TESTS
