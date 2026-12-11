#include "Atmosphere/TNWKLocationVolume.h"

#include "Atmosphere/TNWKAtmosphereDirector.h"
#include "Engine/World.h"

void ATNWKLocationVolume::BeginPlay()
{
	Super::BeginPlay();
	if (UTNWKAtmosphereDirector* Director = UTNWKAtmosphereDirector::Get(this))
	{
		Director->RegisterLocationVolume(this);
	}
}

void ATNWKLocationVolume::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UTNWKAtmosphereDirector* Director = UTNWKAtmosphereDirector::Get(this))
	{
		Director->UnregisterLocationVolume(this);
	}
	Super::EndPlay(EndPlayReason);
}
