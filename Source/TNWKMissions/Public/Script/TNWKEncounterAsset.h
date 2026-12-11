// The Names We Keep: unofficial fan concept. Mission scripting toolkit (US-GPL-01).
// An encounter: spawn groups, roles and AI profiles handed to ai-behaviour, a combat-space tag and a cap.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Script/TNWKMissionTypes.h"
#include "TNWKEncounterAsset.generated.h"

USTRUCT(BlueprintType)
struct TNWKMISSIONS_API FTNWKEncounterRole
{
	GENERATED_BODY()

	/** The role the script and signals use ("clerk", "guard_a"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Encounter")
	FName RoleId;

	/** Cast ID ("archie", "nell") or a generic type ("company_guard"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Encounter")
	FName CharacterId;

	/** Profile name resolved by ai-behaviour (US-AI-02). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Encounter")
	FName AIProfile;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Encounter", meta = (ClampMin = "1"))
	int32 Count = 1;

	/**
	 * Essential people survive by authored escape or checkpoint restart (D-CH-14, PHY-09). When an essential
	 * role is lost or incapacitated, the director raises LossCondition; never visible invulnerability.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Encounter")
	bool bEssential = false;

	/** A failure condition from the record, such as witness_lost. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Encounter", meta = (EditCondition = "bEssential"))
	FName LossCondition;
};

USTRUCT(BlueprintType)
struct TNWKMISSIONS_API FTNWKSpawnGroup
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Encounter")
	FName GroupId;

	/** A spawn point name placed in the mission set. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Encounter")
	FName SpawnPoint;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Encounter")
	TArray<FTNWKEncounterRole> Roles;
};

UCLASS(BlueprintType)
class TNWKMISSIONS_API UTNWKEncounterAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Encounter")
	FName EncounterId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Encounter")
	TArray<FTNWKSpawnGroup> Groups;

	/** A combat space: Archie may never be in one (D-CH-15), by lint here and by spawn rules in US-AI-03. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Encounter")
	bool bCombatSpace = false;

	/** The most actors this encounter may have alive; capacity is sized for 32 encounter actors. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Encounter", meta = (ClampMin = "1", ClampMax = "32"))
	int32 PopulationCap = 12;

	int32 CountActors() const;
	bool ContainsCharacter(FName CharacterId) const;
	const FTNWKEncounterRole* FindRole(FName RoleId) const;
};
