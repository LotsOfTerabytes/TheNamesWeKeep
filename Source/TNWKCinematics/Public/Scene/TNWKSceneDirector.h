// The Names We Keep - unofficial fan concept. Cinematics department (US-CIN-01).

#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"
#include "Subsystems/WorldSubsystem.h"
#include "Scene/TNWKSceneCast.h"
#include "Scene/TNWKSceneInterfaces.h"
#include "Scene/TNWKSceneRules.h"
#include "Scene/TNWKSceneTypes.h"
#include "TNWKSceneDirector.generated.h"

class APlayerController;
class FTNWKSceneSequencerAdaptor;
class ULevelSequence;
class USkinnedMeshComponent;
class UTNWKSceneAsset;
class UTNWKScenePrestreamer;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTNWKSceneStartedSignature, FName, SceneId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTNWKSceneReachedEndSignature, FName, SceneId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTNWKSceneEndedSignature, FName, SceneId, ETNWKSceneEndReason, Reason);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FTNWKSceneLineGateSignature, FName, SceneId, FName, ConversationId, FName, LineId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FTNWKSceneMusicSilenceSignature, FName, SceneId, bool, bSilenced, FName, Reason);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTNWKSceneVariantSignature, FName, SceneId, FName, VariantId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTNWKSceneLockSignature, bool, bLocked);

/**
 * The Scene API (backlog contracts table; consumers gameplay-missions and audio-dialogue). One per game world.
 *
 * - Arm: register a scene and prestream it (CIN-05). Mission scripts arm when the scene becomes reachable.
 * - Play: after `startMission` returns, so freeze points are set. The director snapshots story state once
 *   (D-WS-04), selects the variant, binds live characters by role through Sequencer binding overrides (D-CH-07),
 *   and plays. A scene that starts behind cover holds its first frame until the reveal starts.
 * - Hold / release hold: the timeline waits (line gates, script holds); voice keeps running.
 * - Pause / resume: timeline and voice stop (CIN-07); allowed in every phase.
 * - Skip: lands at the next choice or playable verb, or the end; only once seen on this profile (CIN-07).
 * - Release: back to play. Characters keep their last pose and place.
 *
 * While a scene runs the scene lock is on: world-streaming defers every variant and layer change until the next
 * cover or out of sight (US-CIN-01 AC 2). Scenes never write story state.
 */
UCLASS()
class TNWKCINEMATICS_API UTNWKSceneDirector : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    UTNWKSceneDirector();

    /** The director of WorldContext's world, or null. */
    static UTNWKSceneDirector* Get(const UObject* WorldContext);

    // ----- Scene API: arm, play, hold, pause, skip, release ---------------------------------------------------------

    /** Register a scene and start prestreaming it. Safe to call again. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Scene")
    bool ArmScene(const UTNWKSceneAsset* Scene);

    /** Drop an armed scene and its prestream. Ignored for the active scene. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Scene")
    void DisarmScene(FName SceneId);

    /** Armed and fully prestreamed. */
    UFUNCTION(BlueprintPure, Category = "TNWK|Scene")
    bool IsSceneReady(FName SceneId) const;

    /** Play an armed scene. One scene plays at a time; returns false if another is active or the scene is not armed. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Scene")
    bool PlayScene(FName SceneId);

    /**
     * Play an armed scene that starts behind a cover the mission script began (chapter card, fade, "months pass").
     * CoverTokenId is the Cover API token's ID. The scene's first frame shows only after every swap reports done.
     */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Scene")
    bool PlaySceneBehindCover(FName SceneId, int32 CoverTokenId);

    /**
     * Hand off from play into a seamless scene (CIN-02). Returns the camera blend time for the given view change,
     * always in [0.5, 1.5] s, or a negative value if the scene could not start. The camera and pose blends are
     * US-CIN-02's handoff controller; until it lands the scene starts on its own first camera.
     */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Scene")
    float HandOffScene(FName SceneId, float ViewAngleDegrees, float ViewDistanceCm);

    UFUNCTION(BlueprintCallable, Category = "TNWK|Scene")
    void HoldScene(FName Reason);

    UFUNCTION(BlueprintCallable, Category = "TNWK|Scene")
    void ReleaseHold(FName Reason);

    /** Player or system pause (menu, focus loss, controller disconnect). Stacks by reason. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Scene")
    bool PauseScene(FName Reason);

    UFUNCTION(BlueprintCallable, Category = "TNWK|Scene")
    void ResumeScene(FName Reason);

    /** What a skip would do now, without doing it (for the hold-to-skip prompt). */
    UFUNCTION(BlueprintPure, Category = "TNWK|Scene")
    FTNWKSkipResult QuerySkip() const;

    /** Skip now if allowed. The interface owns the hold timing; the at-most-1 s fade is US-CIN-03. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Scene")
    FTNWKSkipResult RequestSkip();

    /** Release the active scene back to play (also cancels a scene still waiting to start). */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Scene")
    void ReleaseScene();

    // ----- Queries ------------------------------------------------------------------------------------------------

    UFUNCTION(BlueprintPure, Category = "TNWK|Scene")
    ETNWKScenePhase GetPhase() const { return Phase; }

    UFUNCTION(BlueprintPure, Category = "TNWK|Scene")
    FName GetActiveSceneId() const;

    /** Scene time is the only clock inside a scene (PHY-10). */
    UFUNCTION(BlueprintPure, Category = "TNWK|Scene")
    float GetSceneTimeSeconds() const;

    UFUNCTION(BlueprintPure, Category = "TNWK|Scene")
    FName GetActiveVariant() const { return ActiveVariant; }

    UFUNCTION(BlueprintPure, Category = "TNWK|Scene")
    FTNWKSceneSnapshot GetSnapshot() const { return Snapshot; }

    /** True from the moment a scene is asked to play until it is released: no visible world change may land. */
    UFUNCTION(BlueprintPure, Category = "TNWK|Scene")
    bool IsSceneLockActive() const { return Phase != ETNWKScenePhase::Idle; }

    UFUNCTION(BlueprintPure, Category = "TNWK|Scene")
    bool IsScenePaused() const { return HoldState.IsPaused(); }

    UFUNCTION(BlueprintPure, Category = "TNWK|Scene")
    bool IsMusicSilenced() const { return ActiveSilenceIndex != INDEX_NONE; }

    /** An armed scene's MusicSilence windows, for audio to plan the score ahead. */
    UFUNCTION(BlueprintPure, Category = "TNWK|Scene")
    TArray<FTNWKMusicSilenceWindow> GetMusicSilenceWindows(FName SceneId) const;

    /** The live character bound to a role in the active scene. */
    UFUNCTION(BlueprintPure, Category = "TNWK|Scene")
    AActor* GetBoundActor(FName Role) const;

    /** Seeded random stream for simulation inside the active scene (PHY-10); reset at each scene start. */
    FRandomStream& GetSceneRandomStream() { return SceneRandom; }

    // ----- Events -------------------------------------------------------------------------------------------------

    UPROPERTY(BlueprintAssignable, Category = "TNWK|Scene")
    FTNWKSceneStartedSignature OnSceneStarted;

    /** The scene reached its last frame; with HoldAtEnd it waits for ReleaseScene. */
    UPROPERTY(BlueprintAssignable, Category = "TNWK|Scene")
    FTNWKSceneReachedEndSignature OnSceneReachedEnd;

    UPROPERTY(BlueprintAssignable, Category = "TNWK|Scene")
    FTNWKSceneEndedSignature OnSceneEnded;

    /** The timeline reached a line gate and is waiting for the line to finish. */
    UPROPERTY(BlueprintAssignable, Category = "TNWK|Scene")
    FTNWKSceneLineGateSignature OnLineGateReached;

    UPROPERTY(BlueprintAssignable, Category = "TNWK|Scene")
    FTNWKSceneMusicSilenceSignature OnMusicSilenceChanged;

    UPROPERTY(BlueprintAssignable, Category = "TNWK|Scene")
    FTNWKSceneVariantSignature OnVariantSelected;

    UPROPERTY(BlueprintAssignable, Category = "TNWK|Scene")
    FTNWKSceneLockSignature OnSceneLockChanged;

    // ----- Inbound events from the conversation director -----------------------------------------------------------

    UFUNCTION(BlueprintCallable, Category = "TNWK|Scene")
    void NotifyLineStarted(FName ConversationId, FName LineId, FName SpeakerRole);

    UFUNCTION(BlueprintCallable, Category = "TNWK|Scene")
    void NotifyLineFinished(FName ConversationId, FName LineId);

    // ----- Cast registry ------------------------------------------------------------------------------------------

    /** Live characters may register their role; registered characters win over `Cast.<Role>` actor tags. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Scene")
    void RegisterCastMember(FName Role, AActor* Actor);

    UFUNCTION(BlueprintCallable, Category = "TNWK|Scene")
    void UnregisterCastMember(FName Role, AActor* Actor);

    // ----- Ports (C++ only). Defaults: IStoryState and the Cover API through private adapters; the rest unset. ----

    void SetStoryReader(TSharedPtr<ITNWKSceneStoryReader> InReader) { StoryReader = MoveTemp(InReader); }
    void SetConversations(TSharedPtr<ITNWKSceneConversations> InConversations) { Conversations = MoveTemp(InConversations); }
    void SetStreamingHints(TSharedPtr<ITNWKSceneStreamingHints> InHints);
    void SetSpeakerSink(TSharedPtr<ITNWKSceneSpeakerSink> InSink) { SpeakerSink = MoveTemp(InSink); }
    void SetSeenRecord(TSharedPtr<ITNWKSceneSeenRecord> InRecord);
    void SetCastSource(TSharedPtr<ITNWKSceneCastSource> InSource) { CastSource = MoveTemp(InSource); }

    /** Play behind a cover gate supplied directly (tests, or a cover other than the Cover API). */
    bool PlaySceneWithCoverGate(FName SceneId, TSharedPtr<ITNWKSceneCoverGate> InCover);

    //~ UWorldSubsystem / FTickableGameObject
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;
    virtual bool IsTickable() const override;

protected:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
    bool BeginPlayRequest(FName SceneId, TSharedPtr<ITNWKSceneCoverGate> InCover);
    void AdvanceWaiting();
    bool StartActiveScene();
    void UpdatePlaying();
    void HandleReachedEnd(bool bSkipped);
    void EndActiveScene(ETNWKSceneEndReason Reason);
    void ApplyTimelineState();
    void UpdateSpeakers();
    void RestoreSpeakerDetail();
    void SetInputSuppressed(bool bSuppressed);
    void SetSilenceIndex(int32 NewIndex);
    TMap<FName, AActor*> GetCastByRole() const;
    double NowSeconds() const;

    UPROPERTY(Transient)
    TMap<FName, TObjectPtr<UTNWKSceneAsset>> ArmedScenes;

    UPROPERTY(Transient)
    TObjectPtr<UTNWKScenePrestreamer> Prestreamer;

    UPROPERTY(Transient)
    TObjectPtr<UTNWKSceneAsset> ActiveScene;

    UPROPERTY(Transient)
    TObjectPtr<ULevelSequence> ActiveSequence;

    TSharedPtr<FTNWKSceneSequencerAdaptor> Sequencer;

    TSharedPtr<ITNWKSceneStoryReader> StoryReader;
    TSharedPtr<ITNWKSceneConversations> Conversations;
    TSharedPtr<ITNWKSceneStreamingHints> StreamingHints;
    TSharedPtr<ITNWKSceneSpeakerSink> SpeakerSink;
    TSharedPtr<ITNWKSceneSeenRecord> SeenRecord;
    TSharedPtr<ITNWKSceneCastSource> CastSource;
    TSharedPtr<ITNWKSceneCoverGate> ActiveCover;
    FTNWKActorTagCastSource FallbackCastSource;

    ETNWKScenePhase Phase = ETNWKScenePhase::Idle;
    FTNWKSceneSnapshot Snapshot;
    FName ActiveVariant;
    FTNWKCastBindingResult CastBinding;
    FTNWKSceneHoldState HoldState;
    FTNWKLineGateTracker Gates;
    TArray<FTNWKSceneConversationCue> PendingCues;
    TSet<FName> StartedConversations;
    TMap<TPair<FName, FName>, FName> SpeakingLines;
    TArray<TPair<TWeakObjectPtr<USkinnedMeshComponent>, int32>> ForcedLodRestore;
    TWeakObjectPtr<APlayerController> SuppressedController;
    FRandomStream SceneRandom;
    double WaitStartedAt = 0.0;
    int32 CoverWorkHandle = 0;
    int32 ActiveSilenceIndex = INDEX_NONE;
    bool bVoicePaused = false;
    bool bCoverHoldActive = false;
    bool bReachedEnd = false;
};
