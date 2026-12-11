// The Names We Keep: unofficial fan concept. World-state core (US-NAR-02).
// Port of content.js:indexContent and the earliest-start pass of content.js:checkCampaign.
// The rest of checkCampaign stays in Node: the validator gates every import (US-TLS-01).

#include "WorldState/StoryContent.h"

const FName FStoryContent::Canon(TEXT("canon"));
const FName FStoryContent::TrustTrack(TEXT("trust"));
const FName FStoryContent::RestitutionTrack(TEXT("restitution"));
const FName FStoryContent::ReadinessTrack(TEXT("readiness"));
const FName FStoryContent::EvidenceTrack(TEXT("evidence"));
const FName FStoryContent::FundTrack(TEXT("fund"));

namespace StoryContentPrivate
{
	template <typename T>
	static void BuildIndex(const TArray<T>& Items, TMap<FName, int32>& Out, const TCHAR* Label, TArray<FString>& Errors)
	{
		Out.Reset();
		Out.Reserve(Items.Num());
		for (int32 I = 0; I < Items.Num(); ++I)
		{
			if (Out.Contains(Items[I].Id))
			{
				Errors.Add(FString::Printf(TEXT("duplicate %s '%s'"), Label, *Items[I].Id.ToString()));
				continue;
			}
			Out.Add(Items[I].Id, I);
		}
	}

	static const TCHAR* GValueNames[] = {
		TEXT("fund.balance"),
		TEXT("fund.legitimate_income"),
		TEXT("warrants.count"),
		TEXT("harm.outstanding"),
		TEXT("restitution.score"),
		TEXT("readiness.score"),
		TEXT("evidence.score"),
		TEXT("readiness.seats"),
		TEXT("readiness.food_days"),
		TEXT("readiness.routes")
	};
	static_assert(UE_ARRAY_COUNT(GValueNames) == static_cast<int32>(EStoryValueName::Count), "value names out of step");
}

FName FStoryContent::ValueFName(EStoryValueName Value)
{
	static const TArray<FName> Names = []()
	{
		TArray<FName> Out;
		for (const TCHAR* Name : StoryContentPrivate::GValueNames)
		{
			Out.Add(FName(Name));
		}
		return Out;
	}();
	const int32 Index = static_cast<int32>(Value);
	return Names.IsValidIndex(Index) ? Names[Index] : NAME_None;
}

bool FStoryContent::ParseValueName(FName Name, EStoryValueName& Out)
{
	for (int32 I = 0; I < static_cast<int32>(EStoryValueName::Count); ++I)
	{
		if (ValueFName(static_cast<EStoryValueName>(I)) == Name)
		{
			Out = static_cast<EStoryValueName>(I);
			return true;
		}
	}
	return false;
}

bool FStoryContent::Index(TArray<FString>& OutErrors)
{
	const int32 ErrorsBefore = OutErrors.Num();
	using namespace StoryContentPrivate;

	BuildIndex(People, PersonIndex, TEXT("person"), OutErrors);
	BuildIndex(Zones, ZoneIndex, TEXT("zone"), OutErrors);
	BuildIndex(Facts, FactIndexMap, TEXT("fact"), OutErrors);
	BuildIndex(Missions, MissionIndexMap, TEXT("mission"), OutErrors);
	BuildIndex(Tracks, TrackIndex, TEXT("track"), OutErrors);
	BuildIndex(Harms, HarmIndex, TEXT("harm"), OutErrors);
	BuildIndex(Arcs, ArcIndex, TEXT("arc"), OutErrors);
	BuildIndex(Objects, ObjectIndex, TEXT("object"), OutErrors);

	// Approach flags are derived from the mission id.
	for (FStoryMissionDef& M : Missions)
	{
		M.ApproachFlag = M.Approaches.Num() > 0 ? FName(*(M.Id.ToString().ToLower() + TEXT(".approach"))) : NAME_None;
	}

	// Every flag and where it comes from. A later declaration replaces an earlier one in place, as Map.set does;
	// the Node validator reports the clash.
	FlagList.Reset();
	FlagIndex.Reset();
	auto AddFlag = [this](const FStoryFlagDef& Def)
	{
		if (const int32* Existing = FlagIndex.Find(Def.Id))
		{
			FlagList[*Existing] = Def;
			return;
		}
		FlagIndex.Add(Def.Id, FlagList.Add(Def));
	};
	for (const FStoryMissionDef& M : Missions)
	{
		for (const FStoryChoiceDef& Ch : M.Choices)
		{
			FStoryFlagDef Def;
			Def.Id = Ch.Id;
			Def.Kind = EStoryFlagKind::Choice;
			Def.Source = M.Id;
			Def.Options = Ch.Options;
			Def.bMulti = Ch.bMulti;
			Def.MaxFromFlag = Ch.MaxFromFlag;
			AddFlag(Def);
		}
		if (M.Approaches.Num() > 0)
		{
			FStoryFlagDef Def;
			Def.Id = M.ApproachFlag;
			Def.Kind = EStoryFlagKind::Approach;
			Def.Source = M.Id;
			for (const FStoryApproach& A : M.Approaches)
			{
				Def.Options.Add(FStoryCoreValue::MakeString(A.Id.ToString()));
			}
			AddFlag(Def);
		}
	}
	for (const FStoryFreezeDef& F : Freezes)
	{
		FStoryFlagDef Def;
		Def.Id = F.Flag;
		Def.Kind = EStoryFlagKind::Freeze;
		Def.Source = F.AtMission;
		for (const FStoryFreezeThreshold& T : F.Thresholds)
		{
			Def.Options.Add(T.Value);
		}
		AddFlag(Def);
	}
	for (const FStoryPromiseDef& P : Calendar.Promises)
	{
		FStoryFlagDef Def;
		Def.Id = P.Flag;
		Def.Kind = EStoryFlagKind::Promise;
		Def.Source = P.EvaluatedAt;
		Def.Options.Add(FStoryCoreValue::MakeString(P.OnTime));
		Def.Options.Add(FStoryCoreValue::MakeString(P.Late));
		AddFlag(Def);
	}

	// Flag-triggered effects, by flag, missions in data order.
	FlagEffectMissions.Reset();
	for (int32 MI = 0; MI < Missions.Num(); ++MI)
	{
		for (const FStoryEffect& E : Missions[MI].Effects)
		{
			if (E.On == EStoryEffectTrigger::Flag)
			{
				FlagEffectMissions.FindOrAdd(E.Flag).AddUnique(MI);
			}
		}
	}

	TrustPeopleCache.Reset();
	if (const int32* Trust = TrackIndex.Find(TrustTrack))
	{
		TrustPeopleCache = Tracks[*Trust].People;
	}
	else
	{
		OutErrors.Add(TEXT("tracks: no trust track"));
	}
	for (const FName Needed : { RestitutionTrack, ReadinessTrack, EvidenceTrack })
	{
		if (!TrackIndex.Contains(Needed))
		{
			OutErrors.Add(FString::Printf(TEXT("tracks: no %s track"), *Needed.ToString()));
		}
	}
	if (Calendar.Chapters.Num() == 0)
	{
		OutErrors.Add(TEXT("calendar: no chapters"));
	}
	if (Calendar.StartDate == FStoryDay::None)
	{
		OutErrors.Add(TEXT("calendar: no start date"));
	}

	// Earliest start per mission, prerequisites first (content.js:checkCampaign). Depth-first post-order in
	// data order; a cycle is reported and its back edge ignored.
	EarliestStartMap.Reset();
	{
		TMap<FName, uint8> State; // 1 visiting, 2 done
		TArray<FName> Order;
		TFunction<void(FName)> Visit = [&](FName Id)
		{
			const uint8* St = State.Find(Id);
			if (St && *St == 2)
			{
				return;
			}
			if (St && *St == 1)
			{
				OutErrors.Add(FString::Printf(TEXT("prerequisite cycle through %s"), *Id.ToString()));
				return;
			}
			State.Add(Id, static_cast<uint8>(1));
			if (const int32* MI = MissionIndexMap.Find(Id))
			{
				for (const FName P : Missions[*MI].Prerequisites)
				{
					if (MissionIndexMap.Contains(P))
					{
						Visit(P);
					}
				}
			}
			State.Add(Id, static_cast<uint8>(2));
			Order.Add(Id);
		};
		for (const FStoryMissionDef& M : Missions)
		{
			Visit(M.Id);
		}
		for (const FName Id : Order)
		{
			const FStoryMissionDef& M = Missions[MissionIndexMap.FindChecked(Id)];
			int32 D = M.WindowEarliest;
			for (const FName P : M.Prerequisites)
			{
				if (const int32* Pd = EarliestStartMap.Find(P))
				{
					D = FMath::Max(D, *Pd);
				}
			}
			EarliestStartMap.Add(Id, D);
		}
	}

	// Conditions must be well formed: the evaluator trusts child indices.
	auto CheckTree = [&OutErrors](const FTNWKConditionTree& Tree, const FString& Where)
	{
		FString Problem;
		if (!Tree.IsWellFormed(&Problem))
		{
			OutErrors.Add(FString::Printf(TEXT("%s: %s"), *Where, *Problem));
		}
	};
	for (const FStoryReactionDef& R : Reactions)
	{
		CheckTree(R.When, FString::Printf(TEXT("reaction %s"), *R.Id.ToString()));
	}
	for (const FStoryObjectDef& O : Objects)
	{
		for (int32 VI = 0; VI < O.Variants.Num(); ++VI)
		{
			CheckTree(O.Variants[VI].When, FString::Printf(TEXT("object %s variant %s"), *O.Id.ToString(), *O.Variants[VI].Id.ToString()));
		}
		if (O.Variants.Num() == 0)
		{
			OutErrors.Add(FString::Printf(TEXT("object %s: no variants"), *O.Id.ToString()));
		}
	}

	bIndexed = OutErrors.Num() == ErrorsBefore;
	return bIndexed;
}

const FStoryPerson* FStoryContent::FindPerson(FName Id) const
{
	const int32* I = PersonIndex.Find(Id);
	return I ? &People[*I] : nullptr;
}

const FStoryZone* FStoryContent::FindZone(FName Id) const
{
	const int32* I = ZoneIndex.Find(Id);
	return I ? &Zones[*I] : nullptr;
}

const FStoryFactDef* FStoryContent::FindFact(FName Id) const
{
	const int32* I = FactIndexMap.Find(Id);
	return I ? &Facts[*I] : nullptr;
}

int32 FStoryContent::FactIndex(FName Id) const
{
	const int32* I = FactIndexMap.Find(Id);
	return I ? *I : INDEX_NONE;
}

const FStoryMissionDef* FStoryContent::FindMission(FName Id) const
{
	const int32* I = MissionIndexMap.Find(Id);
	return I ? &Missions[*I] : nullptr;
}

int32 FStoryContent::MissionIndex(FName Id) const
{
	const int32* I = MissionIndexMap.Find(Id);
	return I ? *I : INDEX_NONE;
}

const FStoryTrackDef* FStoryContent::FindTrack(FName Id) const
{
	const int32* I = TrackIndex.Find(Id);
	return I ? &Tracks[*I] : nullptr;
}

const FStoryHarmDef* FStoryContent::FindHarm(FName Id) const
{
	const int32* I = HarmIndex.Find(Id);
	return I ? &Harms[*I] : nullptr;
}

const FStoryArcDef* FStoryContent::FindArc(FName Id) const
{
	const int32* I = ArcIndex.Find(Id);
	return I ? &Arcs[*I] : nullptr;
}

const FStoryObjectDef* FStoryContent::FindObject(FName Id) const
{
	const int32* I = ObjectIndex.Find(Id);
	return I ? &Objects[*I] : nullptr;
}

const FStoryFlagDef* FStoryContent::FindFlag(FName Id) const
{
	const int32* I = FlagIndex.Find(Id);
	return I ? &FlagList[*I] : nullptr;
}

bool FStoryContent::ExpandContains(const TArray<FName>& List, FName Knower) const
{
	for (const FName K : List)
	{
		if (const TArray<FName>* Group = Groups.Find(K))
		{
			if (Group->Contains(Knower))
			{
				return true;
			}
		}
		else if (K == Knower)
		{
			return true;
		}
	}
	return false;
}

int32 FStoryContent::EarliestStart(FName MissionId) const
{
	const int32* D = EarliestStartMap.Find(MissionId);
	return D ? *D : FStoryDay::None;
}

const TArray<int32>* FStoryContent::MissionsWithFlagEffects(FName Flag) const
{
	return FlagEffectMissions.Find(Flag);
}
