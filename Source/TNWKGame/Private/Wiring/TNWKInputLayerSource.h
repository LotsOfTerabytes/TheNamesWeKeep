#pragma once

#include "CoreMinimal.h"
#include "Player/TNWKPlayerInputSource.h"
#include "TNWKInputTypes.h"
#include "UObject/Object.h"
#include "TNWKInputLayerSource.generated.h"

class UTNWKInputSubsystem;

/**
 * The player controller's input, from the input platform layer (US-ENG-05): the player's own keys, sensitivity, dead
 * zones and toggles. TNWKInput never depends on the game, so the translation lives here.
 */
UCLASS(Transient)
class UTNWKInputLayerSource final : public UObject, public ITNWKPlayerInputSource
{
    GENERATED_BODY()

public:
    virtual void BindToPlayer(APlayerController* PlayerController) override;
    virtual void UnbindFromPlayer(APlayerController* PlayerController) override;
    virtual void SampleFrame(float DeltaSeconds, FTNWKPlayerInputFrame& OutFrame) override;

    static void Translate(const FTNWKInputSnapshot& From, FTNWKPlayerInputFrame& To);

private:
    TWeakObjectPtr<UTNWKInputSubsystem> Input;
    TWeakObjectPtr<APlayerController> Controller;
    FTNWKInputSnapshot Now;
};
