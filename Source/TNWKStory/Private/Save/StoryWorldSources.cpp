// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-03).

#include "Save/StoryWorldSources.h"

void FStoryWorldSources::Reset()
{
	Clock.Reset();
	Weather.Reset();
	Surface.Reset();
}

void FStoryWorldSources::SaveTo(FStorySavePhysical& Physical)
{
	Clock.Save(Physical);
	Weather.Save(Physical);
	Surface.Save(Physical);
}

void FStoryWorldSources::LoadFrom(const FStorySavePhysical& Physical)
{
	// The clock first: weather sources read the hour to place a blend.
	Clock.Load(Physical);
	Weather.Load(Physical);
	Surface.Load(Physical);
}
