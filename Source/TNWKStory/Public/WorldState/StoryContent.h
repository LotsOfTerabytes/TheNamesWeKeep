// The Names We Keep: unofficial fan concept. World-state core (US-NAR-02).
// FStoryContent: immutable, indexed story content, the C++ form of content.js:indexContent.
// Filled by a loader (FStoryContentLoader reads world-state/data JSON today; US-TLS-01's data assets later),
// then Index() builds the lookups. Nothing in the model can set a fact: facts carry literal values only.

#pragma once

#include "CoreMinimal.h"
#include "WorldState/StoryCoreTypes.h"
#include "WorldState/StoryCondition.h"

struct TNWKSTORY_API FStoryPerson
{
	FName Id;
	FString Name;
	FName Protection; // player | principal | resident | none
};

struct TNWKSTORY_API FStoryZone
{
	FName Id;
	FString Name;
	FName Jurisdiction; // county | none
};

struct TNWKSTORY_API FStoryFactDef
{
	FName Id;
	FString Statement;
	FStoryCoreValue Value;
	bool bCanon = false;
	FName EstablishedBy; // mission id, or "canon"
	TArray<FName> KnownAtStart;
	TArray<FName> KnownBy;
};

struct TNWKSTORY_API FStoryStage
{
	FName Id;
	FString Objective;
	bool bCheckpoint = false;
};

struct TNWKSTORY_API FStoryApproach
{
	FName Id;
	FString Label;
};

struct TNWKSTORY_API FStoryChoiceDef
{
	FName Id; // the flag
	FString Prompt;
	TArray<FStoryCoreValue> Options; // strings or booleans
	FName Presentation;
	bool bMulti = false;
	FName MaxFromFlag;
};

/** A ledger entry as authored (common.schema.json ledgerEntry) or reported by gameplay. */
struct TNWKSTORY_API FStoryLedgerSpec
{
	FName Track;
	FName Kind;
	int32 Amount = 0;
	FName Person; // None when absent
	FName Harm;   // None when absent
};

struct TNWKSTORY_API FStoryFundSpec
{
	FName Kind;
	int32 Amount = 0;
	bool bLegitimate = false;
};

enum class EStoryEffectTrigger : uint8
{
	Start,
	Complete,
	Flag
};

struct TNWKSTORY_API FStoryEffect
{
	EStoryEffectTrigger On = EStoryEffectTrigger::Start;
	FName Flag;
	FStoryCoreValue Eq;
	TArray<FStoryLedgerSpec> Ledger;
	TArray<FStoryFundSpec> Fund;
};

struct TNWKSTORY_API FStoryReveal
{
	FName Fact;
	TArray<FName> To;
};

struct TNWKSTORY_API FStoryMissionDef
{
	FName Id;
	FString Title;
	FName Chapter;
	bool bRequired = false;
	FName Playable; // amos | nell | any
	FName Detail;
	TArray<FName> Prerequisites;
	int32 WindowEarliest = FStoryDay::None;
	int32 WindowLatest = FStoryDay::None;
	FName Zone;
	FString Place;
	TArray<FName> Companions;
	TArray<FStoryStage> Stages;
	TArray<FStoryApproach> Approaches;
	TArray<FStoryChoiceDef> Choices;
	TArray<FStoryEffect> Effects;
	TArray<FName> Establishes;
	TArray<FStoryReveal> Reveals;
	int32 AcknowledgesOwnConductMaxSeverity = INDEX_NONE; // INDEX_NONE when absent
	TArray<FName> FailureConditions;
	FName RestartFrom;
	FString RelationshipBeat;
	TArray<FName> NextConsequenceObjects;
	FString NextConsequenceNote;
	EStoryFreeRoam FreeRoamAfter = EStoryFreeRoam::Open;
	bool bContinuous = false;
	bool bWarnBefore = false;
	int32 AdvanceOnComplete = FStoryDay::None;

	/** The approach flag, `<mission lower>.approach`; None when the mission has no approaches. */
	FName ApproachFlag;
};

struct TNWKSTORY_API FStoryTrackDef
{
	FName Id;
	bool bPersonScope = false;
	TArray<FName> People;
	FString Description;
	TArray<FName> AcceptedKinds;
	bool bHarmRequired = false;
	bool bSubtractOutstandingConductHarm = false;
	TMap<FName, int32> CapPerChapter;
	int32 Mid = 0;
	int32 High = 0;
};

struct TNWKSTORY_API FStoryFundDef
{
	FString Description;
	int32 OpeningBalance = 0;
	bool bOpeningLegitimate = false;
	TArray<FName> Kinds;
	int32 Mid = 0;
	int32 High = 0;
	int32 JarLow = 0;
	int32 JarHalf = 0;
};

struct TNWKSTORY_API FStoryHarmDef
{
	FName Id;
	FName Claimant;
	int32 Value = 0;
	bool bCanon = false;
	FName ActiveFrom; // mission id or "canon"
	FString Note;
};

struct TNWKSTORY_API FStorySeason
{
	FName Id;
	TArray<int32> Months;
};

struct TNWKSTORY_API FStoryChapterDef
{
	FName Id;
	FString Title;
	int32 WindowEarliest = FStoryDay::None;
	int32 WindowLatest = FStoryDay::None;
	TArray<FName> Weather;
};

struct TNWKSTORY_API FStoryPromiseDef
{
	FName Id;
	FString Description;
	FName MadeIn;
	int32 DueDate = FStoryDay::None;
	FName EvaluatedAt;
	FName Flag;
	FString OnTime;
	FString Late;
};

struct TNWKSTORY_API FStoryCalendarDef
{
	int32 StartDate = FStoryDay::None;
	TArray<FStorySeason> Seasons;
	TArray<FStoryChapterDef> Chapters;
	TArray<FStoryPromiseDef> Promises;
};

struct TNWKSTORY_API FStoryConductRules
{
	TArray<FName> Acts;
	TArray<FName> VictimClasses;
	TArray<FName> ProtectedClasses;
	/** Severity[act][class]. */
	TMap<FName, TMap<FName, int32>> Severity;
	TArray<FName> HarmClasses;
	TMap<FName, int32> HarmValue;
	int32 AckThreshold = 2;

	int32 WarrantMinSeverity = 1;
	TArray<FName> WarrantIdentified;
	bool bWarrantRequiresWitness = true;
	TArray<FName> WarrantJurisdictions;
	TArray<FName> WarrantExcludeClasses;

	int32 WitnessTrustFromSeverity = 2;
	int32 WitnessTrustOffset = 1;
	TMap<FName, TArray<FName>> WitnessTrustExempt;

	int32 GossipMinSeverity = 3;
	TArray<FName> GossipIdentified;
	int32 GossipAmount = -1;

	FName RestartInMission;
	FName RestartFreeRoam;
};

struct TNWKSTORY_API FStoryReactionDef
{
	FName Id;
	FName Trigger; // "zone:<id>" or "missionStart"
	int32 MinSeverity = 0;
	FName WitnessedBy;
	FTNWKConditionTree When; // empty when absent
	bool bConsumesAll = false;
	int32 Priority = 0;
	bool bFallback = false;
	FString Scene;
};

enum class EStoryFreezeTermKind : uint8
{
	Const,
	Band,
	Flag,
	ConductInMission
};

struct TNWKSTORY_API FStoryFreezeTerm
{
	EStoryFreezeTermKind Kind = EStoryFreezeTermKind::Const;
	int32 Const = 0;
	FName Track;            // Band ("fund" allowed)
	FName Person;           // Band, trust only
	int32 BandPoints[3] = { 0, 0, 0 }; // low, mid, high
	FName Flag;             // Flag
	TMap<FString, int32> FlagPoints; // keyed by String(value)
	FName Mission;          // ConductInMission
	TArray<FName> Classes;
	int32 MinSeverity = 0;
	int32 Points = 0;
};

struct TNWKSTORY_API FStoryFreezeThreshold
{
	bool bHasMin = false;
	int32 Min = 0;
	FStoryCoreValue Value;
};

struct TNWKSTORY_API FStoryFreezeDef
{
	FName Flag;
	FName AtMission;
	bool bAtComplete = false; // false: on start
	FString Description;
	TArray<FStoryFreezeTerm> Score;
	TArray<FStoryFreezeThreshold> Thresholds;
};

struct TNWKSTORY_API FStoryArcDef
{
	FName Id;
	FString Title;
	TArray<FName> Missions;
	FName ExpiresBefore;
	FString Payoff;
};

struct TNWKSTORY_API FStoryVariantDef
{
	FName Id;
	FString Asset;
	FTNWKConditionTree When; // empty for the last, default variant
};

struct TNWKSTORY_API FStoryObjectDef
{
	FName Id;
	FName Zone;
	bool bRevealNextEntry = false; // false: "scene"
	FName Kind;
	FString Description;
	TArray<FName> Bindings;
	TArray<FStoryVariantDef> Variants;
};

enum class EStoryFlagKind : uint8
{
	Choice,
	Approach,
	Freeze,
	Promise
};

/** Every flag and where it comes from (content.js:indexContent's c.flags). */
struct TNWKSTORY_API FStoryFlagDef
{
	FName Id;
	EStoryFlagKind Kind = EStoryFlagKind::Choice;
	FName Source; // mission id
	TArray<FStoryCoreValue> Options;
	bool bMulti = false;
	FName MaxFromFlag;
};

/** The ten named values in rules.js:VALUES. */
enum class EStoryValueName : uint8
{
	FundBalance,
	FundLegitimateIncome,
	WarrantsCount,
	HarmOutstanding,
	RestitutionScore,
	ReadinessScore,
	EvidenceScore,
	ReadinessSeats,
	ReadinessFoodDays,
	ReadinessRoutes,
	Count
};

/**
 * All story content. Fill the arrays (a loader does this), then call Index() once; after that the
 * object is treated as immutable and may be shared between worlds and threads.
 */
class TNWKSTORY_API FStoryContent
{
public:
	FString Version;
	TMap<FName, FName> MissionAliases;
	TMap<FName, FName> FlagAliases;
	TArray<FStoryPerson> People;
	TMap<FName, TArray<FName>> Groups;
	TArray<FStoryZone> Zones;
	TArray<FStoryFactDef> Facts;
	TArray<FStoryMissionDef> Missions;
	TArray<FStoryTrackDef> Tracks;
	FStoryFundDef Fund;
	TArray<FStoryHarmDef> Harms;
	TArray<FName> Claimants;
	FStoryCalendarDef Calendar;
	FStoryConductRules Conduct;
	TArray<FStoryReactionDef> Reactions;
	TArray<FStoryFreezeDef> Freezes;
	TArray<FStoryArcDef> Arcs;
	TArray<FStoryObjectDef> Objects;

	/** Builds the lookups, the flag table and the earliest-start dates. Returns false and lists problems on error. */
	bool Index(TArray<FString>& OutErrors);
	bool IsIndexed() const { return bIndexed; }

	// ---- lookups (valid after Index) ----
	const FStoryPerson* FindPerson(FName Id) const;
	const FStoryZone* FindZone(FName Id) const;
	const FStoryFactDef* FindFact(FName Id) const;
	int32 FactIndex(FName Id) const;
	const FStoryMissionDef* FindMission(FName Id) const;
	int32 MissionIndex(FName Id) const;
	const FStoryTrackDef* FindTrack(FName Id) const;
	const FStoryHarmDef* FindHarm(FName Id) const;
	const FStoryArcDef* FindArc(FName Id) const;
	const FStoryObjectDef* FindObject(FName Id) const;
	const FStoryFlagDef* FindFlag(FName Id) const;
	const TArray<FStoryFlagDef>& FlagDefs() const { return FlagList; }

	/** The trust track's people, in data order. */
	const TArray<FName>& TrustPeople() const { return TrustPeopleCache; }

	/** groups[k] or [k], tested for membership (rules.js:expand). */
	bool ExpandContains(const TArray<FName>& List, FName Knower) const;

	/** checkCampaign's earliest start per mission (prerequisites included); used by the play-order helper. */
	int32 EarliestStart(FName MissionId) const;

	/** Mission ids whose flag effects fire on this flag (missions in data order). */
	const TArray<int32>* MissionsWithFlagEffects(FName Flag) const;

	static FName ValueFName(EStoryValueName Value);
	static bool ParseValueName(FName Name, EStoryValueName& Out);

	static const FName Canon;
	static const FName TrustTrack;
	static const FName RestitutionTrack;
	static const FName ReadinessTrack;
	static const FName EvidenceTrack;
	static const FName FundTrack;

private:
	bool bIndexed = false;
	TMap<FName, int32> PersonIndex;
	TMap<FName, int32> ZoneIndex;
	TMap<FName, int32> FactIndexMap;
	TMap<FName, int32> MissionIndexMap;
	TMap<FName, int32> TrackIndex;
	TMap<FName, int32> HarmIndex;
	TMap<FName, int32> ArcIndex;
	TMap<FName, int32> ObjectIndex;
	TArray<FStoryFlagDef> FlagList;
	TMap<FName, int32> FlagIndex;
	TArray<FName> TrustPeopleCache;
	TMap<FName, int32> EarliestStartMap;
	TMap<FName, TArray<int32>> FlagEffectMissions;
};
