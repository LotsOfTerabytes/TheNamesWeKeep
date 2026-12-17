// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-02).
// FStoryJournalState: IStoryState answered by the C++ world-state core (FStoryWorld). Owns the world;
// every change goes through Mutate or Replace so the events fire in the contract's order.

#pragma once

#include "CoreMinimal.h"
#include "Templates/Function.h"
#include "Templates/UniquePtr.h"
#include "WorldState/StoryState.h"
#include "WorldState/StoryWorld.h"

class TNWKSTORY_API FStoryJournalState final : public IStoryState
{
public:
	/** Starts a new game over the content. */
	explicit FStoryJournalState(TSharedRef<const FStoryContent> InContent);

	const FStoryWorld& World() const { return *WorldPtr; }

	/**
	 * The write path for the mission runtime (US-NAR-04): runs Fn on the world (StartMission, Choose ...),
	 * then fires OnDateChanged, OnOutcomeSet and OnBeatChanged for what changed.
	 */
	void Mutate(TFunctionRef<void(FStoryWorld&)> Fn);

	/** Swaps in another world (a loaded save, a debug beat), firing events for the difference. */
	void Replace(FStoryWorld&& NewWorld);

	/** The beat of any world, by US-NAR-01's definition. */
	static FStoryBeat BeatOf(const FStoryWorld& InWorld);

	/** Every beat in bible order: NewGame, then Running and After for each required mission. */
	static TArray<FStoryBeat> AllBeats(const FStoryContent& InContent);

#if !UE_BUILD_SHIPPING
	/**
	 * Debug beat picker: replays a profile ("generous", "middling" or "careless", from world-state/test/helpers.js)
	 * to the beat, with optional overrides of player choices. Outcomes that freeze from play (injuries, Mercy's
	 * fate) cannot be overridden; pick the profile that reaches them. Fails, changing nothing, on any refusal.
	 */
	bool DebugSetBeat(FName Mission, EStoryBeatPhase Phase, const FString& Profile,
		const TMap<FName, FStoryCoreValue>& ChoiceOverrides, FString& OutError);
#endif

	// IStoryState
	virtual FStoryBeat CurrentBeat() const override { return BeatOf(*WorldPtr); }
	virtual int32 StoryDate() const override { return WorldPtr->Date(); }
	virtual FName Chapter() const override { return WorldPtr->Chapter(); }
	virtual FName Season() const override { return WorldPtr->Season(); }
	virtual FName Protagonist() const override { return WorldPtr->Protagonist(); }
	virtual TOptional<FStoryCoreValue> Fact(FName Key) const override;
	virtual TOptional<FStoryCoreValue> Outcome(FName Key) const override;
	virtual bool Knows(FName Knower, FName FactKey) const override { return WorldPtr->Knows(Knower, FactKey); }
	virtual const FStoryVariantDef* Resolve(FName ObjectId) const override { return WorldPtr->Resolve(ObjectId); }
	virtual EStoryCoreBand Band(FName Track, FName Person = NAME_None) const override { return WorldPtr->Band(Track, Person); }
	virtual TOptional<int32> Value(FName Name) const override;
	virtual EStoryFreeRoam FreeRoam() const override { return WorldPtr->State().FreeRoam; }
	virtual TArray<FName> AvailableMissions() const override { return WorldPtr->Available(); }
	virtual TArray<FString> WhyNotStart(FName MissionId) const override { return WorldPtr->WhyNotStart(MissionId); }
	virtual TArray<FName> ExpiringArcs(FName BeforeMission) const override;
	virtual TArray<FName> PendingAcks() const override { return WorldPtr->PendingAcks(); }
	virtual void GetPlayedAcknowledgements(TArray<FStoryAcknowledgement>& Out) const override;
	virtual bool IsAcknowledged(FName ConductId) const override;
	virtual int32 BeatOrdinal(FName MissionId, EStoryBeatPhase Phase) const override;
	virtual int32 BeatPositionOrdinal(FName Position) const override;
	virtual int32 EndOrdinal() const override { return 2 * RequiredOrder.Num(); }
	virtual bool BeatAtOrdinal(int32 Ordinal, FStoryBeat& Out) const override;
	virtual FName BeatPositionName(int32 Ordinal) const override;
	virtual bool GetMission(FName MissionId, FStoryMissionView& Out) const override;
	virtual FStoryConditionHandle CompileCondition(const FString& ConditionJson, FString* OutError = nullptr) const override;
	virtual FStoryConditionHandle CompileConditionTree(const FTNWKConditionTree& Tree, FString* OutError = nullptr) const override;
	virtual bool EvaluateCondition(FStoryConditionHandle Handle) const override;
	virtual bool EvaluateConditionTree(const FTNWKConditionTree& Tree) const override { return WorldPtr->Check(Tree); }
	virtual FOnStoryDateChanged& OnDateChanged() override { return DateChanged; }
	virtual FOnStoryOutcomeSet& OnOutcomeSet() override { return OutcomeSet; }
	virtual FOnStoryBeatChanged& OnBeatChanged() override { return BeatChanged; }

private:
	struct FSnapshot
	{
		FStoryBeat Beat;
		int32 Date = FStoryDay::None;
		TMap<FName, FStoryCoreValue> Flags;
	};

	FSnapshot Take() const;
	void Publish(const FSnapshot& Before);

	TSharedRef<const FStoryContent> Content;
	TUniquePtr<FStoryWorld> WorldPtr;
	FOnStoryDateChanged DateChanged;
	FOnStoryOutcomeSet OutcomeSet;
	FOnStoryBeatChanged BeatChanged;

	/** Required missions in bible order, and each one's index. */
	TArray<FName> RequiredOrder;
	TMap<FName, int32> RequiredIndex;

	/** Compiled conditions. Content never changes under a state object, so handles outlive Replace. */
	mutable TArray<FTNWKConditionTree> CompiledConditions;
	mutable TMap<FString, int32> CompiledByText;
};
