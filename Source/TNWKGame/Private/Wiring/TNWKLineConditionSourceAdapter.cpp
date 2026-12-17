#include "Wiring/TNWKLineConditionSourceAdapter.h"

#include "WorldState/StoryState.h"
#include "WorldState/TNWKStorySubsystem.h"

FTNWKLineConditionSourceAdapter::FTNWKLineConditionSourceAdapter(UTNWKStorySubsystem* InStory)
    : Story(InStory)
{
}

int32 FTNWKLineConditionSourceAdapter::Compile(const FString& ConditionJson, FString& OutError) const
{
    const UTNWKStorySubsystem* Subsystem = Story.Get();
    const IStoryState* State = Subsystem ? Subsystem->GetStoryState() : nullptr;
    if (!State)
    {
        OutError = TEXT("story state not ready");
        return InvalidHandle;
    }
    const FStoryConditionHandle Handle = State->CompileCondition(ConditionJson, &OutError);
    return Handle.IsValid() ? Handle.Index : InvalidHandle;
}

bool FTNWKLineConditionSourceAdapter::Evaluate(int32 Handle) const
{
    if (Handle == InvalidHandle)
    {
        return false;
    }
    const UTNWKStorySubsystem* Subsystem = Story.Get();
    const IStoryState* State = Subsystem ? Subsystem->GetStoryState() : nullptr;
    if (!State)
    {
        return false;
    }
    FStoryConditionHandle StoryHandle;
    StoryHandle.Index = Handle;
    return State->EvaluateCondition(StoryHandle);
}
