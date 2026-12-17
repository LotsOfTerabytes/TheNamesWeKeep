// The Names We Keep: unofficial fan concept. Mission scripting toolkit (US-GPL-01).

#include "Script/TNWKEncounterAsset.h"
#include "Script/TNWKMissionScriptAsset.h"
#include "Script/TNWKMissionTriggers.h"

int32 UTNWKEncounterAsset::CountActors() const
{
	int32 Total = 0;
	for (const FTNWKSpawnGroup& Group : Groups)
	{
		for (const FTNWKEncounterRole& Role : Group.Roles)
		{
			Total += FMath::Max(1, Role.Count);
		}
	}
	return Total;
}

bool UTNWKEncounterAsset::ContainsCharacter(FName CharacterId) const
{
	for (const FTNWKSpawnGroup& Group : Groups)
	{
		for (const FTNWKEncounterRole& Role : Group.Roles)
		{
			if (Role.CharacterId == CharacterId || Role.RoleId == CharacterId)
			{
				return true;
			}
		}
	}
	return false;
}

const FTNWKEncounterRole* UTNWKEncounterAsset::FindRole(FName RoleId) const
{
	for (const FTNWKSpawnGroup& Group : Groups)
	{
		for (const FTNWKEncounterRole& Role : Group.Roles)
		{
			if (Role.RoleId == RoleId)
			{
				return &Role;
			}
		}
	}
	return nullptr;
}

const FPrimaryAssetType UTNWKMissionScriptAsset::PrimaryAssetType(TEXT("TNWKMissionScript"));

int32 UTNWKMissionScriptAsset::FindStageIndex(FName StageId) const
{
	return Stages.IndexOfByPredicate([StageId](const FTNWKStageScript& Stage) { return Stage.StageId == StageId; });
}

const FTNWKStageScript* UTNWKMissionScriptAsset::FindStage(FName StageId) const
{
	const int32 Index = FindStageIndex(StageId);
	return Index == INDEX_NONE ? nullptr : &Stages[Index];
}

void UTNWKMissionScriptAsset::ForEachTrigger(TFunctionRef<void(const UTNWKMissionTrigger& Trigger, FName StageId)> Visit) const
{
	auto Offer = [&Visit](const UTNWKMissionTrigger* Trigger, FName StageId)
	{
		if (Trigger != nullptr)
		{
			Visit(*Trigger, StageId);
		}
	};
	for (const FTNWKStageScript& Stage : Stages)
	{
		Offer(Stage.EnterWhen, Stage.StageId);
		for (const FTNWKObjectiveScript& Objective : Stage.Objectives)
		{
			Offer(Objective.CompleteWhen, Stage.StageId);
		}
	}
	for (const FTNWKApproachBinding& Binding : Approaches)
	{
		Offer(Binding.When, NAME_None);
	}
	for (const FTNWKChoiceBinding& Binding : Choices)
	{
		for (const FTNWKChoiceOptionBinding& Option : Binding.Options)
		{
			Offer(Option.When, Binding.StageId);
		}
	}
	for (const FTNWKFailRule& Rule : FailRules)
	{
		Offer(Rule.Detector, NAME_None);
	}
}

FPrimaryAssetId UTNWKMissionScriptAsset::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(PrimaryAssetType, MissionId.IsNone() ? GetFName() : MissionId);
}
