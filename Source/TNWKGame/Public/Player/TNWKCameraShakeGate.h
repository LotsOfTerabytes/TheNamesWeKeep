#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TNWKCameraShakeGate.generated.h"

struct FTNWKCameraComfort;

/** Running log of shakes that passed the gate, read by TNWK.Camera.Comfort and QA's shake capture (criterion 3). */
USTRUCT(BlueprintType)
struct TNWKGAME_API FTNWKShakeLog
{
    GENERATED_BODY()

    /** Shakes requested of the gate. */
    UPROPERTY(BlueprintReadOnly, Category = "Camera")
    int32 Requests = 0;

    /** Shakes that played with a scale above zero. */
    UPROPERTY(BlueprintReadOnly, Category = "Camera")
    int32 Played = 0;

    /** Sum of the scales that played. Zero when shake is off. */
    UPROPERTY(BlueprintReadOnly, Category = "Camera")
    float TotalAmplitude = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category = "Camera")
    float MaxAmplitude = 0.0f;

    void Record(float GatedScale);
    void Reset() { *this = FTNWKShakeLog(); }
};

/**
 * Every camera shake passes here (US-GPL-07). ATNWKPlayerCameraManager routes StartCameraShake through Gate,
 * so a shake started anywhere through the player's camera manager respects the comfort setting.
 */
UCLASS()
class TNWKGAME_API UTNWKCameraShakeGate : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    /** The scale a shake requested at RequestedScale plays at, given the comfort options. Pure. */
    static float ComputeScale(const FTNWKCameraComfort& Comfort, float RequestedScale);

    /** Gates with the current user comfort options and logs the result. */
    float Gate(float RequestedScale);

    UFUNCTION(BlueprintPure, Category = "TNWK|Camera")
    FTNWKShakeLog GetLog() const { return Log; }

    UFUNCTION(BlueprintCallable, Category = "TNWK|Camera")
    void ResetLog() { Log.Reset(); }

private:
    FTNWKShakeLog Log;
};
