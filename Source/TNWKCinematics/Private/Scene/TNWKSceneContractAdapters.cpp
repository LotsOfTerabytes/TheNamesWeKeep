// The Names We Keep - unofficial fan concept. Cinematics department (US-CIN-01).

#include "Scene/TNWKSceneContractAdapters.h"

#include "Cover/TNWKCoverSubsystem.h"
#include "Cover/TNWKCoverTypes.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "WorldState/StoryContent.h"
#include "WorldState/StoryState.h"
#include "WorldState/TNWKStorySubsystem.h"

// ---------------------------------------------------------------------------------------------------------------------
// Story state

FTNWKStoryStateSceneReader::FTNWKStoryStateSceneReader(UTNWKStorySubsystem* InStory)
    : Story(InStory)
{
}

TSharedPtr<ITNWKSceneStoryReader> FTNWKStoryStateSceneReader::MakeForWorld(const UObject* WorldContext)
{
    UTNWKStorySubsystem* Subsystem = UTNWKStorySubsystem::Get(WorldContext);
    if (!Subsystem)
    {
        return nullptr;
    }
    return MakeShared<FTNWKStoryStateSceneReader>(Subsystem);
}

FName FTNWKStoryStateSceneReader::GetCurrentBeat() const
{
    const UTNWKStorySubsystem* Subsystem = Story.Get();
    const IStoryState* State = Subsystem ? Subsystem->GetStoryState() : nullptr;
    if (!State)
    {
        return NAME_None;
    }
    // The backlog's beat positions: `M` while a mission runs, `M+` once it is complete.
    const FStoryBeat Beat = State->CurrentBeat();
    switch (Beat.Phase)
    {
    case EStoryBeatPhase::Running:
        return Beat.Mission;
    case EStoryBeatPhase::After:
        return FName(*(Beat.Mission.ToString() + TEXT("+")));
    case EStoryBeatPhase::NewGame:
    default:
        return FName(TEXT("NewGame"));
    }
}

FString FTNWKStoryStateSceneReader::GetStoryDate() const
{
    const UTNWKStorySubsystem* Subsystem = Story.Get();
    int32 Year = 0;
    int32 Month = 0;
    int32 Day = 0;
    if (!Subsystem || !Subsystem->GetStoryDateCivil(Year, Month, Day))
    {
        return FString();
    }
    return FString::Printf(TEXT("%04d-%02d-%02d"), Year, Month, Day);
}

TOptional<FString> FTNWKStoryStateSceneReader::GetOutcome(FName Key) const
{
    const UTNWKStorySubsystem* Subsystem = Story.Get();
    const IStoryState* State = Subsystem ? Subsystem->GetStoryState() : nullptr;
    if (!State)
    {
        return {};
    }
    TOptional<FStoryCoreValue> Value = State->Outcome(Key);
    if (!Value.IsSet() || !Value->IsSet())
    {
        // Facts are read-only too, and a scene may frame a fact (for example that C2_05 has happened).
        Value = State->Fact(Key);
    }
    if (!Value.IsSet() || !Value->IsSet())
    {
        return {};
    }
    return TOptional<FString>(Value->ToJsString());
}

FName FTNWKStoryStateSceneReader::ResolveObject(FName ObjectId) const
{
    const UTNWKStorySubsystem* Subsystem = Story.Get();
    const IStoryState* State = Subsystem ? Subsystem->GetStoryState() : nullptr;
    if (!State)
    {
        return NAME_None;
    }
    const FStoryVariantDef* Variant = State->Resolve(ObjectId);
    return Variant ? Variant->Id : NAME_None;
}

// ---------------------------------------------------------------------------------------------------------------------
// Cover

FTNWKCoverSceneGate::FTNWKCoverSceneGate(UTNWKCoverSubsystem* InCover, int32 InTokenId)
    : Cover(InCover)
    , TokenId(InTokenId)
{
}

TSharedPtr<ITNWKSceneCoverGate> FTNWKCoverSceneGate::MakeForWorld(const UObject* WorldContext, int32 InTokenId)
{
    const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
    UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
    UTNWKCoverSubsystem* Subsystem = GameInstance ? GameInstance->GetSubsystem<UTNWKCoverSubsystem>() : nullptr;
    if (!Subsystem)
    {
        return nullptr;
    }
    return MakeShared<FTNWKCoverSceneGate>(Subsystem, InTokenId);
}

bool FTNWKCoverSceneGate::IsCoverOpaque() const
{
    const UTNWKCoverSubsystem* Subsystem = Cover.Get();
    return Subsystem && Subsystem->GetPhase() == ETNWKCoverPhase::Covered;
}

bool FTNWKCoverSceneGate::IsRevealing() const
{
    const UTNWKCoverSubsystem* Subsystem = Cover.Get();
    if (!Subsystem)
    {
        return true;
    }
    const ETNWKCoverPhase Phase = Subsystem->GetPhase();
    return Phase == ETNWKCoverPhase::Revealing || Phase == ETNWKCoverPhase::Clear;
}

int32 FTNWKCoverSceneGate::AddSceneWork(FName WorkName)
{
    UTNWKCoverSubsystem* Subsystem = Cover.Get();
    if (!Subsystem || TokenId <= 0)
    {
        return 0;
    }
    FTNWKCoverToken Token;
    Token.Id = TokenId;
    if (!Subsystem->IsTokenActive(Token))
    {
        return 0;
    }
    return Subsystem->AddPendingWork(Token, WorkName).Id;
}

void FTNWKCoverSceneGate::CompleteSceneWork(int32 Handle)
{
    UTNWKCoverSubsystem* Subsystem = Cover.Get();
    if (!Subsystem || Handle <= 0)
    {
        return;
    }
    FTNWKCoverWorkHandle WorkHandle;
    WorkHandle.Id = Handle;
    Subsystem->CompleteWork(WorkHandle);
}
