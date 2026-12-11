#include "Player/TNWKPlayerGameMode.h"

#include "Player/TNWKPlayerCharacter.h"
#include "Player/TNWKPlayerController.h"

ATNWKPlayerGameMode::ATNWKPlayerGameMode(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    DefaultPawnClass = ATNWKPlayerCharacter::StaticClass();
    PlayerControllerClass = ATNWKPlayerController::StaticClass();
}
