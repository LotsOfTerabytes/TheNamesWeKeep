#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "TNWKExposureProfile.generated.h"

/** The brightest and darkest scenes the eye adapts to, in EV100. */
USTRUCT(BlueprintType)
struct TNWKRENDER_API FTNWKExposureRange
{
	GENERATED_BODY()

	FTNWKExposureRange() = default;
	FTNWKExposureRange(float InMin, float InMax) : MinEV100(InMin), MaxEV100(InMax) {}

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exposure")
	float MinEV100 = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exposure")
	float MaxEV100 = 0.f;
};

/** Exposure clamps per kind of place (WORLD_STREAMING_ARCHITECTURE.md section 3). Starting values for art review. */
USTRUCT(BlueprintType)
struct TNWKRENDER_API FTNWKExposureRanges
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exposure")
	FTNWKExposureRange ExteriorDay = FTNWKExposureRange(9.f, 15.f);

	/** Opens one stop less than the architecture's -3: below that a moonlit yard reads as an overcast afternoon. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exposure")
	FTNWKExposureRange ExteriorNight = FTNWKExposureRange(-2.f, 5.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exposure")
	FTNWKExposureRange InteriorLamplit = FTNWKExposureRange(0.f, 8.f);

	/** The part of the open sky's light that reaches a lamplit room: a couple of hundredths, as with a small window. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exposure", meta = (ClampMin = "0", ClampMax = "1"))
	float InteriorSkyShare = 0.02f;

	/**
	 * Stops per second. The story asks for 1.5 and 1.0; the owner found that left the player blind for seconds on
	 * stepping out of a lamplit room, so these stay faster until art review settles it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exposure", meta = (ClampMin = "0.1"))
	float BrightenStopsPerSecond = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exposure", meta = (ClampMin = "0.1"))
	float DarkenStopsPerSecond = 3.f;
};

/** Optional asset over the code defaults (Project Settings > TNWK Atmosphere > Exposure Profile). */
UCLASS(BlueprintType)
class TNWKRENDER_API UTNWKExposureProfile : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Exposure")
	FTNWKExposureRanges Ranges;
};
