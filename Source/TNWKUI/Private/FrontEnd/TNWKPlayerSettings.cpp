// WRITERS: every label and help line in this file is a NEW LINE for you to approve.

#include "FrontEnd/TNWKPlayerSettings.h"

#include "Prompts/TNWKPromptTypes.h"

#define LOCTEXT_NAMESPACE "TNWKSettings"

namespace TNWKSettingsPrivate
{
    static float Between(float Value, float Low, float High, float Fallback)
    {
        return FMath::IsFinite(Value) ? FMath::Clamp(Value, Low, High) : Fallback;
    }

    template <typename EnumType>
    static EnumType AtMost(EnumType Value, EnumType Last)
    {
        return static_cast<uint8>(Value) <= static_cast<uint8>(Last) ? Value : Last;
    }

    static FText Percent(float Value) { return FText::Format(LOCTEXT("Percent", "{0}%"), FMath::RoundToInt32(Value * 100.0f)); }
    static FText PercentOrOff(float Value) { return Value < 0.005f ? LOCTEXT("Off", "Off") : Percent(Value); }
    static FText Whole(float Value) { return FText::AsNumber(FMath::RoundToInt32(Value)); }
    static FText Degrees(float Value) { return FText::Format(LOCTEXT("Degrees", "{0}\u00B0"), FMath::RoundToInt32(Value)); }
    static FText Seconds(float Value)
    {
        FNumberFormattingOptions Options;
        Options.SetMinimumFractionalDigits(1).SetMaximumFractionalDigits(1);
        return FText::Format(LOCTEXT("Seconds", "{0} s"), FText::AsNumber(Value, &Options));
    }

    static FTNWKSettingRow Named(const TCHAR* Id, const FText& Label, const FText& Help, ETNWKSettingKind Kind)
    {
        FTNWKSettingRow Row;
        Row.Id = FName(Id);
        Row.Label = Label;
        Row.Help = Help;
        Row.Kind = Kind;
        return Row;
    }

    static FTNWKSettingRow Switch(const TCHAR* Id, const FText& Label, const FText& Help, bool FTNWKPlayerSettings::*Field)
    {
        FTNWKSettingRow Row = Named(Id, Label, Help, ETNWKSettingKind::Switch);
        Row.Choices = { LOCTEXT("Off", "Off"), LOCTEXT("On", "On") };
        Row.Get = [Field](const FTNWKPlayerSettings& Settings) { return Settings.*Field ? 1.0f : 0.0f; };
        Row.Set = [Field](FTNWKPlayerSettings& Settings, float Value) { Settings.*Field = Value > 0.5f; };
        return Row;
    }

    static FTNWKSettingRow Slider(const TCHAR* Id, const FText& Label, const FText& Help, float FTNWKPlayerSettings::*Field, float Min, float Max, float Step,
        FText (*Format)(float))
    {
        FTNWKSettingRow Row = Named(Id, Label, Help, ETNWKSettingKind::Slider);
        Row.Min = Min;
        Row.Max = Max;
        Row.Step = Step;
        Row.Get = [Field](const FTNWKPlayerSettings& Settings) { return Settings.*Field; };
        Row.Set = [Field](FTNWKPlayerSettings& Settings, float Value) { Settings.*Field = Value; };
        Row.Format = Format;
        return Row;
    }

    template <typename EnumType>
    static FTNWKSettingRow Choice(const TCHAR* Id, const FText& Label, const FText& Help, EnumType FTNWKPlayerSettings::*Field, TArray<FText>&& Choices)
    {
        FTNWKSettingRow Row = Named(Id, Label, Help, ETNWKSettingKind::Choice);
        Row.Max = static_cast<float>(Choices.Num() - 1);
        Row.Choices = MoveTemp(Choices);
        Row.Get = [Field](const FTNWKPlayerSettings& Settings) { return static_cast<float>(Settings.*Field); };
        Row.Set = [Field](FTNWKPlayerSettings& Settings, float Value) { Settings.*Field = static_cast<EnumType>(FMath::RoundToInt32(Value)); };
        return Row;
    }

    static TArray<FTNWKSettingsPage> Write()
    {
        using S = FTNWKPlayerSettings;
        TArray<FTNWKSettingsPage> Pages;
        const auto Page = [&Pages](ETNWKSettingsPage Which, const FText& Title) -> TArray<FTNWKSettingRow>&
        {
            FTNWKSettingsPage& Added = Pages.AddDefaulted_GetRef();
            Added.Page = Which;
            Added.Title = Title;
            return Added.Rows;
        };
        {
            TArray<FTNWKSettingRow>& Rows = Page(ETNWKSettingsPage::Controls, LOCTEXT("Controls", "Controls"));
            Rows.Add(Slider(TEXT("mouse_x"), LOCTEXT("MouseX", "Mouse speed, side to side"), LOCTEXT("MouseXHelp", "How far the view turns for the same hand movement."), &S::MouseX, 0.2f, 4.0f, 0.05f, &Percent));
            Rows.Add(Slider(TEXT("mouse_y"), LOCTEXT("MouseY", "Mouse speed, up and down"), LOCTEXT("MouseYHelp", "Set apart from side to side, so either can be slower."), &S::MouseY, 0.2f, 4.0f, 0.05f, &Percent));
            Rows.Add(Switch(TEXT("invert_mouse_y"), LOCTEXT("InvertMouseY", "Mouse up looks down"), LOCTEXT("InvertMouseYHelp", "Turns the mouse's up and down round."), &S::bInvertMouseY));
            Rows.Add(Switch(TEXT("invert_mouse_x"), LOCTEXT("InvertMouseX", "Mouse left looks right"), LOCTEXT("InvertMouseXHelp", "Turns the mouse's left and right round."), &S::bInvertMouseX));
            Rows.Add(Choice(TEXT("camera_distance"), LOCTEXT("CameraDistance", "Camera distance"), LOCTEXT("CameraDistanceHelp", "How far behind the camera follows."), &S::CameraDistance,
                { LOCTEXT("Near", "Near"), LOCTEXT("Standard", "Standard"), LOCTEXT("Far", "Far") }));
            Rows.Add(Slider(TEXT("field_of_view"), LOCTEXT("FieldOfView", "Field of view"), LOCTEXT("FieldOfViewHelp", "Wider shows more to the sides. If motion makes you ill, try wider."), &S::FieldOfView, 70.0f, 100.0f, 1.0f, &Degrees));
            Rows.Add(Switch(TEXT("auto_recentre"), LOCTEXT("AutoRecentre", "Camera swings back by itself"), LOCTEXT("AutoRecentreHelp", "Off: the camera only turns when you turn it."), &S::bAutoRecentre));
            Rows.Add(Switch(TEXT("toggle_run"), LOCTEXT("ToggleRun", "Run with one press"), LOCTEXT("ToggleRunHelp", "Off: hold the key to run. On: press once to run, and again to stop. The stick's click is always one press."), &S::bToggleRun));
            Rows.Add(Switch(TEXT("toggle_aim"), LOCTEXT("ToggleAim", "Aim with one press"), LOCTEXT("ToggleAimHelp", "Off: hold to aim. On: press once to aim, and again to stop."), &S::bToggleAim));
            Rows.Add(Switch(TEXT("follow_road"), LOCTEXT("FollowRoad", "Horse keeps to the road"), LOCTEXT("FollowRoadHelp", "Let go of the reins on a road and the horse follows it."), &S::bFollowRoad));
            Rows.Add(Slider(TEXT("stick_x"), LOCTEXT("StickX", "Stick speed, side to side"), LOCTEXT("StickXHelp", "How fast the view turns with the stick pushed all the way."), &S::StickX, 0.3f, 2.5f, 0.05f, &Percent));
            Rows.Add(Slider(TEXT("stick_y"), LOCTEXT("StickY", "Stick speed, up and down"), LOCTEXT("StickYHelp", "Set apart from side to side, so either can be slower."), &S::StickY, 0.3f, 2.5f, 0.05f, &Percent));
            Rows.Add(Switch(TEXT("invert_stick_y"), LOCTEXT("InvertStickY", "Stick up looks down"), LOCTEXT("InvertStickYHelp", "Turns the look stick's up and down round."), &S::bInvertStickY));
            Rows.Add(Switch(TEXT("invert_stick_x"), LOCTEXT("InvertStickX", "Stick left looks right"), LOCTEXT("InvertStickXHelp", "Turns the look stick's left and right round."), &S::bInvertStickX));
            Rows.Add(Slider(TEXT("look_dead_zone"), LOCTEXT("LookDeadZone", "Look stick dead zone"), LOCTEXT("LookDeadZoneHelp", "Raise it if the view drifts with the stick at rest."), &S::LookDeadZone, 0.0f, 0.4f, 0.01f, &Percent));
            Rows.Add(Slider(TEXT("move_dead_zone"), LOCTEXT("MoveDeadZone", "Move stick dead zone"), LOCTEXT("MoveDeadZoneHelp", "Raise it if Amos walks with the stick at rest."), &S::MoveDeadZone, 0.0f, 0.4f, 0.01f, &Percent));
            Rows.Add(Switch(TEXT("swap_sticks"), LOCTEXT("SwapSticks", "Swap the sticks"), LOCTEXT("SwapSticksHelp", "Look with the left stick and walk with the right."), &S::bSwapSticks));
        }
        Page(ETNWKSettingsPage::Buttons, LOCTEXT("Buttons", "Keys and buttons"));
        {
            TArray<FTNWKSettingRow>& Rows = Page(ETNWKSettingsPage::Picture, LOCTEXT("Picture", "Picture"));
            Rows.Add(Choice(TEXT("detail"), LOCTEXT("Detail", "Detail"), LOCTEXT("DetailHelp", "Presets change detail, never the look."), &S::Detail,
                { LOCTEXT("Lowest", "Lowest"), LOCTEXT("Laptop", "Laptop"), LOCTEXT("High", "High") }));
            Rows.Add(Switch(TEXT("smoother_motion"), LOCTEXT("SmootherMotion", "Smoother motion"), LOCTEXT("SmootherMotionHelp", "On: a softer picture that follows your hand sooner. Off: a sharper one that is harder on the computer."), &S::bSmootherMotion));
            FTNWKSettingRow Brightness = Named(TEXT("brightness"), LOCTEXT("Brightness", "Brightness"), LOCTEXT("BrightnessHelp", "4 is the picture as it was made."), ETNWKSettingKind::Slider);
            Brightness.Min = 1.0f;
            Brightness.Max = 7.0f;
            Brightness.Get = [](const S& Settings) { return static_cast<float>(Settings.Brightness); };
            Brightness.Set = [](S& Settings, float Value) { Settings.Brightness = FMath::RoundToInt32(Value); };
            Brightness.Format = &Whole;
            Rows.Add(MoveTemp(Brightness));
            Rows.Add(Switch(TEXT("motion_blur"), LOCTEXT("MotionBlur", "Motion blur"), LOCTEXT("MotionBlurHelp", "Off keeps every frame sharp when the view turns."), &S::bMotionBlur));
        }
        {
            TArray<FTNWKSettingRow>& Rows = Page(ETNWKSettingsPage::Sound, LOCTEXT("Sound", "Sound"));
            Rows.Add(Slider(TEXT("sound_all"), LOCTEXT("SoundAll", "Everything"), LOCTEXT("SoundAllHelp", "All sound together."), &S::SoundAll, 0.0f, 1.0f, 0.05f, &PercentOrOff));
            Rows.Add(Slider(TEXT("sound_voices"), LOCTEXT("SoundVoices", "Voices"), LOCTEXT("SoundVoicesHelp", "What people say."), &S::SoundVoices, 0.0f, 1.0f, 0.05f, &PercentOrOff));
            Rows.Add(Slider(TEXT("sound_world"), LOCTEXT("SoundWorld", "The world"), LOCTEXT("SoundWorldHelp", "Wind, water, hooves and tools."), &S::SoundWorld, 0.0f, 1.0f, 0.05f, &PercentOrOff));
            Rows.Add(Slider(TEXT("sound_music"), LOCTEXT("SoundMusic", "Music"), LOCTEXT("SoundMusicHelp", "The music on its own. Everything else stays as it is."), &S::SoundMusic, 0.0f, 1.0f, 0.05f, &PercentOrOff));
        }
        {
            TArray<FTNWKSettingRow>& Rows = Page(ETNWKSettingsPage::Subtitles, LOCTEXT("SubtitlesPage", "Subtitles"));
            Rows.Add(Switch(TEXT("subtitles"), LOCTEXT("Subtitles", "Subtitles"), LOCTEXT("SubtitlesHelp", "What people say, with who is saying it."), &S::bSubtitles));
            Rows.Add(Choice(TEXT("subtitle_size"), LOCTEXT("SubtitleSize", "Subtitle size"), LOCTEXT("SubtitleSizeHelp", "The size of the words at the foot of the screen."), &S::SubtitleSize,
                { LOCTEXT("SizeSmall", "Small"), LOCTEXT("SizeStandard", "Standard"), LOCTEXT("SizeLarge", "Large"), LOCTEXT("SizeLargest", "Largest") }));
            Rows.Add(Choice(TEXT("subtitle_background"), LOCTEXT("SubtitleBackground", "Subtitle background"), LOCTEXT("SubtitleBackgroundHelp", "How dark it is behind the words."), &S::SubtitleScrim,
                { LOCTEXT("ScrimStandard", "Standard"), LOCTEXT("ScrimDarker", "Darker"), LOCTEXT("ScrimSolid", "Solid") }));
            Rows.Add(Switch(TEXT("captions"), LOCTEXT("Captions", "Captions for sounds"), LOCTEXT("CaptionsHelp", "Sounds that matter to the story, in words."), &S::bCaptions));
        }
        {
            TArray<FTNWKSettingRow>& Rows = Page(ETNWKSettingsPage::Accessibility, LOCTEXT("Accessibility", "Accessibility"));
            Rows.Add(Choice(TEXT("text_size"), LOCTEXT("TextSize", "Text size"), LOCTEXT("TextSizeHelp", "Menus, the notebook and papers."), &S::TextSize,
                { LOCTEXT("Text100", "100%"), LOCTEXT("Text125", "125%"), LOCTEXT("Text150", "150%") }));
            Rows.Add(Switch(TEXT("toggle_holds"), LOCTEXT("ToggleHolds", "Hold with one press"), LOCTEXT("ToggleHoldsHelp", "On: press once to start and again to let go. Nothing ever needs tapping fast."), &S::bToggleHolds));
            Rows.Add(Slider(TEXT("hold_seconds"), LOCTEXT("HoldSeconds", "Hold time"), LOCTEXT("HoldSecondsHelp", "How long a hold takes."), &S::HoldSeconds, FTNWKHoldPolicy::MinSeconds, FTNWKHoldPolicy::MaxSeconds, 0.1f, &Seconds));
            Rows.Add(Switch(TEXT("assist"), LOCTEXT("Assist", "Easier handling"), LOCTEXT("AssistHelp", "One held button for each job. Loads line themselves up."), &S::bAssist));
            Rows.Add(Switch(TEXT("outlines"), LOCTEXT("Outlines", "Outline things to use"), LOCTEXT("OutlinesHelp", "A pale line round anything near that can be used."), &S::bOutlines));
            Rows.Add(Slider(TEXT("camera_shake"), LOCTEXT("CameraShake", "Camera shake"), LOCTEXT("CameraShakeHelp", "How much blows and hooves shake the view."), &S::CameraShake, 0.0f, 1.0f, 0.1f, &PercentOrOff));
            Rows.Add(Switch(TEXT("head_bob"), LOCTEXT("HeadBob", "View moves with each step"), LOCTEXT("HeadBobHelp", "Off keeps the view level on foot and in the saddle."), &S::bHeadBob));
            Rows.Add(Switch(TEXT("reduced_motion"), LOCTEXT("ReducedMotion", "Less movement on screens"), LOCTEXT("ReducedMotionHelp", "Shorter, plainer fades between scenes."), &S::bReducedMotion));
            Rows.Add(Slider(TEXT("rumble"), LOCTEXT("Rumble", "Rumble"), LOCTEXT("RumbleHelp", "How strongly the controller shakes."), &S::Rumble, 0.0f, 1.0f, 0.1f, &PercentOrOff));
            Rows.Add(Slider(TEXT("light_bar"), LOCTEXT("LightBar", "Light bar"), LOCTEXT("LightBarHelp", "How bright the controller's light is. It never flashes."), &S::LightBar, 0.0f, 1.0f, 0.1f, &PercentOrOff));
            Rows.Add(Switch(TEXT("damage_numbers"), LOCTEXT("DamageNumbers", "Show hurt as a number"), LOCTEXT("DamageNumbersHelp", "As well as what you see and hear."), &S::bDamageNumbers));
            Rows.Add(Switch(TEXT("content_notices"), LOCTEXT("ContentNotices", "Warnings before hard scenes"), LOCTEXT("ContentNoticesHelp", "Says what is coming, and about bright light, before it starts."), &S::bContentNotices));
            Rows.Add(Switch(TEXT("wide_margin"), LOCTEXT("WideMargin", "Bring words in from the edges"), LOCTEXT("WideMarginHelp", "Keeps prompts and subtitles further from the edge of the screen."), &S::bWideMargin));
        }
        return Pages;
    }
}

void FTNWKPlayerSettings::Sanitise()
{
    using namespace TNWKSettingsPrivate;
    const FTNWKPlayerSettings Fresh;
    // Each slider's own ends are the limits: one place to change them.
    for (const FTNWKSettingsPage& Page : FTNWKSettingsPage::All())
    {
        for (const FTNWKSettingRow& Row : Page.Rows)
        {
            if (Row.Kind == ETNWKSettingKind::Slider) { Row.Set(*this, Between(Row.Get(*this), Row.Min, Row.Max, Row.Get(Fresh))); }
        }
    }
    Detail = AtMost(Detail, ETNWKPictureDetail::High);
    CameraDistance = AtMost(CameraDistance, ETNWKViewDistance::Far);
    SubtitleSize = AtMost(SubtitleSize, ETNWKSubtitleSize::Px42);
    SubtitleScrim = AtMost(SubtitleScrim, ETNWKSubtitleScrim::Percent100);
    TextSize = AtMost(TextSize, ETNWKTextSize::Percent150);
}

FText FTNWKSettingRow::ValueText(const FTNWKPlayerSettings& Settings) const
{
    const float Value = Get(Settings);
    if (Kind == ETNWKSettingKind::Slider) { return Format(Value); }
    const int32 Index = FMath::RoundToInt32(Value);
    return Choices.IsValidIndex(Index) ? Choices[Index] : FText();
}

float FTNWKSettingRow::GetShare(const FTNWKPlayerSettings& Settings) const
{
    return FMath::Clamp((Get(Settings) - Min) / FMath::Max(Max - Min, UE_KINDA_SMALL_NUMBER), 0.0f, 1.0f);
}

bool FTNWKSettingRow::Put(FTNWKPlayerSettings& Settings, float Value) const
{
    const float Before = Get(Settings);
    // On a step, counted from the low end.
    const float Snapped = Min + FMath::RoundToFloat((FMath::Clamp(Value, Min, Max) - Min) / Step) * Step;
    Set(Settings, FMath::Clamp(Snapped, Min, Max));
    return !FMath::IsNearlyEqual(Before, Get(Settings), Step * 0.01f);
}

bool FTNWKSettingRow::SetShare(FTNWKPlayerSettings& Settings, float Share) const
{
    return Put(Settings, FMath::Lerp(Min, Max, FMath::Clamp(Share, 0.0f, 1.0f)));
}

bool FTNWKSettingRow::StepBy(FTNWKPlayerSettings& Settings, int32 Delta, bool bWrap) const
{
    if (Kind == ETNWKSettingKind::Switch) { return Put(Settings, 1.0f - Get(Settings)); }
    float Value = Get(Settings) + static_cast<float>(Delta) * Step;
    if (bWrap && Kind == ETNWKSettingKind::Choice)
    {
        Value = Value > Max ? Min : Value < Min ? Max : Value;
    }
    return Put(Settings, Value);
}

const TArray<FTNWKSettingsPage>& FTNWKSettingsPage::All()
{
    static const TArray<FTNWKSettingsPage> Pages = TNWKSettingsPrivate::Write();
    return Pages;
}

const FTNWKSettingRow* FTNWKSettingsPage::FindRow(FName Id)
{
    for (const FTNWKSettingsPage& Sheet : All())
    {
        if (const FTNWKSettingRow* Row = Sheet.Rows.FindByPredicate([Id](const FTNWKSettingRow& Each) { return Each.Id == Id; })) { return Row; }
    }
    return nullptr;
}

void FTNWKSettingsPage::Reset(FTNWKPlayerSettings& Settings) const
{
    const FTNWKPlayerSettings Fresh;
    for (const FTNWKSettingRow& Row : Rows) { Row.Set(Settings, Row.Get(Fresh)); }
}

#undef LOCTEXT_NAMESPACE
