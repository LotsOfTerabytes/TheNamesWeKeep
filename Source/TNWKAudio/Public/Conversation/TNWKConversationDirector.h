// The Names We Keep: unofficial fan concept. The one conversation director (US-AUD-03, D-CH-05).
#pragma once

#include "CoreMinimal.h"
#include "Conversation/TNWKConversationDirectorInterface.h"
#include "Conversation/TNWKConversationScheduler.h"
#include "Conversation/TNWKConversationTypes.h"
#include "Conversation/TNWKLineSource.h"
#include "Subsystems/WorldSubsystem.h"
#include "UObject/ObjectKey.h"
#include "TNWKConversationDirector.generated.h"

class AActor;
class UTNWKConversationAsset;
class UTNWKConversationTuningAsset;
class UTNWKLineSetAsset;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTNWKOnLineEvent, const FTNWKLineEvent&, Event);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTNWKOnSubtitleEvent, const FTNWKSubtitleEvent&, Event);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTNWKOnChoiceOffered, const FTNWKChoiceOfferedEvent&, Event);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTNWKOnChoiceResolved, const FTNWKChoiceResolvedEvent&, Event);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTNWKOnInterrupted, const FTNWKInterruptEvent&, Event);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTNWKOnResumed, const FTNWKResumeEvent&, Event);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTNWKOnConversationEnded, const FTNWKConversationEndEvent&, Event);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTNWKOnGazeRequested, const FTNWKGazeRequest&, Event);

/**
 * The conversation director for one game world. Wraps `FTNWKConversationScheduler` (all scheduling logic) with
 * world wiring: a voice backend, the line table, registered participant actors and Blueprint events.
 *
 * C++ consumers (US-UI-02, US-CIN-01) should bind the native delegates on `GetScheduler()`; the dynamic delegates
 * here serve Blueprint glue and are broadcast only when bound. Game-thread budget: 0.25 ms (US-AUD-03), measured
 * under `stat TNWKDialogue`.
 */
UCLASS()
class TNWKAUDIO_API UTNWKConversationDirector final : public UTickableWorldSubsystem,
                                                      public ITNWKConversationDirector,
                                                      public ITNWKParticipantLocator
{
    GENERATED_BODY()

public:
    // USubsystem
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    // FTickableGameObject
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;

    // ITNWKConversationDirector
    UFUNCTION(BlueprintCallable, Category = "TNWK|Conversation")
    virtual FTNWKConversationHandle StartConversation(const UTNWKConversationAsset* Conversation, const FTNWKConversationStartParams& Params) override;

    UFUNCTION(BlueprintCallable, Category = "TNWK|Conversation")
    virtual bool Interrupt(FTNWKConversationHandle Handle, ETNWKInterruptSource Source) override;

    UFUNCTION(BlueprintCallable, Category = "TNWK|Conversation")
    virtual bool Resume(FTNWKConversationHandle Handle, ETNWKInterruptSource Source) override;

    UFUNCTION(BlueprintCallable, Category = "TNWK|Conversation")
    virtual bool Stop(FTNWKConversationHandle Handle) override;

    UFUNCTION(BlueprintCallable, Category = "TNWK|Conversation")
    virtual bool GetProgress(FTNWKConversationHandle Handle, FTNWKConversationProgress& OutProgress) const override;

    UFUNCTION(BlueprintCallable, Category = "TNWK|Conversation")
    virtual bool SelectChoice(FTNWKConversationHandle Handle, int32 OptionIndex) override;

    UFUNCTION(BlueprintCallable, Category = "TNWK|Conversation")
    virtual void BeginThreat(FName ThreatId, const TArray<FName>& Participants) override;

    UFUNCTION(BlueprintCallable, Category = "TNWK|Conversation")
    virtual void EndThreat(FName ThreatId) override;

    /** DLG-08: authored looks (Bertha's held look in C2_01) win over system gaze until cleared. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Conversation")
    void SetAuthoredGaze(FName Participant, FName LookAt);

    UFUNCTION(BlueprintCallable, Category = "TNWK|Conversation")
    void ClearAuthoredGaze(FName Participant);

    /** Binds a participant ID to the actor that voices and locates them. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Conversation")
    void RegisterParticipant(FName Participant, AActor* Actor);

    UFUNCTION(BlueprintCallable, Category = "TNWK|Conversation")
    void UnregisterParticipant(FName Participant);

    /** Prototype line data until US-AUD-02's line database is set with `SetLineSource`. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Conversation")
    void RegisterLineSet(const UTNWKLineSetAsset* LineSet);

    UFUNCTION(BlueprintCallable, Category = "TNWK|Conversation")
    void ApplyTuning(const UTNWKConversationTuningAsset* TuningAsset);

    /** Starts a conversation from a definition built in code (cinematics, tests, the bark scheduler). */
    FTNWKConversationHandle StartConversationFromDefinition(const TSharedRef<const FTNWKConversationDefinition>& Definition,
        const FTNWKConversationStartParams& Params);

    /** Replaces the voice backend (the Wwise backend, or the stub in functional tests). */
    void SetVoiceBackend(TSharedPtr<ITNWKVoiceBackend> InBackend);

    /** Replaces the built-in line table (US-AUD-02's `UTNWKLineDatabase`). Null restores the built-in table. */
    void SetLineSource(const ITNWKLineSource* InLineSource);

    /** Read-only conditions over `IStoryState` (US-AUD-02). */
    void SetConditionEvaluator(const ITNWKLineConditionEvaluator* InEvaluator);

    FTNWKConversationScheduler& GetScheduler() { return *Scheduler; }

    // ITNWKParticipantLocator
    virtual bool GetParticipantLocation(FName Participant, FVector& OutLocation) const override;
    virtual AActor* GetParticipantEmitter(FName Participant) const override;

    UPROPERTY(BlueprintAssignable, Category = "TNWK|Conversation")
    FTNWKOnLineEvent OnLineStarted;

    UPROPERTY(BlueprintAssignable, Category = "TNWK|Conversation")
    FTNWKOnLineEvent OnLineEnded;

    UPROPERTY(BlueprintAssignable, Category = "TNWK|Conversation")
    FTNWKOnSubtitleEvent OnSubtitle;

    UPROPERTY(BlueprintAssignable, Category = "TNWK|Conversation")
    FTNWKOnChoiceOffered OnChoiceOffered;

    UPROPERTY(BlueprintAssignable, Category = "TNWK|Conversation")
    FTNWKOnChoiceResolved OnChoiceResolved;

    UPROPERTY(BlueprintAssignable, Category = "TNWK|Conversation")
    FTNWKOnInterrupted OnInterrupted;

    UPROPERTY(BlueprintAssignable, Category = "TNWK|Conversation")
    FTNWKOnResumed OnResumed;

    UPROPERTY(BlueprintAssignable, Category = "TNWK|Conversation")
    FTNWKOnConversationEnded OnEnded;

    UPROPERTY(BlueprintAssignable, Category = "TNWK|Conversation")
    FTNWKOnGazeRequested OnGazeRequested;

protected:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
    void BindSchedulerEvents();
    void DrawDebug();

    TUniquePtr<FTNWKConversationScheduler> Scheduler;
    TSharedPtr<ITNWKVoiceBackend> Backend;
    FTNWKLineTable LineTable;
    FTNWKConversationDirectorTuning Tuning;
    TMap<FName, TWeakObjectPtr<AActor>> Participants;
    TMap<FObjectKey, TSharedRef<const FTNWKConversationDefinition>> DefinitionCache;
    float DebugAccumulator = 0.f;
};
