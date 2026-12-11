// The Names We Keep: unofficial fan concept. Original work.

#include "Interaction/TNWKInteractableDefinition.h"
#include "Interaction/TNWKInteractionSettings.h"
#include "Interaction/TNWKVerbTable.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

const FPrimaryAssetType UTNWKInteractableDefinition::PrimaryAssetType(TEXT("TNWKInteractable"));

namespace
{
    template <typename ElementType, typename PredicateType>
    const ElementType* FindIn(const TArray<ElementType>& Array, PredicateType Predicate)
    {
        for (const ElementType& Element : Array)
        {
            if (Predicate(Element))
            {
                return &Element;
            }
        }
        return nullptr;
    }
}

const FTNWKVerbSpec* UTNWKInteractableDefinition::FindVerb(FName VerbId) const
{
    if (VerbId.IsNone())
    {
        return nullptr;
    }
    return FindIn(Verbs, [VerbId](const FTNWKVerbSpec& Spec) { return Spec.VerbId == VerbId; });
}

const FTNWKHandle* UTNWKInteractableDefinition::FindHandle(FName HandleId) const
{
    if (HandleId.IsNone())
    {
        return nullptr;
    }
    return FindIn(Handles, [HandleId](const FTNWKHandle& Handle) { return Handle.HandleId == HandleId; });
}

const FTNWKApproachPoint* UTNWKInteractableDefinition::FindApproachPoint(FName PointId) const
{
    if (PointId.IsNone())
    {
        return nullptr;
    }
    return FindIn(ApproachPoints, [PointId](const FTNWKApproachPoint& Point) { return Point.PointId == PointId; });
}

const FTNWKCarrierSlot* UTNWKInteractableDefinition::FindCarrierSlot(FName SlotId) const
{
    if (SlotId.IsNone())
    {
        return nullptr;
    }
    return FindIn(CarrierSlots, [SlotId](const FTNWKCarrierSlot& Slot) { return Slot.SlotId == SlotId; });
}

const FTNWKConstraintLink* UTNWKInteractableDefinition::FindConstraint(FName ConstraintId) const
{
    if (ConstraintId.IsNone())
    {
        return nullptr;
    }
    return FindIn(Constraints, [ConstraintId](const FTNWKConstraintLink& Link) { return Link.ConstraintId == ConstraintId; });
}

const FTNWKStateDefinition* UTNWKInteractableDefinition::FindState(FName StateId) const
{
    if (StateId.IsNone())
    {
        return nullptr;
    }
    return FindIn(States, [StateId](const FTNWKStateDefinition& State) { return State.StateId == StateId; });
}

const FTNWKCloseViewFraming* UTNWKInteractableDefinition::FindCloseView(FName VerbId) const
{
    if (!VerbId.IsNone())
    {
        if (const FTNWKCloseViewFraming* Specific = FindIn(CloseViews,
            [VerbId](const FTNWKCloseViewFraming& Framing) { return Framing.VerbId == VerbId; }))
        {
            return Specific;
        }
    }
    return FindIn(CloseViews, [](const FTNWKCloseViewFraming& Framing) { return Framing.VerbId.IsNone(); });
}

const FTNWKStateTransition* UTNWKInteractableDefinition::FindVerbTransition(
    FName FromState, FName VerbId, ETNWKTransitionTrigger Trigger) const
{
    const FTNWKStateTransition* AnyFrom = nullptr;
    for (const FTNWKStateTransition& Transition : Transitions)
    {
        if (Transition.Trigger != Trigger || Transition.VerbId != VerbId)
        {
            continue;
        }
        if (!FromState.IsNone() && Transition.FromState == FromState)
        {
            return &Transition;
        }
        if (Transition.FromState.IsNone() && !AnyFrom)
        {
            AnyFrom = &Transition;
        }
    }
    return AnyFrom;
}

const FTNWKStateTransition* UTNWKInteractableDefinition::FindScriptTransition(FName FromState, FName ToState) const
{
    const FTNWKStateTransition* AnyFrom = nullptr;
    for (const FTNWKStateTransition& Transition : Transitions)
    {
        if (Transition.Trigger != ETNWKTransitionTrigger::Script || Transition.ToState != ToState)
        {
            continue;
        }
        if (!FromState.IsNone() && Transition.FromState == FromState)
        {
            return &Transition;
        }
        if (Transition.FromState.IsNone() && !AnyFrom)
        {
            AnyFrom = &Transition;
        }
    }
    return AnyFrom;
}

bool UTNWKInteractableDefinition::IsVerbMandatory(const FTNWKVerbSpec& Spec, const UTNWKVerbTable* VerbTable) const
{
    if (Spec.bMandatory)
    {
        return true;
    }
    const FTNWKVerbRow* Row = VerbTable ? VerbTable->FindVerb(Spec.VerbId) : nullptr;
    return Row && Row->bMandatory;
}

FPrimaryAssetId UTNWKInteractableDefinition::GetPrimaryAssetId() const
{
    // One fixed type for every definition (subclasses included), named by asset.
    return FPrimaryAssetId(PrimaryAssetType, GetFName());
}

#if WITH_EDITOR
EDataValidationResult UTNWKInteractableDefinition::IsDataValid(FDataValidationContext& Context) const
{
    EDataValidationResult Result = Super::IsDataValid(Context);

    TArray<FTNWKValidationIssue> Issues;
    const bool bValid = Validate(UTNWKInteractionSettings::LoadVerbTable(), Issues);
    for (const FTNWKValidationIssue& Issue : Issues)
    {
        const FText Text = FText::FromString(Issue.ToString());
        if (Issue.Severity == ETNWKValidationSeverity::Error)
        {
            Context.AddError(Text);
        }
        else
        {
            Context.AddWarning(Text);
        }
    }

    if (!bValid)
    {
        return EDataValidationResult::Invalid;
    }
    return Result == EDataValidationResult::NotValidated ? EDataValidationResult::Valid : Result;
}
#endif
