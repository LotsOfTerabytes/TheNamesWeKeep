#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Opening/TNWKOpeningSettings.h"
#include "Player/TNWKDefaultPlayerInputSource.h"
#include "TNWKInputActionRegistry.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"
#include "Wiring/TNWKInputBindingList.h"
#include "Wiring/TNWKInputLayerSource.h"
#include "Wiring/TNWKPlayerOptions.h"

namespace TNWKPlayerOptionsTest
{
    constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter;

    /** The first settings page's own sums. */
    float OldLoudness(int32 Step) { return FMath::Square(static_cast<float>(Step) / 10.0f) * 1.6f; }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKMouseFeelTest, "TNWK.Game.PlayerOptions.MouseFeel", TNWKPlayerOptionsTest::Flags)

/** The same hand movement turns the view exactly as far as it did before the input layer, at every speed the old page offered. */
bool FTNWKMouseFeelTest::RunTest(const FString& Parameters)
{
    const TStrongObjectPtr<UTNWKOpeningSettings> Old(NewObject<UTNWKOpeningSettings>(GetTransientPackage()));
    const UTNWKDefaultPlayerInputSource* Before = GetDefault<UTNWKDefaultPlayerInputSource>();
    const FVector2D Counts(600.0, -200.0);
    for (int32 Speed = 1; Speed <= UTNWKOpeningSettings::MaxMouseSpeed; ++Speed)
    {
        Old->MouseSpeed = Speed;
        const FVector2D Was = FVector2D(Counts.X, Counts.Y * Before->MousePitchScale) * Old->MouseDegreesPerCount();
        const FTNWKPlayerSettings Carried = TNWKPlayerOptions::CarryOver(*Old, FTNWKCameraComfort(), FTNWKPlayerSettings());
        const FTNWKInputTuning Tuning = TNWKPlayerOptions::MakeTuning(Carried, FTNWKInputTuning());

        FTNWKInputSnapshot Snapshot;
        Snapshot.LookMouseDegrees = FTNWKInputMath::MouseCountsToDegrees(Counts, Tuning);
        FTNWKPlayerInputFrame Frame;
        UTNWKInputLayerSource::Translate(Snapshot, Frame);
        TestTrue(FString::Printf(TEXT("Speed %d: %.3f, %.3f degrees before and %.3f, %.3f now"), Speed, Was.X, Was.Y, Frame.LookMouseDegrees.X, Frame.LookMouseDegrees.Y),
            Frame.LookMouseDegrees.Equals(Was, 0.001));
    }
    const FTNWKInputTuning Default = TNWKPlayerOptions::MakeTuning(FTNWKPlayerSettings(), FTNWKInputTuning());
    TestEqual(TEXT("0.05 degrees a count at the default speed"), Default.MouseDegreesPerCountX, 0.05f, 0.000001f);
    TestEqual(TEXT("0.04 up and down"), Default.MouseDegreesPerCountY, 0.04f, 0.000001f);
    TestEqual(TEXT("As the old source had it"), Before->MouseDegreesPerCount, Default.MouseDegreesPerCountX, 0.000001f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKCarryOverTest, "TNWK.Game.PlayerOptions.CarryOver", TNWKPlayerOptionsTest::Flags)

bool FTNWKCarryOverTest::RunTest(const FString& Parameters)
{
    using namespace TNWKPlayerOptionsTest;
    const TStrongObjectPtr<UTNWKOpeningSettings> Old(NewObject<UTNWKOpeningSettings>(GetTransientPackage()));
    Old->MouseSpeed = 5;
    Old->Brightness = 4;
    Old->Sound = 6;
    Old->Voices = 8;
    Old->Music = 5;
    Old->bSmootherMotion = false; // What everyone had who never touched it.
    const FTNWKPlayerSettings Fresh;
    const FTNWKPlayerSettings Same = TNWKPlayerOptions::CarryOver(*Old, FTNWKCameraComfort(), Fresh);
    for (const TCHAR* Id : TNWKPlayerOptions::RowsInUse())
    {
        const FTNWKSettingRow* Row = FTNWKSettingsPage::FindRow(FName(Id));
        if (TestNotNull(FString::Printf(TEXT("%s is a setting"), Id), Row)) { TestEqual(FString::Printf(TEXT("%s: the old defaults are the new ones"), Id), Row->Get(Same), Row->Get(Fresh), 0.0001f); }
    }

    Old->Brightness = 6;
    Old->Sound = 3;
    Old->Voices = 0;
    Old->Music = 10;
    FTNWKCameraComfort Camera;
    Camera.HorizontalFOV = 95.0f;
    Camera.Distance = ETNWKCameraDistance::Far;
    Camera.bInvertYMouse = Camera.bInvertYGamepad = true;
    const FTNWKPlayerSettings Now = TNWKPlayerOptions::CarryOver(*Old, Camera, Fresh);
    TestEqual(TEXT("Brightness"), TNWKPlayerOptions::BrightnessStops(Now), 0.7f, 0.0001f);
    TestEqual(TEXT("Sound"), TNWKPlayerOptions::WorldVolume(Now), OldLoudness(3), 0.0001f);
    TestEqual(TEXT("Voices off"), TNWKPlayerOptions::VoiceVolume(Now), 0.0f);
    TestEqual(TEXT("Music"), TNWKPlayerOptions::MusicVolume(Now), OldLoudness(10), 0.0001f);
    TestTrue(TEXT("The old page's off was only its default: smoother now"), Now.bSmootherMotion);
    Old->bSmootherMotion = true;
    TestTrue(TEXT("And on stays on"), TNWKPlayerOptions::CarryOver(*Old, Camera, Fresh).bSmootherMotion);
    const FTNWKCameraComfort Back = TNWKPlayerOptions::MakeComfort(Now, FTNWKCameraComfort());
    TestTrue(TEXT("The camera's options"), Back == Camera);
    const FTNWKInputTuning Tuning = TNWKPlayerOptions::MakeTuning(Now, FTNWKInputTuning());
    TestTrue(TEXT("Looking reversed, on both devices"), Tuning.bInvertMouseY && Tuning.bInvertStickY && !Tuning.bInvertMouseX && !Tuning.bInvertStickX);

    FTNWKPlayerSettings Holds;
    TestEqual(TEXT("A hold keeps its length"), TNWKPlayerOptions::HoldTime(1.0f, Holds), 1.0f, 0.0001f);
    TestEqual(TEXT("So does the tree"), TNWKPlayerOptions::HoldTime(3.0f, Holds), 3.0f, 0.0001f);
    Holds.HoldSeconds = 0.4f;
    TestEqual(TEXT("Half the hold time is half the wait"), TNWKPlayerOptions::HoldTime(3.0f, Holds), 1.5f, 0.0001f);
    Holds.SoundAll = 0.0f;
    TestTrue(TEXT("Everything off is silence"), TNWKPlayerOptions::WorldVolume(Holds) == 0.0f && TNWKPlayerOptions::MusicVolume(Holds) == 0.0f && TNWKPlayerOptions::VoiceVolume(Holds) == 0.0f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKPictureDefaultTest, "TNWK.Game.PlayerOptions.Picture", TNWKPlayerOptionsTest::Flags)

/** Smoother motion is on for a new player and after a reset, and a player's off is written to the file and read back. */
bool FTNWKPictureDefaultTest::RunTest(const FString& Parameters)
{
    TestTrue(TEXT("On for a new player"), FTNWKPlayerSettings().bSmootherMotion);
    FTNWKPlayerSettings Off;
    Off.bSmootherMotion = false;
    Off.Sanitise();
    TestFalse(TEXT("Tidying leaves off alone"), Off.bSmootherMotion);

    const FString File = FPaths::ConvertRelativePathToFull(FPaths::AutomationTransientDir() / TEXT("PictureDefault.ini"));
    IFileManager::Get().Delete(*File, false, true, true);
    const TStrongObjectPtr<UTNWKPlayerSettingsStore> Saved(NewObject<UTNWKPlayerSettingsStore>(GetTransientPackage()));
    Saved->Values = Off;
    Saved->SaveConfig(CPF_Config, *File);
    GConfig->Flush(true, File);
    FString Text;
    TestTrue(TEXT("Off is in the file, in so many words"), FFileHelper::LoadFileToString(Text, *File) && Text.Contains(TEXT("bSmootherMotion=False")));
    const TStrongObjectPtr<UTNWKPlayerSettingsStore> Loaded(NewObject<UTNWKPlayerSettingsStore>(GetTransientPackage()));
    Loaded->Values = FTNWKPlayerSettings();
    Loaded->LoadConfig(UTNWKPlayerSettingsStore::StaticClass(), *File);
    TestFalse(TEXT("And off when it is read again"), Loaded->Values.bSmootherMotion);
    GConfig->Flush(true, File);
    IFileManager::Get().Delete(*File, false, true, true);

    FTNWKSettingsPage::All()[static_cast<int32>(ETNWKSettingsPage::Picture)].Reset(Off);
    TestTrue(TEXT("Putting the page back turns it on"), Off.bSmootherMotion);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKBindingListTest, "TNWK.Game.PlayerOptions.Keys", TNWKPlayerOptionsTest::Flags)

bool FTNWKBindingListTest::RunTest(const FString& Parameters)
{
    using EAction = ETNWKInputAction;
    using FList = FTNWKInputBindingList;
    const auto Name = [](EAction Action) { return FName(FTNWKInputActionRegistry::GetInfo(Action).Id); };
    FTNWKInputBindingSet Keys;
    FText Other;

    // The keys the early playable has always had.
    const TPair<EAction, FKey> Always[] = { { EAction::MoveForward, EKeys::W }, { EAction::MoveLeft, EKeys::A }, { EAction::MoveBack, EKeys::S }, { EAction::MoveRight, EKeys::D },
        { EAction::Look, EKeys::Mouse2D }, { EAction::Run, EKeys::LeftShift }, { EAction::WalkToggle, EKeys::LeftControl }, { EAction::Jump, EKeys::SpaceBar }, { EAction::Primary, EKeys::E },
        { EAction::Back, EKeys::Q }, { EAction::Adjust, EKeys::R }, { EAction::Mount, EKeys::F }, { EAction::Whistle, EKeys::H }, { EAction::Map, EKeys::M }, { EAction::Journal, EKeys::J },
        { EAction::Objective, EKeys::Tab }, { EAction::Aim, EKeys::RightMouseButton }, { EAction::Camera, EKeys::V }, { EAction::Zoom, EKeys::MouseWheelAxis }, { EAction::Pause, EKeys::Escape },
        { EAction::Fire, EKeys::LeftMouseButton }, { EAction::Hands, EKeys::G }, { EAction::Warn, EKeys::T }, { EAction::Draw, EKeys::X } };
    for (const TPair<EAction, FKey>& Each : Always) { TestEqual(Name(Each.Key).ToString(), FList::KeyOf(Keys, Each.Key, false).ToString(), Each.Value.ToString()); }
    const TPair<EAction, FKey> Pad[] = { { EAction::Jump, EKeys::Gamepad_DPad_Down }, { EAction::Primary, EKeys::Gamepad_FaceButton_Bottom }, { EAction::Back, EKeys::Gamepad_FaceButton_Right },
        { EAction::Adjust, EKeys::Gamepad_FaceButton_Left }, { EAction::Mount, EKeys::Gamepad_FaceButton_Top }, { EAction::Whistle, EKeys::Gamepad_DPad_Up }, { EAction::Map, EKeys::Gamepad_DPad_Right },
        { EAction::Journal, EKeys::Gamepad_Special_Left }, { EAction::Aim, EKeys::Gamepad_LeftTrigger }, { EAction::Camera, EKeys::Gamepad_RightThumbstick }, { EAction::Pause, EKeys::Gamepad_Special_Right },
        { EAction::Fire, EKeys::Gamepad_RightTrigger }, { EAction::Hands, EKeys::Gamepad_RightShoulder }, { EAction::Warn, EKeys::Gamepad_DPad_Left } };
    for (const TPair<EAction, FKey>& Each : Pad) { TestEqual(Name(Each.Key).ToString() + TEXT(" on the controller"), FList::KeyOf(Keys, Each.Key, true).ToString(), Each.Value.ToString()); }

    TArray<FTNWKBindingRow> Rows;
    FList::ListRows(Keys, false, Rows);
    TestEqual(TEXT("A row for each action the game answers to"), Rows.Num(), FList::Listed().Num());
    TestTrue(TEXT("The sticks and the mouse are shown, not changed"), Rows[0].bPadFixed && !Rows[0].bKeyboardFixed && Rows[0].Pad == EKeys::Gamepad_Left2D);

    // A free key; a taken one; and a taken one swapped, in every context at once.
    TestTrue(TEXT("Free"), FList::BindIn(Keys, Name(EAction::Map), false, EKeys::N, false, Other) == ETNWKBindAnswer::Done && FList::KeyOf(Keys, EAction::Map, false) == EKeys::N);
    TestTrue(TEXT("Taken"), FList::BindIn(Keys, Name(EAction::Jump), false, EKeys::LeftControl, false, Other) == ETNWKBindAnswer::Taken && FList::KeyOf(Keys, EAction::Jump, false) == EKeys::SpaceBar);
    TestFalse(TEXT("It says by what"), Other.IsEmpty());
    TestTrue(TEXT("Swapped"), FList::BindIn(Keys, Name(EAction::Jump), false, EKeys::LeftControl, true, Other) == ETNWKBindAnswer::Done);
    TestTrue(TEXT("On foot, riding and carrying alike"), Keys.GetFirstKey(ETNWKInputContext::OnFoot, EAction::WalkToggle, ETNWKInputFamily::KeyboardMouse) == EKeys::SpaceBar
        && Keys.GetFirstKey(ETNWKInputContext::Riding, EAction::WalkToggle, ETNWKInputFamily::KeyboardMouse) == EKeys::SpaceBar
        && Keys.GetFirstKey(ETNWKInputContext::Carry, EAction::WalkToggle, ETNWKInputFamily::KeyboardMouse) == EKeys::SpaceBar);
    TestFalse(TEXT("No clash is left"), Keys.HasConflicts(ETNWKInputFamily::KeyboardMouse));

    // An action with nothing behind it yet gives way without a question the player couldn't make sense of.
    TestTrue(TEXT("C is free to take"), FList::BindIn(Keys, Name(EAction::Whistle), false, EKeys::C, false, Other) == ETNWKBindAnswer::Done);
    TestFalse(TEXT("Still no clash"), Keys.HasConflicts(ETNWKInputFamily::KeyboardMouse));

    // No way to be left without a way out.
    const FTNWKInputBindingSet Before = Keys;
    TestTrue(TEXT("Nothing else can have Escape"), FList::BindIn(Keys, Name(EAction::Whistle), false, EKeys::Escape, true, Other) != ETNWKBindAnswer::Done);
    TestTrue(TEXT("Pause can't be swapped onto something else's key"), FList::BindIn(Keys, Name(EAction::Pause), false, EKeys::J, true, Other) == ETNWKBindAnswer::LeavesNone);
    TestTrue(TEXT("Refused is unchanged"), FList::KeyOf(Keys, EAction::Pause, false) == EKeys::Escape && FList::KeyOf(Keys, EAction::Whistle, false) == FList::KeyOf(Before, EAction::Whistle, false));
    TestTrue(TEXT("A free key will do"), FList::BindIn(Keys, Name(EAction::Pause), false, EKeys::P, false, Other) == ETNWKBindAnswer::Done);
    TestTrue(TEXT("And Escape is still nobody else's"), FList::BindIn(Keys, Name(EAction::Whistle), false, EKeys::Escape, true, Other) == ETNWKBindAnswer::NotAllowed);
    TestTrue(TEXT("Nor Options"), FList::BindIn(Keys, Name(EAction::Whistle), true, EKeys::Gamepad_Special_Right, true, Other) != ETNWKBindAnswer::Done);
    TestTrue(TEXT("A swap never leaves the other with nothing"), FList::BindIn(Keys, Name(EAction::Objective), true, EKeys::Gamepad_DPad_Up, true, Other) == ETNWKBindAnswer::LeavesNone);
    TestTrue(TEXT("An action without a button can be given a free one"), FList::BindIn(Keys, Name(EAction::Objective), true, EKeys::Gamepad_LeftShoulder, false, Other) == ETNWKBindAnswer::Done);
    return true;
}

#endif
