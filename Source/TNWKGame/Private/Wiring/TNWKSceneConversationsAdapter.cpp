#include "Wiring/TNWKSceneConversationsAdapter.h"

#include "Conversation/TNWKConversationAssets.h"
#include "Conversation/TNWKConversationDirector.h"
#include "Conversation/TNWKConversationScheduler.h"
#include "Player/TNWKPlayerTypes.h"
#include "Scene/TNWKSceneDirector.h"
#include "UObject/UObjectGlobals.h"

FTNWKSceneConversationsAdapter::FTNWKSceneConversationsAdapter(UTNWKConversationDirector* InConversations, UTNWKSceneDirector* InScenes)
    : Conversations(InConversations)
    , Scenes(InScenes)
{
}

FTNWKSceneConversationsAdapter::~FTNWKSceneConversationsAdapter()
{
    if (UTNWKConversationDirector* Director = Conversations.Get())
    {
        FTNWKConversationScheduler& Scheduler = Director->GetScheduler();
        Scheduler.OnLineStarted.Remove(LineStartedHandle);
        Scheduler.OnLineEnded.Remove(LineEndedHandle);
        Scheduler.OnEnded.Remove(EndedHandle);
    }
}

void FTNWKSceneConversationsAdapter::Bind()
{
    UTNWKConversationDirector* Director = Conversations.Get();
    if (!Director || LineStartedHandle.IsValid())
    {
        return;
    }
    FTNWKConversationScheduler& Scheduler = Director->GetScheduler();
    LineStartedHandle = Scheduler.OnLineStarted.AddSP(this, &FTNWKSceneConversationsAdapter::HandleLineStarted);
    LineEndedHandle = Scheduler.OnLineEnded.AddSP(this, &FTNWKSceneConversationsAdapter::HandleLineEnded);
    EndedHandle = Scheduler.OnEnded.AddSP(this, &FTNWKSceneConversationsAdapter::HandleConversationEnded);
}

void FTNWKSceneConversationsAdapter::RegisterConversation(const UTNWKConversationAsset* Asset)
{
    if (Asset && !Asset->Definition.ConversationId.IsNone())
    {
        Registered.Add(Asset->Definition.ConversationId, Asset);
    }
}

const UTNWKConversationAsset* FTNWKSceneConversationsAdapter::FindConversation(FName ConversationId)
{
    if (const TWeakObjectPtr<const UTNWKConversationAsset>* Found = Registered.Find(ConversationId))
    {
        if (const UTNWKConversationAsset* Asset = Found->Get())
        {
            return Asset;
        }
    }
    // Scenes are prestreamed before they play; this synchronous load is a proof-of-concept fallback.
    const FString AssetName = FString::Printf(TEXT("DA_Conversation_%s"), *ConversationId.ToString());
    const FString Path = FString::Printf(TEXT("%s/%s.%s"), *ConversationFolder, *AssetName, *AssetName);
    const UTNWKConversationAsset* Loaded = LoadObject<UTNWKConversationAsset>(nullptr, *Path, nullptr, LOAD_NoWarn);
    if (Loaded)
    {
        Registered.Add(ConversationId, Loaded);
    }
    return Loaded;
}

bool FTNWKSceneConversationsAdapter::StartSceneConversation(FName SceneId, FName ConversationId, const TMap<FName, AActor*>& CastByRole)
{
    UTNWKConversationDirector* Director = Conversations.Get();
    const UTNWKConversationAsset* Asset = Director ? FindConversation(ConversationId) : nullptr;
    if (!Asset)
    {
        UE_LOG(LogTNWKPlayer, Warning, TEXT("Scene %s: conversation %s not found (register it, or place DA_Conversation_%s in %s)."),
            *SceneId.ToString(), *ConversationId.ToString(), *ConversationId.ToString(), *ConversationFolder);
        return false;
    }

    for (const TPair<FName, AActor*>& Member : CastByRole)
    {
        if (Member.Value)
        {
            Director->RegisterCastMember(Member.Key, Member.Value);
        }
    }

    const FTNWKConversationHandle Handle = Director->StartConversation(Asset, FTNWKConversationStartParams());
    if (!Handle.IsValid())
    {
        return false;
    }
    FRunning& Entry = Running.AddDefaulted_GetRef();
    Entry.SceneId = SceneId;
    Entry.ConversationId = ConversationId;
    Entry.Handle = Handle;
    return true;
}

void FTNWKSceneConversationsAdapter::PauseSceneConversations(FName SceneId)
{
    if (UTNWKConversationDirector* Director = Conversations.Get())
    {
        for (const FRunning& Entry : Running)
        {
            if (Entry.SceneId == SceneId)
            {
                Director->Interrupt(Entry.Handle, ETNWKInterruptSource::SceneTrigger);
            }
        }
    }
}

void FTNWKSceneConversationsAdapter::ResumeSceneConversations(FName SceneId)
{
    if (UTNWKConversationDirector* Director = Conversations.Get())
    {
        for (const FRunning& Entry : Running)
        {
            if (Entry.SceneId == SceneId)
            {
                Director->Resume(Entry.Handle, ETNWKInterruptSource::SceneTrigger);
            }
        }
    }
}

void FTNWKSceneConversationsAdapter::SkipSceneConversations(FName SceneId, FName UntilConversationId, FName UntilLineId)
{
    UTNWKConversationDirector* Director = Conversations.Get();
    if (!Director)
    {
        return;
    }
    for (int32 Index = Running.Num() - 1; Index >= 0; --Index)
    {
        const FRunning& Entry = Running[Index];
        if (Entry.SceneId != SceneId)
        {
            continue;
        }
        if (!UntilConversationId.IsNone() && Entry.ConversationId == UntilConversationId)
        {
            // A choice is never skipped: this conversation keeps running from UntilLineId. If the director refuses
            // the seek (a choice on the way), it carries on from where it is and the choice is still offered.
            if (!UntilLineId.IsNone() && !Director->SeekToLine(Entry.Handle, UntilLineId))
            {
                UE_LOG(LogTNWKPlayer, Log, TEXT("Scene %s: seek to %s refused; %s continues from where it is."),
                    *SceneId.ToString(), *UntilLineId.ToString(), *Entry.ConversationId.ToString());
            }
            continue;
        }
        Director->Stop(Entry.Handle);
        Running.RemoveAtSwap(Index);
    }
}

void FTNWKSceneConversationsAdapter::StopSceneConversations(FName SceneId)
{
    UTNWKConversationDirector* Director = Conversations.Get();
    for (int32 Index = Running.Num() - 1; Index >= 0; --Index)
    {
        if (Running[Index].SceneId == SceneId)
        {
            if (Director)
            {
                Director->Stop(Running[Index].Handle);
            }
            Running.RemoveAtSwap(Index);
        }
    }
}

void FTNWKSceneConversationsAdapter::HandleLineStarted(const FTNWKLineEvent& Event)
{
    if (UTNWKSceneDirector* SceneDirector = Scenes.Get())
    {
        SceneDirector->NotifyLineStarted(Event.ConversationId, Event.LineId, Event.Speaker);
    }
}

void FTNWKSceneConversationsAdapter::HandleLineEnded(const FTNWKLineEvent& Event)
{
    if (UTNWKSceneDirector* SceneDirector = Scenes.Get())
    {
        SceneDirector->NotifyLineFinished(Event.ConversationId, Event.LineId);
    }
}

void FTNWKSceneConversationsAdapter::HandleConversationEnded(const FTNWKConversationEndEvent& Event)
{
    for (int32 Index = Running.Num() - 1; Index >= 0; --Index)
    {
        if (Running[Index].Handle == Event.Handle)
        {
            Running.RemoveAtSwap(Index);
        }
    }
}
