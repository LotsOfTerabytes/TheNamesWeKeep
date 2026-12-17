#include "Wiring/TNWKStoryDateAdapter.h"

#include "WorldState/TNWKStorySubsystem.h"

FTNWKStoryDateAdapter::FTNWKStoryDateAdapter(UTNWKStorySubsystem* InStory)
    : Story(InStory)
{
}

bool FTNWKStoryDateAdapter::GetStoryDate(FTNWKAtmosphereDate& OutDate) const
{
    const UTNWKStorySubsystem* Subsystem = Story.Get();
    int32 Year = 0;
    int32 Month = 0;
    int32 Day = 0;
    if (!Subsystem || !Subsystem->GetStoryDateCivil(Year, Month, Day))
    {
        return false;
    }
    OutDate = FTNWKAtmosphereDate(Year, Month, Day);
    return OutDate.IsValid();
}

FName FTNWKStoryDateAdapter::GetCurrentMissionId() const
{
    const UTNWKStorySubsystem* Subsystem = Story.Get();
    return Subsystem ? Subsystem->GetRunningMissionId() : NAME_None;
}
