#pragma once

#include "CoreMinimal.h"
#include "Atmosphere/TNWKAtmosphereTypes.h"

/**
 * Where the director reads the story date and current beat. US-NAR-01's `IStoryState` provides these
 * (`StoryDate`, `CurrentBeat`); an adapter in the module that owns that wiring implements this interface
 * so TNWKStory never has to depend on TNWKRender. Plain C++ so a non-UObject `IStoryState` can implement it.
 */
class TNWKRENDER_API ITNWKStoryDateSource
{
public:
	virtual ~ITNWKStoryDateSource() = default;

	/** The story date inside the current mission's window. Returns false while no date is known. */
	virtual bool GetStoryDate(FTNWKAtmosphereDate& OutDate) const = 0;

	/** The bible's mission ID for the current beat (`P02`, `C2_01` ...), or NAME_None between missions. */
	virtual FName GetCurrentMissionId() const { return NAME_None; }
};

/**
 * Where the director reads free-roam weather. US-WLD-06's Weather Controller implements it (or pushes
 * through `SetWeatherState` / `SetSurfaceAccumulation`). It never sets light itself.
 */
class TNWKRENDER_API ITNWKWeatherSource
{
public:
	virtual ~ITNWKWeatherSource() = default;

	/** Current (already blended) weather. Returns false if the source has nothing yet. */
	virtual bool GetWeather(FTNWKWeatherInput& OutWeather) const = 0;

	/** Saved surface accumulation, if this source owns it. */
	virtual bool GetSurfaceAccumulation(FTNWKSurfaceAccumulation& OutSurface) const { return false; }
};
