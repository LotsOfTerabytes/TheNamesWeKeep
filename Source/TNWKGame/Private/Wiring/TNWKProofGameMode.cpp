#include "Wiring/TNWKProofGameMode.h"

#include "Engine/World.h"
#include "Wiring/TNWKProofWiringSubsystem.h"

ATNWKProofGameMode::ATNWKProofGameMode(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
}

void ATNWKProofGameMode::BeginPlay()
{
    Super::BeginPlay();
    if (UWorld* World = GetWorld())
    {
        if (UTNWKProofWiringSubsystem* Wiring = World->GetSubsystem<UTNWKProofWiringSubsystem>())
        {
            Wiring->Wire();
        }
    }
}

void ATNWKProofGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (UWorld* World = GetWorld())
    {
        if (UTNWKProofWiringSubsystem* Wiring = World->GetSubsystem<UTNWKProofWiringSubsystem>())
        {
            Wiring->Unwire();
        }
    }
    Super::EndPlay(EndPlayReason);
}
