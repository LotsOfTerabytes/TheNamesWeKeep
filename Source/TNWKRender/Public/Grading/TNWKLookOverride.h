#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Atmosphere/TNWKAtmosphereTypes.h"
#include "Grading/TNWKGrade.h"
#include "TNWKLookOverride.generated.h"

/**
 * One authored exception to the lighting system (US-REN-04, WORLD_STREAMING_ARCHITECTURE.md section 4). The request
 * holds the only things it may change: clock, weather, season, fixed exposure and how strongly its grade shows.
 */
USTRUCT(BlueprintType)
struct TNWKRENDER_API FTNWKLookOverrideEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Override")
	FTNWKLookOverrideRequest Request;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Override")
	FTNWKGradeValues Grade;

	/** The bible's mission IDs. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Approval")
	TArray<FName> AllowedMissions;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Approval")
	FString Approver;

	/** YYYY-MM-DD. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Approval")
	FString ApprovedOn;
};

/** `DA_LookOverrideRegistry`: tuned values for the overrides FTNWKLookOverrideRegistry approves. It cannot approve one itself. */
UCLASS(BlueprintType)
class TNWKRENDER_API UTNWKLookOverrideRegistryAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Override")
	TArray<FTNWKLookOverrideEntry> Entries;
};

namespace TNWKLookOverrides
{
	/**
	 * `LO_Memory1891`: P02's frost-blue night, reused by the C2_01 insert. Interim values until art direction signs
	 * them (US-GPL-18): its approver and date are empty on purpose, so lint reports it until then. Clear winter night
	 * at 23:00; the date only places the moon and is not a story fact.
	 */
	TNWKRENDER_API const FTNWKLookOverrideEntry& Memory1891();

	/** The built-in entry for a name, or null. */
	TNWKRENDER_API const FTNWKLookOverrideEntry* Find(FName OverrideName);

	/** `REN.OverrideRegistry` on one entry: every reason it may not ship. */
	TNWKRENDER_API void Validate(const FTNWKLookOverrideEntry& Entry, TArray<FString>& OutProblems);

	/** `REN.OverrideRegistry` on one use of an override by a map, a scene or a mission. Empty when allowed. */
	TNWKRENDER_API FString ValidateUse(FName OverrideName, FName MissionId);
}
