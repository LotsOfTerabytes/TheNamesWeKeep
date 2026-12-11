#pragma once

#include "GameFramework/Volume.h"
#include "Atmosphere/TNWKAtmosphereTypes.h"
#include "TNWKLocationVolume.generated.h"

/**
 * Location volume (§4 input 4): valley, Mercy interior, county seat or contained map. The director uses
 * the highest-priority volume containing the view point; outside all volumes it uses the settings default.
 */
UCLASS()
class TNWKRENDER_API ATNWKLocationVolume : public AVolume
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Atmosphere")
	ETNWKAtmosphereLocation LocationType = ETNWKAtmosphereLocation::MercyInterior;

	/** Higher wins where volumes nest (a room inside a building). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Atmosphere")
	int32 Priority = 0;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
};
