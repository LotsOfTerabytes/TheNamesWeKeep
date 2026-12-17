#pragma once

#include "CoreMinimal.h"
#include "Player/TNWKPlayerGameMode.h"
#include "TNWKProofGameMode.generated.h"

/**
 * The proof-of-concept game mode: the stand-in Amos pawn and controller (ATNWKPlayerGameMode) plus the wiring
 * between story, atmosphere, cover, world state, dialogue and scenes (UTNWKProofWiringSubsystem::Wire at
 * BeginPlay). A grey-box map needs only this as its GameMode Override. See Source/TNWKGame/PROOF_OF_CONCEPT.md.
 */
UCLASS()
class TNWKGAME_API ATNWKProofGameMode : public ATNWKPlayerGameMode
{
    GENERATED_BODY()

public:
    ATNWKProofGameMode(const FObjectInitializer& ObjectInitializer);

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
};
