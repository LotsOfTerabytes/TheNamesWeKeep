// The Names We Keep: unofficial fan concept. The outdoors, by place, hour, season and weather (US-AUD-01).
#pragma once

#include "CoreMinimal.h"
#include "Soundscape/TNWKSoundscapeTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "TNWKSoundscape.generated.h"

class FTNWKSoundscapeSynth;
class FTNWKSpeechWatch;
class UAudioComponent;
class USoundBase;

/**
 * Wind, rain, water, insects and far-off calls, made in code. Tell it about the world as often as you like:
 *
 *     FTNWKSoundscapeContext C;
 *     C.Place = ETNWKSoundPlace::Mercy; C.Hour = 6.5f; C.SetWeather(TEXT("Clear"));
 *     UTNWKSoundscape::Get(this)->SetContext(C);
 *
 * Silent until the first call. It steps back a little while anybody speaks. `TEMP` until recorded ambience
 * replaces it. Budget: 0.05 ms of game thread, under `stat TNWK`.
 */
UCLASS()
class TNWKAUDIO_API UTNWKSoundscape final : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    /** Null outside game and PIE worlds. */
    static UTNWKSoundscape* Get(const UObject* WorldContextObject);

    /** Cheap: call it every frame, or only when something changes. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Soundscape")
    void SetContext(const FTNWKSoundscapeContext& InContext);

    /** The player's setting, 0 to 1. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Soundscape")
    void SetVolume(float InVolume) { Volume = FMath::Clamp(InVolume, 0.f, 1.5f); }

    /** True once a cover's change has finished: complete the cover's pending work on this (US-UI-04). */
    UFUNCTION(BlueprintPure, Category = "TNWK|Soundscape")
    bool IsReadyUnderCover() const { return CoveredFor >= 0.6f; }

    // USubsystem
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    // FTickableGameObject
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;

protected:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
    TSharedPtr<FTNWKSpeechWatch> Speech;
    TSharedPtr<FTNWKSoundscapeSynth, ESPMode::ThreadSafe> Synth;

    UPROPERTY(Transient)
    TObjectPtr<USoundBase> Wave;

    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> Stream;

    FTNWKSoundscapeContext Context;
    float Volume = 1.f;
    float CoveredFor = 0.f;
    bool bHasContext = false;
    bool bTriedToOpen = false;
};
