// The Names We Keep: unofficial fan concept. The early playable's first settings, kept only so a player's choices carry over
// to the settings screen (US-UI-05), once. See TNWKPlayerOptions::CarryOver.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "TNWKOpeningSettings.generated.h"

/** Kept per user in GameUserSettings.ini. */
UCLASS(Config = GameUserSettings)
class UTNWKOpeningSettings : public UObject
{
    GENERATED_BODY()

public:
    static UTNWKOpeningSettings* Get() { return GetMutableDefault<UTNWKOpeningSettings>(); }

    static constexpr int32 MaxMouseSpeed = 10;
    static constexpr int32 MaxBrightness = 7;

    /** 1 to 10. Each step is a quarter faster than the last. */
    UPROPERTY(Config)
    int32 MouseSpeed = 5;

    /** 1 to 7; 4 is the look as graded. */
    UPROPERTY(Config)
    int32 Brightness = 4;

    /** 0 (silent) to 10. */
    UPROPERTY(Config)
    int32 Sound = 6;

    /** 0 (off, subtitles only) to 10. */
    UPROPERTY(Config)
    int32 Voices = 8;

    /** 0 (off) to 10. */
    UPROPERTY(Config)
    int32 Music = 5;

    /**
     * Off keeps the decided upscaler (XeSS, or TSR where it is missing). On uses temporal AA upsampling: a softer
     * picture that costs this laptop about a third as much, so the view follows the hand sooner and more evenly.
     */
    UPROPERTY(Config)
    bool bSmootherMotion = false;

    /** The settings screen has these now. */
    UPROPERTY(Config)
    bool bCarriedOver = false;

    float VoiceVolume() const { return static_cast<float>(FMath::Clamp(Voices, 0, 10)) / 10.0f; }
    float MusicVolume() const { return FMath::Square(static_cast<float>(FMath::Clamp(Music, 0, 10)) / 10.0f) * 1.6f; }
    float Volume() const { return FMath::Square(static_cast<float>(FMath::Clamp(Sound, 0, 10)) / 10.0f) * 1.6f; }
    float MouseDegreesPerCount() const { return 0.05f * FMath::Pow(1.25f, static_cast<float>(FMath::Clamp(MouseSpeed, 1, MaxMouseSpeed) - 5)); }
    float BrightnessStops() const { return 0.35f * static_cast<float>(FMath::Clamp(Brightness, 1, MaxBrightness) - 4); }
};
