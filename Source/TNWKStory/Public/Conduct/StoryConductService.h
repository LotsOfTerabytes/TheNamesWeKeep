// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-05, conduct, D-WS-05).
// FStoryConductService: the one way an act of violence or crime reaches the journal, and the one place to ask what
// people know about it and who still has to say something. Plain C++ over FStoryJournalState, so tests need no game
// instance; UTNWKConductSubsystem owns the game's instance.
//
// What happens to an act:
//   1. Combat (US-GPL-02), AI perception (US-AI-02) or a mission reports it, with the witnesses it reached.
//   2. The report is checked against the content, then journaled. The rulebook's consequences (warrants, harms,
//      trust, whether somebody must answer it) are derived from the journal, never stored.
//   3. At the next trigger (arriving in Mercy, a required mission starting) the core picks the authored
//      acknowledgements, exactly as world.js:_trigger does, and OnAcknowledgementDue asks a scene to show them.
//   4. The scene calls MarkDelivered. Until then the acknowledgement is awaiting delivery, and a save made in
//      between still knows. It must play during that arrival: leaving for another zone drops it.
//
// Game thread only. Nothing here ticks.

#pragma once

#include "CoreMinimal.h"
#include "Conduct/StoryConductTypes.h"
#include "Containers/ArrayView.h"
#include "Delegates/Delegate.h"
#include "Save/StorySaveTypes.h"

class FStoryJournalState;
struct FStoryReactionDef;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnStoryAcknowledgementDue, const FStoryAcknowledgementDue& /*Due*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnStoryProtectedHarmed, const FStoryProtectedHarm& /*Harm*/);

/** The narrow write interface for combat and AI witnesses, behind the mission runtime's recordConduct. */
class TNWKSTORY_API IConductSink
{
public:
	virtual ~IConductSink() = default;

	/** Reports an act with everyone near it; folds the observers into witnesses first. */
	virtual FStoryConductResult ReportConduct(const FStoryConductReport& Report) = 0;
	/** world.js:recordConduct, with zone, identification and witness ids checked as well. */
	virtual FStoryConductResult RecordConduct(const FStoryConductInput& Input) = 0;
};

class TNWKSTORY_API FStoryConductService final : public IConductSink, public ISaveContributor
{
public:
	/** The save entity holding acknowledgements whose scene has not played yet. */
	static const TCHAR* SaveKey() { return TEXT("conduct.awaiting"); }

	/** State must outlive this service. */
	explicit FStoryConductService(FStoryJournalState& InState);

	FStoryConductService(const FStoryConductService&) = delete;
	FStoryConductService& operator=(const FStoryConductService&) = delete;

	// ---- writes ----

	virtual FStoryConductResult ReportConduct(const FStoryConductReport& Report) override;
	virtual FStoryConductResult RecordConduct(const FStoryConductInput& Input) override;

	/** Many acts in one frame (a gunfight): one journal transaction. Results match Inputs by index. */
	TArray<FStoryConductResult> RecordConductBatch(TConstArrayView<FStoryConductInput> Inputs);

	/**
	 * world.js:enterZone: the player has arrived. Reveals pending object variants and plays the owed
	 * acknowledgements. Called from world-streaming's zone volumes, or through the mission runtime.
	 */
	FStoryCallResult EnterZone(FName Zone);

	/**
	 * Catches up with journal events other callers wrote (a mission start plays acknowledgements too) and raises
	 * OnAcknowledgementDue for new ones. After a restart or a load it forgets what no longer happened. Cheap when
	 * nothing changed; safe to call at any time.
	 */
	void SyncJournal();

	// ---- what happened, and who knows ----

	bool GetAct(FName ConductId, FStoryConductView& Out) const;
	/** Every recorded act, oldest first. */
	void GetActs(TArray<FStoryConductView>& Out) const;
	int32 NumActs() const;

	/** Whether a person saw an act, heard of it, or knows nothing of it. Word reaches only the people Amos has to live with. */
	EStoryConductAwareness AwarenessOf(FName Person, FName ConductId) const;
	/** The acts this person saw or heard of, oldest first. Empty when they have nothing to bring up. */
	void GetActsKnownTo(FName Person, TArray<FStoryConductView>& Out) const;
	/** True if this person saw at least one act that somebody has to answer. */
	bool HasWitnessedSeriousAct(FName Person) const;

	// ---- who still has to say something ----

	bool IsAnythingOwed() const;
	/** Acts nobody has answered, worst first, each with who would answer it at each trigger as things stand now. */
	void GetOwed(TArray<FStoryOwedAcknowledgement>& Out) const;
	/** What arriving in a zone would play now. Changes nothing. */
	void PreviewArrival(FName Zone, TArray<FStoryExpectedAcknowledgement>& Out) const;
	/** What starting a required mission would play now. Changes nothing. */
	void PreviewMissionStart(TArray<FStoryExpectedAcknowledgement>& Out) const;
	/** True if this person would be the one to speak at some trigger. */
	bool OwesWords(FName Person) const;

	/** The person behind a reaction id ("ack.nell.names_it" is nell); None when it belongs to a group. */
	FName SpeakerOf(FName ReactionId) const;

	// ---- showing them ----

	/** Acknowledgements journaled but not yet shown, oldest first. Read this after a load: they are not raised again. */
	const TArray<FStoryAcknowledgementDue>& GetAwaitingDelivery() const { return Awaiting; }
	/** A scene, a line or a resident's behaviour has shown it. False if it was not waiting. */
	bool MarkDelivered(int32 Ordinal);

	/** Raised once per acknowledgement, in order, after the journal is up to date. */
	FOnStoryAcknowledgementDue OnAcknowledgementDue;
	/** Raised for an attack on a protected person. Free roam's listener returns to the last-safe save under cover. */
	FOnStoryProtectedHarmed OnProtectedHarmed;

	// ---- ISaveContributor ----

	virtual FString GetSaveContributorName() const override { return TEXT("conduct"); }
	virtual void SaveTo(FStorySavePhysical& Physical) override;
	virtual void LoadFrom(const FStorySavePhysical& Physical) override;

#if !UE_BUILD_SHIPPING
	/** Every act, who saw it, and who owes words, one per line. Development builds only. */
	FString DebugDump() const;
#endif

private:
	/** Fills Refusal and Message and returns false for a report that must not reach the journal. */
	bool Validate(const FStoryConductInput& Input, FStoryConductResult& Out) const;
	static FStoryConductResult Write(FStoryWorld& World, const FStoryConductInput& Input);
	void Preview(FName Trigger, TArray<FStoryExpectedAcknowledgement>& Out) const;
	const FStoryReactionDef* FindReaction(FName ReactionId) const;
	FStoryConductView MakeView(const FStoryConductItem& Item) const;
	EStoryConductAwareness Awareness(FName Person, const FStoryConductItem& Item) const;
	FStoryAcknowledgementDue MakeDue(const FStoryEvent& Event) const;
	/** Accepts the journal as it stands without raising anything, dropping awaiting entries it no longer holds. */
	void Rebase();
	void NoteJournal();

	FStoryJournalState& State;
	TArray<FStoryAcknowledgementDue> Awaiting;

	/** Where the last sync left off. Appends move length and revision together; anything else moves only revision. */
	const FStoryWorld* SeenWorld = nullptr;
	int32 SeenLength = 0;
	uint64 SeenRevision = 0;
};
