#include "Opening/TNWKOpeningSound.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

namespace
{
    TWeakObjectPtr<UTNWKOpeningSound> PlayingNow;
}

UTNWKSynthWave::UTNWKSynthWave(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    NumChannels = 2;
    SetSampleRate(FTNWKOpeningSynth::Rate);
    Duration = INDEFINITELY_LOOPING_DURATION;
    SoundGroup = SOUNDGROUP_Default;
    bLooping = true;
}

int32 UTNWKSynthWave::OnGeneratePCMAudio(TArray<uint8>& OutAudio, int32 NumSamples)
{
    OutAudio.SetNumZeroed(NumSamples * static_cast<int32>(sizeof(int16)));
    if (Synth.IsValid()) { Synth->Render(reinterpret_cast<int16*>(OutAudio.GetData()), NumSamples / 2); }
    return NumSamples;
}

UTNWKOpeningSound* UTNWKOpeningSound::Get(const UWorld* World)
{
    UTNWKOpeningSound* Sound = PlayingNow.Get();
    return Sound && Sound->GetWorld() == World ? Sound : nullptr;
}

void UTNWKOpeningSound::BeginPlay()
{
    Super::BeginPlay();
    PlayingNow = this;
    Synth = MakeShared<FTNWKOpeningSynth, ESPMode::ThreadSafe>();
    Wave = NewObject<UTNWKSynthWave>(this);
    Wave->Synth = Synth;
    Stream = UGameplayStatics::CreateSound2D(this, Wave, 1.0f, 1.0f, 0.0f, nullptr, false, false);
    if (Stream) // None without an audio device.
    {
        Stream->bIsUISound = true; // Wind carries on under the pause menu.
        Stream->Play();
    }
}

void UTNWKOpeningSound::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (Stream) { Stream->Stop(); }
    if (PlayingNow.Get() == this) { PlayingNow.Reset(); }
    Super::EndPlay(EndPlayReason);
}

bool UTNWKOpeningSound::Hear(const FVector& Location, float& OutGain, float& OutPan) const
{
    const APlayerController* PC = GetWorld()->GetFirstPlayerController();
    if (!PC || !PC->PlayerCameraManager) { return false; }
    const FVector To = Location - PC->PlayerCameraManager->GetCameraLocation();
    const double Away = To.Size();
    if (Away > 6000.0) { return false; }
    OutGain = static_cast<float>(1.0 / (1.0 + FMath::Square(Away / 700.0)));
    const FVector Right = FRotationMatrix(PC->PlayerCameraManager->GetCameraRotation()).GetUnitAxis(EAxis::Y);
    OutPan = 0.75f * static_cast<float>(FVector::DotProduct(To.GetSafeNormal(), Right));
    return true;
}

void UTNWKOpeningSound::PlayAt(ETNWKSynthSound Sound, const FVector& Location, float Gain, float Speed)
{
    float Near = 0.0f;
    float Pan = 0.0f;
    if (Synth.IsValid() && Hear(Location, Near, Pan)) { Synth->Play(Sound, Gain * Near, Pan, Speed * FMath::FRandRange(0.92f, 1.08f)); }
}

void UTNWKOpeningSound::PlayFlat(ETNWKSynthSound Sound, float Gain)
{
    if (Synth.IsValid()) { Synth->Play(Sound, Gain, 0.0f, FMath::FRandRange(0.96f, 1.04f)); }
}

void UTNWKOpeningSound::SetBeds(float Wind, float Wheels, const FVector& WheelsAt, float Volume)
{
    float Near = 0.0f;
    float Pan = 0.0f;
    if (!Hear(WheelsAt, Near, Pan)) { Near = 0.0f; }
    if (Synth.IsValid()) { Synth->SetBeds(Wind, Wheels * Near, Pan, Volume); }
}

void UTNWKOpeningSound::SetNight(float Fire, const FVector& FireAt, float Crickets)
{
    float Near = 0.0f;
    float Pan = 0.0f;
    if (!Hear(FireAt, Near, Pan)) { Near = 0.0f; }
    if (Synth.IsValid()) { Synth->SetNight(Fire * Near, Pan, Crickets); }
}
