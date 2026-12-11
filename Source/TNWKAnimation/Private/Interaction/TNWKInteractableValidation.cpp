// The Names We Keep: unofficial fan concept. Original work.
//
// UTNWKInteractableDefinition::Validate: the content-lint rules for interactables
// (US-ANI-02 criterion 3). Every finding names the rule, the asset and the fix.

#include "Interaction/TNWKInteractableValidation.h"
#include "Interaction/TNWKInteractableDefinition.h"
#include "Interaction/TNWKVerbTable.h"

namespace
{
    /** Collects issues for one asset and remembers whether any was an error. */
    class FIssueSink
    {
    public:
        FIssueSink(TArray<FTNWKValidationIssue>& InIssues, FString InAssetPath)
            : Issues(InIssues)
            , AssetPath(MoveTemp(InAssetPath))
        {
        }

        void Error(const TCHAR* Rule, FString Message, FString Fix)
        {
            Add(ETNWKValidationSeverity::Error, Rule, MoveTemp(Message), MoveTemp(Fix));
            bHasError = true;
        }

        void Warning(const TCHAR* Rule, FString Message, FString Fix)
        {
            Add(ETNWKValidationSeverity::Warning, Rule, MoveTemp(Message), MoveTemp(Fix));
        }

        bool HasError() const { return bHasError; }

    private:
        void Add(ETNWKValidationSeverity Severity, const TCHAR* Rule, FString Message, FString Fix)
        {
            FTNWKValidationIssue& Issue = Issues.AddDefaulted_GetRef();
            Issue.Severity = Severity;
            Issue.Rule = FName(Rule);
            Issue.AssetPath = AssetPath;
            Issue.Message = MoveTemp(Message);
            Issue.Fix = MoveTemp(Fix);
        }

        TArray<FTNWKValidationIssue>& Issues;
        FString AssetPath;
        bool bHasError = false;
    };

    /** Adds Id to Seen; returns false when Id is None or already present. */
    bool AddUnique(TSet<FName>& Seen, FName Id, bool& bOutDuplicate)
    {
        bOutDuplicate = false;
        if (Id.IsNone())
        {
            return false;
        }
        Seen.Add(Id, &bOutDuplicate);
        return !bOutDuplicate;
    }

    FString Name(FName Id) { return Id.ToString(); }
}

bool UTNWKInteractableDefinition::Validate(const UTNWKVerbTable* VerbTable, TArray<FTNWKValidationIssue>& OutIssues) const
{
    using namespace TNWKInteractionRules;
    FIssueSink Sink(OutIssues, GetPathName());
    bool bDuplicate = false;

    // Identity and body ------------------------------------------------------------------
    if (InteractableId.IsNone())
    {
        Sink.Error(IdMissing, TEXT("The definition has no InteractableId."),
            TEXT("Set a design id such as prop_table_reading_room (never a mission name)."));
    }
    if (GetName().StartsWith(TEXT("TEMP_")))
    {
        Sink.Warning(TempAsset, TEXT("Prototype-only definition (D-CH-16); it must never ship."),
            TEXT("Replace it with a final definition before any shipping map references it."));
    }
    if (!(MassKg > 0.0f) || !FMath::IsFinite(MassKg))
    {
        Sink.Error(MassInvalid, FString::Printf(TEXT("Mass is %.3f kg; it must be above zero."), MassKg),
            TEXT("Enter the object's real mass in kilograms (the P01 table is 45)."));
    }
    if (!VerbTable)
    {
        Sink.Warning(VerbTableMissing, TEXT("No verb table was supplied, so verb ids were not checked."),
            TEXT("Set Project Settings > Game > TNWK Interaction > Verb Table to DA_VerbTable."));
    }

    // Handles ----------------------------------------------------------------------------
    TSet<FName> HandleIds;
    if (Handles.Num() > TNWKInteraction::MaxHandles)
    {
        Sink.Error(HandleCount, FString::Printf(TEXT("%d handles; the limit is %d."), Handles.Num(), TNWKInteraction::MaxHandles),
            TEXT("Split the object into linked interactables."));
    }
    for (int32 Index = 0; Index < Handles.Num(); ++Index)
    {
        const FTNWKHandle& Handle = Handles[Index];
        const FString Label = Handle.HandleId.IsNone() ? FString::Printf(TEXT("#%d"), Index) : Name(Handle.HandleId);
        if (Handle.HandleId.IsNone())
        {
            Sink.Error(HandleIdMissing, FString::Printf(TEXT("Handle %s has no id."), *Label),
                TEXT("Name the handle, for example end_a_left."));
        }
        else if (!AddUnique(HandleIds, Handle.HandleId, bDuplicate) && bDuplicate)
        {
            Sink.Error(HandleDuplicate, FString::Printf(TEXT("Handle %s is defined twice."), *Label),
                TEXT("Give every handle a unique id."));
        }
        if (Handle.GripPose == ETNWKGripPose::None)
        {
            Sink.Error(HandleNoGripPose, FString::Printf(TEXT("Handle %s has no grip pose."), *Label),
                TEXT("Choose the RIG-03 grip pose the hand takes here (edge, bar, round handle ...)."));
        }
        if (!(Handle.ApproachConeHalfAngleDegrees > 0.0f) || Handle.ApproachConeHalfAngleDegrees > 180.0f
            || Handle.ApproachDirection.IsNearlyZero())
        {
            Sink.Error(HandleApproachCone, FString::Printf(TEXT("Handle %s has no usable approach cone."), *Label),
                TEXT("Set a non-zero ApproachDirection and a half-angle in (0, 180] degrees."));
        }
    }

    // Carrier slots ----------------------------------------------------------------------
    TSet<FName> SlotIds;
    TMap<FName, FName> HandleOwnerSlot;
    if (CarrierSlots.Num() > TNWKInteraction::MaxCarrierSlots)
    {
        Sink.Error(SlotCount, FString::Printf(TEXT("%d carrier slots; the limit is %d."), CarrierSlots.Num(), TNWKInteraction::MaxCarrierSlots),
            TEXT("Remove slots; a load takes at most eight carriers."));
    }
    for (int32 Index = 0; Index < CarrierSlots.Num(); ++Index)
    {
        const FTNWKCarrierSlot& Slot = CarrierSlots[Index];
        const FString Label = Slot.SlotId.IsNone() ? FString::Printf(TEXT("#%d"), Index) : Name(Slot.SlotId);
        if (Slot.SlotId.IsNone())
        {
            Sink.Error(SlotIdMissing, FString::Printf(TEXT("Carrier slot %s has no id."), *Label),
                TEXT("Name the slot, for example end_a."));
        }
        else if (!AddUnique(SlotIds, Slot.SlotId, bDuplicate) && bDuplicate)
        {
            Sink.Error(SlotDuplicate, FString::Printf(TEXT("Carrier slot %s is defined twice."), *Label),
                TEXT("Give every slot a unique id."));
        }
        if (Slot.HandleIds.IsEmpty())
        {
            Sink.Error(SlotNoHandles, FString::Printf(TEXT("Carrier slot %s holds no handles."), *Label),
                TEXT("List the handles this carrier's hands take."));
        }
        for (const FName HandleId : Slot.HandleIds)
        {
            if (!HandleIds.Contains(HandleId))
            {
                Sink.Error(SlotHandleReference, FString::Printf(TEXT("Carrier slot %s names unknown handle %s."), *Label, *Name(HandleId)),
                    TEXT("Add the handle or fix the id."));
                continue;
            }
            if (const FName* Owner = HandleOwnerSlot.Find(HandleId))
            {
                if (*Owner != Slot.SlotId)
                {
                    Sink.Error(SlotHandleShared, FString::Printf(TEXT("Handle %s is used by slots %s and %s."), *Name(HandleId), *Name(*Owner), *Label),
                        TEXT("Each carrier needs its own handles."));
                }
            }
            else
            {
                HandleOwnerSlot.Add(HandleId, Slot.SlotId);
            }
        }
        if (CarrierSlots.Num() >= 2 && Slot.PairedClip.IsNull())
        {
            Sink.Error(PairedClipMissing, FString::Printf(TEXT("Carrier slot %s has no paired clip, and the object has %d carriers."), *Label, CarrierSlots.Num()),
                TEXT("Reference the two-person capture (CAP-03) for this slot."));
        }
    }

    // Approach points --------------------------------------------------------------------
    TSet<FName> PointIds;
    if (!Verbs.IsEmpty() && ApproachPoints.IsEmpty())
    {
        Sink.Error(NoApproachPoint, TEXT("The object has verbs but no approach point."),
            TEXT("Add at least one approach point where the feet go before the hands reach."));
    }
    if (!Verbs.IsEmpty() && Handles.IsEmpty())
    {
        Sink.Error(NoHandles, TEXT("The object has verbs but no handles."),
            TEXT("Add the grip points the hands use."));
    }
    for (int32 Index = 0; Index < ApproachPoints.Num(); ++Index)
    {
        const FTNWKApproachPoint& Point = ApproachPoints[Index];
        const FString Label = Point.PointId.IsNone() ? FString::Printf(TEXT("#%d"), Index) : Name(Point.PointId);
        if (Point.PointId.IsNone())
        {
            Sink.Error(ApproachPointReference, FString::Printf(TEXT("Approach point %s has no id."), *Label),
                TEXT("Name the approach point."));
        }
        else if (!AddUnique(PointIds, Point.PointId, bDuplicate) && bDuplicate)
        {
            Sink.Error(ApproachPointDuplicate, FString::Printf(TEXT("Approach point %s is defined twice."), *Label),
                TEXT("Give every approach point a unique id."));
        }
        if (!Point.CarrierSlotId.IsNone() && !SlotIds.Contains(Point.CarrierSlotId))
        {
            Sink.Error(ApproachPointReference, FString::Printf(TEXT("Approach point %s names unknown slot %s."), *Label, *Name(Point.CarrierSlotId)),
                TEXT("Fix the slot id or clear it."));
        }
        for (const FName HandleId : Point.HandleIds)
        {
            if (!HandleIds.Contains(HandleId))
            {
                Sink.Error(ApproachPointReference, FString::Printf(TEXT("Approach point %s names unknown handle %s."), *Label, *Name(HandleId)),
                    TEXT("Fix the handle id."));
            }
        }
    }
    for (const FTNWKCarrierSlot& Slot : CarrierSlots)
    {
        if (!Slot.ApproachPointId.IsNone() && !PointIds.Contains(Slot.ApproachPointId))
        {
            Sink.Error(ApproachPointReference, FString::Printf(TEXT("Carrier slot %s names unknown approach point %s."), *Name(Slot.SlotId), *Name(Slot.ApproachPointId)),
                TEXT("Fix the approach point id or clear it."));
        }
    }

    // States -----------------------------------------------------------------------------
    TSet<FName> StateIds;
    bool bAnyStable = false;
    for (int32 Index = 0; Index < States.Num(); ++Index)
    {
        const FTNWKStateDefinition& State = States[Index];
        if (State.StateId.IsNone())
        {
            Sink.Error(StateIdMissing, FString::Printf(TEXT("State #%d has no id."), Index),
                TEXT("Name the state, for example set_down."));
        }
        else if (!AddUnique(StateIds, State.StateId, bDuplicate) && bDuplicate)
        {
            Sink.Error(StateDuplicate, FString::Printf(TEXT("State %s is defined twice."), *Name(State.StateId)),
                TEXT("Give every state a unique id."));
        }
        bAnyStable |= State.bStable;
    }
    if (!States.IsEmpty())
    {
        if (!StateIds.Contains(InitialState))
        {
            Sink.Error(InitialStateMissing, FString::Printf(TEXT("Initial state '%s' is not one of the object's states."), *Name(InitialState)),
                TEXT("Set InitialState to a defined state."));
        }
        if (!bAnyStable)
        {
            Sink.Error(NoStableState, TEXT("No state is stable, so an interruption has nowhere to resume from (INT-10)."),
                TEXT("Mark the resting states (set_down, on_hinges) as stable."));
        }
    }
    else if (!InitialState.IsNone() || !Transitions.IsEmpty())
    {
        Sink.Error(InitialStateMissing, TEXT("The object has an initial state or transitions but no states."),
            TEXT("Define the states, or clear InitialState and Transitions."));
    }
    for (const FTNWKStateDefinition& State : States)
    {
        if (State.InterruptTo.IsNone())
        {
            continue;
        }
        const FTNWKStateDefinition* Target = FindState(State.InterruptTo);
        if (!Target)
        {
            Sink.Error(StateReference, FString::Printf(TEXT("State %s interrupts to unknown state %s."), *Name(State.StateId), *Name(State.InterruptTo)),
                TEXT("Fix InterruptTo or clear it to use the last stable state."));
        }
        else if (!Target->bStable)
        {
            Sink.Error(InterruptToUnstable, FString::Printf(TEXT("State %s interrupts to %s, which is not stable."), *Name(State.StateId), *Name(State.InterruptTo)),
                TEXT("Interruptions must end in a stable state (a safe set-down)."));
        }
    }

    // Constraints ------------------------------------------------------------------------
    TSet<FName> ConstraintIds;
    for (int32 Index = 0; Index < Constraints.Num(); ++Index)
    {
        const FTNWKConstraintLink& Link = Constraints[Index];
        if (Link.ConstraintId.IsNone())
        {
            Sink.Error(ConstraintIdMissing, FString::Printf(TEXT("Constraint #%d has no id."), Index),
                TEXT("Name the constraint, for example pin_top."));
        }
        else if (!AddUnique(ConstraintIds, Link.ConstraintId, bDuplicate) && bDuplicate)
        {
            Sink.Error(ConstraintDuplicate, FString::Printf(TEXT("Constraint %s is defined twice."), *Name(Link.ConstraintId)),
                TEXT("Give every constraint a unique id."));
        }
        if (!Link.HandleId.IsNone() && !HandleIds.Contains(Link.HandleId))
        {
            Sink.Error(ConstraintReference, FString::Printf(TEXT("Constraint %s names unknown handle %s."), *Name(Link.ConstraintId), *Name(Link.HandleId)),
                TEXT("Fix the handle id or clear it."));
        }
    }

    // Verbs ------------------------------------------------------------------------------
    TSet<FName> VerbIds;
    TSet<FName> ReleasableConstraints;
    if (Verbs.IsEmpty())
    {
        Sink.Error(NoVerbs, TEXT("The object has no verbs."),
            TEXT("Add at least one verb from DA_VerbTable."));
    }
    for (int32 Index = 0; Index < Verbs.Num(); ++Index)
    {
        const FTNWKVerbSpec& Spec = Verbs[Index];
        const FString Label = Spec.VerbId.IsNone() ? FString::Printf(TEXT("#%d"), Index) : Name(Spec.VerbId);
        if (Spec.VerbId.IsNone())
        {
            Sink.Error(VerbIdMissing, FString::Printf(TEXT("Verb %s has no id."), *Label),
                TEXT("Pick a verb id from DA_VerbTable."));
        }
        else if (!AddUnique(VerbIds, Spec.VerbId, bDuplicate) && bDuplicate)
        {
            Sink.Error(VerbDuplicate, FString::Printf(TEXT("Verb %s appears twice."), *Label),
                TEXT("Keep one entry per verb; list several constraints in ReleasesConstraints instead."));
        }
        if (VerbTable && !Spec.VerbId.IsNone() && !VerbTable->FindVerb(Spec.VerbId))
        {
            Sink.Error(VerbUnknown, FString::Printf(TEXT("Verb %s is not in %s."), *Label, *VerbTable->GetName()),
                TEXT("Use a verb from DA_VerbTable, or ask for a new row there (plain words, never a moral label)."));
        }
        if (Spec.HoldClass == ETNWKHoldClass::Hold && !TNWKInteraction::IsHoldInRange(Spec.DefaultHoldSeconds))
        {
            Sink.Error(HoldOutOfRange, FString::Printf(TEXT("Verb %s holds for %.3f s; holds must lie in %.1f to %.1f s."),
                    *Label, Spec.DefaultHoldSeconds, TNWKInteraction::MinHoldSeconds, TNWKInteraction::MaxHoldSeconds),
                TEXT("Set DefaultHoldSeconds between 0.3 and 2.0 (0.8 is the default)."));
        }
        for (const FName StateId : Spec.AvailableInStates)
        {
            if (!StateIds.Contains(StateId))
            {
                Sink.Error(StateReference, FString::Printf(TEXT("Verb %s is offered in unknown state %s."), *Label, *Name(StateId)),
                    TEXT("Fix the state id or add the state."));
            }
        }
        for (const FName ConstraintId : Spec.RequiresReleasedConstraints)
        {
            if (!ConstraintIds.Contains(ConstraintId))
            {
                Sink.Error(ConstraintReference, FString::Printf(TEXT("Verb %s requires unknown constraint %s."), *Label, *Name(ConstraintId)),
                    TEXT("Fix the constraint id or add the constraint."));
            }
        }
        for (const FName ConstraintId : Spec.ReleasesConstraints)
        {
            if (!ConstraintIds.Contains(ConstraintId))
            {
                Sink.Error(ConstraintReference, FString::Printf(TEXT("Verb %s releases unknown constraint %s."), *Label, *Name(ConstraintId)),
                    TEXT("Fix the constraint id or add the constraint."));
            }
            ReleasableConstraints.Add(ConstraintId);
        }
        if (Spec.bUsesCarrierSlot && CarrierSlots.IsEmpty())
        {
            Sink.Error(CarrierVerbWithoutSlots, FString::Printf(TEXT("Verb %s uses a carrier slot but the object has none."), *Label),
                TEXT("Add carrier slots or clear bUsesCarrierSlot."));
        }
        if (Spec.bUsesCarrierSlot && (Spec.RequiredCarriers < 1 || Spec.RequiredCarriers > FMath::Max(1, CarrierSlots.Num())))
        {
            Sink.Error(RequiredCarriers, FString::Printf(TEXT("Verb %s needs %d carriers; the object has %d slots."), *Label, Spec.RequiredCarriers, CarrierSlots.Num()),
                TEXT("Set RequiredCarriers between 1 and the number of carrier slots."));
        }
    }

    // Transitions ------------------------------------------------------------------------
    TSet<FString> TransitionKeys;
    for (int32 Index = 0; Index < Transitions.Num(); ++Index)
    {
        const FTNWKStateTransition& Transition = Transitions[Index];
        if (!Transition.FromState.IsNone() && !StateIds.Contains(Transition.FromState))
        {
            Sink.Error(StateReference, FString::Printf(TEXT("Transition #%d starts from unknown state %s."), Index, *Name(Transition.FromState)),
                TEXT("Fix FromState, or clear it to mean any state."));
        }
        if (!StateIds.Contains(Transition.ToState))
        {
            Sink.Error(StateReference, FString::Printf(TEXT("Transition #%d goes to unknown state '%s'."), Index, *Name(Transition.ToState)),
                TEXT("Set ToState to a defined state."));
        }
        if (Transition.Trigger != ETNWKTransitionTrigger::Script)
        {
            const FTNWKVerbSpec* Spec = FindVerb(Transition.VerbId);
            if (!Spec)
            {
                Sink.Error(TransitionVerbReference, FString::Printf(TEXT("Transition #%d is driven by verb '%s', which the object does not have."), Index, *Name(Transition.VerbId)),
                    TEXT("Add the verb to Verbs or fix the id."));
            }
            else if (Transition.Trigger == ETNWKTransitionTrigger::OnVerbFailed && IsVerbMandatory(*Spec, VerbTable))
            {
                Sink.Error(MandatoryFailure, FString::Printf(TEXT("Mandatory verb %s has a failure outcome (to %s)."), *Name(Spec->VerbId), *Name(Transition.ToState)),
                    TEXT("Remove the failure transition: mandatory interactions cannot fail (INT-13, D-CH-08)."));
            }
        }
        for (const FName ConstraintId : Transition.RequiresReleasedConstraints)
        {
            if (!ConstraintIds.Contains(ConstraintId))
            {
                Sink.Error(ConstraintReference, FString::Printf(TEXT("Transition #%d requires unknown constraint %s."), Index, *Name(ConstraintId)),
                    TEXT("Fix the constraint id or add the constraint."));
            }
        }
        TArray<FString> Guards;
        for (const FName ConstraintId : Transition.RequiresReleasedConstraints)
        {
            Guards.Add(Name(ConstraintId));
        }
        Guards.Sort();
        const FString Key = FString::Printf(TEXT("%s|%s|%d|%s|%s"),
            *Name(Transition.FromState), *Name(Transition.VerbId), static_cast<int32>(Transition.Trigger),
            Transition.Trigger == ETNWKTransitionTrigger::Script ? *Name(Transition.ToState) : TEXT(""),
            *FString::Join(Guards, TEXT(",")));
        bool bKeyDuplicate = false;
        TransitionKeys.Add(Key, &bKeyDuplicate);
        if (bKeyDuplicate)
        {
            Sink.Error(TransitionAmbiguous, FString::Printf(TEXT("Transition #%d repeats an earlier one from %s by %s."), Index, *Name(Transition.FromState), *Name(Transition.VerbId)),
                TEXT("Keep one transition per state, verb and trigger."));
        }
    }

    for (const FTNWKConstraintLink& Link : Constraints)
    {
        if (Link.bEngagedAtStart && !Link.ConstraintId.IsNone() && !ReleasableConstraints.Contains(Link.ConstraintId))
        {
            Sink.Warning(ConstraintNeverReleased, FString::Printf(TEXT("No verb releases constraint %s."), *Name(Link.ConstraintId)),
                TEXT("Add it to a verb's ReleasesConstraints, unless a script or linked object releases it."));
        }
    }

    // Close views and fit rules ----------------------------------------------------------
    for (int32 Index = 0; Index < CloseViews.Num(); ++Index)
    {
        const FTNWKCloseViewFraming& Framing = CloseViews[Index];
        const FString Label = Framing.FramingId.IsNone() ? FString::Printf(TEXT("#%d"), Index) : Name(Framing.FramingId);
        if (Framing.FieldOfViewDegrees < TNWKInteraction::MinCloseViewFov || Framing.FieldOfViewDegrees > TNWKInteraction::MaxCloseViewFov)
        {
            Sink.Error(CloseViewInvalid, FString::Printf(TEXT("Close view %s has a %.1f degree field of view."), *Label, Framing.FieldOfViewDegrees),
                TEXT("Use a field of view between 5 and 90 degrees."));
        }
        if (!Framing.VerbId.IsNone() && !VerbIds.Contains(Framing.VerbId))
        {
            Sink.Error(CloseViewInvalid, FString::Printf(TEXT("Close view %s names verb %s, which the object does not have."), *Label, *Name(Framing.VerbId)),
                TEXT("Fix the verb id, or clear it for the default framing."));
        }
        if (!Framing.FocusHandleId.IsNone() && !HandleIds.Contains(Framing.FocusHandleId))
        {
            Sink.Error(CloseViewInvalid, FString::Printf(TEXT("Close view %s focuses unknown handle %s."), *Label, *Name(Framing.FocusHandleId)),
                TEXT("Fix the handle id or clear it."));
        }
    }
    for (int32 Index = 0; Index < FitRules.Num(); ++Index)
    {
        if (FitRules[Index].OpeningId.IsNone())
        {
            Sink.Error(FitRuleInvalid, FString::Printf(TEXT("Fit rule #%d has no opening id."), Index),
                TEXT("Name the opening, for example doorway_reading_room."));
        }
    }

    return !Sink.HasError();
}
