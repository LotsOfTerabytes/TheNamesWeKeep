// The Names We Keep: unofficial fan concept. Plays the opening the way a person would: it steers towards the director's
// current goal and presses the same buttons, through the same input frame. Used only by automated tests.

#pragma once

#include "CoreMinimal.h"
#include "Player/TNWKPlayerInputSource.h"
#include "UObject/Object.h"
#include "TNWKOpeningAutoInput.generated.h"

class ATNWKOpeningDirector;
class ATNWKPlayerCharacter;
class ATNWKPlayerController;

UCLASS()
class UTNWKOpeningAutoInput : public UObject, public ITNWKPlayerInputSource
{
    GENERATED_BODY()

public:
    void Setup(ATNWKOpeningDirector* InDirector, ATNWKPlayerController* InController);

    virtual void BindToPlayer(APlayerController* PlayerController) override {}
    virtual void UnbindFromPlayer(APlayerController* PlayerController) override {}
    virtual void SampleFrame(float DeltaSeconds, FTNWKPlayerInputFrame& OutFrame) override;

private:
    TWeakObjectPtr<ATNWKOpeningDirector> Director;
    TWeakObjectPtr<ATNWKPlayerController> Controller;
    /** On foot it walks round things, as anyone would. */
    FVector StepTowards(const ATNWKPlayerCharacter& Amos, const FVector& Goal, float DeltaSeconds);
    TArray<FVector> Way;
    FVector WayTo = FVector::ZeroVector;
    float SincePlan = 0.0f;

    float SinceTap = 0.0f;
    bool bHeld = false;
};
