#pragma once

#include "Engine/DataAsset.h"
#include "Atmosphere/TNWKAtmosphereTypes.h"
#include "TNWKSeasonProfile.generated.h"

/**
 * One season profile (§4 input 2): `SP_Spring`, `SP_Summer`, `SP_Autumn`, `SP_Winter`, `SP_LateSummer1910`.
 * When an asset is missing the director falls back to FTNWKSeasonValues::MakeDefault and logs once.
 */
UCLASS(BlueprintType)
class TNWKRENDER_API UTNWKSeasonProfile : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Season")
	ETNWKSeasonProfileId Season = ETNWKSeasonProfileId::Spring;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Season")
	FTNWKSeasonValues Values;
};
