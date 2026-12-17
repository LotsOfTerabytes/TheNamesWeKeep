// The Names We Keep: unofficial fan concept. Original work.
//
// Test fixtures for US-ANI-02: the verb table and the M1 grey-box definitions (P01 table,
// reading-room door, hinge pin, playing card, C5_04 bar, and the criterion-1 crate), built in
// code so the tests need no assets. Dimensions are the illustrative ones from
// CHARACTER_PIPELINE_REQUIREMENTS.md section 4, in centimetres.

#pragma once

#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "Interaction/TNWKInteractableComponent.h"
#include "Interaction/TNWKInteractableDefinition.h"
#include "Interaction/TNWKInteractionTypes.h"
#include "Interaction/TNWKVerbTable.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"

namespace TNWKInteractionTest
{
    inline FTNWKVerbRow Row(const TCHAR* Id, const TCHAR* Prompt, ETNWKButtonRole Role, ETNWKHoldClass HoldClass, bool bMandatory = false)
    {
        FTNWKVerbRow Out;
        Out.VerbId = FName(Id);
        Out.PromptText = FText::FromString(Prompt);
        Out.DefaultRole = Role;
        Out.DefaultHoldClass = HoldClass;
        Out.bMandatory = bMandatory;
        return Out;
    }

    /** DA_VerbTable as the interface spec lists it. LiftTheBar and Brace are mandatory (C5_04, INT-13). */
    inline UTNWKVerbTable* MakeVerbTable()
    {
        UTNWKVerbTable* Table = NewObject<UTNWKVerbTable>(GetTransientPackage());
        Table->Verbs = {
            Row(TEXT("Carry"),       TEXT("Carry"),         ETNWKButtonRole::Primary,     ETNWKHoldClass::Hold),
            Row(TEXT("Turn"),        TEXT("Turn"),          ETNWKButtonRole::Adjust,      ETNWKHoldClass::Hold),
            Row(TEXT("LiftThePins"), TEXT("Lift the pins"), ETNWKButtonRole::Primary,     ETNWKHoldClass::Hold),
            Row(TEXT("LiftTheBar"),  TEXT("Lift the bar"),  ETNWKButtonRole::Primary,     ETNWKHoldClass::Hold, true),
            Row(TEXT("Brace"),       TEXT("Brace"),         ETNWKButtonRole::Primary,     ETNWKHoldClass::Sustain, true),
            Row(TEXT("Drop"),        TEXT("Drop"),          ETNWKButtonRole::Back,        ETNWKHoldClass::Press),
            Row(TEXT("SetDown"),     TEXT("Set down"),      ETNWKButtonRole::Back,        ETNWKHoldClass::Press),
            Row(TEXT("Fold"),        TEXT("Fold"),          ETNWKButtonRole::Primary,     ETNWKHoldClass::Hold),
            Row(TEXT("Walk"),        TEXT("Walk"),          ETNWKButtonRole::Primary,     ETNWKHoldClass::Sustain),
            Row(TEXT("Place"),       TEXT("Place"),         ETNWKButtonRole::Primary,     ETNWKHoldClass::Hold)
        };
        Table->InvalidateCache();
        return Table;
    }

    inline UTNWKInteractableDefinition* NewDefinition(const TCHAR* BaseName, const TCHAR* Id, float MassKg, ETNWKSizeClass SizeClass)
    {
        const FName Name = MakeUniqueObjectName(GetTransientPackage(), UTNWKInteractableDefinition::StaticClass(), FName(BaseName));
        UTNWKInteractableDefinition* Definition = NewObject<UTNWKInteractableDefinition>(GetTransientPackage(), Name);
        Definition->InteractableId = FName(Id);
        Definition->MassKg = MassKg;
        Definition->SizeClass = SizeClass;
        return Definition;
    }

    inline FTNWKHandle Handle(const TCHAR* Id, ETNWKGripPose Grip, ETNWKHandSide Side, const FVector& Location, const FVector& ApproachDirection)
    {
        FTNWKHandle Out;
        Out.HandleId = FName(Id);
        Out.GripPose = Grip;
        Out.HandSide = Side;
        Out.Location = Location;
        Out.ApproachDirection = ApproachDirection;
        return Out;
    }

    inline FTNWKApproachPoint Approach(const TCHAR* Id, const FVector& Location, float Yaw, const TCHAR* SlotId = nullptr)
    {
        FTNWKApproachPoint Out;
        Out.PointId = FName(Id);
        Out.Location = Location;
        Out.FacingYawDegrees = Yaw;
        Out.CarrierSlotId = SlotId ? FName(SlotId) : FName();
        return Out;
    }

    inline FTNWKCarrierSlot Slot(const TCHAR* Id, std::initializer_list<const TCHAR*> HandleIds, const TCHAR* ApproachId, bool bSteadyOnly = false)
    {
        FTNWKCarrierSlot Out;
        Out.SlotId = FName(Id);
        for (const TCHAR* HandleId : HandleIds)
        {
            Out.HandleIds.Add(FName(HandleId));
        }
        Out.ApproachPointId = ApproachId ? FName(ApproachId) : FName();
        Out.PairedClip = TSoftObjectPtr<UObject>(FSoftObjectPath(TEXT("/Game/Interaction/Paired/CAS_TwoCarrier.CAS_TwoCarrier")));
        Out.bSteadyOnly = bSteadyOnly;
        return Out;
    }

    inline FTNWKVerbSpec Verb(const TCHAR* Id, ETNWKHoldClass HoldClass, std::initializer_list<const TCHAR*> States = {})
    {
        FTNWKVerbSpec Out;
        Out.VerbId = FName(Id);
        Out.HoldClass = HoldClass;
        for (const TCHAR* State : States)
        {
            Out.AvailableInStates.Add(FName(State));
        }
        return Out;
    }

    inline FTNWKStateDefinition State(const TCHAR* Id, bool bStable, const TCHAR* InterruptTo = nullptr)
    {
        FTNWKStateDefinition Out;
        Out.StateId = FName(Id);
        Out.bStable = bStable;
        Out.InterruptTo = InterruptTo ? FName(InterruptTo) : FName();
        return Out;
    }

    inline FTNWKStateTransition Transition(const TCHAR* From, const TCHAR* To, const TCHAR* VerbId,
        ETNWKTransitionTrigger Trigger = ETNWKTransitionTrigger::OnVerbCompleted)
    {
        FTNWKStateTransition Out;
        Out.FromState = From ? FName(From) : FName();
        Out.ToState = FName(To);
        Out.VerbId = VerbId ? FName(VerbId) : FName();
        Out.Trigger = Trigger;
        return Out;
    }

    inline FTNWKConstraintLink Constraint(const TCHAR* Id, ETNWKConstraintKind Kind, const TCHAR* HandleId, const TCHAR* Linked = nullptr)
    {
        FTNWKConstraintLink Out;
        Out.ConstraintId = FName(Id);
        Out.Kind = Kind;
        Out.HandleId = HandleId ? FName(HandleId) : FName();
        Out.LinkedInteractableId = Linked ? FName(Linked) : FName();
        return Out;
    }

    inline FTNWKCloseViewFraming CloseView(const TCHAR* Id, const TCHAR* VerbId, const TCHAR* FocusHandle)
    {
        FTNWKCloseViewFraming Out;
        Out.FramingId = FName(Id);
        Out.VerbId = VerbId ? FName(VerbId) : FName();
        Out.FocusHandleId = FocusHandle ? FName(FocusHandle) : FName();
        return Out;
    }

    /** States shared by carryable objects: resting, and carried (unstable, set down on interruption). */
    inline void AddCarryStates(UTNWKInteractableDefinition* Definition, bool bWithDrop = false)
    {
        Definition->States = { State(TEXT("set_down"), true), State(TEXT("carried"), false, TEXT("set_down")) };
        Definition->InitialState = FName(TEXT("set_down"));
        Definition->Transitions = {
            Transition(nullptr, TEXT("carried"), TEXT("Carry")),
            Transition(TEXT("carried"), TEXT("set_down"), TEXT("SetDown"))
        };
        if (bWithDrop)
        {
            // Drop only on the player's choice (INT-10); it still ends at rest.
            Definition->Transitions.Add(Transition(TEXT("carried"), TEXT("set_down"), TEXT("Drop")));
        }
    }

    /** US-ANI-02 criterion 1: a two-handed crate, two handles, one approach point, Carry and Set down, 30 kg. */
    inline UTNWKInteractableDefinition* MakeCrate(const TCHAR* BaseName = TEXT("DA_Crate"))
    {
        UTNWKInteractableDefinition* Crate = NewDefinition(BaseName, TEXT("prop_crate"), 30.0f, ETNWKSizeClass::TwoHanded);
        Crate->Handles = {
            Handle(TEXT("side_l"), ETNWKGripPose::Edge, ETNWKHandSide::Left,  FVector(0.0, 25.0, 30.0),  FVector(-1.0, 0.0, 0.0)),
            Handle(TEXT("side_r"), ETNWKGripPose::Edge, ETNWKHandSide::Right, FVector(0.0, -25.0, 30.0), FVector(-1.0, 0.0, 0.0))
        };
        Crate->ApproachPoints = { Approach(TEXT("ap_front"), FVector(-60.0, 0.0, 0.0), 0.0f) };
        Crate->Verbs = { Verb(TEXT("Carry"), ETNWKHoldClass::Hold, { TEXT("set_down") }), Verb(TEXT("SetDown"), ETNWKHoldClass::Press, { TEXT("carried") }) };
        AddCarryStates(Crate);
        return Crate;
    }

    /** P01 table (prop_table_reading_room): 45 kg, long, two carriers, rocking until the card shims it. */
    inline UTNWKInteractableDefinition* MakeTable()
    {
        UTNWKInteractableDefinition* Table = NewDefinition(TEXT("DA_Table_ReadingRoom"), TEXT("prop_table_reading_room"), 45.0f, ETNWKSizeClass::Long);
        Table->Handles = {
            Handle(TEXT("end_a_l"), ETNWKGripPose::Edge, ETNWKHandSide::Left,  FVector(-95.0, 40.0, 74.0),  FVector(-1.0, 0.0, 0.0)),
            Handle(TEXT("end_a_r"), ETNWKGripPose::Edge, ETNWKHandSide::Right, FVector(-95.0, -40.0, 74.0), FVector(-1.0, 0.0, 0.0)),
            Handle(TEXT("end_b_l"), ETNWKGripPose::Edge, ETNWKHandSide::Left,  FVector(95.0, -40.0, 74.0),  FVector(1.0, 0.0, 0.0)),
            Handle(TEXT("end_b_r"), ETNWKGripPose::Edge, ETNWKHandSide::Right, FVector(95.0, 40.0, 74.0),   FVector(1.0, 0.0, 0.0))
        };
        Table->ApproachPoints = {
            Approach(TEXT("ap_end_a"), FVector(-140.0, 0.0, 0.0), 0.0f, TEXT("end_a")),
            Approach(TEXT("ap_end_b"), FVector(140.0, 0.0, 0.0), 180.0f, TEXT("end_b"))
        };
        Table->CarrierSlots = {
            Slot(TEXT("end_a"), { TEXT("end_a_l"), TEXT("end_a_r") }, TEXT("ap_end_a")),
            Slot(TEXT("end_b"), { TEXT("end_b_l"), TEXT("end_b_r") }, TEXT("ap_end_b"))
        };

        FTNWKVerbSpec Carry = Verb(TEXT("Carry"), ETNWKHoldClass::Hold, { TEXT("set_down"), TEXT("rocking"), TEXT("shimmed") });
        Carry.bUsesCarrierSlot = true;
        Carry.RequiredCarriers = 2;
        FTNWKVerbSpec SetDown = Verb(TEXT("SetDown"), ETNWKHoldClass::Press, { TEXT("carried") });
        SetDown.bReleasesSlotsOnComplete = true;
        FTNWKVerbSpec Drop = Verb(TEXT("Drop"), ETNWKHoldClass::Press, { TEXT("carried") });
        Drop.bReleasesSlotsOnComplete = true;
        Table->Verbs = { Carry, Verb(TEXT("Turn"), ETNWKHoldClass::Hold, { TEXT("carried") }), SetDown, Drop };

        AddCarryStates(Table, true);
        Table->States.Add(State(TEXT("rocking"), true));
        Table->States.Add(State(TEXT("shimmed"), true));
        Table->Transitions.Add(Transition(nullptr, TEXT("rocking"), nullptr, ETNWKTransitionTrigger::Script));
        Table->Transitions.Add(Transition(TEXT("rocking"), TEXT("shimmed"), nullptr, ETNWKTransitionTrigger::Script));

        FTNWKFitRule DoorOn;
        DoorOn.OpeningId = FName(TEXT("doorway_reading_room"));
        DoorOn.OpeningState = FName(TEXT("door_on"));
        DoorOn.Outcome = ETNWKFitOutcome::DoesNotFit;
        FTNWKFitRule DoorOff = DoorOn;
        DoorOff.OpeningState = FName(TEXT("door_off"));
        DoorOff.Outcome = ETNWKFitOutcome::Fits;
        Table->FitRules = { DoorOn, DoorOff };
        return Table;
    }

    /** P01 reading-room door: two lift-off hinge pins, then a carryable leaf a partner steadies. */
    inline UTNWKInteractableDefinition* MakeDoor()
    {
        UTNWKInteractableDefinition* Door = NewDefinition(TEXT("DA_Door_ReadingRoom"), TEXT("prop_door_reading_room"), 30.0f, ETNWKSizeClass::HeavyLong);
        Door->Handles = {
            Handle(TEXT("pin_top_grip"),    ETNWKGripPose::SmallPin, ETNWKHandSide::Right, FVector(0.0, 0.0, 180.0), FVector(-1.0, 0.0, 0.0)),
            Handle(TEXT("pin_bottom_grip"), ETNWKGripPose::SmallPin, ETNWKHandSide::Right, FVector(0.0, 0.0, 25.0),  FVector(-1.0, 0.0, 0.0)),
            Handle(TEXT("leaf_l"),          ETNWKGripPose::Edge,     ETNWKHandSide::Left,  FVector(0.0, 80.0, 100.0), FVector(-1.0, 0.0, 0.0)),
            Handle(TEXT("leaf_r"),          ETNWKGripPose::Edge,     ETNWKHandSide::Right, FVector(0.0, 80.0, 60.0),  FVector(-1.0, 0.0, 0.0)),
            Handle(TEXT("steady"),          ETNWKGripPose::Edge,     ETNWKHandSide::Right, FVector(0.0, 0.0, 110.0), FVector(1.0, 0.0, 0.0))
        };
        Door->ApproachPoints = {
            Approach(TEXT("ap_hinge"), FVector(-50.0, 0.0, 0.0), 0.0f),
            Approach(TEXT("ap_leaf"),  FVector(-50.0, 80.0, 0.0), 0.0f, TEXT("carrier")),
            Approach(TEXT("ap_steady"), FVector(50.0, 0.0, 0.0), 180.0f, TEXT("steady"))
        };
        Door->CarrierSlots = {
            Slot(TEXT("carrier"), { TEXT("leaf_l"), TEXT("leaf_r") }, TEXT("ap_leaf")),
            Slot(TEXT("steady"),  { TEXT("steady") }, TEXT("ap_steady"), true)
        };
        Door->Constraints = {
            Constraint(TEXT("pin_top"),    ETNWKConstraintKind::HingePin, TEXT("pin_top_grip"),    TEXT("prop_hinge_pin")),
            Constraint(TEXT("pin_bottom"), ETNWKConstraintKind::HingePin, TEXT("pin_bottom_grip"), TEXT("prop_hinge_pin"))
        };

        FTNWKVerbSpec LiftPins = Verb(TEXT("LiftThePins"), ETNWKHoldClass::Hold, { TEXT("on_hinges") });
        LiftPins.ReleasesConstraints = { FName(TEXT("pin_top")), FName(TEXT("pin_bottom")) };
        FTNWKVerbSpec Carry = Verb(TEXT("Carry"), ETNWKHoldClass::Hold, { TEXT("unpinned"), TEXT("leaning") });
        Carry.bUsesCarrierSlot = true;
        Carry.RequiresReleasedConstraints = { FName(TEXT("pin_top")), FName(TEXT("pin_bottom")) };
        FTNWKVerbSpec SetDown = Verb(TEXT("SetDown"), ETNWKHoldClass::Press, { TEXT("carried") });
        SetDown.bReleasesSlotsOnComplete = true;
        Door->Verbs = { LiftPins, Carry, SetDown };

        Door->States = {
            State(TEXT("on_hinges"), true), State(TEXT("unpinned"), true),
            State(TEXT("carried"), false, TEXT("leaning")), State(TEXT("leaning"), true)
        };
        Door->InitialState = FName(TEXT("on_hinges"));
        FTNWKStateTransition PinsOut = Transition(TEXT("on_hinges"), TEXT("unpinned"), TEXT("LiftThePins"));
        PinsOut.RequiresReleasedConstraints = { FName(TEXT("pin_top")), FName(TEXT("pin_bottom")) };
        Door->Transitions = {
            PinsOut,
            Transition(nullptr, TEXT("carried"), TEXT("Carry")),
            Transition(TEXT("carried"), TEXT("leaning"), TEXT("SetDown"))
        };
        Door->CloseViews = { CloseView(TEXT("cv_pins"), TEXT("LiftThePins"), TEXT("pin_top_grip")) };
        Door->FitRules = {};
        return Door;
    }

    /** A hinge pin once lifted out: a small physical object (INT-06). */
    inline UTNWKInteractableDefinition* MakeHingePin()
    {
        UTNWKInteractableDefinition* Pin = NewDefinition(TEXT("DA_HingePin"), TEXT("prop_hinge_pin"), 0.3f, ETNWKSizeClass::Small);
        Pin->Handles = { Handle(TEXT("pin"), ETNWKGripPose::SmallPin, ETNWKHandSide::Either, FVector::ZeroVector, FVector(0.0, 0.0, 1.0)) };
        Pin->ApproachPoints = { Approach(TEXT("ap_pin"), FVector(-40.0, 0.0, 0.0), 0.0f) };
        Pin->Verbs = { Verb(TEXT("Place"), ETNWKHoldClass::Hold) };
        Pin->ContactTags = { FName(TEXT("pin_on_floor")), FName(TEXT("pin_in_hand")) };
        Pin->CloseViews = { CloseView(TEXT("cv_pin"), nullptr, TEXT("pin")) };
        return Pin;
    }

    /** The playing card folded and placed under the short leg (P01 test T4). */
    inline UTNWKInteractableDefinition* MakeCard()
    {
        UTNWKInteractableDefinition* Card = NewDefinition(TEXT("DA_PlayingCard"), TEXT("prop_playing_card"), 0.002f, ETNWKSizeClass::Small);
        Card->Handles = { Handle(TEXT("corner"), ETNWKGripPose::FingertipPinch, ETNWKHandSide::Right, FVector::ZeroVector, FVector(0.0, 0.0, 1.0)) };
        Card->ApproachPoints = { Approach(TEXT("ap_card"), FVector(-40.0, 0.0, 0.0), 0.0f) };
        Card->Verbs = { Verb(TEXT("Fold"), ETNWKHoldClass::Hold, { TEXT("flat") }), Verb(TEXT("Place"), ETNWKHoldClass::Hold, { TEXT("folded") }) };
        Card->States = { State(TEXT("flat"), true), State(TEXT("folded"), true), State(TEXT("placed"), true) };
        Card->InitialState = FName(TEXT("flat"));
        Card->Transitions = { Transition(TEXT("flat"), TEXT("folded"), TEXT("Fold")), Transition(TEXT("folded"), TEXT("placed"), TEXT("Place")) };
        Card->CloseViews = { CloseView(TEXT("cv_fold"), TEXT("Fold"), TEXT("corner")), CloseView(TEXT("cv_place"), TEXT("Place"), TEXT("corner")) };
        Card->ContactTags = { FName(TEXT("card_under_leg")) };
        return Card;
    }

    /** C5_04 bar in its iron stirrups: heavy, two-handed, mandatory (INT-06, INT-13). */
    inline UTNWKInteractableDefinition* MakeBar()
    {
        UTNWKInteractableDefinition* Bar = NewDefinition(TEXT("DA_Bar_Stirrups"), TEXT("prop_bar_stirrups"), 18.0f, ETNWKSizeClass::Long);
        Bar->Handles = {
            Handle(TEXT("bar_l"), ETNWKGripPose::Bar, ETNWKHandSide::Left,  FVector(0.0, 40.0, 110.0),  FVector(-1.0, 0.0, 0.0)),
            Handle(TEXT("bar_r"), ETNWKGripPose::Bar, ETNWKHandSide::Right, FVector(0.0, -40.0, 110.0), FVector(-1.0, 0.0, 0.0))
        };
        Bar->ApproachPoints = { Approach(TEXT("ap_front"), FVector(-55.0, 0.0, 0.0), 0.0f) };
        Bar->Constraints = { Constraint(TEXT("stirrups"), ETNWKConstraintKind::BarInStirrups, nullptr) };
        FTNWKVerbSpec Lift = Verb(TEXT("LiftTheBar"), ETNWKHoldClass::Hold, { TEXT("barred") });
        Lift.ReleasesConstraints = { FName(TEXT("stirrups")) };
        Lift.bCompleteOnCommit = false; // the constraint-object performer (US-ANI-05) completes it
        Bar->Verbs = { Lift };
        Bar->States = { State(TEXT("barred"), true), State(TEXT("lifted"), true) };
        Bar->InitialState = FName(TEXT("barred"));
        Bar->Transitions = { Transition(TEXT("barred"), TEXT("lifted"), TEXT("LiftTheBar")) };
        return Bar;
    }

    inline UTNWKInteractableComponent* MakeComponent(UTNWKInteractableDefinition* Definition, const UTNWKVerbTable* Table)
    {
        UTNWKInteractableComponent* Component = NewObject<UTNWKInteractableComponent>(GetTransientPackage());
        Component->SetVerbTable(Table);
        Component->BindDefinition(Definition);
        return Component;
    }

    /** An interactor identity; any UObject will do outside a world. */
    inline FTNWKInteractorContext MakeInteractor(ETNWKInteractorKind Kind, float HoldSeconds = TNWKInteraction::DefaultHoldSeconds, bool bToggle = false)
    {
        FTNWKInteractorContext Context;
        Context.Interactor = NewObject<USceneComponent>(GetTransientPackage());
        Context.Kind = Kind;
        Context.Hold.HoldSeconds = HoldSeconds;
        Context.Hold.bToggle = bToggle;
        return Context;
    }

    /** Records every event a component raises. */
    struct FEventLog
    {
        TArray<FTNWKInteractionEvent> Events;

        void Attach(UTNWKInteractableComponent* Component)
        {
            Component->OnInteractionEvent().AddLambda([this](const FTNWKInteractionEvent& Event) { Events.Add(Event); });
        }

        int32 Count(ETNWKInteractionEventType Type) const
        {
            int32 Total = 0;
            for (const FTNWKInteractionEvent& Event : Events)
            {
                Total += Event.Type == Type ? 1 : 0;
            }
            return Total;
        }
    };

    inline bool HasRule(const TArray<FTNWKValidationIssue>& Issues, const TCHAR* Rule, ETNWKValidationSeverity Severity = ETNWKValidationSeverity::Error)
    {
        const FName RuleName(Rule);
        return Issues.ContainsByPredicate([RuleName, Severity](const FTNWKValidationIssue& Issue)
        {
            return Issue.Rule == RuleName && Issue.Severity == Severity;
        });
    }

    inline int32 CountErrors(const TArray<FTNWKValidationIssue>& Issues)
    {
        int32 Errors = 0;
        for (const FTNWKValidationIssue& Issue : Issues)
        {
            Errors += Issue.Severity == ETNWKValidationSeverity::Error ? 1 : 0;
        }
        return Errors;
    }
}

#endif // WITH_DEV_AUTOMATION_TESTS
