#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Volume.h"
#include "Weather/TNWKWeatherTypes.h"
#include "TNWKWeatherRegionVolume.generated.h"

/** Marks the high pass or the creek bottom. Its region picks the next change of weather, never the current one. */
UCLASS()
class TNWKWORLD_API ATNWKWeatherRegionVolume : public AVolume
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TNWK|Weather")
    ETNWKWeatherRegion Region = ETNWKWeatherRegion::HighPass;

    /** Higher wins where volumes overlap. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TNWK|Weather")
    int32 Priority = 0;

protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
};
