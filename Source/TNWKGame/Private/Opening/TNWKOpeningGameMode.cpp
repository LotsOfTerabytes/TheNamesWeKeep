#include "Opening/TNWKOpeningGameMode.h"

#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Opening/TNWKOpeningDirector.h"
#include "Opening/TNWKOpeningFight.h"

ATNWKOpeningGameMode::ATNWKOpeningGameMode(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    HUDClass = ATNWKOpeningHud::StaticClass();
}

void ATNWKOpeningHud::DrawHUD()
{
    Super::DrawHUD();
    if (Opening && Canvas)
    {
        Opening->DrawLabels(*this, Canvas->ClipY);
        if (const ATNWKOpeningFight* Fight = Opening->GetFight()) { Fight->DrawSights(*this, Canvas->ClipX, Canvas->ClipY); }
    }
}

void ATNWKOpeningGameMode::BeginPlay()
{
    // The proof mode wires the world first: story, dialogue, sky and cover answer to each other before anything plays.
    Super::BeginPlay();
    Opening = GetWorld()->SpawnActor<ATNWKOpeningDirector>();
    if (const APlayerController* Controller = GetWorld()->GetFirstPlayerController())
    {
        if (ATNWKOpeningHud* Hud = Cast<ATNWKOpeningHud>(Controller->GetHUD())) { Hud->Opening = Opening; }
    }
}
