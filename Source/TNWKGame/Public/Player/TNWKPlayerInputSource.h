#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Player/TNWKPlayerTypes.h"
#include "TNWKPlayerInputSource.generated.h"

class APlayerController;

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UTNWKPlayerInputSource : public UInterface
{
    GENERATED_BODY()
};

/**
 * Where the player controller gets one frame of input (US-GPL-07). US-ENG-05 owns devices, Enhanced Input
 * contexts, remapping, hold-or-toggle triggers, dead zones and sensitivity; it is exposed here through a thin
 * adapter in TNWKGame so TNWKInput never depends on the game module. Until it lands,
 * UTNWKDefaultPlayerInputSource is a code-built stand-in.
 */
class TNWKGAME_API ITNWKPlayerInputSource
{
    GENERATED_BODY()

public:
    /** Add mapping contexts for this player. Called once the controller has a local player. */
    virtual void BindToPlayer(APlayerController* PlayerController) = 0;

    /** Remove mapping contexts. */
    virtual void UnbindFromPlayer(APlayerController* PlayerController) = 0;

    /** Fill OutFrame for this frame, after the engine has processed input. Must not allocate. */
    virtual void SampleFrame(float DeltaSeconds, FTNWKPlayerInputFrame& OutFrame) = 0;
};
