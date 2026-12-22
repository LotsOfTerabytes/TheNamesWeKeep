// The Names We Keep: unofficial fan concept. The score's one door (US-AUD-05).
#pragma once

#include "CoreMinimal.h"
#include "Music/TNWKMusicTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "TNWKMusicDirector.generated.h"

class FTNWKMusicMind;
class FTNWKScorePlayer;
class FTNWKSpeechWatch;
class UAudioComponent;
class USoundBase;

/**
 * Plays an original, sparse score made in code: plucked strings, a bowed drone and a soft drum. Tell it where the
 * player is and what they are doing, as often as you like, and it does the rest: which tune, which parts, when to
 * rest, when to step back. It finds out about speech by itself, from the conversation director.
 *
 *     UTNWKMusicDirector::Get(this)->SetContext(Context);
 *
 * It is silent until the first call. It cannot be told about a choice or an outcome, and must not be (US-AUD-05
 * criterion 1). Everything it plays is `TEMP` until a composer's score replaces it (D-CH-16).
 *
 * Budget: 0.085 ms of game thread (`stat TNWK`, "Music director"); 0.85 ms of each 1,024-frame buffer.
 */
UCLASS()
class TNWKAUDIO_API UTNWKMusicDirector final : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    /** Null outside game and PIE worlds. */
    static UTNWKMusicDirector* Get(const UObject* WorldContextObject);

    /** Cheap: call it every frame, or only when something changes. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Music")
    void SetContext(const FTNWKMusicContext& InContext);

    /** The player's setting, 0 to 1. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Music")
    void SetVolume(float InVolume);

    /** An authored death (D-CH-13): silence within 2 s, for at least 30 s and until the story moves on. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Music")
    void MarkDeath();

    /** A scene's `MusicSilence` window. Silent while any reason is held. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Music")
    void SetSilence(FName Reason, bool bSilent);

    /** Optional data; its rows win over the ones in code. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Music")
    void ApplyMissionMusic(const UTNWKMissionMusicAsset* Asset);

    UFUNCTION(BlueprintPure, Category = "TNWK|Music")
    ETNWKMusicState GetState() const;

    /** False while it rests, which is most of the time. */
    UFUNCTION(BlueprintPure, Category = "TNWK|Music")
    bool IsSounding() const;

    /** True once a cover's 0.3 s fade is done: complete the cover's pending work on this (US-UI-04). */
    UFUNCTION(BlueprintPure, Category = "TNWK|Music")
    bool IsReadyUnderCover() const { return CoveredFor >= 0.35f; }

    // USubsystem
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    // FTickableGameObject
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;

protected:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
    TSharedPtr<FTNWKMusicMind> Mind;
    TSharedPtr<FTNWKSpeechWatch> Speech;
    TSharedPtr<FTNWKScorePlayer, ESPMode::ThreadSafe> Player;

    UPROPERTY(Transient)
    TObjectPtr<USoundBase> Wave;

    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> Stream;

    FTNWKMusicContext Context;
    float CoveredFor = 0.f;
    bool bHasContext = false;
    bool bTriedToOpen = false;
};
