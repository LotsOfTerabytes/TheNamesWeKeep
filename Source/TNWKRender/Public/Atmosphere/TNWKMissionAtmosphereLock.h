#pragma once

#include "Engine/DataAsset.h"
#include "Atmosphere/TNWKAtmosphereTypes.h"
#include "TNWKMissionAtmosphereLock.generated.h"

/**
 * A mission's atmosphere lock (§4 "Mission locks"), one asset per row: `MAL_<MissionId>`, for example
 * `MAL_C4_04`. Gameplay applies it at mission start behind the start fade (`ApplyMissionLock`).
 * New missions add assets, not code.
 */
UCLASS(BlueprintType)
class TNWKRENDER_API UTNWKMissionAtmosphereLock : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lock")
	FTNWKMissionLockSpec Lock;

	/** The asset name the director looks up for a mission: `MAL_<MissionId>`. */
	static FString MakeAssetName(FName MissionId);
};

namespace TNWKAtmosphere
{
	/**
	 * The fourteen rows of §4's lock table as reference specs (P01, P02, C1_01, C2_02, C2_03, C2_05, C3_03,
	 * C4_02, C4_03, C4_04, C5_02, C5_04, C5_05, E04). Used by tests and, with a logged warning, when a
	 * `MAL_*` asset has not been created yet. Numbers the table leaves open are starting values.
	 */
	TNWKRENDER_API TConstArrayView<FTNWKMissionLockSpec> GetReferenceLockSpecs();
	TNWKRENDER_API const FTNWKMissionLockSpec* FindReferenceLockSpec(FName MissionId);
}
