#pragma once

#include "GameFramework/Character.h"
#include "TNWKMercyPreviewPawn.generated.h"

class UCameraComponent;

/** Grounded first-person controls for the stand-alone Mercy preview map. */
UCLASS()
class TNWKWORLD_API ATNWKMercyPreviewPawn final : public ACharacter
{
    GENERATED_BODY()

public:
    ATNWKMercyPreviewPawn();
    virtual void Tick(float DeltaSeconds) override;

private:
    UPROPERTY(VisibleDefaultsOnly, Category = "Preview")
    TObjectPtr<UCameraComponent> PreviewCamera;
};
