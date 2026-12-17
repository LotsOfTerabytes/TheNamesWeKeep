// The Names We Keep: unofficial fan concept. Original work.

#include "Interaction/TNWKInteractableComponent.h"
#include "Interaction/TNWKInteractableDefinition.h"
#include "Interaction/TNWKInteractableSubsystem.h"
#include "Interaction/TNWKInteractionSettings.h"
#include "Interaction/TNWKVerbTable.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "TNWKInteractionLog.h"

namespace
{
    /** Float tolerance so a 0.8 s hold fed in 0.1 s steps commits on the eighth step. */
    constexpr float HoldCommitTolerance = 1.0e-4f;

    bool IsFailureResult(ETNWKInteractionResult Result)
    {
        switch (Result)
        {
        case ETNWKInteractionResult::Unavailable:
        case ETNWKInteractionResult::SlotTaken:
        case ETNWKInteractionResult::Busy:
        case ETNWKInteractionResult::NoDefinition:
        case ETNWKInteractionResult::InvalidInteractor:
        case ETNWKInteractionResult::Refused:
            return true;
        default:
            return false;
        }
    }
}

UTNWKInteractableComponent::UTNWKInteractableComponent()
{
    // Ticks only while a hold fills (CodingStandard.md: ticking off by default, named budget).
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;
    PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

// Binding ------------------------------------------------------------------------------------

void UTNWKInteractableComponent::OnRegister()
{
    Super::OnRegister();
    UTNWKInteractableDefinition* Loaded = Definition.Get();
    if (Loaded && Loaded != BoundDefinition)
    {
        BindDefinition(Loaded);
    }
}

void UTNWKInteractableComponent::BeginPlay()
{
    Super::BeginPlay();

    if (!BoundDefinition && !Definition.IsNull())
    {
        if (UAssetManager::IsInitialized())
        {
            UAssetManager::GetStreamableManager().RequestAsyncLoad(Definition.ToSoftObjectPath(),
                FStreamableDelegate::CreateUObject(this, &UTNWKInteractableComponent::HandleDefinitionLoaded));
        }
        else
        {
            BindDefinition(Definition.LoadSynchronous());
        }
    }

    if (UTNWKInteractableSubsystem* Subsystem = GetInteractableSubsystem())
    {
        Subsystem->RegisterInteractable(this);
        bRegisteredWithSubsystem = true;
    }
}

void UTNWKInteractableComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (bRegisteredWithSubsystem)
    {
        if (UTNWKInteractableSubsystem* Subsystem = GetInteractableSubsystem())
        {
            Subsystem->UnregisterInteractable(this);
        }
        bRegisteredWithSubsystem = false;
    }
    Active.Reset();
    Claims.Reset();
    Super::EndPlay(EndPlayReason);
}

void UTNWKInteractableComponent::HandleDefinitionLoaded()
{
    if (!BoundDefinition)
    {
        BindDefinition(Definition.Get());
    }
}

void UTNWKInteractableComponent::BindDefinition(UTNWKInteractableDefinition* InDefinition)
{
    BoundDefinition = InDefinition;
    Active.Reset();
    Claims.Reset();
    PendingResumes.Reset();
    ReleasedConstraints.Reset();
    CurrentState = NAME_None;
    LastStableState = NAME_None;

    if (BoundDefinition)
    {
        CurrentState = BoundDefinition->InitialState;
        const FTNWKStateDefinition* Initial = BoundDefinition->FindState(CurrentState);
        LastStableState = (Initial && Initial->bStable) ? CurrentState : FName();
        for (const FTNWKConstraintLink& Link : BoundDefinition->Constraints)
        {
            if (!Link.bEngagedAtStart)
            {
                ReleasedConstraints.Add(Link.ConstraintId);
            }
        }
    }
    UpdateTickEnabled();
}

void UTNWKInteractableComponent::SetVerbTable(const UTNWKVerbTable* InVerbTable)
{
    VerbTable = InVerbTable;
}

const UTNWKVerbTable* UTNWKInteractableComponent::ResolveVerbTable() const
{
    if (const UTNWKVerbTable* Cached = VerbTable.Get())
    {
        return Cached;
    }
    const UTNWKVerbTable* Resolved = nullptr;
    if (const UTNWKInteractableSubsystem* Subsystem = GetInteractableSubsystem())
    {
        Resolved = Subsystem->GetVerbTable();
    }
    if (!Resolved && !GetWorld())
    {
        // Editor tools and tests outside a world: read the settings directly.
        Resolved = UTNWKInteractionSettings::LoadVerbTable();
    }
    VerbTable = Resolved;
    return Resolved;
}

UTNWKInteractableSubsystem* UTNWKInteractableComponent::GetInteractableSubsystem() const
{
    const UWorld* World = GetWorld();
    return World ? World->GetSubsystem<UTNWKInteractableSubsystem>() : nullptr;
}

FName UTNWKInteractableComponent::GetInteractableId() const
{
    return BoundDefinition ? BoundDefinition->InteractableId : NAME_None;
}

float UTNWKInteractableComponent::GetMassKg() const
{
    return BoundDefinition ? BoundDefinition->MassKg : 0.0f;
}

// Hold rules ---------------------------------------------------------------------------------

float UTNWKInteractableComponent::ResolveHoldSeconds(const FTNWKVerbSpec& Spec, const FTNWKInteractorContext& Interactor) const
{
    if (Spec.HoldClass != ETNWKHoldClass::Hold)
    {
        return 0.0f;
    }
    // The player's accessibility setting applies to every verb; everyone else uses the authored pace.
    const float Seconds = Interactor.Kind == ETNWKInteractorKind::Player ? Interactor.Hold.HoldSeconds : Spec.DefaultHoldSeconds;
    return TNWKInteraction::ClampHoldSeconds(Seconds);
}

bool UTNWKInteractableComponent::ResolveToggle(const FTNWKVerbSpec& Spec, const FTNWKInteractorContext& Interactor) const
{
    return Interactor.Kind == ETNWKInteractorKind::Player
        && Interactor.Hold.bToggle
        && Spec.HoldClass != ETNWKHoldClass::Press;
}

bool UTNWKInteractableComponent::CheckVerbPreconditions(const FTNWKVerbSpec& Spec, UObject* Interactor, bool bFromScene) const
{
    if (Spec.bPromptless && !bFromScene)
    {
        return false;
    }
    if (!Spec.AvailableInStates.IsEmpty() && !Spec.AvailableInStates.Contains(CurrentState))
    {
        return false;
    }
    for (const FName ConstraintId : Spec.RequiresReleasedConstraints)
    {
        if (!ReleasedConstraints.Contains(ConstraintId))
        {
            return false;
        }
    }
    if (!Spec.ReleasesConstraints.IsEmpty())
    {
        bool bAnyEngaged = false;
        for (const FName ConstraintId : Spec.ReleasesConstraints)
        {
            bAnyEngaged |= IsConstraintEngaged(ConstraintId);
        }
        if (!bAnyEngaged)
        {
            return false;
        }
    }
    if (Spec.bUsesCarrierSlot && FindSlotFor(Interactor).IsNone())
    {
        return false;
    }
    return true;
}

bool UTNWKInteractableComponent::CanCommit(const FTNWKActiveInteractionRecord& Record) const
{
    const FTNWKVerbSpec* Spec = BoundDefinition ? BoundDefinition->FindVerb(Record.VerbId) : nullptr;
    if (!Spec || !Spec->bUsesCarrierSlot)
    {
        return true;
    }
    // Waiting for a partner is never a failure: the hold stays full until the slots are claimed.
    return CountClaims() >= FMath::Max(1, Spec->RequiredCarriers);
}

// Input --------------------------------------------------------------------------------------

ETNWKInteractionResult UTNWKInteractableComponent::PressVerb(const FTNWKInteractorContext& Interactor, FName VerbId, FName SlotId)
{
    if (!BoundDefinition)
    {
        return ETNWKInteractionResult::NoDefinition;
    }
    if (!Interactor.IsValid())
    {
        return ETNWKInteractionResult::InvalidInteractor;
    }

    const int32 ActiveIndex = FindActiveIndex(Interactor.Interactor);
    if (ActiveIndex != INDEX_NONE)
    {
        FTNWKActiveInteractionRecord& Record = Active[ActiveIndex];
        if (Record.VerbId != VerbId)
        {
            return ETNWKInteractionResult::Busy;
        }
        const bool bHolding = Record.Phase == ETNWKInteractionPhase::Holding;
        if (!bHolding && Record.HoldClass != ETNWKHoldClass::Sustain)
        {
            return ETNWKInteractionResult::Busy;
        }
        // A repeated press never adds progress: it only turns time-based filling on or off.
        Record.bInputActive = Record.bToggle ? !Record.bInputActive : true;
        const bool bNowActive = Record.bInputActive;
        if (!bNowActive)
        {
            FTNWKInteractionEvent Event = MakeEvent(ETNWKInteractionEventType::HoldPaused, Interactor.Interactor, Interactor.Kind);
            Event.VerbId = VerbId;
            Event.SlotId = Record.SlotId;
            Event.Progress = Record.GetProgress();
            UpdateTickEnabled();
            Broadcast(Event);
            return ETNWKInteractionResult::Paused;
        }
        UpdateTickEnabled();
        TryCommitWaiting();
        return ETNWKInteractionResult::Continued;
    }

    const int32 ResumeIndex = FindResumeIndex(Interactor.Interactor);
    if (ResumeIndex != INDEX_NONE && GetResumeVerb(PendingResumes[ResumeIndex]) == VerbId)
    {
        return ResumeInteraction(Interactor);
    }

    return StartVerb(Interactor, VerbId, SlotId, Interactor.Kind == ETNWKInteractorKind::Scene, 0.0f, ETNWKInteractionPhase::Holding);
}

ETNWKInteractionResult UTNWKInteractableComponent::StartFromScene(const FTNWKInteractorContext& Interactor, FName VerbId, FName SlotId)
{
    if (!BoundDefinition)
    {
        return ETNWKInteractionResult::NoDefinition;
    }
    if (!Interactor.IsValid())
    {
        return ETNWKInteractionResult::InvalidInteractor;
    }
    if (FindActiveIndex(Interactor.Interactor) != INDEX_NONE)
    {
        return ETNWKInteractionResult::Busy;
    }
    return StartVerb(Interactor, VerbId, SlotId, true, 0.0f, ETNWKInteractionPhase::Holding);
}

ETNWKInteractionResult UTNWKInteractableComponent::StartVerb(const FTNWKInteractorContext& Interactor, FName VerbId, FName SlotId,
    bool bFromScene, float InitialProgress, ETNWKInteractionPhase InitialPhase)
{
    const FTNWKVerbSpec* Spec = BoundDefinition->FindVerb(VerbId);
    if (!Spec || !CheckVerbPreconditions(*Spec, Interactor.Interactor, bFromScene))
    {
        return ETNWKInteractionResult::Unavailable;
    }

    FTNWKActiveInteractionRecord Record;
    Record.VerbId = VerbId;
    Record.Interactor = Interactor.Interactor;
    Record.Kind = Interactor.Kind;
    Record.HoldClass = Spec->HoldClass;
    Record.HoldSeconds = ResolveHoldSeconds(*Spec, Interactor);
    Record.bToggle = ResolveToggle(*Spec, Interactor);
    Record.bMandatory = BoundDefinition->IsVerbMandatory(*Spec, ResolveVerbTable());
    Record.bKeepProgress = Record.bMandatory || Spec->bKeepProgressOnRelease;
    Record.bInputActive = true;
    Record.ElapsedSeconds = FMath::Clamp(InitialProgress, 0.0f, 1.0f) * Record.HoldSeconds;

    if (Spec->bUsesCarrierSlot)
    {
        const FName UseSlot = SlotId.IsNone() ? FindSlotFor(Interactor.Interactor) : SlotId;
        if (!BoundDefinition->FindCarrierSlot(UseSlot))
        {
            return ETNWKInteractionResult::Unavailable;
        }
        const UObject* Claimant = GetSlotClaimant(UseSlot);
        if (Claimant && Claimant != Interactor.Interactor)
        {
            return ETNWKInteractionResult::SlotTaken;
        }
        Record.SlotId = UseSlot;
        if (!Claimant)
        {
            ClaimSlotInternal(Interactor.Interactor, Interactor.Kind, UseSlot);
            Record.bClaimedSlotHere = true;
        }
    }

    Active.Add(Record);

    FTNWKInteractionEvent Started = MakeEvent(ETNWKInteractionEventType::VerbStarted, Interactor.Interactor, Interactor.Kind);
    Started.VerbId = VerbId;
    Started.SlotId = Record.SlotId;
    Started.Progress = Record.GetProgress();
    Broadcast(Started);

    const int32 Index = FindActiveIndex(Interactor.Interactor);
    if (Index == INDEX_NONE || Active[Index].VerbId != VerbId)
    {
        // A listener ended it already.
        UpdateTickEnabled();
        return ETNWKInteractionResult::Started;
    }

    const bool bHoldFull = Active[Index].ElapsedSeconds >= Active[Index].HoldSeconds - HoldCommitTolerance;
    if ((InitialPhase == ETNWKInteractionPhase::Committed || bHoldFull) && CanCommit(Active[Index]))
    {
        const bool bCompleted = CommitActive(Index);
        UpdateTickEnabled();
        return bCompleted ? ETNWKInteractionResult::Completed : ETNWKInteractionResult::Committed;
    }

    UpdateTickEnabled();
    return ETNWKInteractionResult::Started;
}

ETNWKInteractionResult UTNWKInteractableComponent::ReleaseVerb(const FTNWKInteractorContext& Interactor, FName VerbId)
{
    const int32 Index = FindActiveIndex(Interactor.Interactor);
    if (Index == INDEX_NONE || Active[Index].VerbId != VerbId)
    {
        return ETNWKInteractionResult::Unavailable;
    }
    FTNWKActiveInteractionRecord& Record = Active[Index];
    if (Record.bToggle)
    {
        // Toggle mode: releasing the button does nothing; the next press pauses.
        return ETNWKInteractionResult::Continued;
    }

    const bool bHolding = Record.Phase == ETNWKInteractionPhase::Holding;
    if (bHolding && !Record.bKeepProgress)
    {
        // Letting go early is a change of mind, not a failure: the ring empties, nothing else happens.
        const FTNWKActiveInteractionRecord Removed = Record;
        Active.RemoveAt(Index);
        if (Removed.bClaimedSlotHere)
        {
            ReleaseSlot(Removed.Interactor.Get(), Removed.SlotId);
        }
        FTNWKInteractionEvent Event = MakeEvent(ETNWKInteractionEventType::VerbCancelled, Removed.Interactor.Get(), Removed.Kind);
        Event.VerbId = Removed.VerbId;
        Event.SlotId = Removed.SlotId;
        Event.Progress = Removed.GetProgress();
        UpdateTickEnabled();
        Broadcast(Event);
        return ETNWKInteractionResult::Cancelled;
    }

    if (bHolding || Record.HoldClass == ETNWKHoldClass::Sustain)
    {
        // INT-13: mandatory holds pause and keep their progress; sustained actions pause.
        Record.bInputActive = false;
        FTNWKInteractionEvent Event = MakeEvent(ETNWKInteractionEventType::HoldPaused, Record.Interactor.Get(), Record.Kind);
        Event.VerbId = Record.VerbId;
        Event.SlotId = Record.SlotId;
        Event.Progress = Record.GetProgress();
        UpdateTickEnabled();
        Broadcast(Event);
        return ETNWKInteractionResult::Paused;
    }
    return ETNWKInteractionResult::Continued;
}

void UTNWKInteractableComponent::AdvanceHolds(float DeltaSeconds)
{
    SCOPE_CYCLE_COUNTER(STAT_TNWKInteractableHolds);
    PruneStale();
    if (DeltaSeconds > 0.0f)
    {
        for (FTNWKActiveInteractionRecord& Record : Active)
        {
            if (Record.Phase == ETNWKInteractionPhase::Holding && Record.bInputActive)
            {
                Record.ElapsedSeconds = FMath::Min(Record.ElapsedSeconds + DeltaSeconds, Record.HoldSeconds);
            }
        }
    }
    TryCommitWaiting();
    UpdateTickEnabled();
}

void UTNWKInteractableComponent::TryCommitWaiting()
{
    TArray<TWeakObjectPtr<UObject>, TInlineAllocator<4>> Ready;
    for (const FTNWKActiveInteractionRecord& Record : Active)
    {
        if (Record.Phase == ETNWKInteractionPhase::Holding && Record.bInputActive
            && Record.ElapsedSeconds >= Record.HoldSeconds - HoldCommitTolerance)
        {
            Ready.Add(Record.Interactor);
        }
    }
    // Commits broadcast events and may complete (removing records), so look each one up again.
    for (const TWeakObjectPtr<UObject>& Who : Ready)
    {
        const int32 Index = FindActiveIndex(Who.Get());
        if (Index != INDEX_NONE && Active[Index].Phase == ETNWKInteractionPhase::Holding && CanCommit(Active[Index]))
        {
            CommitActive(Index);
        }
    }
}

bool UTNWKInteractableComponent::CommitActive(int32 Index)
{
    FTNWKActiveInteractionRecord& Record = Active[Index];
    Record.Phase = ETNWKInteractionPhase::Committed;
    Record.ElapsedSeconds = Record.HoldSeconds;
    const TWeakObjectPtr<UObject> Who = Record.Interactor;
    const FName VerbId = Record.VerbId;
    const ETNWKHoldClass HoldClass = Record.HoldClass;

    FTNWKInteractionEvent Stable = MakeEvent(ETNWKInteractionEventType::VerbStable, Who.Get(), Record.Kind);
    Stable.VerbId = VerbId;
    Stable.SlotId = Record.SlotId;
    Stable.Progress = 1.0f;
    Broadcast(Stable);

    const FTNWKVerbSpec* Spec = BoundDefinition ? BoundDefinition->FindVerb(VerbId) : nullptr;
    if (Spec && Spec->bCompleteOnCommit && HoldClass != ETNWKHoldClass::Sustain)
    {
        const int32 Current = FindActiveIndex(Who.Get());
        if (Current != INDEX_NONE && Active[Current].VerbId == VerbId)
        {
            CompleteActive(Current);
        }
        return true;
    }
    return false;
}

ETNWKInteractionResult UTNWKInteractableComponent::CompleteInteraction(UObject* Interactor, FName VerbId)
{
    const int32 Index = FindActiveIndex(Interactor);
    if (Index == INDEX_NONE || Active[Index].VerbId != VerbId)
    {
        return ETNWKInteractionResult::Unavailable;
    }
    if (Active[Index].Phase != ETNWKInteractionPhase::Committed)
    {
        // The hold must finish first; a performer cannot skip the player's hold.
        return ETNWKInteractionResult::Busy;
    }
    CompleteActive(Index);
    return ETNWKInteractionResult::Completed;
}

void UTNWKInteractableComponent::CompleteActive(int32 Index)
{
    const FTNWKActiveInteractionRecord Record = Active[Index];
    Active.RemoveAt(Index);
    UObject* Who = Record.Interactor.Get();

    if (const FTNWKVerbSpec* Spec = BoundDefinition ? BoundDefinition->FindVerb(Record.VerbId) : nullptr)
    {
        ReleaseFirstEngaged(*Spec, Who, Record.Kind);
        if (const FTNWKStateTransition* Transition = BoundDefinition->FindVerbTransition(
            CurrentState, Record.VerbId, ETNWKTransitionTrigger::OnVerbCompleted, &ReleasedConstraints))
        {
            SetStateInternal(Transition->ToState, Who, Record.Kind);
        }
        if (Spec->bReleasesSlotsOnComplete)
        {
            ReleaseClaimsOf(Who);
        }
    }

    // A completed verb supersedes this interactor's (and anyone's open) resume records.
    PendingResumes.RemoveAll([Who](const FTNWKInterruptSnapshot& Snapshot)
    {
        return !Snapshot.Interactor.IsValid() || Snapshot.Interactor.Get() == Who;
    });

    FTNWKInteractionEvent Event = MakeEvent(ETNWKInteractionEventType::VerbCompleted, Who, Record.Kind);
    Event.VerbId = Record.VerbId;
    Event.SlotId = Record.SlotId;
    Event.Progress = 1.0f;
    Event.ToState = CurrentState;
    UpdateTickEnabled();
    Broadcast(Event);
}

ETNWKInteractionResult UTNWKInteractableComponent::FailInteraction(UObject* Interactor, FName VerbId)
{
    const int32 Index = FindActiveIndex(Interactor);
    if (Index == INDEX_NONE || Active[Index].VerbId != VerbId)
    {
        return ETNWKInteractionResult::Unavailable;
    }
    if (Active[Index].bMandatory)
    {
        UE_LOG(LogTNWKInteraction, Log, TEXT("Refused to fail mandatory verb %s on %s (INT-13)."),
            *VerbId.ToString(), *GetInteractableId().ToString());
        return ETNWKInteractionResult::Refused;
    }

    const FTNWKActiveInteractionRecord Record = Active[Index];
    Active.RemoveAt(Index);
    UObject* Who = Record.Interactor.Get();
    if (Record.bClaimedSlotHere)
    {
        ReleaseSlot(Who, Record.SlotId);
    }
    if (const FTNWKStateTransition* Transition = BoundDefinition->FindVerbTransition(
        CurrentState, VerbId, ETNWKTransitionTrigger::OnVerbFailed, &ReleasedConstraints))
    {
        SetStateInternal(Transition->ToState, Who, Record.Kind);
    }
    FTNWKInteractionEvent Event = MakeEvent(ETNWKInteractionEventType::VerbFailed, Who, Record.Kind);
    Event.VerbId = VerbId;
    Event.SlotId = Record.SlotId;
    Event.Progress = Record.GetProgress();
    UpdateTickEnabled();
    Broadcast(Event);
    return ETNWKInteractionResult::Cancelled;
}

// Interrupt and resume (INT-10) ----------------------------------------------------------------

bool UTNWKInteractableComponent::InterruptInteraction(UObject* Interactor, ETNWKInterruptCause Cause)
{
    if (!BoundDefinition)
    {
        return false;
    }

    TArray<FTNWKInteractionEvent, TInlineAllocator<4>> Events;
    TArray<int32, TInlineAllocator<4>> NewSnapshots;

    // 1. Stop every matching interaction and remember where it was. Older resume records of
    //    the same interactors are dropped first, so the indices kept below stay valid.
    PendingResumes.RemoveAll([this, Interactor](const FTNWKInterruptSnapshot& Snapshot)
    {
        const UObject* Owner = Snapshot.Interactor.Get();
        return Owner && (Interactor ? Owner == Interactor : FindActiveIndex(Owner) != INDEX_NONE);
    });
    for (int32 Index = Active.Num() - 1; Index >= 0; --Index)
    {
        const FTNWKActiveInteractionRecord& Record = Active[Index];
        if (Interactor && Record.Interactor.Get() != Interactor)
        {
            continue;
        }
        UObject* Who = Record.Interactor.Get();

        FTNWKInterruptSnapshot Snapshot;
        Snapshot.VerbId = Record.VerbId;
        Snapshot.SlotId = Record.SlotId;
        Snapshot.Progress = Record.GetProgress();
        Snapshot.Phase = Record.Phase;
        Snapshot.Cause = Cause;
        Snapshot.InteractorKind = Record.Kind;
        Snapshot.Interactor = Record.Interactor;
        NewSnapshots.Add(PendingResumes.Add(Snapshot));

        FTNWKInteractionEvent Event = MakeEvent(ETNWKInteractionEventType::VerbInterrupted, Who, Record.Kind);
        Event.VerbId = Record.VerbId;
        Event.SlotId = Record.SlotId;
        Event.Progress = Snapshot.Progress;
        Event.InterruptCause = Cause;
        Events.Add(Event);

        Active.RemoveAt(Index);
    }

    // 2. An unstable state (carried) goes to its safe state (set_down), never a drop.
    const FName FromState = CurrentState;
    FName SafeState = NAME_None;
    if (const FTNWKStateDefinition* State = BoundDefinition->FindState(CurrentState))
    {
        if (!State->bStable)
        {
            SafeState = State->InterruptTo.IsNone() ? LastStableState : State->InterruptTo;
            if (SafeState == CurrentState || !BoundDefinition->FindState(SafeState))
            {
                SafeState = NAME_None;
            }
        }
    }

    if (!SafeState.IsNone())
    {
        const FTNWKStateDefinition* Safe = BoundDefinition->FindState(SafeState);
        for (const int32 SnapshotIndex : NewSnapshots)
        {
            FTNWKInterruptSnapshot& Snapshot = PendingResumes[SnapshotIndex];
            Snapshot.ResumeToState = FromState;
            // A verb that is not offered in the safe state (Turn while set down) resumes as the
            // pick-up that leads back to the interrupted state, with fresh progress.
            const FTNWKVerbSpec* Spec = BoundDefinition->FindVerb(Snapshot.VerbId);
            const bool bOfferedInSafeState = Spec && Safe
                && (Spec->AvailableInStates.IsEmpty() || Spec->AvailableInStates.Contains(SafeState));
            if (!bOfferedInSafeState)
            {
                Snapshot.VerbId = NAME_None;
                Snapshot.Progress = 0.0f;
                Snapshot.Phase = ETNWKInteractionPhase::Holding;
            }
        }
        if (NewSnapshots.IsEmpty())
        {
            FTNWKInterruptSnapshot Snapshot;
            Snapshot.ResumeToState = FromState;
            Snapshot.Cause = Cause;
            Snapshot.Interactor = Interactor;
            PendingResumes.Add(Snapshot);

            FTNWKInteractionEvent Event = MakeEvent(ETNWKInteractionEventType::VerbInterrupted, Interactor, ETNWKInteractorKind::Player);
            Event.InterruptCause = Cause;
            Event.FromState = FromState;
            Event.ToState = SafeState;
            Events.Add(Event);
        }
    }

    if (Events.IsEmpty())
    {
        return false;
    }

    // Hands come off the load: the carriers' claims end with the set-down.
    if (Interactor)
    {
        ReleaseClaimsOf(Interactor);
    }
    else
    {
        while (!Claims.IsEmpty())
        {
            ReleaseSlotInternal(Claims.Num() - 1);
        }
    }

    if (!SafeState.IsNone())
    {
        SetStateInternal(SafeState, Interactor, ETNWKInteractorKind::Scene);
    }
    UpdateTickEnabled();
    for (const FTNWKInteractionEvent& Event : Events)
    {
        Broadcast(Event);
    }
    return true;
}

FName UTNWKInteractableComponent::GetResumeVerb(const FTNWKInterruptSnapshot& Snapshot) const
{
    if (!Snapshot.VerbId.IsNone())
    {
        return Snapshot.VerbId;
    }
    if (!BoundDefinition || Snapshot.ResumeToState.IsNone())
    {
        return NAME_None;
    }
    // The verb whose completion leads from here back to the interrupted state (Carry).
    int32 BestRank = INDEX_NONE;
    FName BestVerb = NAME_None;
    for (const FTNWKStateTransition& Transition : BoundDefinition->Transitions)
    {
        if (Transition.Trigger != ETNWKTransitionTrigger::OnVerbCompleted || Transition.ToState != Snapshot.ResumeToState)
        {
            continue;
        }
        const int32 Rank = UTNWKInteractableDefinition::RankTransition(Transition, CurrentState, &ReleasedConstraints);
        if (Rank > BestRank)
        {
            BestRank = Rank;
            BestVerb = Transition.VerbId;
        }
    }
    return BestVerb;
}

bool UTNWKInteractableComponent::CanResume(const FTNWKInteractorContext& Interactor) const
{
    if (!BoundDefinition || !Interactor.IsValid() || FindActiveIndex(Interactor.Interactor) != INDEX_NONE)
    {
        return false;
    }
    const int32 Index = FindResumeIndex(Interactor.Interactor);
    if (Index == INDEX_NONE)
    {
        return false;
    }
    const FTNWKVerbSpec* Spec = BoundDefinition->FindVerb(GetResumeVerb(PendingResumes[Index]));
    return Spec && CheckVerbPreconditions(*Spec, Interactor.Interactor, true);
}

ETNWKInteractionResult UTNWKInteractableComponent::ResumeInteraction(const FTNWKInteractorContext& Interactor)
{
    if (!BoundDefinition)
    {
        return ETNWKInteractionResult::NoDefinition;
    }
    if (!Interactor.IsValid())
    {
        return ETNWKInteractionResult::InvalidInteractor;
    }
    if (FindActiveIndex(Interactor.Interactor) != INDEX_NONE)
    {
        return ETNWKInteractionResult::Busy;
    }
    const int32 Index = FindResumeIndex(Interactor.Interactor);
    if (Index == INDEX_NONE)
    {
        return ETNWKInteractionResult::Unavailable;
    }

    const FTNWKInterruptSnapshot Snapshot = PendingResumes[Index];
    const FName VerbId = GetResumeVerb(Snapshot);
    if (VerbId.IsNone())
    {
        return ETNWKInteractionResult::Unavailable;
    }
    const bool bSameVerb = Snapshot.VerbId == VerbId;
    PendingResumes.RemoveAt(Index);

    // Resuming may restart a promptless verb that a scene started, so scene preconditions apply.
    const ETNWKInteractionResult Result = StartVerb(Interactor, VerbId, Snapshot.SlotId, true,
        bSameVerb ? Snapshot.Progress : 0.0f,
        bSameVerb ? Snapshot.Phase : ETNWKInteractionPhase::Holding);
    if (IsFailureResult(Result))
    {
        PendingResumes.Insert(Snapshot, FMath::Min(Index, PendingResumes.Num()));
        return Result;
    }

    FTNWKInteractionEvent Event = MakeEvent(ETNWKInteractionEventType::VerbResumed, Interactor.Interactor, Interactor.Kind);
    Event.VerbId = VerbId;
    Event.SlotId = Snapshot.SlotId;
    Event.Progress = GetHoldProgress(Interactor.Interactor);
    Event.InterruptCause = Snapshot.Cause;
    Broadcast(Event);
    return Result == ETNWKInteractionResult::Completed ? Result : ETNWKInteractionResult::Resumed;
}

int32 UTNWKInteractableComponent::FindActiveIndex(const UObject* Interactor) const
{
    if (!Interactor)
    {
        return INDEX_NONE;
    }
    return Active.IndexOfByPredicate([Interactor](const FTNWKActiveInteractionRecord& Record)
    {
        return Record.Interactor.Get() == Interactor;
    });
}

int32 UTNWKInteractableComponent::FindResumeIndex(const UObject* Interactor) const
{
    int32 OpenIndex = INDEX_NONE;
    for (int32 Index = 0; Index < PendingResumes.Num(); ++Index)
    {
        const FTNWKInterruptSnapshot& Snapshot = PendingResumes[Index];
        if (Interactor && Snapshot.Interactor.Get() == Interactor)
        {
            return Index;
        }
        if (!Snapshot.Interactor.IsValid() && OpenIndex == INDEX_NONE)
        {
            OpenIndex = Index;
        }
    }
    return OpenIndex;
}

// Slots --------------------------------------------------------------------------------------

bool UTNWKInteractableComponent::ClaimSlot(const FTNWKInteractorContext& Interactor, FName SlotId)
{
    if (!BoundDefinition || !Interactor.IsValid() || !BoundDefinition->FindCarrierSlot(SlotId))
    {
        return false;
    }
    const UObject* Claimant = GetSlotClaimant(SlotId);
    if (Claimant && Claimant != Interactor.Interactor)
    {
        return false;
    }
    if (!Claimant)
    {
        ClaimSlotInternal(Interactor.Interactor, Interactor.Kind, SlotId);
    }
    // A partner taking the other end lets a waiting hold commit straight away.
    TryCommitWaiting();
    UpdateTickEnabled();
    return true;
}

void UTNWKInteractableComponent::ClaimSlotInternal(UObject* Interactor, ETNWKInteractorKind Kind, FName SlotId)
{
    PruneStale();
    FTNWKSlotClaimRecord& Claim = Claims.AddDefaulted_GetRef();
    Claim.SlotId = SlotId;
    Claim.Owner = Interactor;
    Claim.Kind = Kind;

    FTNWKInteractionEvent Event = MakeEvent(ETNWKInteractionEventType::SlotClaimed, Interactor, Kind);
    Event.SlotId = SlotId;
    Broadcast(Event);
}

bool UTNWKInteractableComponent::ReleaseSlot(UObject* Interactor, FName SlotId)
{
    const int32 Index = Claims.IndexOfByPredicate([Interactor, SlotId](const FTNWKSlotClaimRecord& Claim)
    {
        return Claim.SlotId == SlotId && Claim.Owner.Get() == Interactor;
    });
    return Index != INDEX_NONE && ReleaseSlotInternal(Index);
}

bool UTNWKInteractableComponent::ReleaseSlotInternal(int32 ClaimIndex)
{
    if (!Claims.IsValidIndex(ClaimIndex))
    {
        return false;
    }
    const FTNWKSlotClaimRecord Claim = Claims[ClaimIndex];
    Claims.RemoveAt(ClaimIndex);
    FTNWKInteractionEvent Event = MakeEvent(ETNWKInteractionEventType::SlotReleased, Claim.Owner.Get(), Claim.Kind);
    Event.SlotId = Claim.SlotId;
    Broadcast(Event);
    return true;
}

void UTNWKInteractableComponent::ReleaseClaimsOf(const UObject* Interactor)
{
    if (!Interactor)
    {
        return;
    }
    for (int32 Index = Claims.Num() - 1; Index >= 0; --Index)
    {
        if (Claims.IsValidIndex(Index) && Claims[Index].Owner.Get() == Interactor)
        {
            ReleaseSlotInternal(Index);
        }
    }
}

UObject* UTNWKInteractableComponent::GetSlotClaimant(FName SlotId) const
{
    for (const FTNWKSlotClaimRecord& Claim : Claims)
    {
        if (Claim.SlotId == SlotId && Claim.Owner.IsValid())
        {
            return Claim.Owner.Get();
        }
    }
    return nullptr;
}

FName UTNWKInteractableComponent::FindSlotFor(UObject* Interactor) const
{
    if (!BoundDefinition)
    {
        return NAME_None;
    }
    for (const FTNWKSlotClaimRecord& Claim : Claims)
    {
        if (Interactor && Claim.Owner.Get() == Interactor)
        {
            return Claim.SlotId;
        }
    }
    // Lifting slots first; a steadying slot is taken only when nothing else is free.
    FName SteadySlot = NAME_None;
    for (const FTNWKCarrierSlot& Slot : BoundDefinition->CarrierSlots)
    {
        if (GetSlotClaimant(Slot.SlotId))
        {
            continue;
        }
        if (!Slot.bSteadyOnly)
        {
            return Slot.SlotId;
        }
        if (SteadySlot.IsNone())
        {
            SteadySlot = Slot.SlotId;
        }
    }
    return SteadySlot;
}

int32 UTNWKInteractableComponent::CountClaims() const
{
    int32 Count = 0;
    for (const FTNWKSlotClaimRecord& Claim : Claims)
    {
        Count += Claim.Owner.IsValid() ? 1 : 0;
    }
    return Count;
}

void UTNWKInteractableComponent::PruneStale()
{
    // Interactors that were destroyed mid-interaction leave no claims or holds behind.
    Active.RemoveAll([](const FTNWKActiveInteractionRecord& Record) { return !Record.Interactor.IsValid(); });
    Claims.RemoveAll([](const FTNWKSlotClaimRecord& Claim) { return !Claim.Owner.IsValid(); });
}

// State --------------------------------------------------------------------------------------

bool UTNWKInteractableComponent::SetState(FName NewState)
{
    if (!BoundDefinition || !BoundDefinition->FindState(NewState))
    {
        return false;
    }
    if (NewState == CurrentState)
    {
        return true;
    }
    if (!BoundDefinition->FindScriptTransition(CurrentState, NewState))
    {
        UE_LOG(LogTNWKInteraction, Log, TEXT("No script transition from %s to %s on %s."),
            *CurrentState.ToString(), *NewState.ToString(), *GetInteractableId().ToString());
        return false;
    }
    return SetStateInternal(NewState, nullptr, ETNWKInteractorKind::Scene);
}

bool UTNWKInteractableComponent::ForceState(FName NewState)
{
    if (!BoundDefinition)
    {
        return false;
    }
    if (!NewState.IsNone() && !BoundDefinition->FindState(NewState))
    {
        return false;
    }
    SetStateInternal(NewState, nullptr, ETNWKInteractorKind::Scene);
    return true;
}

bool UTNWKInteractableComponent::SetStateInternal(FName NewState, UObject* Interactor, ETNWKInteractorKind Kind)
{
    if (NewState == CurrentState)
    {
        return false;
    }
    const FName OldState = CurrentState;
    CurrentState = NewState;
    const FTNWKStateDefinition* State = BoundDefinition ? BoundDefinition->FindState(NewState) : nullptr;
    if (State && State->bStable)
    {
        LastStableState = NewState;
    }
    FTNWKInteractionEvent Event = MakeEvent(ETNWKInteractionEventType::StateChanged, Interactor, Kind);
    Event.FromState = OldState;
    Event.ToState = NewState;
    Broadcast(Event);
    return true;
}

bool UTNWKInteractableComponent::IsConstraintEngaged(FName ConstraintId) const
{
    return BoundDefinition && BoundDefinition->FindConstraint(ConstraintId) && !ReleasedConstraints.Contains(ConstraintId);
}

bool UTNWKInteractableComponent::ReleaseConstraint(FName ConstraintId, UObject* Interactor)
{
    if (!IsConstraintEngaged(ConstraintId))
    {
        return false;
    }
    ReleasedConstraints.Add(ConstraintId);
    FTNWKInteractionEvent Event = MakeEvent(ETNWKInteractionEventType::ConstraintReleased, Interactor, ETNWKInteractorKind::Player);
    if (const FTNWKActiveInteractionRecord* Record = Active.FindByPredicate(
        [Interactor](const FTNWKActiveInteractionRecord& R) { return Interactor && R.Interactor.Get() == Interactor; }))
    {
        Event.InteractorKind = Record->Kind;
    }
    Event.ConstraintId = ConstraintId;
    Broadcast(Event);
    return true;
}

bool UTNWKInteractableComponent::ReleaseFirstEngaged(const FTNWKVerbSpec& Spec, UObject* Interactor, ETNWKInteractorKind Kind)
{
    for (const FName ConstraintId : Spec.ReleasesConstraints)
    {
        if (IsConstraintEngaged(ConstraintId))
        {
            ReleasedConstraints.Add(ConstraintId);
            FTNWKInteractionEvent Event = MakeEvent(ETNWKInteractionEventType::ConstraintReleased, Interactor, Kind);
            Event.VerbId = Spec.VerbId;
            Event.ConstraintId = ConstraintId;
            Broadcast(Event);
            return true;
        }
    }
    return false;
}

// Queries ------------------------------------------------------------------------------------

void UTNWKInteractableComponent::GetAvailableVerbs(const FTNWKInteractorContext& Interactor, TArray<FTNWKAvailableVerb>& OutVerbs) const
{
    SCOPE_CYCLE_COUNTER(STAT_TNWKInteractableQueries);
    OutVerbs.Reset();
    if (!BoundDefinition || !Interactor.IsValid())
    {
        return;
    }
    const UTNWKVerbTable* Table = ResolveVerbTable();
    const bool bFromScene = Interactor.Kind == ETNWKInteractorKind::Scene;
    const int32 ActiveIndex = FindActiveIndex(Interactor.Interactor);
    const int32 ResumeIndex = FindResumeIndex(Interactor.Interactor);

    for (const FTNWKVerbSpec& Spec : BoundDefinition->Verbs)
    {
        if (!CheckVerbPreconditions(Spec, Interactor.Interactor, bFromScene))
        {
            continue;
        }
        FTNWKAvailableVerb& Verb = OutVerbs.AddDefaulted_GetRef();
        Verb.VerbId = Spec.VerbId;
        Verb.HoldClass = Spec.HoldClass;
        Verb.HoldSeconds = ResolveHoldSeconds(Spec, Interactor);
        Verb.bToggle = ResolveToggle(Spec, Interactor);
        Verb.bMandatory = BoundDefinition->IsVerbMandatory(Spec, Table);
        Verb.SlotId = Spec.bUsesCarrierSlot ? FindSlotFor(Interactor.Interactor) : FName();
        if (const FTNWKVerbRow* Row = Table ? Table->FindVerb(Spec.VerbId) : nullptr)
        {
            Verb.PromptText = Row->PromptText;
            Verb.ButtonRole = Row->DefaultRole;
        }
        else
        {
            Verb.PromptText = FText::FromName(Spec.VerbId);
        }
        if (ActiveIndex != INDEX_NONE && Active[ActiveIndex].VerbId == Spec.VerbId)
        {
            Verb.Progress = Active[ActiveIndex].GetProgress();
        }
        else if (ResumeIndex != INDEX_NONE && PendingResumes[ResumeIndex].VerbId == Spec.VerbId)
        {
            Verb.Progress = PendingResumes[ResumeIndex].Progress;
        }
    }
}

bool UTNWKInteractableComponent::IsVerbAvailable(const FTNWKInteractorContext& Interactor, FName VerbId) const
{
    const FTNWKVerbSpec* Spec = BoundDefinition ? BoundDefinition->FindVerb(VerbId) : nullptr;
    return Spec && Interactor.IsValid()
        && CheckVerbPreconditions(*Spec, Interactor.Interactor, Interactor.Kind == ETNWKInteractorKind::Scene);
}

float UTNWKInteractableComponent::GetHoldProgress(UObject* Interactor) const
{
    const int32 ActiveIndex = FindActiveIndex(Interactor);
    if (ActiveIndex != INDEX_NONE)
    {
        return Active[ActiveIndex].GetProgress();
    }
    for (const FTNWKInterruptSnapshot& Snapshot : PendingResumes)
    {
        if (Interactor && Snapshot.Interactor.Get() == Interactor)
        {
            return Snapshot.Progress;
        }
    }
    return 0.0f;
}

bool UTNWKInteractableComponent::IsInteracting(UObject* Interactor) const
{
    return FindActiveIndex(Interactor) != INDEX_NONE;
}

bool UTNWKInteractableComponent::GetHandleWorldTransform(FName HandleId, FTransform& OutTransform) const
{
    const FTNWKHandle* Handle = BoundDefinition ? BoundDefinition->FindHandle(HandleId) : nullptr;
    if (!Handle)
    {
        return false;
    }
    OutTransform = FTransform(Handle->Rotation, Handle->Location) * GetComponentTransform();
    return true;
}

bool UTNWKInteractableComponent::IsApproachAllowed(FName HandleId, const FVector& FromWorldLocation) const
{
    const FTNWKHandle* Handle = BoundDefinition ? BoundDefinition->FindHandle(HandleId) : nullptr;
    if (!Handle || Handle->ApproachDirection.IsNearlyZero())
    {
        return false;
    }
    const FTransform& ComponentTransform = GetComponentTransform();
    const FVector HandleWorld = ComponentTransform.TransformPosition(Handle->Location);
    const FVector ToInteractor = (FromWorldLocation - HandleWorld).GetSafeNormal();
    if (ToInteractor.IsNearlyZero())
    {
        return true;
    }
    const FVector ConeAxis = ComponentTransform.TransformVectorNoScale(Handle->ApproachDirection.GetSafeNormal());
    const double CosHalfAngle = FMath::Cos(FMath::DegreesToRadians(static_cast<double>(Handle->ApproachConeHalfAngleDegrees)));
    return FVector::DotProduct(ToInteractor, ConeAxis) >= CosHalfAngle - UE_KINDA_SMALL_NUMBER;
}

bool UTNWKInteractableComponent::FindBestApproachPoint(const FVector& FromWorldLocation, FName SlotId,
    FName& OutPointId, FTransform& OutTransform) const
{
    OutPointId = NAME_None;
    if (!BoundDefinition)
    {
        return false;
    }
    const FTransform& ComponentTransform = GetComponentTransform();
    double BestDistanceSquared = TNumericLimits<double>::Max();
    for (const FTNWKApproachPoint& Point : BoundDefinition->ApproachPoints)
    {
        if (!SlotId.IsNone() && !Point.CarrierSlotId.IsNone() && Point.CarrierSlotId != SlotId)
        {
            continue;
        }
        const FTransform PointWorld = FTransform(FRotator(0.0, Point.FacingYawDegrees, 0.0), Point.Location) * ComponentTransform;
        const double DistanceSquared = FVector::DistSquared(PointWorld.GetLocation(), FromWorldLocation);
        if (DistanceSquared < BestDistanceSquared)
        {
            BestDistanceSquared = DistanceSquared;
            OutPointId = Point.PointId;
            OutTransform = PointWorld;
        }
    }
    return !OutPointId.IsNone();
}

bool UTNWKInteractableComponent::GetCloseView(FName VerbId, FTNWKCloseViewFraming& OutFraming, FTransform& OutCameraWorld) const
{
    const FTNWKCloseViewFraming* Framing = BoundDefinition ? BoundDefinition->FindCloseView(VerbId) : nullptr;
    if (!Framing)
    {
        return false;
    }
    OutFraming = *Framing;
    OutCameraWorld = FTransform(Framing->CameraRotation, Framing->CameraLocation) * GetComponentTransform();
    return true;
}

// Performer events ---------------------------------------------------------------------------

void UTNWKInteractableComponent::ReportLoadBlocked(UObject* Interactor, FName ObstacleId, const FVector& WorldLocation)
{
    if (!BoundDefinition)
    {
        return;
    }
    FTNWKInteractionEvent Event = MakeEvent(ETNWKInteractionEventType::LoadBlocked, Interactor, ETNWKInteractorKind::Player);
    const int32 Index = FindActiveIndex(Interactor);
    if (Index != INDEX_NONE)
    {
        Event.InteractorKind = Active[Index].Kind;
        Event.VerbId = Active[Index].VerbId;
        Event.SlotId = Active[Index].SlotId;
    }
    Event.ContactTag = ObstacleId;
    Event.Location = WorldLocation;
    Event.FromState = CurrentState;
    Broadcast(Event);
}

bool UTNWKInteractableComponent::ReportSmallContact(FName ContactTag, float SpeedCmPerSecond, const FVector& WorldLocation)
{
    if (!BoundDefinition || ContactTag.IsNone())
    {
        return false;
    }
    if (!BoundDefinition->ContactTags.IsEmpty() && !BoundDefinition->ContactTags.Contains(ContactTag))
    {
        UE_LOG(LogTNWKInteraction, Log, TEXT("Contact tag %s is not listed on %s; event not raised."),
            *ContactTag.ToString(), *GetInteractableId().ToString());
        return false;
    }
    FTNWKInteractionEvent Event = MakeEvent(ETNWKInteractionEventType::SmallContact, nullptr, ETNWKInteractorKind::Player);
    Event.ContactTag = ContactTag;
    Event.Speed = SpeedCmPerSecond;
    Event.Location = WorldLocation;
    Broadcast(Event);
    return true;
}

// Save ---------------------------------------------------------------------------------------

FTNWKInteractableSaveState UTNWKInteractableComponent::GetSaveState() const
{
    FTNWKInteractableSaveState Save;
    Save.InteractableId = GetInteractableId();
    Save.State = CurrentState;
    Save.LastStableState = LastStableState;
    Save.ReleasedConstraints = ReleasedConstraints;
    Save.ReleasedConstraints.Sort(FNameLexicalLess());
    Save.PendingResumes = PendingResumes;

    // An interaction in progress at save time is saved as interrupted, so a load resumes it.
    for (const FTNWKActiveInteractionRecord& Record : Active)
    {
        FTNWKInterruptSnapshot& Snapshot = Save.PendingResumes.AddDefaulted_GetRef();
        Snapshot.VerbId = Record.VerbId;
        Snapshot.SlotId = Record.SlotId;
        Snapshot.Progress = Record.GetProgress();
        Snapshot.Phase = Record.Phase;
        Snapshot.Cause = ETNWKInterruptCause::System;
        Snapshot.InteractorKind = Record.Kind;
    }
    for (FTNWKInterruptSnapshot& Snapshot : Save.PendingResumes)
    {
        Snapshot.Interactor.Reset();
    }

    // INT-10: a save never holds an unstable state (a load mid-carry). It holds the safe state
    // and a resume record that leads back, exactly as an interruption would.
    const FTNWKStateDefinition* State = BoundDefinition ? BoundDefinition->FindState(CurrentState) : nullptr;
    if (State && !State->bStable)
    {
        const FName SafeState = State->InterruptTo.IsNone() ? LastStableState : State->InterruptTo;
        const FTNWKStateDefinition* Safe = BoundDefinition->FindState(SafeState);
        if (Safe && SafeState != CurrentState)
        {
            Save.State = SafeState;
            bool bHasStateRecord = false;
            for (FTNWKInterruptSnapshot& Snapshot : Save.PendingResumes)
            {
                const FTNWKVerbSpec* Spec = BoundDefinition->FindVerb(Snapshot.VerbId);
                const bool bOffered = Spec && (Spec->AvailableInStates.IsEmpty() || Spec->AvailableInStates.Contains(SafeState));
                if (!bOffered)
                {
                    Snapshot.VerbId = NAME_None;
                    Snapshot.Progress = 0.0f;
                    Snapshot.Phase = ETNWKInteractionPhase::Holding;
                }
                Snapshot.ResumeToState = CurrentState;
                bHasStateRecord |= Snapshot.VerbId.IsNone();
            }
            if (!bHasStateRecord)
            {
                FTNWKInterruptSnapshot& Snapshot = Save.PendingResumes.AddDefaulted_GetRef();
                Snapshot.ResumeToState = CurrentState;
                Snapshot.Cause = ETNWKInterruptCause::System;
            }
        }
    }
    return Save;
}

bool UTNWKInteractableComponent::ApplySaveState(const FTNWKInteractableSaveState& SaveState)
{
    if (!BoundDefinition)
    {
        return false;
    }
    if (!SaveState.InteractableId.IsNone() && SaveState.InteractableId != BoundDefinition->InteractableId)
    {
        UE_LOG(LogTNWKInteraction, Log, TEXT("Save state for %s does not match %s."),
            *SaveState.InteractableId.ToString(), *BoundDefinition->InteractableId.ToString());
        return false;
    }
    const bool bHasStates = !BoundDefinition->States.IsEmpty();
    if (bHasStates && !BoundDefinition->FindState(SaveState.State))
    {
        return false;
    }

    Active.Reset();
    Claims.Reset();
    CurrentState = SaveState.State;
    LastStableState = BoundDefinition->FindState(SaveState.LastStableState) ? SaveState.LastStableState : FName();
    ReleasedConstraints.Reset();
    for (const FName ConstraintId : SaveState.ReleasedConstraints)
    {
        if (BoundDefinition->FindConstraint(ConstraintId))
        {
            ReleasedConstraints.AddUnique(ConstraintId);
        }
    }
    PendingResumes = SaveState.PendingResumes;
    for (FTNWKInterruptSnapshot& Snapshot : PendingResumes)
    {
        Snapshot.Interactor.Reset();
    }
    UpdateTickEnabled();
    return true;
}

// Events -------------------------------------------------------------------------------------

FTNWKInteractionEvent UTNWKInteractableComponent::MakeEvent(ETNWKInteractionEventType Type, UObject* Interactor, ETNWKInteractorKind Kind) const
{
    FTNWKInteractionEvent Event;
    Event.Type = Type;
    Event.InteractableId = GetInteractableId();
    Event.Source = const_cast<UTNWKInteractableComponent*>(this);
    Event.Interactor = Interactor;
    Event.InteractorKind = Kind;
    Event.Location = GetComponentLocation();
    return Event;
}

void UTNWKInteractableComponent::Broadcast(const FTNWKInteractionEvent& Event)
{
    switch (Event.Type)
    {
    case ETNWKInteractionEventType::VerbStarted:        OnVerbStarted.Broadcast(Event); break;
    case ETNWKInteractionEventType::VerbStable:         OnVerbStable.Broadcast(Event); break;
    case ETNWKInteractionEventType::VerbCompleted:      OnVerbCompleted.Broadcast(Event); break;
    case ETNWKInteractionEventType::VerbInterrupted:    OnVerbInterrupted.Broadcast(Event); break;
    case ETNWKInteractionEventType::StateChanged:       OnStateChanged.Broadcast(Event); break;
    case ETNWKInteractionEventType::ConstraintReleased: OnConstraintReleased.Broadcast(Event); break;
    case ETNWKInteractionEventType::LoadBlocked:        OnLoadBlocked.Broadcast(Event); break;
    case ETNWKInteractionEventType::SmallContact:       OnSmallContact.Broadcast(Event); break;
    default: break;
    }
    InteractionEvent.Broadcast(Event);
    if (UTNWKInteractableSubsystem* Subsystem = GetInteractableSubsystem())
    {
        Subsystem->BroadcastEvent(Event);
    }
}

void UTNWKInteractableComponent::UpdateTickEnabled()
{
    if (!IsRegistered())
    {
        return;
    }
    const bool bNeedsTick = Active.ContainsByPredicate([](const FTNWKActiveInteractionRecord& Record)
    {
        return Record.Phase == ETNWKInteractionPhase::Holding && Record.bInputActive;
    });
    if (IsComponentTickEnabled() != bNeedsTick)
    {
        SetComponentTickEnabled(bNeedsTick);
    }
}

void UTNWKInteractableComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    AdvanceHolds(DeltaTime);
}
