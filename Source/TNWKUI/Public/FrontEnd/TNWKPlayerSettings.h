// The Names We Keep: unofficial fan concept. Everything the player can set (US-UI-05), as one plain struct, and the pages
// and rows the settings screen is built from. Consumers read the struct; none of them needs the screen.
//
// Nothing here touches sun, sky or grade: presets change detail, never the look.

#pragma once

#include "CoreMinimal.h"
#include "Cover/TNWKCoverTypes.h"
#include "Subtitles/TNWKSubtitleTypes.h"
#include "UObject/Object.h"
#include "TNWKPlayerSettings.generated.h"

UENUM()
enum class ETNWKPictureDetail : uint8
{
    // In ETNWKPreset's order.
    Lowest,
    Laptop,
    High
};

UENUM()
enum class ETNWKViewDistance : uint8
{
    // In ETNWKCameraDistance's order.
    Near,
    Standard,
    Far
};

USTRUCT()
struct TNWKUI_API FTNWKPlayerSettings
{
    GENERATED_BODY()

    // Controls. Speeds multiply the input layer's defaults; 1 leaves them alone.
    UPROPERTY() float MouseX = 1.0f;
    UPROPERTY() float MouseY = 1.0f;
    UPROPERTY() bool bInvertMouseX = false;
    UPROPERTY() bool bInvertMouseY = false;
    UPROPERTY() float StickX = 1.0f;
    UPROPERTY() float StickY = 1.0f;
    UPROPERTY() bool bInvertStickX = false;
    UPROPERTY() bool bInvertStickY = false;
    /** Fractions of full travel. */
    UPROPERTY() float MoveDeadZone = 0.15f;
    UPROPERTY() float LookDeadZone = 0.12f;
    UPROPERTY() bool bSwapSticks = false;
    UPROPERTY() ETNWKViewDistance CameraDistance = ETNWKViewDistance::Standard;
    /** Horizontal degrees. */
    UPROPERTY() float FieldOfView = 80.0f;
    UPROPERTY() bool bAutoRecentre = true;
    UPROPERTY() bool bToggleRun = false;
    UPROPERTY() bool bToggleAim = false;
    UPROPERTY() bool bFollowRoad = false;

    // Picture.
    UPROPERTY() ETNWKPictureDetail Detail = ETNWKPictureDetail::Laptop;
    /** On: temporal AA upsampling. Off: the engine's sharper, slower upscaler (TSR). On by default: the owner's decision, 22 December 2026. */
    UPROPERTY() bool bSmootherMotion = true;
    /** 1 to 7; 4 is the picture as graded. */
    UPROPERTY() int32 Brightness = 4;
    UPROPERTY() bool bMotionBlur = true;

    // Sound, 0 to 1.
    UPROPERTY() float SoundAll = 1.0f;
    UPROPERTY() float SoundVoices = 0.8f;
    UPROPERTY() float SoundWorld = 0.6f;
    UPROPERTY() float SoundMusic = 0.5f;

    // Subtitles.
    UPROPERTY() bool bSubtitles = true;
    UPROPERTY() ETNWKSubtitleSize SubtitleSize = ETNWKSubtitleSize::Px28;
    UPROPERTY() ETNWKSubtitleScrim SubtitleScrim = ETNWKSubtitleScrim::Percent74;
    UPROPERTY() bool bCaptions = true;

    // Accessibility.
    UPROPERTY() ETNWKTextSize TextSize = ETNWKTextSize::Percent100;
    UPROPERTY() bool bToggleHolds = false;
    /** 0.3 to 2.0; FTNWKHoldPolicy turns it into each action's time. */
    UPROPERTY() float HoldSeconds = 0.8f;
    UPROPERTY() bool bAssist = false;
    UPROPERTY() bool bOutlines = false;
    UPROPERTY() float CameraShake = 1.0f;
    UPROPERTY() bool bHeadBob = true;
    UPROPERTY() bool bReducedMotion = false;
    UPROPERTY() float Rumble = 1.0f;
    UPROPERTY() float LightBar = 0.4f;
    UPROPERTY() bool bDamageNumbers = false;
    UPROPERTY() bool bContentNotices = true;
    UPROPERTY() bool bWideMargin = false;

    /** Clamps every field; a value that isn't a number goes back to its default. */
    void Sanitise();
};

/** Per-user store, in GameUserSettings.ini. */
UCLASS(Config = GameUserSettings)
class TNWKUI_API UTNWKPlayerSettingsStore : public UObject
{
    GENERATED_BODY()

public:
    static UTNWKPlayerSettingsStore* Get() { return GetMutableDefault<UTNWKPlayerSettingsStore>(); }

    UPROPERTY(Config)
    FTNWKPlayerSettings Values;
};

enum class ETNWKSettingKind : uint8
{
    /** Off or On. */
    Switch,
    /** One of a few words. */
    Choice,
    /** A number between two ends. */
    Slider
};

/** One line on a settings page. Every value is a float here: 0 or 1 for a switch, an index for a choice. */
struct TNWKUI_API FTNWKSettingRow
{
    FName Id;
    FText Label;
    /** One plain sentence, shown while the row is picked out. */
    FText Help;
    ETNWKSettingKind Kind = ETNWKSettingKind::Switch;
    float Min = 0.0f;
    float Max = 1.0f;
    float Step = 1.0f;
    TArray<FText> Choices;
    TFunction<float(const FTNWKPlayerSettings&)> Get;
    TFunction<void(FTNWKPlayerSettings&, float)> Set;
    /** Sliders only. */
    TFunction<FText(float)> Format;

    FText ValueText(const FTNWKPlayerSettings& Settings) const;
    /** 0 to 1 along a slider. */
    float GetShare(const FTNWKPlayerSettings& Settings) const;
    /** Both return true when the value changed. */
    bool SetShare(FTNWKPlayerSettings& Settings, float Share) const;
    /** One step down or up. A switch flips either way; a choice stops at its ends unless bWrap. */
    bool StepBy(FTNWKPlayerSettings& Settings, int32 Delta, bool bWrap = false) const;

private:
    bool Put(FTNWKPlayerSettings& Settings, float Value) const;
};

enum class ETNWKSettingsPage : uint8
{
    Controls,
    /** Keys and buttons: rows come from ITNWKBindingList, not from here. */
    Buttons,
    Picture,
    Sound,
    Subtitles,
    Accessibility,
    Count
};

struct TNWKUI_API FTNWKSettingsPage
{
    ETNWKSettingsPage Page = ETNWKSettingsPage::Controls;
    FText Title;
    TArray<FTNWKSettingRow> Rows;

    /** In ETNWKSettingsPage's order. */
    static const TArray<FTNWKSettingsPage>& All();
    static const FTNWKSettingRow* FindRow(FName Id);
    /** Puts this page's rows back to their defaults and leaves the others alone. */
    void Reset(FTNWKPlayerSettings& Settings) const;
};
