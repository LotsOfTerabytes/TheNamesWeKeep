#include "Weather/TNWKWeatherRegionVolume.h"

#include "Engine/World.h"
#include "Weather/TNWKWeatherController.h"

void ATNWKWeatherRegionVolume::BeginPlay()
{
    Super::BeginPlay();
    if (UTNWKWeatherController* Weather = UTNWKWeatherController::Get(GetWorld()))
    {
        Weather->RegisterRegionVolume(this);
    }
}

void ATNWKWeatherRegionVolume::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (UTNWKWeatherController* Weather = UTNWKWeatherController::Get(GetWorld()))
    {
        Weather->UnregisterRegionVolume(this);
    }
    Super::EndPlay(EndPlayReason);
}
