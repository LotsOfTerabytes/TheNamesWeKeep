// The Names We Keep: unofficial fan concept. Original work.

#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "Interaction/TNWKInteractionTypes.h"
#include "TNWKInteractableComponent.generated.h"

class UTNWKInteractableDefinition;
class UTNWKVerbTable;
class UTNWKInteractableSubsystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTNWKInteractionEventSignature, const FTNWKInteractionEvent&, Event);
DECLARE_MULTICAST_DELEGATE_OneParam(FTNWKInteractionEventNative, const FTNWKInteractionEvent&);

/** Runtime record of one interactor's interaction. Not reflected; never saved directly. */
struct FTNWKActiveInteractionRecord
{
    FName VerbId;
    FName SlotId;
    TWeakObjectPtr<UObject> Interactor;
    ETNWKInteractorKind Kind = ETNWKInteractorKind::Player;
    ETNWKHoldClass HoldClass = ETNWKHoldClass::Hold;
    ETNWKInteractionPhase Phase = ETNWKInteractionPhase::Holding;
    float HoldSeconds = 0.0f;
    float ElapsedSeconds = 0.0f;
    bool bToggle = false;
    bool bMandatory = false;
    bool bKeepProgress = false;
    /** Button held (or toggled on); progress fills only while true. */
    bool bInputActive = false;
    /** The slot was claimed by this interaction (released again if it is cancelled). */
    bool bClaimedSlotHere = false;

    float GetProgress() const
    {
        if (Phase == ETNWKInteractionPhase::Committed)
        {
            return 1.0f;
        }
        return HoldSeconds > 0.0f ? FMath::Clamp(ElapsedSeconds / HoldSeconds, 0.0f, 1.0f) : 0.0f;
    }
};

/** A carrier slot claim. Claims carry an owner, so a co-op build could claim per player. */
struct FTNWKSlotClaimRecord
{
    FName SlotId;
    TWeakObjectPtr<UObject> Owner;
    ETNWKInteractorKind Kind = ETNWKInteractorKind::Player;
};

/**
 * Binds an interactable definition to an actor and holds its runtime state (US-ANI-02).
 * The story text names this the Handle component; handles, approach points and close views
 * are in this component's space, so place it at the object's reference frame.
 *
 * Rules it enforces:
 * - Hold progress is time-based only. The number of presses never matters (D-CH-08).
 * - The player's hold time and toggle setting apply to every verb (INT-12).
 * - Mandatory verbs cannot fail; releasing their hold pauses progress (INT-13).
 * - Any interaction can be interrupted and resumed from its last stable state (INT-10).
 *
 * Ticks only while a hold is filling; otherwise costs nothing per frame.
 */
UCLASS(ClassGroup = (TNWK), meta = (BlueprintSpawnableComponent, DisplayName = "TNWK Interactable"))
class TNWKANIMATION_API UTNWKInteractableComponent : public USceneComponent
{
    GENERATED_BODY()

public:
    UTNWKInteractableComponent();

    // Binding ------------------------------------------------------------------------------

    /** Soft reference so many actors share one definition; loaded asynchronously at BeginPlay. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interactable")
    TSoftObjectPtr<UTNWKInteractableDefinition> Definition;

    /** Binds a loaded definition and resets runtime state to its initial state. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Interaction")
    void BindDefinition(UTNWKInteractableDefinition* InDefinition);

    /** Overrides the verb table (tests, tools); otherwise the subsystem's or settings' table is used. */
    void SetVerbTable(const UTNWKVerbTable* InVerbTable);

    UFUNCTION(BlueprintPure, Category = "TNWK|Interaction")
    UTNWKInteractableDefinition* GetDefinition() const { return BoundDefinition; }

    UFUNCTION(BlueprintPure, Category = "TNWK|Interaction")
    FName GetInteractableId() const;

    UFUNCTION(BlueprintPure, Category = "TNWK|Interaction")
    float GetMassKg() const;

    // Input from interactors ---------------------------------------------------------------

    /**
     * The interactor pressed the verb's button. Starts the verb, resumes a hold that was
     * interrupted or released, or, in toggle mode, pauses a running hold. SlotId may be None to
     * take the first free carrier slot.
     */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Interaction")
    ETNWKInteractionResult PressVerb(const FTNWKInteractorContext& Interactor, FName VerbId, FName SlotId = NAME_None);

    /**
     * The interactor released the button. In hold mode a non-mandatory hold is cancelled with no
     * penalty; a mandatory one pauses with its progress kept. Ignored in toggle mode.
     */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Interaction")
    ETNWKInteractionResult ReleaseVerb(const FTNWKInteractorContext& Interactor, FName VerbId);

    /** Starts a promptless verb through the Scene API (C5_05's lay); also any other verb. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Interaction")
    ETNWKInteractionResult StartFromScene(const FTNWKInteractorContext& Interactor, FName VerbId, FName SlotId = NAME_None);

    /** A performer (carry, pin lift) reports the committed action has finished. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Interaction")
    ETNWKInteractionResult CompleteInteraction(UObject* Interactor, FName VerbId);

    /** Fails an optional verb (follows its OnVerbFailed transition). Refused for mandatory verbs (INT-13). */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Interaction")
    ETNWKInteractionResult FailInteraction(UObject* Interactor, FName VerbId);

    /**
     * Interrupts the interactor's interaction, or every interaction when Interactor is null
     * (a threat or a scene trigger). Unstable states go to their InterruptTo state (a safe
     * set-down) and a resume record is kept. Returns true when anything was interrupted.
     */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Interaction")
    bool InterruptInteraction(UObject* Interactor, ETNWKInterruptCause Cause);

    UFUNCTION(BlueprintPure, Category = "TNWK|Interaction")
    bool CanResume(const FTNWKInteractorContext& Interactor) const;

    /** Resumes from the last stable state with hold progress kept. PressVerb does this too. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Interaction")
    ETNWKInteractionResult ResumeInteraction(const FTNWKInteractorContext& Interactor);

    /** Advances filling holds. Called by TickComponent; public for drivers and tests. */
    void AdvanceHolds(float DeltaSeconds);

    // Carrier slots ------------------------------------------------------------------------

    /** Claims a slot (AI partners, Smart Object glue). Claims carry an owner. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Interaction")
    bool ClaimSlot(const FTNWKInteractorContext& Interactor, FName SlotId);

    UFUNCTION(BlueprintCallable, Category = "TNWK|Interaction")
    bool ReleaseSlot(UObject* Interactor, FName SlotId);

    UFUNCTION(BlueprintPure, Category = "TNWK|Interaction")
    UObject* GetSlotClaimant(FName SlotId) const;

    UFUNCTION(BlueprintPure, Category = "TNWK|Interaction")
    int32 GetClaimedSlotCount() const { return Claims.Num(); }

    /** First slot that is free or already held by Interactor; None when there is none. */
    UFUNCTION(BlueprintPure, Category = "TNWK|Interaction")
    FName FindSlotFor(UObject* Interactor) const;

    // State --------------------------------------------------------------------------------

    UFUNCTION(BlueprintPure, Category = "TNWK|Interaction")
    FName GetCurrentState() const { return CurrentState; }

    UFUNCTION(BlueprintPure, Category = "TNWK|Interaction")
    FName GetLastStableState() const { return LastStableState; }

    /** Script transition (mission scripts, scenes). Refused unless a Script transition allows it. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Interaction")
    bool SetState(FName NewState);

    /** Sets any defined state with no transition check, for loads and the variant resolver. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Interaction")
    bool ForceState(FName NewState);

    UFUNCTION(BlueprintPure, Category = "TNWK|Interaction")
    bool IsConstraintEngaged(FName ConstraintId) const;

    /** Releases a constraint from outside (a linked pin object, a script). */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Interaction")
    bool ReleaseConstraint(FName ConstraintId, UObject* Interactor = nullptr);

    // Queries ------------------------------------------------------------------------------

    /**
     * Verbs the interactor can use now, with their hold time and toggle setting (US-UI-01).
     * A verb whose preconditions fail is left out, so no prompt is ever shown greyed out.
     */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Interaction")
    void GetAvailableVerbs(const FTNWKInteractorContext& Interactor, TArray<FTNWKAvailableVerb>& OutVerbs) const;

    UFUNCTION(BlueprintPure, Category = "TNWK|Interaction")
    bool IsVerbAvailable(const FTNWKInteractorContext& Interactor, FName VerbId) const;

    /** The interactor's current hold progress 0..1 (paused or saved progress included). */
    UFUNCTION(BlueprintPure, Category = "TNWK|Interaction")
    float GetHoldProgress(UObject* Interactor) const;

    UFUNCTION(BlueprintPure, Category = "TNWK|Interaction")
    bool IsInteracting(UObject* Interactor) const;

    UFUNCTION(BlueprintPure, Category = "TNWK|Interaction")
    bool GetHandleWorldTransform(FName HandleId, FTransform& OutTransform) const;

    /** True when a hand coming from FromWorldLocation lies inside the handle's approach cone. */
    UFUNCTION(BlueprintPure, Category = "TNWK|Interaction")
    bool IsApproachAllowed(FName HandleId, const FVector& FromWorldLocation) const;

    /** Nearest approach point serving SlotId (None: any), as a world transform. */
    UFUNCTION(BlueprintPure, Category = "TNWK|Interaction")
    bool FindBestApproachPoint(const FVector& FromWorldLocation, FName SlotId, FName& OutPointId, FTransform& OutTransform) const;

    /** Close-view framing for a verb in world space (US-GPL-07 camera, scenes). */
    UFUNCTION(BlueprintPure, Category = "TNWK|Interaction")
    bool GetCloseView(FName VerbId, FTNWKCloseViewFraming& OutFraming, FTransform& OutCameraWorld) const;

    // Events from performers ---------------------------------------------------------------

    /** US-ANI-05's fit test reports a blocked load (bark DLG-12, rumble INP-04). */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Interaction")
    void ReportLoadBlocked(UObject* Interactor, FName ObstacleId, const FVector& WorldLocation);

    /** US-ANI-08 reports a visible contact (spoon on cup, gun on table). Unknown tags are refused. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Interaction")
    bool ReportSmallContact(FName ContactTag, float SpeedCmPerSecond, const FVector& WorldLocation);

    // Save ---------------------------------------------------------------------------------

    UFUNCTION(BlueprintPure, Category = "TNWK|Interaction")
    FTNWKInteractableSaveState GetSaveState() const;

    /** Restores state; active holds are dropped and resume records become open to anyone. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Interaction")
    bool ApplySaveState(const FTNWKInteractableSaveState& SaveState);

    // Events -------------------------------------------------------------------------------

    UPROPERTY(BlueprintAssignable, Category = "TNWK|Interaction")
    FTNWKInteractionEventSignature OnVerbStarted;

    /** The hold is complete and the action is committed (OnInteractionStable). */
    UPROPERTY(BlueprintAssignable, Category = "TNWK|Interaction")
    FTNWKInteractionEventSignature OnVerbStable;

    UPROPERTY(BlueprintAssignable, Category = "TNWK|Interaction")
    FTNWKInteractionEventSignature OnVerbCompleted;

    UPROPERTY(BlueprintAssignable, Category = "TNWK|Interaction")
    FTNWKInteractionEventSignature OnVerbInterrupted;

    UPROPERTY(BlueprintAssignable, Category = "TNWK|Interaction")
    FTNWKInteractionEventSignature OnStateChanged;

    UPROPERTY(BlueprintAssignable, Category = "TNWK|Interaction")
    FTNWKInteractionEventSignature OnConstraintReleased;

    UPROPERTY(BlueprintAssignable, Category = "TNWK|Interaction")
    FTNWKInteractionEventSignature OnLoadBlocked;

    UPROPERTY(BlueprintAssignable, Category = "TNWK|Interaction")
    FTNWKInteractionEventSignature OnSmallContact;

    /** Every event of every type, for C++ consumers (audio, rumble, the subsystem's stream). */
    FTNWKInteractionEventNative& OnInteractionEvent() { return InteractionEvent; }

    // UActorComponent
    virtual void OnRegister() override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
    ETNWKInteractionResult StartVerb(const FTNWKInteractorContext& Interactor, FName VerbId, FName SlotId, bool bFromScene, float InitialProgress, ETNWKInteractionPhase InitialPhase);
    bool CheckVerbPreconditions(const FTNWKVerbSpec& Spec, UObject* Interactor, bool bFromScene) const;
    float ResolveHoldSeconds(const FTNWKVerbSpec& Spec, const FTNWKInteractorContext& Interactor) const;
    bool ResolveToggle(const FTNWKVerbSpec& Spec, const FTNWKInteractorContext& Interactor) const;
    bool CanCommit(const FTNWKActiveInteractionRecord& Record) const;
    /** Commits Active[Index]; returns true when it also completed (the record is then gone). */
    bool CommitActive(int32 Index);
    void CompleteActive(int32 Index);
    void TryCommitWaiting();
    int32 FindActiveIndex(const UObject* Interactor) const;
    int32 FindResumeIndex(const UObject* Interactor) const;
    FName GetResumeVerb(const FTNWKInterruptSnapshot& Snapshot) const;
    bool SetStateInternal(FName NewState, UObject* Interactor, ETNWKInteractorKind Kind);
    bool ReleaseFirstEngaged(const FTNWKVerbSpec& Spec, UObject* Interactor, ETNWKInteractorKind Kind);
    void ClaimSlotInternal(UObject* Interactor, ETNWKInteractorKind Kind, FName SlotId);
    bool ReleaseSlotInternal(int32 ClaimIndex);
    void ReleaseClaimsOf(const UObject* Interactor);
    int32 CountClaims() const;
    void PruneStale();
    void UpdateTickEnabled();
    const UTNWKVerbTable* ResolveVerbTable() const;
    UTNWKInteractableSubsystem* GetInteractableSubsystem() const;
    void HandleDefinitionLoaded();

    FTNWKInteractionEvent MakeEvent(ETNWKInteractionEventType Type, UObject* Interactor, ETNWKInteractorKind Kind) const;
    void Broadcast(const FTNWKInteractionEvent& Event);

    UPROPERTY(Transient)
    TObjectPtr<UTNWKInteractableDefinition> BoundDefinition = nullptr;

    /** Resolved lazily; the subsystem (or the caller of SetVerbTable) keeps the table alive. */
    mutable TWeakObjectPtr<const UTNWKVerbTable> VerbTable;

    UPROPERTY(VisibleInstanceOnly, Transient, Category = "Interactable|Runtime")
    FName CurrentState;

    UPROPERTY(VisibleInstanceOnly, Transient, Category = "Interactable|Runtime")
    FName LastStableState;

    /** Constraints released so far, in release order. */
    UPROPERTY(VisibleInstanceOnly, Transient, Category = "Interactable|Runtime")
    TArray<FName> ReleasedConstraints;

    UPROPERTY(Transient)
    TArray<FTNWKInterruptSnapshot> PendingResumes;

    TArray<FTNWKActiveInteractionRecord> Active;
    TArray<FTNWKSlotClaimRecord> Claims;
    FTNWKInteractionEventNative InteractionEvent;
    bool bRegisteredWithSubsystem = false;
};
