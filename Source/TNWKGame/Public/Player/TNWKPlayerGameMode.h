#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "TNWKPlayerGameMode.generated.h"

/**
 * Spawns the stand-in Amos pawn with the TNWK controller for the proof of concept and TM_Camera_Gauntlet.
 * Select it in a map's World Settings (GameMode Override), or engine-platform can make it the project default
 * in Config/DefaultEngine.ini (GlobalDefaultGameMode=/Script/TNWKGame.TNWKPlayerGameMode). Not the final game
 * mode: mission flow and free roam (US-GPL-01, US-GPL-08) own that.
 */
UCLASS()
class TNWKGAME_API ATNWKPlayerGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    ATNWKPlayerGameMode(const FObjectInitializer& ObjectInitializer);
};
