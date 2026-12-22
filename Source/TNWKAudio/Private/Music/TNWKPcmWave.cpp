// The Names We Keep: unofficial fan concept.
#include "Music/TNWKPcmWave.h"

#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"

UTNWKPcmWave::UTNWKPcmWave(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    NumChannels = 2;
    SetSampleRate(48000);
    Duration = INDEFINITELY_LOOPING_DURATION;
    SoundGroup = SOUNDGROUP_Default;
    bLooping = true;
}

int32 UTNWKPcmWave::OnGeneratePCMAudio(TArray<uint8>& OutAudio, int32 NumSamples)
{
    OutAudio.SetNumZeroed(NumSamples * static_cast<int32>(sizeof(int16)));
    if (Source.IsValid()) { Source->RenderPcm(reinterpret_cast<int16*>(OutAudio.GetData()), NumSamples / 2); }
    return NumSamples;
}

UAudioComponent* UTNWKPcmWave::Open(UObject* Owner, const TSharedRef<ITNWKPcmSource, ESPMode::ThreadSafe>& InSource, TObjectPtr<USoundBase>& OutWave)
{
    OutWave = nullptr;
    if (!FApp::CanEverRenderAudio()) { return nullptr; }
    UTNWKPcmWave* Wave = NewObject<UTNWKPcmWave>(Owner);
    Wave->Source = InSource;
    UAudioComponent* Stream = UGameplayStatics::CreateSound2D(Owner, Wave, 1.0f, 1.0f, 0.0f, nullptr, false, false);
    if (Stream != nullptr)
    {
        OutWave = Wave;
        Stream->bIsUISound = true;
        Stream->Play();
    }
    return Stream;
}
