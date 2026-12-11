// The Names We Keep: unofficial fan concept. Original work.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Interaction/TNWKInteractionTypes.h"
#include "TNWKInteractor.generated.h"

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UTNWKInteractor : public UInterface
{
    GENERATED_BODY()
};

/**
 * Anyone who uses interactables: the player character, companions (Nell taking the other end),
 * residents running routines through Smart Objects (INT-11) and scene-driven performers.
 * Implemented in C++ by the pawn (US-GPL-07) and the AI characters (US-AI-01).
 */
class TNWKANIMATION_API ITNWKInteractor
{
    GENERATED_BODY()

public:
    virtual ETNWKInteractorKind GetInteractorKind() const = 0;

    /**
     * The player's hold setting from the accessibility settings (US-UI-05). Non-player kinds
     * may return the default; each verb's DefaultHoldSeconds is used for them.
     */
    virtual FTNWKHoldSettings GetHoldSettings() const { return FTNWKHoldSettings(); }

    /** Builds the context the interactable API takes. Self must be the implementing object. */
    static FTNWKInteractorContext MakeContext(UObject* Self);
};
