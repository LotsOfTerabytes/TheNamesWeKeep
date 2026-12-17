#pragma once

#include "CoreMinimal.h"
#include "Conversation/TNWKConversationTypes.h"
#include "Scene/TNWKSceneInterfaces.h"
#include "Templates/SharedPointer.h"

class UTNWKConversationAsset;
class UTNWKConversationDirector;
class UTNWKSceneDirector;

/**
 * The scene runtime's conversation port (ITNWKSceneConversations, US-CIN-01) over audio-dialogue's conversation
 * director (US-AUD-03), and the way back: the director's line events become UTNWKSceneDirector::NotifyLine*.
 *
 * Conversations are found by ID: a registered asset first, then `<ConversationFolder>/DA_Conversation_<Id>`
 * (US-AUD-02's importer naming). Cast members go to the director with RegisterCastMember, which resolves each role
 * to its participant (`Amos` is `amos`; `Player` follows the alias the wiring sets from IStoryState::Protagonist).
 * A skip moves a choice's conversation to the scene's resume line with SeekToLine.
 */
class FTNWKSceneConversationsAdapter final : public ITNWKSceneConversations, public TSharedFromThis<FTNWKSceneConversationsAdapter>
{
public:
    FTNWKSceneConversationsAdapter(UTNWKConversationDirector* InConversations, UTNWKSceneDirector* InScenes);
    virtual ~FTNWKSceneConversationsAdapter() override;

    /** Subscribes to the conversation director's line events. Call once owned by a shared pointer. */
    void Bind();

    /** Registers a conversation asset under its definition's ConversationId (prototype scenes, tests). */
    void RegisterConversation(const UTNWKConversationAsset* Asset);

    /** Where unregistered conversations are loaded from. */
    FString ConversationFolder = TEXT("/Game/Dialogue/Conversations");

    // ITNWKSceneConversations
    virtual bool StartSceneConversation(FName SceneId, FName ConversationId, const TMap<FName, AActor*>& CastByRole) override;
    virtual void PauseSceneConversations(FName SceneId) override;
    virtual void ResumeSceneConversations(FName SceneId) override;
    virtual void SkipSceneConversations(FName SceneId, FName UntilConversationId, FName UntilLineId) override;
    virtual void StopSceneConversations(FName SceneId) override;

private:
    struct FRunning
    {
        FName SceneId;
        FName ConversationId;
        FTNWKConversationHandle Handle;
    };

    const UTNWKConversationAsset* FindConversation(FName ConversationId);
    void HandleLineStarted(const FTNWKLineEvent& Event);
    void HandleLineEnded(const FTNWKLineEvent& Event);
    void HandleConversationEnded(const FTNWKConversationEndEvent& Event);

    TWeakObjectPtr<UTNWKConversationDirector> Conversations;
    TWeakObjectPtr<UTNWKSceneDirector> Scenes;
    TMap<FName, TWeakObjectPtr<const UTNWKConversationAsset>> Registered;
    TArray<FRunning> Running;
    FDelegateHandle LineStartedHandle;
    FDelegateHandle LineEndedHandle;
    FDelegateHandle EndedHandle;
};
