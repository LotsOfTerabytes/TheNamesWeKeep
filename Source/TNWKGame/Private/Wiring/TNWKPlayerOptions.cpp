#include "Wiring/TNWKPlayerOptions.h"

#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"

#include "FrontEnd/TNWKFrontEndSubsystem.h"

#include "Opening/TNWKOpeningSettings.h"
#include "Paper/TNWKPaperSubsystem.h"
#include "Play/TNWKPlayHudSubsystem.h"

#include "Prompts/TNWKPromptSubsystem.h"
#include "Subtitles/TNWKSubtitleSubsystem.h"
#include "TNWKInputSubsystem.h"
#include "Wiring/TNWKInputBindingList.h"

namespace TNWKPlayerOptions
{
    namespace
    {
        /** Loudness as the ear hears it. The 1.6 puts the default at the level the scenes were mixed at. */
        float Loudness(float Setting) { return FMath::Square(FMath::Clamp(Setting, 0.0f, 1.0f)) * 1.6f; }
    }

    TConstArrayView<const TCHAR*> RowsInUse()
    {
        // Left out until something answers to them: follow_road, detail, motion_blur (the grade has none), assist, outlines,
        // camera_shake, head_bob (the grey-box horse has no saddle to move), rumble, light_bar and damage_numbers.
        static const TCHAR* const Ids[] = {
            TEXT("mouse_x"), TEXT("mouse_y"), TEXT("invert_mouse_y"), TEXT("invert_mouse_x"), TEXT("camera_distance"), TEXT("field_of_view"), TEXT("auto_recentre"),
            TEXT("toggle_run"), TEXT("toggle_aim"), TEXT("stick_x"), TEXT("stick_y"), TEXT("invert_stick_y"), TEXT("invert_stick_x"), TEXT("look_dead_zone"), TEXT("move_dead_zone"), TEXT("swap_sticks"),
            TEXT("smoother_motion"), TEXT("brightness"),
            TEXT("sound_all"), TEXT("sound_voices"), TEXT("sound_world"), TEXT("sound_music"),
            TEXT("subtitles"), TEXT("subtitle_size"), TEXT("subtitle_background"), TEXT("captions"),
            TEXT("text_size"), TEXT("toggle_holds"), TEXT("hold_seconds"), TEXT("reduced_motion"), TEXT("content_notices"), TEXT("wide_margin") };
        return Ids;
    }

    FTNWKInputTuning MakeTuning(const FTNWKPlayerSettings& Settings, const FTNWKInputTuning& Base)
    {
        const FTNWKInputTuning Default;
        FTNWKInputTuning Out = Base;
        Out.MouseDegreesPerCountX = Default.MouseDegreesPerCountX * Settings.MouseX;
        Out.MouseDegreesPerCountY = Default.MouseDegreesPerCountY * Settings.MouseY;
        Out.bInvertMouseX = Settings.bInvertMouseX;
        Out.bInvertMouseY = Settings.bInvertMouseY;
        Out.StickDegreesPerSecondX = Default.StickDegreesPerSecondX * Settings.StickX;
        Out.StickDegreesPerSecondY = Default.StickDegreesPerSecondY * Settings.StickY;
        Out.bInvertStickX = Settings.bInvertStickX;
        Out.bInvertStickY = Settings.bInvertStickY;
        Out.MoveDeadZone = Settings.MoveDeadZone;
        Out.LookDeadZone = Settings.LookDeadZone;
        Out.bSwapSticks = Settings.bSwapSticks;
        Out.HoldSeconds = Settings.HoldSeconds;
        // The stick's click stays one press on the controller. Holds on the Use key are resolved where the hold is timed,
        // because the same key is also tapped.
        Out.SetHoldMode(ETNWKInputAction::Run, ETNWKInputFamily::KeyboardMouse, Settings.bToggleRun ? ETNWKHoldMode::Toggle : ETNWKHoldMode::Hold);
        for (const ETNWKInputFamily Family : { ETNWKInputFamily::KeyboardMouse, ETNWKInputFamily::Gamepad })
        {
            Out.SetHoldMode(ETNWKInputAction::Aim, Family, Settings.bToggleAim ? ETNWKHoldMode::Toggle : ETNWKHoldMode::Hold);
        }
        Out.Sanitise();
        return Out;
    }

    FTNWKCameraComfort MakeComfort(const FTNWKPlayerSettings& Settings, const FTNWKCameraComfort& Base)
    {
        FTNWKCameraComfort Out = Base;
        Out.HorizontalFOV = Settings.FieldOfView;
        Out.Distance = static_cast<ETNWKCameraDistance>(Settings.CameraDistance);
        Out.bAutoRecentre = Settings.bAutoRecentre;
        Out.bHeadBob = Settings.bHeadBob;
        Out.ShakeScale = Settings.CameraShake;
        Out.bInvertXMouse = Settings.bInvertMouseX;
        Out.bInvertYMouse = Settings.bInvertMouseY;
        Out.bInvertXGamepad = Settings.bInvertStickX;
        Out.bInvertYGamepad = Settings.bInvertStickY;
        Out.Sanitise();
        return Out;
    }

    float WorldVolume(const FTNWKPlayerSettings& Settings) { return Settings.SoundAll * Loudness(Settings.SoundWorld); }
    float MusicVolume(const FTNWKPlayerSettings& Settings) { return Settings.SoundAll * Loudness(Settings.SoundMusic); }
    float VoiceVolume(const FTNWKPlayerSettings& Settings) { return Settings.SoundAll * Settings.SoundVoices; }
    float BrightnessStops(const FTNWKPlayerSettings& Settings) { return 0.35f * static_cast<float>(Settings.Brightness - 4); }

    float HoldTime(float Seconds, const FTNWKPlayerSettings& Settings)
    {
        return FMath::Clamp(Seconds * Settings.HoldSeconds / FTNWKHoldPolicy::DefaultSeconds, FTNWKHoldPolicy::MinSeconds, FMath::Max(FTNWKHoldPolicy::MaxSeconds, Seconds));
    }

    FTNWKPlayerSettings CarryOver(const UTNWKOpeningSettings& Old, const FTNWKCameraComfort& Camera, const FTNWKPlayerSettings& Base)
    {
        FTNWKPlayerSettings Out = Base;
        Out.MouseX = Out.MouseY = Old.MouseDegreesPerCount() / 0.05f;
        Out.Brightness = Old.Brightness;
        Out.SoundWorld = static_cast<float>(Old.Sound) / 10.0f;
        Out.SoundVoices = static_cast<float>(Old.Voices) / 10.0f;
        Out.SoundMusic = static_cast<float>(Old.Music) / 10.0f;
        Out.bSmootherMotion = Old.bSmootherMotion;
        Out.FieldOfView = Camera.HorizontalFOV;
        Out.CameraDistance = static_cast<ETNWKViewDistance>(Camera.Distance);
        Out.bAutoRecentre = Camera.bAutoRecentre;
        Out.bInvertMouseX = Camera.bInvertXMouse;
        Out.bInvertMouseY = Camera.bInvertYMouse;
        Out.bInvertStickX = Camera.bInvertXGamepad;
        Out.bInvertStickY = Camera.bInvertYGamepad;
        Out.Sanitise();
        return Out;
    }
}

void UTNWKPlayerOptionsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Input = Collection.InitializeDependency<UTNWKInputSubsystem>();
    const ULocalPlayer* Player = GetLocalPlayer();
    const UGameInstance* Game = Player ? Player->GetGameInstance() : nullptr;
    FrontEnd = Game ? Game->GetSubsystem<UTNWKFrontEndSubsystem>() : nullptr;
    if (!Input.IsValid() || !FrontEnd.IsValid()) { return; }

    UTNWKOpeningSettings* Old = UTNWKOpeningSettings::Get();
    if (!Old->bCarriedOver)
    {
        // Once: the old page's file stays as it was, so the previous build still finds it.
        FrontEnd->SetSettings(TNWKPlayerOptions::CarryOver(*Old, UTNWKCameraComfortSettings::Get()->GetComfort(), FrontEnd->GetSettings()));
        Old->bCarriedOver = true;
        Old->SaveConfig();
    }

    FrontEnd->SetBindings(MakeShared<FTNWKInputBindingList>(Input.Get()));
    FrontEnd->SetRowsInUse(TNWKPlayerOptions::RowsInUse());
    FrontEnd->OnSettingsChanged.AddUObject(this, &UTNWKPlayerOptionsSubsystem::Apply);
    Input->OnSettingsChanged.AddUObject(this, &UTNWKPlayerOptionsSubsystem::ShowKeys);
    WatchHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UTNWKPlayerOptionsSubsystem::Watch));
    Apply(FrontEnd->GetSettings());
    ShowKeys();
}

void UTNWKPlayerOptionsSubsystem::Deinitialize()
{
    FTSTicker::RemoveTicker(WatchHandle);
    if (UTNWKFrontEndSubsystem* Screens = FrontEnd.Get())
    {
        Screens->OnSettingsChanged.RemoveAll(this);
        Screens->SetBindings(nullptr);
    }
    if (UTNWKInputSubsystem* Layer = Input.Get()) { Layer->OnSettingsChanged.RemoveAll(this); }
    Super::Deinitialize();
}

void UTNWKPlayerOptionsSubsystem::Apply(const FTNWKPlayerSettings& Settings)
{
    if (UTNWKInputSubsystem* Layer = Input.Get()) { Layer->SetTuning(TNWKPlayerOptions::MakeTuning(Settings, Layer->GetTuning())); }
    // The settings screen's file is the one that counts, so the camera's own is not written.
    UTNWKCameraComfortSettings* Camera = UTNWKCameraComfortSettings::Get();
    Camera->SetComfort(TNWKPlayerOptions::MakeComfort(Settings, Camera->GetComfort()), false);
}

void UTNWKPlayerOptionsSubsystem::ShowKeys()
{
    const ULocalPlayer* Player = GetLocalPlayer();
    const UGameInstance* Game = Player ? Player->GetGameInstance() : nullptr;
    const UTNWKInputSubsystem* Layer = Input.Get();
    if (!Game || !Layer) { return; }
    const FTNWKInputBindingSet& Keys = Layer->GetBindings();
    if (UTNWKPromptSubsystem* Prompts = Game->GetSubsystem<UTNWKPromptSubsystem>())
    {
        for (const TPair<ETNWKPromptRole, ETNWKInputAction>& Each : { TPair<ETNWKPromptRole, ETNWKInputAction>(ETNWKPromptRole::Primary, ETNWKInputAction::Primary),
            { ETNWKPromptRole::Back, ETNWKInputAction::Back }, { ETNWKPromptRole::Adjust, ETNWKInputAction::Adjust }, { ETNWKPromptRole::Doors, ETNWKInputAction::Mount } })
        {
            Prompts->SetKeys(Each.Key, FTNWKInputBindingList::KeyOf(Keys, Each.Value, true), FTNWKInputBindingList::KeyOf(Keys, Each.Value, false));
        }
    }
    if (UTNWKPaperSubsystem* Paper = Game->GetSubsystem<UTNWKPaperSubsystem>())
    {
        Paper->SetPageKeys(FTNWKInputBindingList::AllKeysOf(Keys, ETNWKInputAction::Map), FTNWKInputBindingList::AllKeysOf(Keys, ETNWKInputAction::Journal));
    }
    if (UTNWKSubtitleSubsystem* Subtitles = Game->GetSubsystem<UTNWKSubtitleSubsystem>())
    {
        Subtitles->SetUseKeys(FTNWKInputBindingList::AllKeysOf(Keys, ETNWKInputAction::Primary));
    }
}

bool UTNWKPlayerOptionsSubsystem::Watch(float)
{
    const ULocalPlayer* Player = GetLocalPlayer();
    const UGameInstance* Game = Player ? Player->GetGameInstance() : nullptr;
    UTNWKInputSubsystem* Layer = Input.Get();
    if (!Game || !Layer || !FrontEnd.IsValid()) { return true; }
    const UTNWKPlayHudSubsystem* Hud = Game->GetSubsystem<UTNWKPlayHudSubsystem>();
    const UTNWKPaperSubsystem* Paper = Game->GetSubsystem<UTNWKPaperSubsystem>();
    const UTNWKSubtitleSubsystem* Subtitles = Game->GetSubsystem<UTNWKSubtitleSubsystem>();
    if (!Hud || !Paper || !Subtitles) { return true; }

    // One screen at a time has the keyboard, and never loses it to the game behind: Escape always gets out.
    Layer->SetMenuOpen(FrontEnd->IsOpen() || Paper->IsOpen() || Hud->IsMenuOpen());
    if (FrontEnd->IsOpen()) { FrontEnd->KeepFocus(); }
    else if (Paper->IsOpen()) { Paper->KeepFocus(); }
    else if (Hud->IsMenuOpen()) { Hud->KeepFocus(); }

    // The Use key that answered a choice is still down: it isn't also the next thing Amos does.
    if (bChoiceWasOpen && !Subtitles->IsChoiceOpen()) { Layer->IgnoreHeldButtons(); }
    bChoiceWasOpen = Subtitles->IsChoiceOpen();
    return true;
}
