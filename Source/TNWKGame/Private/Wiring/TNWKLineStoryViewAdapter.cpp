#include "Wiring/TNWKLineStoryViewAdapter.h"

#include "WorldState/StoryState.h"
#include "WorldState/TNWKStorySubsystem.h"

FTNWKLineStoryViewAdapter::FTNWKLineStoryViewAdapter(UTNWKStorySubsystem* InStory)
    : Story(InStory)
{
}

bool FTNWKLineStoryViewAdapter::HasFact(FName FactId) const
{
    const UTNWKStorySubsystem* Subsystem = Story.Get();
    const IStoryState* State = Subsystem ? Subsystem->GetStoryState() : nullptr;
    if (!State)
    {
        return false;
    }
    const TOptional<FStoryCoreValue> Value = State->Fact(FactId);
    return Value.IsSet() && Value->IsSet();
}

bool FTNWKLineStoryViewAdapter::IsMissionComplete(FName MissionId) const
{
    const UTNWKStorySubsystem* Subsystem = Story.Get();
    const IStoryState* State = Subsystem ? Subsystem->GetStoryState() : nullptr;
    FStoryMissionView View;
    return State && State->GetMission(MissionId, View) && View.IsComplete();
}
