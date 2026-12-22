// The Names We Keep: unofficial fan concept. A sound the engine plays by asking an ITNWKPcmSource for it.
#pragma once

#include "CoreMinimal.h"
#include "Music/TNWKPcmSource.h"
#include "Sound/SoundWaveProcedural.h"
#include "TNWKPcmWave.generated.h"

class UAudioComponent;
class USoundBase;

/** Pulls frames straight from the source on the audio render thread. */
UCLASS(Transient)
class UTNWKPcmWave : public USoundWaveProcedural
{
    GENERATED_BODY()

public:
    UTNWKPcmWave(const FObjectInitializer& ObjectInitializer);
    virtual int32 OnGeneratePCMAudio(TArray<uint8>& OutAudio, int32 NumSamples) override;

    /**
     * Starts Source as one stereo stream that carries on under the pause menu. The caller keeps both objects alive
     * in UPROPERTYs. Null, with OutWave null, where there is no audio device.
     */
    static UAudioComponent* Open(UObject* Owner, const TSharedRef<ITNWKPcmSource, ESPMode::ThreadSafe>& Source, TObjectPtr<USoundBase>& OutWave);

private:
    TSharedPtr<ITNWKPcmSource, ESPMode::ThreadSafe> Source;
};
