#pragma once

#include "CoreMinimal.h"
#include "Scene/TNWKSceneTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "Templates/SharedPointer.h"
#include "TNWKProofWiringSubsystem.generated.h"

class FTNWKCoverChangePolicy;
class FTNWKLineConditionSourceAdapter;
class FTNWKLineStoryViewAdapter;
class FTNWKSceneConversationsAdapter;
class FTNWKScenePlayerCamera;
class FTNWKStoryDateAdapter;
class FTNWKStoryLayerContext;
class UTNWKAtmosphereDirector;
class UTNWKConversationAsset;
class UTNWKConversationDirector;
class UTNWKLineDatabase;
class UTNWKSceneDirector;
class UTNWKStorySubsystem;
class UWorldStateDirector;
struct FStoryBeat;
struct FStoryCoreValue;

/**
 * Connects the hooks the departments left open, on the TNWKGame side only, for the proof of concept:
 *  1. REN-01's story date source <- UTNWKStorySubsystem (story date and running mission).
 *  2. The player's protagonist-swap cover check <- the Cover API's IsCovered.
 *  3. The World State Director <- IStoryState (beat, flags, facts) and its events; layer changes go through the
 *     Cover API (FTNWKCoverChangePolicy).
 *  4. The conversation director <- US-AUD-02's line database (reference lines.json) with a read-only story view.
 *  5. The scene director <- conversations (start, pause, skip, stop; line events back as NotifyLine*), and the
 *     player camera taken at scene start and handed back from the scene's last frame at scene end.
 * Interactables need no wiring here: the player character is their ITNWKInteractor (Player/).
 * Inert until Wire() is called (ATNWKProofGameMode does it at BeginPlay). Reads story state; never writes it.
 */
UCLASS()
class TNWKGAME_API UTNWKProofWiringSubsystem final : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual void Deinitialize() override;

    /** Connects everything that exists; logs what is missing. Safe to call twice. Returns true if the story is ready. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Proof")
    bool Wire();

    UFUNCTION(BlueprintCallable, Category = "TNWK|Proof")
    void Unwire();

    UFUNCTION(BlueprintPure, Category = "TNWK|Proof")
    bool IsWired() const { return bWired; }

    /** Every dialogue chunk has finished loading (or there is no dialogue to load). */
    bool IsDialogueReady() const;

    /** Makes a conversation asset available to scenes by its ConversationId (prototype scenes). */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Proof")
    void RegisterSceneConversation(const UTNWKConversationAsset* Conversation);

protected:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
    void WireDialogue(UTNWKStorySubsystem* StorySubsystem);
    void WireScenes();
    /** Maps the conversation director's `Player` cast role to IStoryState::Protagonist (Amos, then Nell). */
    void RefreshPlayerCastAlias();

    void HandleBeatChanged(const FStoryBeat& /*Beat*/);
    void HandleOutcomeSet(FName /*Key*/, const FStoryCoreValue& /*Value*/);
    void HandleDateChanged(int32 /*OldDay*/, int32 /*NewDay*/);

    UFUNCTION()
    void HandleSceneStarted(FName SceneId);

    UFUNCTION()
    void HandleSceneEnded(FName SceneId, ETNWKSceneEndReason Reason);

    // Shared pointers: their deleters are bound where the adapters are made, so this header needs no complete types.
    TSharedPtr<FTNWKStoryDateAdapter> DateAdapter;
    TSharedPtr<FTNWKStoryLayerContext> LayerContext;
    TSharedPtr<FTNWKCoverChangePolicy> CoverPolicy;
    TSharedPtr<FTNWKLineStoryViewAdapter> LineStoryView;
    TSharedPtr<FTNWKLineConditionSourceAdapter> LineConditions;
    TSharedPtr<FTNWKSceneConversationsAdapter> SceneConversations;
    TSharedPtr<FTNWKScenePlayerCamera> ScenePlayerCamera;

    /** US-AUD-02's runtime line database over Saved/Dialogue/lines.json (node tools/import-screenplay.js). */
    UPROPERTY(Transient)
    TObjectPtr<UTNWKLineDatabase> LineDatabase;

    TWeakObjectPtr<UTNWKStorySubsystem> Story;
    TWeakObjectPtr<UTNWKAtmosphereDirector> Atmosphere;
    TWeakObjectPtr<UWorldStateDirector> WorldDirector;
    TWeakObjectPtr<UTNWKConversationDirector> ConversationDirector;
    TWeakObjectPtr<UTNWKSceneDirector> SceneDirector;

    FDelegateHandle BeatHandle;
    FDelegateHandle OutcomeHandle;
    FDelegateHandle DateHandle;

    bool bWired = false;
    bool bBoundCoverQuery = false;
};
