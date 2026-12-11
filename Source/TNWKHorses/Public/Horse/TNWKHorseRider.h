#pragma once

// The narrow interface a rider implements (HRS-03). The player pawn and companion pawns
// belong to other departments; horses talk to them only through this, so this module never
// depends on their types.
//
// Flow: UTNWKHorseRiderComponent::BeginMount calls OnHorseMountBegin. The rider plays its
// mount from the given side (a paired interaction from character-animation) and calls
// CompleteMount on the horse's rider component when the seat is reached. The component
// attaches the rider to the saddle socket and calls OnHorseMounted, where the rider turns off
// its own movement and capsule collision with the horse. Dismount mirrors this.

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Horse/TNWKHorseTypes.h"
#include "Horse/TNWKHorseGaitTypes.h"
#include "TNWKHorseRider.generated.h"

class ATNWKHorse;

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UTNWKHorseRider : public UInterface
{
    GENERATED_BODY()
};

class TNWKHORSES_API ITNWKHorseRider
{
    GENERATED_BODY()

public:
    /** World-state person id (`amos`, `nell`, `rosa` ...). Throw safety (US-HOR-02) reads protection from it. */
    virtual FName GetRiderCharacterId() const = 0;

    /** Play the mount from Side; call UTNWKHorseRiderComponent::CompleteMount on arrival. */
    virtual void OnHorseMountBegin(ATNWKHorse* Horse, ETNWKMountSide Side) = 0;

    /** Seated and attached to the saddle socket. Disable own locomotion here. */
    virtual void OnHorseMounted(ATNWKHorse* Horse, ETNWKMountSide Side) = 0;

    /** Play the dismount to Side; call UTNWKHorseRiderComponent::CompleteDismount on landing. */
    virtual void OnHorseDismountBegin(ATNWKHorse* Horse, ETNWKMountSide Side) = 0;

    /** Detached and standing at the dismount point. Re-enable own locomotion here. */
    virtual void OnHorseDismounted(ATNWKHorse* Horse, ETNWKMountSide Side) = 0;

    /** Posture target for the current gait; the rider layer blends toward it. */
    virtual void ApplyRiderPosture(const FTNWKRiderPostureTarget& Posture) = 0;
};
