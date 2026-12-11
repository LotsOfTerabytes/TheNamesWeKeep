// The Names We Keep: unofficial fan concept. Mission scripting toolkit (US-GPL-01).

#include "Script/TNWKEncounterAsset.h"
#include "Script/TNWKMissionScriptAsset.h"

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

FPrimaryAssetId UTNWKMissionScriptAsset::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(PrimaryAssetType, MissionId.IsNone() ? GetFName() : MissionId);
}
