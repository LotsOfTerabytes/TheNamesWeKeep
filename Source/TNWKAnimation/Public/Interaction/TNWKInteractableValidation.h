// The Names We Keep: unofficial fan concept. Original work.
//
// Stable rule names for interactable validation (US-ANI-02 criterion 3). Content lint
// (US-TLS-02) prints them; never rename one, add new rules instead.

#pragma once

#include "CoreMinimal.h"

class UTNWKInteractableDefinition;
class UTNWKVerbTable;
struct FTNWKValidationIssue;

namespace TNWKInteractionRules
{
    // Identity and body
    inline constexpr const TCHAR* IdMissing                = TEXT("Interact.IdMissing");
    inline constexpr const TCHAR* TempAsset                = TEXT("Interact.TempAsset");
    inline constexpr const TCHAR* MassInvalid              = TEXT("Interact.MassInvalid");

    // Verbs and holds
    inline constexpr const TCHAR* VerbTableMissing         = TEXT("Interact.VerbTableMissing");
    inline constexpr const TCHAR* NoVerbs                  = TEXT("Interact.NoVerbs");
    inline constexpr const TCHAR* VerbIdMissing            = TEXT("Interact.VerbIdMissing");
    inline constexpr const TCHAR* VerbUnknown              = TEXT("Interact.VerbUnknown");
    inline constexpr const TCHAR* VerbDuplicate            = TEXT("Interact.VerbDuplicate");
    inline constexpr const TCHAR* HoldOutOfRange           = TEXT("Interact.HoldOutOfRange");
    inline constexpr const TCHAR* MandatoryFailure         = TEXT("Interact.MandatoryFailure");
    inline constexpr const TCHAR* CarrierVerbWithoutSlots  = TEXT("Interact.CarrierVerbWithoutSlots");
    inline constexpr const TCHAR* RequiredCarriers         = TEXT("Interact.RequiredCarriers");

    // Hands and approach
    inline constexpr const TCHAR* HandleIdMissing          = TEXT("Interact.HandleIdMissing");
    inline constexpr const TCHAR* HandleDuplicate          = TEXT("Interact.HandleDuplicate");
    inline constexpr const TCHAR* HandleNoGripPose         = TEXT("Interact.HandleNoGripPose");
    inline constexpr const TCHAR* HandleApproachCone       = TEXT("Interact.HandleApproachCone");
    inline constexpr const TCHAR* HandleCount              = TEXT("Interact.HandleCount");
    inline constexpr const TCHAR* NoHandles                = TEXT("Interact.NoHandles");
    inline constexpr const TCHAR* NoApproachPoint          = TEXT("Interact.NoApproachPoint");
    inline constexpr const TCHAR* ApproachPointDuplicate   = TEXT("Interact.ApproachPointDuplicate");
    inline constexpr const TCHAR* ApproachPointReference   = TEXT("Interact.ApproachPointReference");

    // Carriers
    inline constexpr const TCHAR* SlotIdMissing            = TEXT("Interact.SlotIdMissing");
    inline constexpr const TCHAR* SlotDuplicate            = TEXT("Interact.SlotDuplicate");
    inline constexpr const TCHAR* SlotCount                = TEXT("Interact.SlotCount");
    inline constexpr const TCHAR* SlotNoHandles            = TEXT("Interact.SlotNoHandles");
    inline constexpr const TCHAR* SlotHandleReference      = TEXT("Interact.SlotHandleReference");
    inline constexpr const TCHAR* SlotHandleShared         = TEXT("Interact.SlotHandleShared");
    inline constexpr const TCHAR* PairedClipMissing        = TEXT("Interact.PairedClipMissing");

    // Constraints
    inline constexpr const TCHAR* ConstraintIdMissing      = TEXT("Interact.ConstraintIdMissing");
    inline constexpr const TCHAR* ConstraintDuplicate      = TEXT("Interact.ConstraintDuplicate");
    inline constexpr const TCHAR* ConstraintReference      = TEXT("Interact.ConstraintReference");
    inline constexpr const TCHAR* ConstraintNeverReleased  = TEXT("Interact.ConstraintNeverReleased");

    // States
    inline constexpr const TCHAR* StateIdMissing           = TEXT("Interact.StateIdMissing");
    inline constexpr const TCHAR* StateDuplicate           = TEXT("Interact.StateDuplicate");
    inline constexpr const TCHAR* StateReference           = TEXT("Interact.StateReference");
    inline constexpr const TCHAR* InitialStateMissing      = TEXT("Interact.InitialStateMissing");
    inline constexpr const TCHAR* NoStableState            = TEXT("Interact.NoStableState");
    inline constexpr const TCHAR* InterruptToUnstable      = TEXT("Interact.InterruptToUnstable");
    inline constexpr const TCHAR* TransitionVerbReference  = TEXT("Interact.TransitionVerbReference");
    inline constexpr const TCHAR* TransitionAmbiguous      = TEXT("Interact.TransitionAmbiguous");

    // Close views and fit
    inline constexpr const TCHAR* CloseViewInvalid         = TEXT("Interact.CloseViewInvalid");
    inline constexpr const TCHAR* FitRuleInvalid           = TEXT("Interact.FitRuleInvalid");
}
