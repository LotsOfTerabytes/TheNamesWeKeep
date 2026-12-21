#pragma once

#include "GameFramework/Character.h"
#include "TNWKMercyPreviewPawn.generated.h"

UCLASS()
class ATNWKMercyPreviewPawn final : public ACharacter
{
    GENERATED_BODY()

public:
    ATNWKMercyPreviewPawn();

protected:
    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

private:
    void MoveForward(float Value);
    void MoveRight(float Value);
    void Turn(float Value);
    void LookUp(float Value);
};
