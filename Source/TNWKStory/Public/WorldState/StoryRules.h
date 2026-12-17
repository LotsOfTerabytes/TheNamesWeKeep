// The Names We Keep: unofficial fan concept. World-state core (US-NAR-02).
// FStoryRules: read-only questions about a projected state, a port of rules.js and conduct.js.
// Nothing here can change state. Each function names its Node origin.

#pragma once

#include "CoreMinimal.h"
#include "WorldState/StoryCoreTypes.h"
#include "WorldState/StoryCondition.h"
#include "WorldState/StoryContent.h"
#include "WorldState/StoryProjection.h"

struct TNWKSTORY_API FStoryRules
{
	// ---- facts and knowledge ----

	/** rules.js:facts. True if the fact holds now: canon, or its owning mission is complete. */
	static bool HasFact(const FStoryContent& C, const FStoryProjection& S, FName Fact);

	/** The fact's literal value if it holds; unset otherwise. */
	static FStoryCoreValue FactValue(const FStoryContent& C, const FStoryProjection& S, FName Fact);

	/** Every fact that holds, in content order. */
	static void Facts(const FStoryContent& C, const FStoryProjection& S, TArray<TPair<FName, FStoryCoreValue>>& Out);

	/** rules.js:knows. Knower is a person id, "player" or a group id. */
	static bool Knows(const FStoryContent& C, const FStoryProjection& S, FName Knower, FName Fact);

	// ---- missions, calendar, protagonist ----

	/** rules.js:missionStatus. */
	static EStoryMissionStatus MissionStatus(const FStoryContent& C, const FStoryProjection& S, FName Mission);

	/** rules.js:chapterForDate. */
	static FName ChapterForDate(const FStoryContent& C, int32 Date);

	/** Season from calendar.json's months for the date; None if no season lists the month. */
	static FName SeasonForDate(const FStoryContent& C, int32 Date);

	/** rules.js:protagonist: "amos" or "nell". */
	static FName Protagonist(const FStoryContent& C, const FStoryProjection& S);

	/** rules.js:ceiling: the latest date free roam may reach. Exclude may be None. */
	static int32 Ceiling(const FStoryContent& C, const FStoryProjection& S, FName Exclude = NAME_None);

	// ---- tracks, harms and values ----

	/** rules.js:harmsActive, authored harms in content order then conduct harms in journal order. */
	static const TArray<FStoryActiveHarm>& HarmsActive(const FStoryContent& C, const FStoryProjection& S);
	static const FStoryActiveHarm* FindActiveHarm(const FStoryContent& C, const FStoryProjection& S, FName Harm);

	/** rules.js:score. Track may be "fund". Person is used by trust only. */
	static int32 Score(const FStoryContent& C, const FStoryProjection& S, FName Track, FName Person = NAME_None);

	/** rules.js:band. */
	static EStoryCoreBand Band(const FStoryContent& C, const FStoryProjection& S, FName Track, FName Person = NAME_None);

	/** rules.js:value. */
	static int32 Value(const FStoryContent& C, const FStoryProjection& S, EStoryValueName Name);

	// ---- conditions and freezes ----

	/** rules.js:evalCond over a flat tree. An empty tree is true. */
	static bool EvalCond(const FStoryContent& C, const FStoryProjection& S, const FTNWKConditionTree& Tree);

	/**
	 * content.js:checkCondition: every fact, knower, flag value, mission, band and value a condition names
	 * must exist, so a typo fails at compile time instead of reading false forever. Appends one line per problem.
	 */
	static void CheckCondition(const FStoryContent& C, const FTNWKConditionTree& Tree, TArray<FString>& OutErrors);

	/** rules.js:evalFreeze. */
	static FStoryCoreValue EvalFreeze(const FStoryContent& C, const FStoryProjection& S, const FStoryFreezeDef& Freeze);

	// ---- conduct ----

	/** conduct.js:classify: a known protected person's protection, else the reported class. */
	static FName Classify(const FStoryContent& C, FName VictimId, FName VictimClass);

	/** conduct.js:assess. Deliberately never reads Record.Mission. */
	static FStoryConductAssessment Assess(const FStoryContent& C, const FStoryConductRecord& Record);

	/** rules.js:acknowledged. */
	static bool Acknowledged(const FStoryContent& C, const FStoryProjection& S, const FStoryConductItem& Item);

	/** rules.js:pendingAcks: indices into S.Conduct, worst first, then oldest first. */
	static TArray<int32> PendingAcks(const FStoryContent& C, const FStoryProjection& S);

private:
	static bool EvalNode(const FStoryContent& C, const FStoryProjection& S, const FTNWKConditionTree& Tree, int32 Index);
	static const TMap<FName, int32>& RestitutionPaid(const FStoryContent& C, const FStoryProjection& S);
	static int32 OutstandingConductHarm(const FStoryContent& C, const FStoryProjection& S);
	static int32 SumKind(const FStoryProjection& S, FName Track, FName Kind);
	static const TArray<bool>& FactTable(const FStoryContent& C, const FStoryProjection& S);
};
