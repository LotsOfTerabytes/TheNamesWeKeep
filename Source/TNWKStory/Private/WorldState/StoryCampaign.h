// The Names We Keep: unofficial fan concept. World-state core (US-NAR-02).
// C++ port of world-state/test/helpers.js: the play order and the three campaign profiles (generous,
// middling, careless). Development only (parity test and debug beat picker); compiled out of Shipping.

#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "WorldState/StoryContent.h"
#include "WorldState/StoryCoreTypes.h"

class FStoryContent;
class FStoryWorld;

struct FStoryCampaignProfile
{
	FString Name;
	/** Companion missions to play whenever they can start, in this order (helpers.js:runCampaign opts.arcs). */
	TArray<FName> Arcs;
	/** Overrides of helpers.js:DEFAULT_CHOICES. The string "max" fills a multi choice up to its limit. */
	TMap<FName, FStoryCoreValue> Choices;
	/** Overrides of helpers.js:DEFAULT_APPROACHES. */
	TMap<FName, FName> Approaches;
	/** helpers.js `before` hooks that advance free-roam days before a mission (careless: C1_04, 30 days). */
	TMap<FName, int32> AdvanceDaysBefore;
	/** Fund entries added just before a mission starts (export-beats.js: qa.c4_04.low_fund). */
	TMap<FName, FStoryFundSpec> FundBefore;
	/** Stop after this required mission (helpers.js opts.stopAfter); None plays to the end. */
	FName StopAfter;
	/** Stop before this required mission, after its `before` hook (debug beat picker, phase Running). */
	FName StopBefore;
};

struct FStoryCampaign
{
	/** helpers.js:playOrder: required missions by earliest possible start, then prerequisites. */
	static TArray<FName> PlayOrder(const FStoryContent& Content);

	/** helpers.js:PROFILES. */
	static FStoryCampaignProfile Generous();
	static FStoryCampaignProfile Middling();
	static FStoryCampaignProfile Careless();

	/**
	 * A profile by name: "generous", "middling", "careless", or the QA fixture "qa.c4_04.low_fund" (careless with
	 * $25 of supplies bought before C4_04, so the fund jar reads low). False for any other name.
	 */
	static bool ProfileByName(const FString& Name, FStoryCampaignProfile& Out);

	/** helpers.js:playOne. Returns false with the first failing call's error. */
	static bool PlayOne(FStoryWorld& World, FName MissionId, const FStoryCampaignProfile& Profile, FString& OutError);

	/**
	 * helpers.js:runCampaign on a world that holds a new game. BeforeMission runs before each required
	 * mission, ahead of the profile's own before hook, as world-state/tools/make-parity-fixture.js does.
	 */
	static bool Run(FStoryWorld& World, const FStoryCampaignProfile& Profile, TFunctionRef<void(FName)> BeforeMission, FString& OutError);
};

#endif // !UE_BUILD_SHIPPING
