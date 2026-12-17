#include "Wiring/TNWKStoryLayerContext.h"

#include "WorldState/StoryState.h"
#include "WorldState/TNWKSpanLayerCatalogue.h"
#include "WorldState/TNWKStorySubsystem.h"
#include "WorldState/TNWKWorldStateDirector.h"

FTNWKStoryLayerContext::FTNWKStoryLayerContext(UTNWKStorySubsystem* InStory, UWorldStateDirector* InDirector)
    : Story(InStory)
    , Director(InDirector)
{
}

FTNWKBeatPosition FTNWKStoryLayerContext::ToBeatPosition(const FStoryBeat& Beat, TConstArrayView<FName> RequiredMissionOrder)
{
    if (Beat.Phase == EStoryBeatPhase::NewGame)
    {
        return FTNWKBeatPosition::Running(0);
    }
    const int32 Index = RequiredMissionOrder.IndexOfByKey(Beat.Mission);
    if (Index != INDEX_NONE)
    {
        return Beat.Phase == EStoryBeatPhase::After ? FTNWKBeatPosition::Complete(Index) : FTNWKBeatPosition::Running(Index);
    }
    return FTNWKBeatPosition(Beat.Ordinal);
}

FName FTNWKStoryLayerContext::ToName(const FStoryCoreValue& Value)
{
    return FName(*Value.ToJsString());
}

FTNWKBeatPosition FTNWKStoryLayerContext::GetBeatPosition() const
{
    const UTNWKStorySubsystem* Subsystem = Story.Get();
    const IStoryState* State = Subsystem ? Subsystem->GetStoryState() : nullptr;
    if (!State)
    {
        return FTNWKBeatPosition();
    }
    const UWorldStateDirector* WorldDirector = Director.Get();
    const UTNWKSpanLayerCatalogue* Catalogue = WorldDirector ? WorldDirector->GetCatalogue() : nullptr;
    const TConstArrayView<FName> Order = Catalogue ? TConstArrayView<FName>(Catalogue->RequiredMissionOrder) : TConstArrayView<FName>();
    return ToBeatPosition(State->CurrentBeat(), Order);
}

bool FTNWKStoryLayerContext::TryGetFlag(FName Flag, FName& OutValue) const
{
    const UTNWKStorySubsystem* Subsystem = Story.Get();
    const IStoryState* State = Subsystem ? Subsystem->GetStoryState() : nullptr;
    if (!State)
    {
        return false;
    }
    const TOptional<FStoryCoreValue> Value = State->Outcome(Flag);
    if (!Value.IsSet() || !Value->IsSet())
    {
        return false;
    }
    OutValue = ToName(Value.GetValue());
    return true;
}

bool FTNWKStoryLayerContext::TryGetFact(FName Fact, FName& OutValue) const
{
    const UTNWKStorySubsystem* Subsystem = Story.Get();
    const IStoryState* State = Subsystem ? Subsystem->GetStoryState() : nullptr;
    if (!State)
    {
        return false;
    }
    const TOptional<FStoryCoreValue> Value = State->Fact(Fact);
    if (!Value.IsSet() || !Value->IsSet())
    {
        return false;
    }
    OutValue = ToName(Value.GetValue());
    return true;
}
