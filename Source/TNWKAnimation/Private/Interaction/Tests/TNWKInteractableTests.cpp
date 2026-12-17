// The Names We Keep: unofficial fan concept. Original work.
//
// US-ANI-02 automation: TNWK.Interact.Schema, .Validate, .StateTransitions, .HoldTiming,
// .InterruptResume and .Queries. They run without a world or assets; every definition is
// built in code from TNWKInteractableTestFixtures.h.

#include "TNWKInteractableTestFixtures.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Interaction/TNWKInteractableValidation.h"
#include "Misc/AutomationTest.h"

using namespace TNWKInteractionTest;

#define TNWK_INTERACT_TEST_FLAGS (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

namespace
{
    const FName NAME_Carry(TEXT("Carry"));
    const FName NAME_Turn(TEXT("Turn"));
    const FName NAME_SetDown(TEXT("SetDown"));
    const FName NAME_LiftThePins(TEXT("LiftThePins"));
    const FName NAME_LiftTheBar(TEXT("LiftTheBar"));
    const FName NAME_Fold(TEXT("Fold"));
    const FName NAME_SetDownState(TEXT("set_down"));
    const FName NAME_Carried(TEXT("carried"));

    bool HasVerb(const TArray<FTNWKAvailableVerb>& Verbs, FName VerbId)
    {
        return Verbs.ContainsByPredicate([VerbId](const FTNWKAvailableVerb& Verb) { return Verb.VerbId == VerbId; });
    }

    const FTNWKAvailableVerb* FindVerb(const TArray<FTNWKAvailableVerb>& Verbs, FName VerbId)
    {
        return Verbs.FindByPredicate([VerbId](const FTNWKAvailableVerb& Verb) { return Verb.VerbId == VerbId; });
    }
}

// ---------------------------------------------------------------------------------------------
// Criterion 2: the five M1 objects are valid from data alone.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKInteractSchemaTest, "TNWK.Interact.Schema", TNWK_INTERACT_TEST_FLAGS)

bool FTNWKInteractSchemaTest::RunTest(const FString& Parameters)
{
    UTNWKVerbTable* Table = MakeVerbTable();
    TArray<FTNWKValidationIssue> TableIssues;
    TestTrue(TEXT("Verb table is valid"), Table->Validate(TableIssues));

    const TArray<UTNWKInteractableDefinition*> Definitions = { MakeTable(), MakeDoor(), MakeHingePin(), MakeCard(), MakeBar(), MakeCrate() };
    for (const UTNWKInteractableDefinition* Definition : Definitions)
    {
        TArray<FTNWKValidationIssue> Issues;
        const bool bValid = Definition->Validate(Table, Issues);
        TestTrue(FString::Printf(TEXT("%s validates"), *Definition->InteractableId.ToString()), bValid);
        for (const FTNWKValidationIssue& Issue : Issues)
        {
            if (Issue.Severity == ETNWKValidationSeverity::Error)
            {
                AddError(Issue.ToString());
            }
        }
        TestTrue(TEXT("Primary asset type is fixed"),
            Definition->GetPrimaryAssetId().PrimaryAssetType == UTNWKInteractableDefinition::PrimaryAssetType);
    }

    // Lookups the consumers rely on.
    const UTNWKInteractableDefinition* Door = Definitions[1];
    TestNotNull(TEXT("Door has the pins close view"), Door->FindCloseView(NAME_LiftThePins));
    TestNull(TEXT("Door has no default close view, so Carry has none"), Door->FindCloseView(NAME_Carry));
    TestTrue(TEXT("LiftTheBar is mandatory through the verb table"),
        Definitions[4]->IsVerbMandatory(*Definitions[4]->FindVerb(NAME_LiftTheBar), Table));
    return true;
}

// ---------------------------------------------------------------------------------------------
// Criterion 3: one seeded bad definition per rule; each fails with the rule, asset and fix.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKInteractValidateTest, "TNWK.Interact.Validate", TNWK_INTERACT_TEST_FLAGS)

bool FTNWKInteractValidateTest::RunTest(const FString& Parameters)
{
    using namespace TNWKInteractionRules;
    UTNWKVerbTable* Table = MakeVerbTable();

    auto Check = [this, Table](const TCHAR* Label, UTNWKInteractableDefinition* Definition, const TCHAR* Rule,
        ETNWKValidationSeverity Severity = ETNWKValidationSeverity::Error, const UTNWKVerbTable* UseTable = nullptr, bool bUseNullTable = false)
    {
        TArray<FTNWKValidationIssue> Issues;
        const bool bValid = Definition->Validate(bUseNullTable ? nullptr : (UseTable ? UseTable : Table), Issues);
        TestTrue(FString::Printf(TEXT("%s reports %s"), Label, Rule), HasRule(Issues, Rule, Severity));
        if (Severity == ETNWKValidationSeverity::Error)
        {
            TestFalse(FString::Printf(TEXT("%s fails validation"), Label), bValid);
        }
        for (const FTNWKValidationIssue& Issue : Issues)
        {
            TestFalse(TEXT("Every issue names its asset"), Issue.AssetPath.IsEmpty());
            TestFalse(TEXT("Every issue carries a fix"), Issue.Fix.IsEmpty());
        }
    };

    {
        UTNWKInteractableDefinition* Crate = MakeCrate();
        Crate->Handles[0].GripPose = ETNWKGripPose::None;
        Check(TEXT("Missing grip pose"), Crate, HandleNoGripPose);
    }
    {
        UTNWKInteractableDefinition* Crate = MakeCrate();
        Crate->Verbs.Add(Verb(TEXT("Juggle"), ETNWKHoldClass::Hold));
        Check(TEXT("Verb outside DA_VerbTable"), Crate, VerbUnknown);
    }
    for (const float Seconds : { 0.0f, 0.2f, 0.29f, 2.01f, 2.5f })
    {
        UTNWKInteractableDefinition* Crate = MakeCrate();
        Crate->Verbs[0].DefaultHoldSeconds = Seconds;
        Check(*FString::Printf(TEXT("Hold of %.2f s"), Seconds), Crate, HoldOutOfRange);
    }
    for (const float Seconds : { 0.3f, 0.8f, 2.0f })
    {
        UTNWKInteractableDefinition* Crate = MakeCrate();
        Crate->Verbs[0].DefaultHoldSeconds = Seconds;
        TArray<FTNWKValidationIssue> Issues;
        TestTrue(*FString::Printf(TEXT("Hold of %.1f s is accepted"), Seconds), Crate->Validate(Table, Issues));
    }
    {
        UTNWKInteractableDefinition* Table2 = MakeTable();
        Table2->CarrierSlots[1].PairedClip.Reset();
        Check(TEXT("Two-carrier slot without a paired clip"), Table2, PairedClipMissing);
    }
    {
        UTNWKInteractableDefinition* Crate = MakeCrate();
        Crate->MassKg = 0.0f;
        Check(TEXT("Mass of zero"), Crate, MassInvalid);
    }
    {
        // Mandatory through the spec flag.
        UTNWKInteractableDefinition* Crate = MakeCrate();
        Crate->Verbs[0].bMandatory = true;
        Crate->Transitions.Add(Transition(TEXT("set_down"), TEXT("set_down"), TEXT("Carry"), ETNWKTransitionTrigger::OnVerbFailed));
        Check(TEXT("Failure outcome on a mandatory verb (spec)"), Crate, MandatoryFailure);
    }
    {
        // Mandatory through the verb table row (LiftTheBar).
        UTNWKInteractableDefinition* Bar = MakeBar();
        Bar->Transitions.Add(Transition(TEXT("barred"), TEXT("barred"), TEXT("LiftTheBar"), ETNWKTransitionTrigger::OnVerbFailed));
        Check(TEXT("Failure outcome on a mandatory verb (table)"), Bar, MandatoryFailure);
    }
    {
        UTNWKInteractableDefinition* Crate = MakeCrate();
        Crate->ApproachPoints.Reset();
        Check(TEXT("No approach point"), Crate, NoApproachPoint);
    }
    {
        UTNWKInteractableDefinition* Crate = MakeCrate();
        for (FTNWKStateDefinition& State : Crate->States)
        {
            State.bStable = false;
            State.InterruptTo = NAME_None;
        }
        Check(TEXT("No stable state"), Crate, NoStableState);
    }
    {
        UTNWKInteractableDefinition* Crate = MakeCrate();
        Crate->Transitions.Add(Transition(TEXT("set_down"), TEXT("flying"), TEXT("Carry")));
        Check(TEXT("Transition to an unknown state"), Crate, StateReference);
    }
    {
        UTNWKInteractableDefinition* Crate = MakeCrate();
        const FTNWKHandle Copy = Crate->Handles[0];
        Crate->Handles.Add(Copy);
        Check(TEXT("Duplicate handle"), Crate, HandleDuplicate);
    }
    {
        UTNWKInteractableDefinition* Door = MakeDoor();
        Door->Verbs[1].RequiresReleasedConstraints.Add(FName(TEXT("pin_middle")));
        Check(TEXT("Unknown constraint"), Door, ConstraintReference);
    }
    {
        UTNWKInteractableDefinition* Card = MakeCard();
        Card->CloseViews[0].FieldOfViewDegrees = 150.0f;
        Check(TEXT("Close view lens"), Card, CloseViewInvalid);
    }
    {
        UTNWKInteractableDefinition* Crate = MakeCrate(TEXT("TEMP_Crate"));
        Check(TEXT("TEMP_ definition"), Crate, TempAsset, ETNWKValidationSeverity::Warning);
    }
    {
        UTNWKInteractableDefinition* Crate = MakeCrate();
        Check(TEXT("No verb table"), Crate, VerbTableMissing, ETNWKValidationSeverity::Warning, nullptr, true);
        TArray<FTNWKValidationIssue> Issues;
        TestTrue(TEXT("A missing verb table is only a warning"), Crate->Validate(nullptr, Issues));
    }
    {
        UTNWKVerbTable* BadTable = MakeVerbTable();
        const FTNWKVerbRow Copy = BadTable->Verbs[0];
        BadTable->Verbs.Add(Copy);
        BadTable->InvalidateCache();
        TArray<FTNWKValidationIssue> Issues;
        TestFalse(TEXT("Duplicate verb rows fail"), BadTable->Validate(Issues));
        TestTrue(TEXT("Duplicate verb rule"), HasRule(Issues, TEXT("VerbTable.IdDuplicate")));
    }
    return true;
}

// ---------------------------------------------------------------------------------------------
// States, transitions, constraints and slots.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKInteractStateTransitionsTest, "TNWK.Interact.StateTransitions", TNWK_INTERACT_TEST_FLAGS)

bool FTNWKInteractStateTransitionsTest::RunTest(const FString& Parameters)
{
    UTNWKVerbTable* VerbTable = MakeVerbTable();
    const FTNWKInteractorContext Amos = MakeInteractor(ETNWKInteractorKind::Player);
    const FTNWKInteractorContext Nell = MakeInteractor(ETNWKInteractorKind::Companion);

    // P01 table: paired carry.
    UTNWKInteractableComponent* Table = MakeComponent(MakeTable(), VerbTable);
    FEventLog Log;
    Log.Attach(Table);

    TestTrue(TEXT("Table starts set down"), Table->GetCurrentState() == NAME_SetDownState);
    TestTrue(TEXT("Set down is the last stable state"), Table->GetLastStableState() == NAME_SetDownState);

    TArray<FTNWKAvailableVerb> Verbs;
    Table->GetAvailableVerbs(Amos, Verbs);
    TestTrue(TEXT("Carry is offered"), HasVerb(Verbs, NAME_Carry));
    TestFalse(TEXT("Turn is not offered while set down"), HasVerb(Verbs, NAME_Turn));
    TestFalse(TEXT("Set down is not offered while set down"), HasVerb(Verbs, NAME_SetDown));
    if (const FTNWKAvailableVerb* Carry = FindVerb(Verbs, NAME_Carry))
    {
        TestTrue(TEXT("Prompt text comes from the verb table"), Carry->PromptText.ToString() == TEXT("Carry"));
        TestTrue(TEXT("Carry uses end_a first"), Carry->SlotId == FName(TEXT("end_a")));
    }

    TestTrue(TEXT("Amos starts Carry on end_a"),
        Table->PressVerb(Amos, NAME_Carry, FName(TEXT("end_a"))) == ETNWKInteractionResult::Started);
    TestTrue(TEXT("Amos holds end_a"), Table->GetSlotClaimant(FName(TEXT("end_a"))) == Amos.Interactor);
    Table->AdvanceHolds(0.8f);
    TestTrue(TEXT("The table waits for a second carrier"), Table->GetCurrentState() == NAME_SetDownState);
    TestTrue(TEXT("Waiting is not a failure"), Table->IsInteracting(Amos.Interactor));

    TestTrue(TEXT("Nell takes end_b"), Table->ClaimSlot(Nell, FName(TEXT("end_b"))));
    TestTrue(TEXT("Both carriers: the table is carried"), Table->GetCurrentState() == NAME_Carried);
    TestEqual(TEXT("One stable event"), Log.Count(ETNWKInteractionEventType::VerbStable), 1);
    TestEqual(TEXT("One completed event"), Log.Count(ETNWKInteractionEventType::VerbCompleted), 1);
    TestEqual(TEXT("One state change"), Log.Count(ETNWKInteractionEventType::StateChanged), 1);
    TestTrue(TEXT("Last stable state is still set down"), Table->GetLastStableState() == NAME_SetDownState);

    Table->GetAvailableVerbs(Amos, Verbs);
    TestTrue(TEXT("Turn is offered while carried"), HasVerb(Verbs, NAME_Turn));
    TestFalse(TEXT("Carry is not offered while carried"), HasVerb(Verbs, NAME_Carry));
    TestFalse(TEXT("Carry is not offered to anyone while carried"), Table->IsVerbAvailable(MakeInteractor(ETNWKInteractorKind::Resident), NAME_Carry));

    TestTrue(TEXT("Set down is a single press"),
        Table->PressVerb(Amos, NAME_SetDown) == ETNWKInteractionResult::Completed);
    TestTrue(TEXT("The table is set down"), Table->GetCurrentState() == NAME_SetDownState);
    TestTrue(TEXT("Amos's hands are off"), Table->GetSlotClaimant(FName(TEXT("end_a"))) == nullptr);

    // Script transitions (the short leg rocks, then the card shims it).
    TestTrue(TEXT("Script: set down to rocking"), Table->SetState(FName(TEXT("rocking"))));
    TestFalse(TEXT("Script: no transition from rocking back to set down"), Table->SetState(NAME_SetDownState));
    TestTrue(TEXT("Script: rocking to shimmed"), Table->SetState(FName(TEXT("shimmed"))));
    TestFalse(TEXT("Script: unknown state refused"), Table->SetState(FName(TEXT("floating"))));
    TestTrue(TEXT("ForceState for loads"), Table->ForceState(NAME_SetDownState));

    // Door: two holds lift two pins; only then is the leaf carryable (INT-06).
    UTNWKInteractableComponent* Door = MakeComponent(MakeDoor(), VerbTable);
    FEventLog DoorLog;
    DoorLog.Attach(Door);
    TestFalse(TEXT("Door cannot be carried on its pins"), Door->IsVerbAvailable(Amos, NAME_Carry));

    TestTrue(TEXT("First pin hold starts"), Door->PressVerb(Amos, NAME_LiftThePins) == ETNWKInteractionResult::Started);
    Door->AdvanceHolds(0.8f);
    TestFalse(TEXT("Top pin is out"), Door->IsConstraintEngaged(FName(TEXT("pin_top"))));
    TestTrue(TEXT("Bottom pin is still in"), Door->IsConstraintEngaged(FName(TEXT("pin_bottom"))));
    TestTrue(TEXT("Door stays on its hinges after one pin"), Door->GetCurrentState() == FName(TEXT("on_hinges")));
    TestFalse(TEXT("Still not carryable"), Door->IsVerbAvailable(Amos, NAME_Carry));

    Door->PressVerb(Amos, NAME_LiftThePins);
    Door->AdvanceHolds(0.8f);
    TestFalse(TEXT("Bottom pin is out"), Door->IsConstraintEngaged(FName(TEXT("pin_bottom"))));
    TestTrue(TEXT("Door is unpinned"), Door->GetCurrentState() == FName(TEXT("unpinned")));
    TestFalse(TEXT("No pins left to lift"), Door->IsVerbAvailable(Amos, NAME_LiftThePins));
    TestTrue(TEXT("The leaf is carryable"), Door->IsVerbAvailable(Amos, NAME_Carry));
    TestEqual(TEXT("Two constraint releases"), DoorLog.Count(ETNWKInteractionEventType::ConstraintReleased), 2);
    TestTrue(TEXT("Lifting slot is offered before the steadying one"), Door->FindSlotFor(Amos.Interactor) == FName(TEXT("carrier")));

    // Save round trip (D-WS-06 physical snapshot).
    const FTNWKInteractableSaveState Save = Door->GetSaveState();
    UTNWKInteractableComponent* Loaded = MakeComponent(Door->GetDefinition(), VerbTable);
    TestTrue(TEXT("Save applies"), Loaded->ApplySaveState(Save));
    TestTrue(TEXT("Loaded state matches"), Loaded->GetCurrentState() == Door->GetCurrentState());
    TestFalse(TEXT("Loaded pins stay out"), Loaded->IsConstraintEngaged(FName(TEXT("pin_top"))));
    FTNWKInteractableSaveState Wrong = Save;
    Wrong.InteractableId = FName(TEXT("prop_other"));
    TestFalse(TEXT("A save for another object is refused"), Loaded->ApplySaveState(Wrong));

    // Card: fold, then place.
    UTNWKInteractableComponent* Card = MakeComponent(MakeCard(), VerbTable);
    TestFalse(TEXT("Card cannot be placed flat"), Card->IsVerbAvailable(Amos, FName(TEXT("Place"))));
    Card->PressVerb(Amos, NAME_Fold);
    Card->AdvanceHolds(0.8f);
    TestTrue(TEXT("Card is folded"), Card->GetCurrentState() == FName(TEXT("folded")));
    Card->PressVerb(Amos, FName(TEXT("Place")));
    Card->AdvanceHolds(0.8f);
    TestTrue(TEXT("Card is placed"), Card->GetCurrentState() == FName(TEXT("placed")));
    return true;
}

// ---------------------------------------------------------------------------------------------
// Hold timing: player setting everywhere, clamped range, toggle, never a mash (D-CH-08, INT-12, INT-13).

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKInteractHoldTimingTest, "TNWK.Interact.HoldTiming", TNWK_INTERACT_TEST_FLAGS)

bool FTNWKInteractHoldTimingTest::RunTest(const FString& Parameters)
{
    UTNWKVerbTable* VerbTable = MakeVerbTable();

    {
        // Default 0.8 s: not before, exactly at.
        const FTNWKInteractorContext Amos = MakeInteractor(ETNWKInteractorKind::Player);
        UTNWKInteractableComponent* Crate = MakeComponent(MakeCrate(), VerbTable);
        Crate->PressVerb(Amos, NAME_Carry);
        Crate->AdvanceHolds(0.79f);
        TestTrue(TEXT("Not carried at 0.79 s"), Crate->GetCurrentState() == NAME_SetDownState);
        TestEqual(TEXT("Progress at 0.79 s"), Crate->GetHoldProgress(Amos.Interactor), 0.79f / 0.8f, 1.0e-3f);
        Crate->AdvanceHolds(0.01f);
        TestTrue(TEXT("Carried at 0.8 s"), Crate->GetCurrentState() == NAME_Carried);
    }
    {
        // The player's setting is clamped to 0.3..2.0 and applies to every verb.
        UTNWKInteractableComponent* Crate = MakeComponent(MakeCrate(), VerbTable);
        TArray<FTNWKAvailableVerb> Verbs;
        Crate->GetAvailableVerbs(MakeInteractor(ETNWKInteractorKind::Player, 0.1f), Verbs);
        TestEqual(TEXT("Hold below range clamps to 0.3 s"), FindVerb(Verbs, NAME_Carry) ? FindVerb(Verbs, NAME_Carry)->HoldSeconds : -1.0f, 0.3f, 1.0e-4f);
        Crate->GetAvailableVerbs(MakeInteractor(ETNWKInteractorKind::Player, 5.0f, true), Verbs);
        const FTNWKAvailableVerb* Carry = FindVerb(Verbs, NAME_Carry);
        TestEqual(TEXT("Hold above range clamps to 2.0 s"), Carry ? Carry->HoldSeconds : -1.0f, 2.0f, 1.0e-4f);
        TestTrue(TEXT("Toggle setting is reported"), Carry && Carry->bToggle);
    }
    {
        // Residents use the authored pace, not a player setting (INT-11).
        UTNWKInteractableDefinition* Definition = MakeCrate();
        Definition->Verbs[0].DefaultHoldSeconds = 1.2f;
        UTNWKInteractableComponent* Crate = MakeComponent(Definition, VerbTable);
        TArray<FTNWKAvailableVerb> Verbs;
        Crate->GetAvailableVerbs(MakeInteractor(ETNWKInteractorKind::Resident, 0.3f), Verbs);
        TestEqual(TEXT("Resident hold uses the verb's default"), FindVerb(Verbs, NAME_Carry) ? FindVerb(Verbs, NAME_Carry)->HoldSeconds : -1.0f, 1.2f, 1.0e-4f);
    }
    {
        // Mashing a non-mandatory hold never completes it, and costs nothing.
        const FTNWKInteractorContext Amos = MakeInteractor(ETNWKInteractorKind::Player);
        UTNWKInteractableComponent* Crate = MakeComponent(MakeCrate(), VerbTable);
        for (int32 Press = 0; Press < 100; ++Press)
        {
            Crate->PressVerb(Amos, NAME_Carry);
            Crate->AdvanceHolds(0.01f);
            Crate->ReleaseVerb(Amos, NAME_Carry);
        }
        TestTrue(TEXT("100 quick presses do not lift the crate"), Crate->GetCurrentState() == NAME_SetDownState);
        TestEqual(TEXT("Release empties the ring"), Crate->GetHoldProgress(Amos.Interactor), 0.0f, 1.0e-6f);
        TestTrue(TEXT("A normal hold still works afterwards"), Crate->PressVerb(Amos, NAME_Carry) == ETNWKInteractionResult::Started);
        Crate->AdvanceHolds(0.8f);
        TestTrue(TEXT("Carried"), Crate->GetCurrentState() == NAME_Carried);
    }
    {
        // Mandatory (the C5_04 bar): release pauses, presses add nothing, time completes it.
        const FTNWKInteractorContext Amos = MakeInteractor(ETNWKInteractorKind::Player);
        UTNWKInteractableComponent* Bar = MakeComponent(MakeBar(), VerbTable);
        FEventLog Log;
        Log.Attach(Bar);
        Bar->PressVerb(Amos, NAME_LiftTheBar);
        Bar->AdvanceHolds(0.4f);
        TestTrue(TEXT("Mandatory release pauses"), Bar->ReleaseVerb(Amos, NAME_LiftTheBar) == ETNWKInteractionResult::Paused);
        TestEqual(TEXT("Progress kept at half"), Bar->GetHoldProgress(Amos.Interactor), 0.5f, 1.0e-3f);
        Bar->AdvanceHolds(600.0f);
        TestEqual(TEXT("Ten minutes away loses nothing"), Bar->GetHoldProgress(Amos.Interactor), 0.5f, 1.0e-3f);
        for (int32 Press = 0; Press < 50; ++Press)
        {
            Bar->PressVerb(Amos, NAME_LiftTheBar);
            Bar->ReleaseVerb(Amos, NAME_LiftTheBar);
        }
        TestEqual(TEXT("Presses alone add no progress"), Bar->GetHoldProgress(Amos.Interactor), 0.5f, 1.0e-3f);
        TestTrue(TEXT("Failing a mandatory verb is refused"),
            Bar->FailInteraction(Amos.Interactor, NAME_LiftTheBar) == ETNWKInteractionResult::Refused);
        Bar->PressVerb(Amos, NAME_LiftTheBar);
        Bar->AdvanceHolds(0.4f);
        TestEqual(TEXT("The hold commits"), Log.Count(ETNWKInteractionEventType::VerbStable), 1);
        TestTrue(TEXT("The performer has not finished yet"), Bar->GetCurrentState() == FName(TEXT("barred")));
        TestTrue(TEXT("The performer completes the lift"),
            Bar->CompleteInteraction(Amos.Interactor, NAME_LiftTheBar) == ETNWKInteractionResult::Completed);
        TestTrue(TEXT("The bar is lifted"), Bar->GetCurrentState() == FName(TEXT("lifted")));
        TestFalse(TEXT("The stirrups are released"), Bar->IsConstraintEngaged(FName(TEXT("stirrups"))));
        TestEqual(TEXT("No failure was ever raised"), Log.Count(ETNWKInteractionEventType::VerbFailed), 0);
    }
    {
        // Toggle: one press holds; release is ignored; a second press pauses.
        const FTNWKInteractorContext Amos = MakeInteractor(ETNWKInteractorKind::Player, 0.8f, true);
        UTNWKInteractableComponent* Crate = MakeComponent(MakeCrate(), VerbTable);
        Crate->PressVerb(Amos, NAME_Carry);
        TestTrue(TEXT("Toggle ignores release"), Crate->ReleaseVerb(Amos, NAME_Carry) == ETNWKInteractionResult::Continued);
        Crate->AdvanceHolds(0.3f);
        TestTrue(TEXT("Second press pauses"), Crate->PressVerb(Amos, NAME_Carry) == ETNWKInteractionResult::Paused);
        Crate->AdvanceHolds(1.0f);
        TestTrue(TEXT("Paused toggle does not fill"), Crate->GetCurrentState() == NAME_SetDownState);
        TestTrue(TEXT("Third press continues"), Crate->PressVerb(Amos, NAME_Carry) == ETNWKInteractionResult::Continued);
        Crate->AdvanceHolds(0.5f);
        TestTrue(TEXT("Toggle completes on time"), Crate->GetCurrentState() == NAME_Carried);
    }
    {
        // A partner who takes ten minutes never fails the carry (INT-13).
        const FTNWKInteractorContext Amos = MakeInteractor(ETNWKInteractorKind::Player);
        const FTNWKInteractorContext Nell = MakeInteractor(ETNWKInteractorKind::Companion);
        UTNWKInteractableComponent* Table = MakeComponent(MakeTable(), VerbTable);
        FEventLog Log;
        Log.Attach(Table);
        Table->PressVerb(Amos, NAME_Carry);
        for (int32 Step = 0; Step < 600; ++Step)
        {
            Table->AdvanceHolds(1.0f);
        }
        TestTrue(TEXT("Still holding after ten minutes"), Table->IsInteracting(Amos.Interactor));
        TestEqual(TEXT("No cancel"), Log.Count(ETNWKInteractionEventType::VerbCancelled), 0);
        Table->ClaimSlot(Nell, FName(TEXT("end_b")));
        TestTrue(TEXT("Carried as soon as Nell takes her end"), Table->GetCurrentState() == NAME_Carried);
    }
    return true;
}

// ---------------------------------------------------------------------------------------------
// Interrupt and resume (INT-10).

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKInteractInterruptResumeTest, "TNWK.Interact.InterruptResume", TNWK_INTERACT_TEST_FLAGS)

bool FTNWKInteractInterruptResumeTest::RunTest(const FString& Parameters)
{
    UTNWKVerbTable* VerbTable = MakeVerbTable();
    const FTNWKInteractorContext Amos = MakeInteractor(ETNWKInteractorKind::Player);

    {
        // A carry interrupted by a threat is set down, never dropped, and resumes by picking up again.
        UTNWKInteractableComponent* Crate = MakeComponent(MakeCrate(), VerbTable);
        FEventLog Log;
        Log.Attach(Crate);
        Crate->PressVerb(Amos, NAME_Carry);
        Crate->AdvanceHolds(0.8f);
        TestTrue(TEXT("Carried"), Crate->GetCurrentState() == NAME_Carried);

        TestTrue(TEXT("Interrupt succeeds"), Crate->InterruptInteraction(Amos.Interactor, ETNWKInterruptCause::Threat));
        TestTrue(TEXT("Set down, not dropped"), Crate->GetCurrentState() == NAME_SetDownState);
        TestEqual(TEXT("One interrupted event"), Log.Count(ETNWKInteractionEventType::VerbInterrupted), 1);
        TestTrue(TEXT("Can resume"), Crate->CanResume(Amos));
        TestTrue(TEXT("Resume restarts the pick-up"), Crate->ResumeInteraction(Amos) == ETNWKInteractionResult::Resumed);
        Crate->AdvanceHolds(0.8f);
        TestTrue(TEXT("Carried again"), Crate->GetCurrentState() == NAME_Carried);
        TestFalse(TEXT("Resume record used up"), Crate->CanResume(Amos));
    }
    {
        // A hold interrupted at half keeps its progress; pressing the verb again resumes it.
        UTNWKInteractableComponent* Crate = MakeComponent(MakeCrate(), VerbTable);
        Crate->PressVerb(Amos, NAME_Carry);
        Crate->AdvanceHolds(0.4f);
        TestTrue(TEXT("Scene interrupt"), Crate->InterruptInteraction(nullptr, ETNWKInterruptCause::SceneTrigger));
        TestFalse(TEXT("No longer interacting"), Crate->IsInteracting(Amos.Interactor));
        TestEqual(TEXT("Progress saved"), Crate->GetHoldProgress(Amos.Interactor), 0.5f, 1.0e-3f);
        TestTrue(TEXT("Pressing again resumes"), Crate->PressVerb(Amos, NAME_Carry) == ETNWKInteractionResult::Resumed);
        Crate->AdvanceHolds(0.39f);
        TestTrue(TEXT("Not yet"), Crate->GetCurrentState() == NAME_SetDownState);
        Crate->AdvanceHolds(0.01f);
        TestTrue(TEXT("Completes after the remaining half"), Crate->GetCurrentState() == NAME_Carried);
    }
    {
        // A committed action (the bar lift) resumes committed and still needs its performer.
        UTNWKInteractableComponent* Bar = MakeComponent(MakeBar(), VerbTable);
        FEventLog Log;
        Log.Attach(Bar);
        Bar->PressVerb(Amos, NAME_LiftTheBar);
        Bar->AdvanceHolds(0.8f);
        TestTrue(TEXT("Interrupt the lift"), Bar->InterruptInteraction(Amos.Interactor, ETNWKInterruptCause::Player));
        TestTrue(TEXT("Still barred"), Bar->GetCurrentState() == FName(TEXT("barred")));
        TestTrue(TEXT("Resume"), Bar->ResumeInteraction(Amos) == ETNWKInteractionResult::Resumed);
        TestEqual(TEXT("Stable raised again for the performer"), Log.Count(ETNWKInteractionEventType::VerbStable), 2);
        TestTrue(TEXT("Complete"), Bar->CompleteInteraction(Amos.Interactor, NAME_LiftTheBar) == ETNWKInteractionResult::Completed);
        TestTrue(TEXT("Lifted"), Bar->GetCurrentState() == FName(TEXT("lifted")));
    }
    {
        // Letting go is a cancel, not an interruption: nothing to resume.
        UTNWKInteractableComponent* Crate = MakeComponent(MakeCrate(), VerbTable);
        Crate->PressVerb(Amos, NAME_Carry);
        Crate->AdvanceHolds(0.2f);
        TestTrue(TEXT("Release cancels"), Crate->ReleaseVerb(Amos, NAME_Carry) == ETNWKInteractionResult::Cancelled);
        TestFalse(TEXT("Nothing to resume"), Crate->CanResume(Amos));
        TestFalse(TEXT("Interrupting nothing does nothing"), Crate->InterruptInteraction(Amos.Interactor, ETNWKInterruptCause::Threat));
    }
    {
        // A save taken mid-carry holds the safe state and resumes after a load.
        UTNWKInteractableComponent* Crate = MakeComponent(MakeCrate(), VerbTable);
        Crate->PressVerb(Amos, NAME_Carry);
        Crate->AdvanceHolds(0.8f);
        const FTNWKInteractableSaveState Save = Crate->GetSaveState();
        TestTrue(TEXT("Saved set down"), Save.State == NAME_SetDownState);
        TestTrue(TEXT("Saved a resume record"), Save.PendingResumes.ContainsByPredicate(
            [](const FTNWKInterruptSnapshot& Snapshot) { return Snapshot.ResumeToState == NAME_Carried; }));

        UTNWKInteractableComponent* Loaded = MakeComponent(Crate->GetDefinition(), VerbTable);
        TestTrue(TEXT("Load"), Loaded->ApplySaveState(Save));
        const FTNWKInteractorContext AmosAfterLoad = MakeInteractor(ETNWKInteractorKind::Player);
        TestTrue(TEXT("Anyone may resume after a load"), Loaded->CanResume(AmosAfterLoad));
        Loaded->ResumeInteraction(AmosAfterLoad);
        Loaded->AdvanceHolds(0.8f);
        TestTrue(TEXT("Carried after load and resume"), Loaded->GetCurrentState() == NAME_Carried);
    }
    return true;
}

// ---------------------------------------------------------------------------------------------
// Spatial queries, close views and OnSmallContact.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKInteractQueriesTest, "TNWK.Interact.Queries", TNWK_INTERACT_TEST_FLAGS)

bool FTNWKInteractQueriesTest::RunTest(const FString& Parameters)
{
    UTNWKVerbTable* VerbTable = MakeVerbTable();
    UTNWKInteractableComponent* Table = MakeComponent(MakeTable(), VerbTable);

    TestTrue(TEXT("Hand from the end_a side is inside the cone"), Table->IsApproachAllowed(FName(TEXT("end_a_l")), FVector(-300.0, 40.0, 74.0)));
    TestFalse(TEXT("Hand from across the table is outside the cone"), Table->IsApproachAllowed(FName(TEXT("end_a_l")), FVector(300.0, 40.0, 74.0)));

    FName PointId;
    FTransform PointTransform;
    TestTrue(TEXT("Best approach point found"), Table->FindBestApproachPoint(FVector(200.0, 0.0, 0.0), NAME_None, PointId, PointTransform));
    TestTrue(TEXT("Nearest is end_b"), PointId == FName(TEXT("ap_end_b")));
    TestTrue(TEXT("Slot filter wins over distance"), Table->FindBestApproachPoint(FVector(200.0, 0.0, 0.0), FName(TEXT("end_a")), PointId, PointTransform)
        && PointId == FName(TEXT("ap_end_a")));

    FTransform HandleTransform;
    TestTrue(TEXT("Handle transform"), Table->GetHandleWorldTransform(FName(TEXT("end_b_r")), HandleTransform));
    TestTrue(TEXT("Handle position"), HandleTransform.GetLocation().Equals(FVector(95.0, 40.0, 74.0), 0.01));

    UTNWKInteractableComponent* Card = MakeComponent(MakeCard(), VerbTable);
    FTNWKCloseViewFraming Framing;
    FTransform Camera;
    TestTrue(TEXT("Fold has a close view"), Card->GetCloseView(NAME_Fold, Framing, Camera) && Framing.FramingId == FName(TEXT("cv_fold")));

    UTNWKInteractableComponent* Pin = MakeComponent(MakeHingePin(), VerbTable);
    FEventLog Log;
    Log.Attach(Pin);
    TestTrue(TEXT("Listed contact raises OnSmallContact"), Pin->ReportSmallContact(FName(TEXT("pin_on_floor")), 120.0f, FVector::ZeroVector));
    TestFalse(TEXT("Unlisted contact is refused"), Pin->ReportSmallContact(FName(TEXT("spoon_on_cup")), 50.0f, FVector::ZeroVector));
    TestEqual(TEXT("Exactly one small contact"), Log.Count(ETNWKInteractionEventType::SmallContact), 1);
    if (Log.Events.Num() > 0)
    {
        const FTNWKInteractionEvent& Event = Log.Events.Last();
        TestTrue(TEXT("Contact carries the object id"), Event.InteractableId == FName(TEXT("prop_hinge_pin")));
        TestEqual(TEXT("Contact carries the speed"), Event.Speed, 120.0f, 1.0e-3f);
    }
    return true;
}

#undef TNWK_INTERACT_TEST_FLAGS

#endif // WITH_DEV_AUTOMATION_TESTS
