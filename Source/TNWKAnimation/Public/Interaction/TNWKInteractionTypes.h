// The Names We Keep: unofficial fan concept. Original work.
//
// Interactable data contract types (US-ANI-02, D-CH-04). Consumers: gameplay-missions,
// ai-behaviour, ui-ux, horses-wagons, audio-dialogue, cinematics. Field names are part of
// the contract: add fields, never rename or renumber them.

#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPtr.h"
#include "TNWKInteractionTypes.generated.h"

class UActorComponent;

namespace TNWKInteraction
{
    /** DESIGN.md context prompt and INT-12: holds are adjustable from 0.3 to 2.0 s, default 0.8 s. */
    inline constexpr float MinHoldSeconds = 0.3f;
    inline constexpr float MaxHoldSeconds = 2.0f;
    inline constexpr float DefaultHoldSeconds = 0.8f;

    /** Capacity headroom from US-ANI-02 (today's maxima are 2 slots and 4 handles). */
    inline constexpr int32 MaxCarrierSlots = 8;
    inline constexpr int32 MaxHandles = 32;

    /** Close-view framings must stay inside a usable lens range. */
    inline constexpr float MinCloseViewFov = 5.0f;
    inline constexpr float MaxCloseViewFov = 90.0f;

    /** Clamps any hold time into the DESIGN.md range. */
    TNWKANIMATION_API float ClampHoldSeconds(float Seconds);

    /** True when Seconds lies in [MinHoldSeconds, MaxHoldSeconds] (with float tolerance). */
    TNWKANIMATION_API bool IsHoldInRange(float Seconds);
}

/**
 * Named grip poses from RIG-03. The first seven are US-ANI-01's library; the last six are the
 * small-hand-work poses US-ANI-08 adds. US-ANI-01 maps each value to a UTNWKGripPose asset.
 * Values are stable: append new poses, never reorder.
 */
UENUM(BlueprintType)
enum class ETNWKGripPose : uint8
{
    None            UMETA(DisplayName = "None (invalid)"),
    Edge,
    Bar,
    RoundHandle     UMETA(DisplayName = "Round handle"),
    ClothPinch      UMETA(DisplayName = "Cloth pinch"),
    Envelope,
    SmallPin        UMETA(DisplayName = "Small pin"),
    BodySupport     UMETA(DisplayName = "Body support"),
    FingertipPinch  UMETA(DisplayName = "Fingertip pinch"),
    Spoon,
    Pencil,
    CupWrap         UMETA(DisplayName = "Cup wrap"),
    PistolLay       UMETA(DisplayName = "Pistol lay"),
    ComposingStick  UMETA(DisplayName = "Composing stick")
};

UENUM(BlueprintType)
enum class ETNWKHandSide : uint8
{
    Left,
    Right,
    /** Small one-handed objects the character may take with either hand. */
    Either
};

/** Selects the carry style and the locomotion database (US-ANI-03), never a mission. */
UENUM(BlueprintType)
enum class ETNWKSizeClass : uint8
{
    Small,
    TwoHanded       UMETA(DisplayName = "Two-handed"),
    Long,
    HeavyLong       UMETA(DisplayName = "Heavy and long"),
    Person
};

/**
 * Hold timings are classes, not seconds (US-ANI-02): the player's setting supplies the time,
 * so accessibility settings apply everywhere at once. Progress is always time-based; the number
 * of presses never matters, so no verb can be a button-mash (D-CH-08).
 */
UENUM(BlueprintType)
enum class ETNWKHoldClass : uint8
{
    /** One press commits (Set down, Drop). */
    Press,
    /** Hold for the interactor's hold time, or toggle it on. */
    Hold,
    /** Commits on press and continues while held (Brace, assisted Walk); release pauses it. */
    Sustain
};

/** INP-02 default layout, one button per role. Remapping is owned by the input layer. */
UENUM(BlueprintType)
enum class ETNWKButtonRole : uint8
{
    /** Cross / primary key: Carry, Lift the pins, Lift the bar. */
    Primary,
    /** Circle: set down or back out. */
    Back,
    /** Square: turn or adjust a load. */
    Adjust,
    /** Triangle: mount, dismount and work doors. */
    MountOrDoor     UMETA(DisplayName = "Mount or door")
};

/** Constraint objects (INT-06). Behaviour is US-ANI-05's; this is only the data. */
UENUM(BlueprintType)
enum class ETNWKConstraintKind : uint8
{
    HingePin        UMETA(DisplayName = "Hinge pin"),
    DoorLeaf        UMETA(DisplayName = "Door leaf"),
    BarInStirrups   UMETA(DisplayName = "Bar in stirrups"),
    ShortLeg        UMETA(DisplayName = "Short leg"),
    Hinge,
    Latch
};

UENUM(BlueprintType)
enum class ETNWKFitOutcome : uint8
{
    Fits,
    FitsWhenTurned  UMETA(DisplayName = "Fits when turned"),
    DoesNotFit      UMETA(DisplayName = "Does not fit")
};

/** Who is interacting (INT-11): every kind uses the same definitions. */
UENUM(BlueprintType)
enum class ETNWKInteractorKind : uint8
{
    Player,
    Companion,
    Resident,
    /** Scene API driven (promptless starts, such as C5_05). */
    Scene
};

/** INT-10: what interrupted an interaction. */
UENUM(BlueprintType)
enum class ETNWKInterruptCause : uint8
{
    Player,
    Threat,
    SceneTrigger    UMETA(DisplayName = "Scene trigger"),
    System
};

/** When a state transition fires. A failure trigger is forbidden on mandatory verbs (INT-13). */
UENUM(BlueprintType)
enum class ETNWKTransitionTrigger : uint8
{
    OnVerbCompleted UMETA(DisplayName = "On verb completed"),
    OnVerbFailed    UMETA(DisplayName = "On verb failed"),
    /** Set by mission scripts or scenes through SetState. */
    Script
};

UENUM(BlueprintType)
enum class ETNWKInteractionPhase : uint8
{
    /** The hold ring is filling (or paused). */
    Holding,
    /** The hold is complete and the action is under way (OnInteractionStable has fired). */
    Committed
};

UENUM(BlueprintType)
enum class ETNWKInteractionEventType : uint8
{
    VerbStarted,
    VerbStable,
    VerbCompleted,
    VerbInterrupted,
    VerbCancelled,
    VerbFailed,
    VerbResumed,
    HoldPaused,
    StateChanged,
    ConstraintReleased,
    SlotClaimed,
    SlotReleased,
    LoadBlocked,
    SmallContact
};

UENUM(BlueprintType)
enum class ETNWKInteractionResult : uint8
{
    Started,
    Continued,
    Paused,
    Resumed,
    Committed,
    Completed,
    Cancelled,
    Unavailable,
    SlotTaken,
    Busy,
    NoDefinition,
    InvalidInteractor,
    /** The request would break a rule (for example failing a mandatory verb). */
    Refused
};

UENUM(BlueprintType)
enum class ETNWKValidationSeverity : uint8
{
    Warning,
    Error
};

/** A grip point (RIG-03, INT-02). Location and rotation are the palm frame in the component's space. */
USTRUCT(BlueprintType)
struct TNWKANIMATION_API FTNWKHandle
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Handle")
    FName HandleId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Handle")
    ETNWKGripPose GripPose = ETNWKGripPose::None;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Handle")
    ETNWKHandSide HandSide = ETNWKHandSide::Right;

    /** Palm contact position, component space, cm. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Handle", meta = (MakeEditWidget = true))
    FVector Location = FVector::ZeroVector;

    /** Palm frame orientation, component space. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Handle")
    FRotator Rotation = FRotator::ZeroRotator;

    /** Direction the hand comes from, component space. Need not be normalised. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Handle|Approach")
    FVector ApproachDirection = FVector(-1.0, 0.0, 0.0);

    /** Half-angle of the allowed approach cone around ApproachDirection, degrees, (0, 180]. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Handle|Approach", meta = (ClampMin = "0.0", ClampMax = "180.0", Units = "Degrees"))
    float ApproachConeHalfAngleDegrees = 60.0f;
};

/** Where the character's feet go before the hands reach (INT-03). */
USTRUCT(BlueprintType)
struct TNWKANIMATION_API FTNWKApproachPoint
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Approach")
    FName PointId;

    /** Foot position, component space, cm. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Approach", meta = (MakeEditWidget = true))
    FVector Location = FVector::ZeroVector;

    /** Facing at arrival, component space yaw, degrees. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Approach", meta = (Units = "Degrees"))
    float FacingYawDegrees = 0.0f;

    /** Arrival tolerance used by motion warping (US-ANI-03), cm. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Approach", meta = (ClampMin = "0.0", Units = "Centimeters"))
    float ToleranceCm = 10.0f;

    /** Carrier slot this point serves; None serves any carrier. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Approach")
    FName CarrierSlotId;

    /** Handles reached from this point; empty means all handles of the slot (or object). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Approach")
    TArray<FName> HandleIds;
};

/** One carrier's place on a shared load (INT-04, CAP-03). */
USTRUCT(BlueprintType)
struct TNWKANIMATION_API FTNWKCarrierSlot
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Carrier")
    FName SlotId;

    /** Handles of the definition this carrier holds (ids into Handles). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Carrier")
    TArray<FName> HandleIds;

    /** Approach point for this slot; None lets the approach picker choose. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Carrier")
    FName ApproachPointId;

    /** Paired clip (Contextual Animation Scene) for pick-up and set-down. Required when an object has two or more slots. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Carrier", meta = (AllowedClasses = "/Script/ContextualAnimation.ContextualAnimSceneAsset"))
    TSoftObjectPtr<UObject> PairedClip;

    /** A steadying slot (the partner who holds a door's weight) rather than a lifting one. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Carrier")
    bool bSteadyOnly = false;
};

/** A verb on this object. The verb itself (prompt text, button role) comes from DA_VerbTable. */
USTRUCT(BlueprintType)
struct TNWKANIMATION_API FTNWKVerbSpec
{
    GENERATED_BODY()

    /** Row name in DA_VerbTable, for example Carry, Turn, LiftThePins. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Verb")
    FName VerbId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Verb|Hold")
    ETNWKHoldClass HoldClass = ETNWKHoldClass::Hold;

    /**
     * Hold time for companions, residents and scenes, which have no player setting. The player
     * always uses their own setting. Must lie in 0.3 to 2.0 s.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Verb|Hold", meta = (UIMin = "0.3", UIMax = "2.0", Units = "Seconds"))
    float DefaultHoldSeconds = TNWKInteraction::DefaultHoldSeconds;

    /** Mandatory (INT-13): no failure outcome, and releasing a hold pauses progress, never resets it. Also set by the verb table row. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Verb|Rules")
    bool bMandatory = false;

    /** Keep hold progress on release even when not mandatory. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Verb|Hold")
    bool bKeepProgressOnRelease = false;

    /** Complete as soon as the hold commits. Clear it when a performer (carry, pin lift) calls CompleteInteraction. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Verb|Rules")
    bool bCompleteOnCommit = true;

    /** The verb needs a carrier slot, claimed for the interactor when it starts. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Verb|Carriers")
    bool bUsesCarrierSlot = false;

    /** Slots that must be claimed before the hold may commit. The hold waits, it never fails. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Verb|Carriers", meta = (ClampMin = "1", EditCondition = "bUsesCarrierSlot"))
    int32 RequiredCarriers = 1;

    /** Release the interactor's slot claims on completion (Set down, Drop). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Verb|Carriers")
    bool bReleasesSlotsOnComplete = false;

    /** Not offered as a prompt; only the Scene API may start it (C5_05's lay). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Verb|Rules")
    bool bPromptless = false;

    /** States in which the verb is offered; empty means any state. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Verb|Preconditions")
    TArray<FName> AvailableInStates;

    /** Constraints that must already be released (the door's Carry needs both pins out). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Verb|Preconditions")
    TArray<FName> RequiresReleasedConstraints;

    /** Each completion releases the first still-engaged constraint in this list (two holds lift two pins). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Verb|Constraints")
    TArray<FName> ReleasesConstraints;
};

/** A link to a constraint object: a pin, a bar in stirrups, a short leg (INT-06). */
USTRUCT(BlueprintType)
struct TNWKANIMATION_API FTNWKConstraintLink
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Constraint")
    FName ConstraintId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Constraint")
    ETNWKConstraintKind Kind = ETNWKConstraintKind::HingePin;

    /** Definition id of the separate physical object it becomes when released (a pin), if any. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Constraint")
    FName LinkedInteractableId;

    /** Handle the hand uses to release it; None when released by script or another object. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Constraint")
    FName HandleId;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Constraint")
    bool bEngagedAtStart = true;
};

/** A named state of the object (carried, set_down, rocking, shimmed). */
USTRUCT(BlueprintType)
struct TNWKANIMATION_API FTNWKStateDefinition
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "State")
    FName StateId;

    /** A resume point for INT-10. At least one state must be stable. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "State")
    bool bStable = true;

    /** Where an interruption in this state goes (carried goes to set_down). None means the last stable state. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "State")
    FName InterruptTo;
};

USTRUCT(BlueprintType)
struct TNWKANIMATION_API FTNWKStateTransition
{
    GENERATED_BODY()

    /** None means any state. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Transition")
    FName FromState;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Transition")
    FName ToState;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Transition")
    ETNWKTransitionTrigger Trigger = ETNWKTransitionTrigger::OnVerbCompleted;

    /** Verb that drives it; None for script transitions. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Transition")
    FName VerbId;

    /** Fires only once these constraints are released (the door leaves on_hinges after both pins). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Transition")
    TArray<FName> RequiresReleasedConstraints;
};

/** Fit rule for an opening (INT-05); evaluated by US-ANI-05's swept fit test. */
USTRUCT(BlueprintType)
struct TNWKANIMATION_API FTNWKFitRule
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fit")
    FName OpeningId;

    /** Opening state this rule applies to, for example door_on; None means any. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fit")
    FName OpeningState;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fit")
    ETNWKFitOutcome Outcome = ETNWKFitOutcome::Fits;
};

/** Camera-close framing for small hand work (INT-09), read by US-GPL-07's camera and scenes. */
USTRUCT(BlueprintType)
struct TNWKANIMATION_API FTNWKCloseViewFraming
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Close view")
    FName FramingId;

    /** Verb this framing serves; None is the object's default framing. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Close view")
    FName VerbId;

    /** Handle the camera keeps in focus; None focuses the component origin. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Close view")
    FName FocusHandleId;

    /** Camera position, component space, cm. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Close view", meta = (MakeEditWidget = true))
    FVector CameraLocation = FVector(-60.0, 0.0, 40.0);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Close view")
    FRotator CameraRotation = FRotator(-30.0, 0.0, 0.0);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Close view", meta = (UIMin = "5.0", UIMax = "90.0", Units = "Degrees"))
    float FieldOfViewDegrees = 35.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Close view", meta = (ClampMin = "0.0", Units = "Seconds"))
    float BlendInSeconds = 0.5f;
};

/** Assist mode (INT-14) parameters, executed by US-ANI-05. */
USTRUCT(BlueprintType)
struct TNWKANIMATION_API FTNWKAssistSnap
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Assist", meta = (ClampMin = "0.0", Units = "Centimeters"))
    float SnapRadiusCm = 100.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Assist")
    bool bAutoAlign = true;

    /** Walk the authored route while one input is held (carries). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Assist")
    bool bAutoWalkAuthoredRoute = false;
};

/** An interactor's hold setting. For the player this is the accessibility setting (DESIGN.md). */
USTRUCT(BlueprintType)
struct TNWKANIMATION_API FTNWKHoldSettings
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hold", meta = (UIMin = "0.3", UIMax = "2.0", Units = "Seconds"))
    float HoldSeconds = TNWKInteraction::DefaultHoldSeconds;

    /** One press starts the hold; a second press pauses it. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hold")
    bool bToggle = false;

    /** Assist mode (INT-14). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hold")
    bool bAssist = false;
};

/** Who is interacting, built from an ITNWKInteractor or directly by scripts and tests. */
USTRUCT(BlueprintType)
struct TNWKANIMATION_API FTNWKInteractorContext
{
    GENERATED_BODY()

    /** Identity of the interactor (usually the character). Required. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interactor")
    TObjectPtr<UObject> Interactor = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interactor")
    ETNWKInteractorKind Kind = ETNWKInteractorKind::Player;

    /** Used only when Kind is Player; other kinds use each verb's DefaultHoldSeconds. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interactor")
    FTNWKHoldSettings Hold;

    bool IsValid() const { return Interactor != nullptr; }
};

/** A verb that can be offered now, for prompts (US-UI-01) and AI choice. */
USTRUCT(BlueprintType)
struct TNWKANIMATION_API FTNWKAvailableVerb
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Verb")
    FName VerbId;

    /** Plain verb text from DA_VerbTable; the verb id when no table is loaded. */
    UPROPERTY(BlueprintReadOnly, Category = "Verb")
    FText PromptText;

    UPROPERTY(BlueprintReadOnly, Category = "Verb")
    ETNWKButtonRole ButtonRole = ETNWKButtonRole::Primary;

    UPROPERTY(BlueprintReadOnly, Category = "Verb")
    ETNWKHoldClass HoldClass = ETNWKHoldClass::Hold;

    /** The interactor's effective hold time for this verb (0 for Press and Sustain). */
    UPROPERTY(BlueprintReadOnly, Category = "Verb")
    float HoldSeconds = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category = "Verb")
    bool bToggle = false;

    UPROPERTY(BlueprintReadOnly, Category = "Verb")
    bool bMandatory = false;

    /** Slot the verb would use for this interactor (None when it uses no slot). */
    UPROPERTY(BlueprintReadOnly, Category = "Verb")
    FName SlotId;

    /** Saved hold progress 0..1, so the ring resumes where it stopped. */
    UPROPERTY(BlueprintReadOnly, Category = "Verb")
    float Progress = 0.0f;
};

/** One event on the interaction stream (prompts, barks DLG-12, rumble INP-04, OnSmallContact). */
USTRUCT(BlueprintType)
struct TNWKANIMATION_API FTNWKInteractionEvent
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Event")
    ETNWKInteractionEventType Type = ETNWKInteractionEventType::VerbStarted;

    /** The definition's InteractableId. */
    UPROPERTY(BlueprintReadOnly, Category = "Event")
    FName InteractableId;

    UPROPERTY(BlueprintReadOnly, Category = "Event")
    TObjectPtr<UActorComponent> Source = nullptr;

    UPROPERTY(BlueprintReadOnly, Category = "Event")
    TObjectPtr<UObject> Interactor = nullptr;

    UPROPERTY(BlueprintReadOnly, Category = "Event")
    ETNWKInteractorKind InteractorKind = ETNWKInteractorKind::Player;

    UPROPERTY(BlueprintReadOnly, Category = "Event")
    FName VerbId;

    UPROPERTY(BlueprintReadOnly, Category = "Event")
    FName SlotId;

    UPROPERTY(BlueprintReadOnly, Category = "Event")
    FName FromState;

    UPROPERTY(BlueprintReadOnly, Category = "Event")
    FName ToState;

    UPROPERTY(BlueprintReadOnly, Category = "Event")
    FName ConstraintId;

    UPROPERTY(BlueprintReadOnly, Category = "Event")
    ETNWKInterruptCause InterruptCause = ETNWKInterruptCause::Player;

    /** Hold progress 0..1 at the time of the event. */
    UPROPERTY(BlueprintReadOnly, Category = "Event")
    float Progress = 0.0f;

    /** OnSmallContact: contact tag (spoon_on_cup, gun_on_table); OnLoadBlocked: obstacle id. */
    UPROPERTY(BlueprintReadOnly, Category = "Event")
    FName ContactTag;

    /** OnSmallContact: contact speed, cm/s. */
    UPROPERTY(BlueprintReadOnly, Category = "Event")
    float Speed = 0.0f;

    /** World location of a contact or a blocked load. */
    UPROPERTY(BlueprintReadOnly, Category = "Event")
    FVector Location = FVector::ZeroVector;
};

/** INT-10 resume record. Saved in the physical snapshot (D-WS-06) as named fields. */
USTRUCT(BlueprintType)
struct TNWKANIMATION_API FTNWKInterruptSnapshot
{
    GENERATED_BODY()

    /** Interrupted verb; None when only the object's state was interrupted (a carry set down). */
    UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Resume")
    FName VerbId;

    UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Resume")
    FName SlotId;

    /** Hold progress 0..1 at interruption; 1 when the verb had committed. */
    UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Resume")
    float Progress = 0.0f;

    UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Resume")
    ETNWKInteractionPhase Phase = ETNWKInteractionPhase::Holding;

    /** The unstable state the object left (carried), to return to on resume. */
    UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Resume")
    FName ResumeToState;

    UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Resume")
    ETNWKInterruptCause Cause = ETNWKInterruptCause::Player;

    UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Resume")
    ETNWKInteractorKind InteractorKind = ETNWKInteractorKind::Player;

    /** Who may resume. Null (and after a load) means any interactor. Not saved. */
    UPROPERTY()
    TWeakObjectPtr<UObject> Interactor;
};

/** Runtime state of one interactable, saved through the physical snapshot (D-WS-06). */
USTRUCT(BlueprintType)
struct TNWKANIMATION_API FTNWKInteractableSaveState
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Save")
    FName InteractableId;

    UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Save")
    FName State;

    UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Save")
    FName LastStableState;

    /** Sorted for stable output. */
    UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Save")
    TArray<FName> ReleasedConstraints;

    UPROPERTY(BlueprintReadOnly, SaveGame, Category = "Save")
    TArray<FTNWKInterruptSnapshot> PendingResumes;
};

/** One content-lint finding: the rule name, the asset, what is wrong and the fix (US-ANI-02 criterion 3). */
USTRUCT(BlueprintType)
struct TNWKANIMATION_API FTNWKValidationIssue
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Validation")
    ETNWKValidationSeverity Severity = ETNWKValidationSeverity::Error;

    /** Stable rule name, for example Interact.HoldOutOfRange. */
    UPROPERTY(BlueprintReadOnly, Category = "Validation")
    FName Rule;

    UPROPERTY(BlueprintReadOnly, Category = "Validation")
    FString AssetPath;

    UPROPERTY(BlueprintReadOnly, Category = "Validation")
    FString Message;

    UPROPERTY(BlueprintReadOnly, Category = "Validation")
    FString Fix;

    /** "Rule: message (asset). Fix: fix", the form CI prints. */
    FString ToString() const;
};
