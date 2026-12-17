// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-01 / US-NAR-02).
// TNWK.Story.Core.Beats: beat positions (M = 2i, M+ = 2i + 1, END = 2N) and played acknowledgements.

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "WorldState/StoryCampaign.h"
#include "WorldState/StoryContent.h"
#include "WorldState/StoryContentLoader.h"
#include "WorldState/StoryJournalState.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FTNWKStoryCoreBeatsTest,
	"TNWK.Story.Core.Beats",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FTNWKStoryCoreBeatsTest::RunTest(const FString& Parameters)
{
	const TSharedRef<FStoryContent> Loaded = MakeShared<FStoryContent>();
	TArray<FString> Errors;
	if (!FStoryContentLoader::LoadFromDirectory(FStoryContentLoader::DefaultDataDir(), *Loaded, Errors))
	{
		for (const FString& E : Errors) { AddError(E); }
		return false;
	}
	FStoryJournalState State(Loaded);
	const IStoryState& Story = State;

	// The bible's 36 required missions: P01 is 0, P01+ is 1, E04+ is 71, END is 72.
	TestEqual(TEXT("END is 2N"), Story.EndOrdinal(), 72);
	TestEqual(TEXT("P01"), Story.BeatPositionOrdinal(FName(TEXT("P01"))), 0);
	TestEqual(TEXT("P01+"), Story.BeatPositionOrdinal(FName(TEXT("P01+"))), 1);
	TestEqual(TEXT("C4_04"), Story.BeatPositionOrdinal(FName(TEXT("C4_04"))), 40);
	TestEqual(TEXT("E04+"), Story.BeatPositionOrdinal(FName(TEXT("E04+"))), 71);
	TestEqual(TEXT("END"), Story.BeatPositionOrdinal(FName(TEXT("END"))), 72);
	TestEqual(TEXT("companion missions have no position"), Story.BeatPositionOrdinal(FName(TEXT("A_ROSA_1"))), static_cast<int32>(INDEX_NONE));
	TestEqual(TEXT("NewGame"), Story.BeatOrdinal(NAME_None, EStoryBeatPhase::NewGame), -1);
	for (int32 Ordinal = 0; Ordinal <= Story.EndOrdinal(); ++Ordinal)
	{
		const FName Name = Story.BeatPositionName(Ordinal);
		TestEqual(FString::Printf(TEXT("position %d round-trips"), Ordinal), Story.BeatPositionOrdinal(Name), Ordinal);
		FStoryBeat Beat;
		if (Ordinal < Story.EndOrdinal())
		{
			TestTrue(TEXT("beat exists"), Story.BeatAtOrdinal(Ordinal, Beat));
			TestEqual(TEXT("beat ordinal agrees"), Story.BeatOrdinal(Beat.Mission, Beat.Phase), Ordinal);
		}
		else
		{
			TestFalse(TEXT("END is not a beat"), Story.BeatAtOrdinal(Ordinal, Beat));
		}
	}

	// Played acknowledgements: a robbery witnessed during C1_01 (as the golden save's fixture records one) is owed a
	// scene; arriving in Mercy plays it (reactions.json), and the list matches the journal's Acknowledged events.
	FString RunError;
	bool bRan = false;
	FStoryCampaignProfile ToC1_01;
	ToC1_01.Name = TEXT("default");
	ToC1_01.StopAfter = FName(TEXT("P02"));
	State.Mutate([&](FStoryWorld& World)
	{
		bRan = FStoryCampaign::Run(World, ToC1_01, [](FName) {}, RunError) && World.StartMission(FName(TEXT("C1_01"))).bOk;
		FStoryConductInput Rob;
		Rob.Act = FName(TEXT("kill"));
		Rob.VictimClass = FName(TEXT("security"));
		Rob.Zone = FName(TEXT("valley"));
		Rob.Witnesses = { FName(TEXT("nell")) };
		Rob.Identified = FName(TEXT("description"));
		bRan &= World.RecordConduct(Rob).bOk;
		TestEqual(TEXT("one act owed a scene"), World.PendingAcks().Num(), 1);
		bRan &= World.AbandonMission().bOk == false; // required missions cannot be abandoned
		bRan &= World.EnterZone(FName(TEXT("mercy"))).bOk;
	});
	TestTrue(FString::Printf(TEXT("story ran %s"), *RunError), bRan);
	TArray<FStoryAcknowledgement> Played;
	Story.GetPlayedAcknowledgements(Played);
	TestTrue(TEXT("arriving in Mercy played a scene"), Played.Num() > 0);
	TestEqual(TEXT("nothing is still owed"), Story.PendingAcks().Num(), 0);
	int32 Journaled = 0;
	for (const FStoryEvent& E : State.World().Journal())
	{
		Journaled += E.Type == EStoryEventType::Acknowledged ? 1 : 0;
	}
	TestEqual(TEXT("every Acknowledged event is listed"), Played.Num(), Journaled);
	for (int32 I = 1; I < Played.Num(); ++I)
	{
		TestTrue(TEXT("oldest first"), Played[I - 1].Ordinal < Played[I].Ordinal);
	}
	for (const FStoryAcknowledgement& A : Played)
	{
		for (const FName Item : A.Items)
		{
			TestTrue(FString::Printf(TEXT("%s is acknowledged"), *Item.ToString()), Story.IsAcknowledged(Item));
		}
	}
	TestFalse(TEXT("unknown conduct id is not acknowledged"), Story.IsAcknowledged(FName(TEXT("cd0"))));
	return !HasAnyErrors();
}

#endif // WITH_DEV_AUTOMATION_TESTS
