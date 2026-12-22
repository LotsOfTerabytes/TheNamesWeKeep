// The Names We Keep: unofficial fan concept. Plays FTNWKOpeningSynth as one stream and places its sounds around the camera. TEMP.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Opening/TNWKOpeningSynth.h"
#include "Sound/SoundWaveProcedural.h"
#include "TNWKOpeningSound.generated.h"

class UAudioComponent;

/** Pulls frames straight from the synth on the audio thread. */
UCLASS(Transient)
class UTNWKSynthWave : public USoundWaveProcedural
{
    GENERATED_BODY()

public:
    UTNWKSynthWave(const FObjectInitializer& ObjectInitializer);
    virtual int32 OnGeneratePCMAudio(TArray<uint8>& OutAudio, int32 NumSamples) override;

    TSharedPtr<FTNWKOpeningSynth, ESPMode::ThreadSafe> Synth;
};

UCLASS(NotBlueprintable)
class UTNWKOpeningSound : public UActorComponent
{
    GENERATED_BODY()

public:
    /** The one in this world, or null (no opening running). */
    static UTNWKOpeningSound* Get(const UWorld* World);

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    /** At a place in the world: fades with distance and pans with the camera. */
    void PlayAt(ETNWKSynthSound Sound, const FVector& Location, float Gain = 1.0f, float Speed = 1.0f);
    /** In the player's ear: paper, menus. */
    void PlayFlat(ETNWKSynthSound Sound, float Gain = 1.0f);
    /** Wind 0 to 1; the loudest moving vehicle and where it is; the player's volume 0 to 1. */
    void SetNight(float Fire, const FVector& FireAt, float Crickets);
    void SetBeds(float Wind, float Wheels, const FVector& WheelsAt, float Volume);

private:
    bool Hear(const FVector& Location, float& OutGain, float& OutPan) const;

    TSharedPtr<FTNWKOpeningSynth, ESPMode::ThreadSafe> Synth;
    UPROPERTY(Transient)
    TObjectPtr<UTNWKSynthWave> Wave;
    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> Stream;
};
