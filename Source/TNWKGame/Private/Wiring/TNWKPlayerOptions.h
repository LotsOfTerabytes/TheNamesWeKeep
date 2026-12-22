#pragma once

#include "Containers/Ticker.h"
#include "CoreMinimal.h"
#include "FrontEnd/TNWKPlayerSettings.h"
#include "Player/TNWKCameraComfortSettings.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "TNWKInputTuning.h"
#include "TNWKPlayerOptions.generated.h"

class UTNWKFrontEndSubsystem;
class UTNWKInputSubsystem;
class UTNWKOpeningSettings;

/** The player's settings (US-UI-05) in the units each system takes. Nothing here needs a player, so all of it can be tested. */
namespace TNWKPlayerOptions
{
    /** The rows of the settings screen that something in this game answers to. Add a row with the system that reads it. */
    TConstArrayView<const TCHAR*> RowsInUse();

    /** Speeds multiply the input layer's defaults: at 100% the mouse turns 0.05 degrees a count, and 0.04 up and down. */
    FTNWKInputTuning MakeTuning(const FTNWKPlayerSettings& Settings, const FTNWKInputTuning& Base);
    FTNWKCameraComfort MakeComfort(const FTNWKPlayerSettings& Settings, const FTNWKCameraComfort& Base);

    float WorldVolume(const FTNWKPlayerSettings& Settings);
    float MusicVolume(const FTNWKPlayerSettings& Settings);
    float VoiceVolume(const FTNWKPlayerSettings& Settings);
    float BrightnessStops(const FTNWKPlayerSettings& Settings);

    /** A hold authored at Seconds, at the player's pace. Longer work than 2 s keeps its length unless the player shortens it. */
    float HoldTime(float Seconds, const FTNWKPlayerSettings& Settings);

    /**
     * What the player chose on the first settings page, as the new screen holds it: every speed and volume exactly as it was.
     * Smoother motion is the exception: it is on now, and the old page's "off" was its default, not a choice.
     */
    FTNWKPlayerSettings CarryOver(const UTNWKOpeningSettings& Old, const FTNWKCameraComfort& Camera, const FTNWKPlayerSettings& Base);
}

/**
 * Joins one player's settings, keys, prompts and screens in play: the settings screen and the remapping page drive the
 * input layer and the camera, prompts and pages show the keys that are bound, and an open screen keeps the keyboard.
 */
UCLASS()
class UTNWKPlayerOptionsSubsystem final : public ULocalPlayerSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

private:
    void Apply(const FTNWKPlayerSettings& Settings);
    /** Prompts, the map, the notebook and choices use the keys bound now. */
    void ShowKeys();
    /** At the end of every frame, paused or not. */
    bool Watch(float DeltaSeconds);

    TWeakObjectPtr<UTNWKInputSubsystem> Input;
    TWeakObjectPtr<UTNWKFrontEndSubsystem> FrontEnd;
    FTSTicker::FDelegateHandle WatchHandle;
    bool bChoiceWasOpen = false;
};
