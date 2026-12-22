// The Names We Keep: unofficial fan concept. The early playable's game mode: the proof map with a title screen and P01, P02, C1_01.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Wiring/TNWKProofGameMode.h"
#include "TNWKOpeningGameMode.generated.h"

class ATNWKOpeningDirector;

/** Draws the opening director's names and marks. */
UCLASS(NotBlueprintable)
class ATNWKOpeningHud : public AHUD
{
    GENERATED_BODY()

public:
    virtual void DrawHUD() override;

    UPROPERTY(Transient)
    TObjectPtr<ATNWKOpeningDirector> Opening;
};

UCLASS()
class ATNWKOpeningGameMode : public ATNWKProofGameMode
{
    GENERATED_BODY()

public:
    ATNWKOpeningGameMode(const FObjectInitializer& ObjectInitializer);

    virtual void BeginPlay() override;

private:
    UPROPERTY(Transient)
    TObjectPtr<ATNWKOpeningDirector> Opening;
};
