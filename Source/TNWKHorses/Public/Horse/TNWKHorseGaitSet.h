#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Horse/TNWKHorseGaitTypes.h"
#include "TNWKHorseGaitSet.generated.h"

/**
 * One locomotion set for every horse (RIG-02, D-CH-03): the gait table plus the motion
 * matching assets that read it. Saddle and draught horses share it by retarget.
 *
 * The database and rig are soft references typed as UObject so this module does not
 * depend on the Pose Search or Control Rig plugins before character-animation's
 * skeleton (US-ANI-01) lands. Until CAP-05 is decided, the database holds TEMP_ clips
 * (D-CH-16), so the swap to final clips is data only.
 */
UCLASS(BlueprintType)
class TNWKHORSES_API UTNWKHorseGaitSet : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gait")
    FTNWKHorseGaitTable Table = FTNWKHorseGaitTable::MakeDefault();

    /** Pose Search database for walk, trot, canter, gallop, turns, stops, backing and rearing. */
    UPROPERTY(EditDefaultsOnly, Category = "Motion Matching", meta = (AllowedClasses = "/Script/PoseSearch.PoseSearchDatabase"))
    TSoftObjectPtr<UObject> LocomotionDatabase;

    /** Four-hoof placement Control Rig asset (ground traces, pelvis pitch to slope). */
    UPROPERTY(EditDefaultsOnly, Category = "Motion Matching")
    TSoftObjectPtr<UObject> HoofPlacementRig;

    virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};
