#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"
#include "TNWKInputActionRegistry.h"
#include "TNWKInputBindings.h"
#include "TNWKInputButtons.h"
#include "TNWKInputContextSet.h"
#include "TNWKInputDeviceTracker.h"
#include "TNWKInputGlyphs.h"
#include "TNWKInputTuning.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

namespace TNWKInputLayerTests
{
    constexpr EAutomationTestFlags Flags =
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter;

    constexpr ETNWKInputFamily Kbm = ETNWKInputFamily::KeyboardMouse;
    constexpr ETNWKInputFamily Pad = ETNWKInputFamily::Gamepad;

    FTNWKBindingRef MakeRef(ETNWKInputContext Context, ETNWKInputAction Action, ETNWKInputFamily Family, int32 Slot = 0)
    {
        FTNWKBindingRef Ref;
        Ref.Context = Context;
        Ref.Action = Action;
        Ref.Family = Family;
        Ref.Slot = Slot;
        return Ref;
    }

    /** One tracker frame for a single button on one device. */
    FTNWKButtonState Step(FTNWKInputButtonTracker& Tracker, ETNWKInputAction Action, ETNWKInputFamily Family, bool bDown,
        const FTNWKInputTuning& Tuning, float StillSeconds = 0.0f)
    {
        bool bRaw[TNWKInputFamilyCount] = {};
        bool bWentDown[TNWKInputFamilyCount] = {};
        bRaw[static_cast<int32>(Family)] = bDown;
        Tracker.Update(Action, bRaw, Tuning, StillSeconds, bWentDown);
        return Tracker.Get(Action);
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKInputDefaultsTest, "TNWK.Input.DefaultLayout", TNWKInputLayerTests::Flags)

bool FTNWKInputDefaultsTest::RunTest(const FString& Parameters)
{
    using namespace TNWKInputLayerTests;
    const FTNWKInputBindingSet Bindings;
    TestFalse(TEXT("Keyboard and mouse defaults have no clash"), Bindings.HasConflicts(Kbm));
    TestFalse(TEXT("Controller defaults have no clash"), Bindings.HasConflicts(Pad));

    TSet<FString> Ids;
    for (int32 Index = 0; Index < TNWKInputActionCount; ++Index)
    {
        const FTNWKInputActionInfo& Info = FTNWKInputActionRegistry::GetInfo(static_cast<ETNWKInputAction>(Index));
        TestEqual(TEXT("Each action describes itself"), static_cast<int32>(Info.Action), Index);
        bool bAlreadyUsed = false;
        Ids.Add(Info.Id, &bAlreadyUsed);
        TestFalse(FString::Printf(TEXT("%s has its own ID"), Info.Id), bAlreadyUsed);
    }

    for (const FTNWKInputBindingRow& Row : FTNWKInputActionRegistry::GetRows())
    {
        const FTNWKInputActionInfo& Info = FTNWKInputActionRegistry::GetInfo(Row.Action);
        const FString Name = FString::Printf(TEXT("%s.%s"), FTNWKInputActionRegistry::GetContextId(Row.Context), Info.Id);
        for (const ETNWKInputFamily Family : { Kbm, Pad })
        {
            for (int32 Slot = 0; Slot < TNWKInputSlotCount; ++Slot)
            {
                const FKey& Key = Row.Defaults[static_cast<int32>(Family)][Slot];
                if (!Key.IsValid())
                {
                    continue;
                }
                TestTrue(FString::Printf(TEXT("%s default %s can be bound"), *Name, *Key.ToString()),
                    Info.bAnalog || FTNWKInputActionRegistry::IsBindableKey(Key, Family));
                TestTrue(FString::Printf(TEXT("%s default %s has a symbol"), *Name, *Key.ToString()),
                    FTNWKInputGlyphs::Find(Key, ETNWKGlyphStyle::DualShock4).IsValid());
            }
        }
    }

    // INP-02, and INP-08: every gameplay and menu action has a key except the stick itself.
    TestTrue(TEXT("Cross is the primary verb"),
        Bindings.GetFirstKey(ETNWKInputContext::Carry, ETNWKInputAction::Primary, Pad) == EKeys::Gamepad_FaceButton_Bottom);
    TestTrue(TEXT("Triangle mounts"),
        Bindings.GetFirstKey(ETNWKInputContext::Riding, ETNWKInputAction::Mount, Pad) == EKeys::Gamepad_FaceButton_Top);
    for (int32 Index = 0; Index < TNWKInputActionCount; ++Index)
    {
        const ETNWKInputAction Action = static_cast<ETNWKInputAction>(Index);
        bool bReachable = Action == ETNWKInputAction::Move;
        for (int32 Context = 0; Context < TNWKInputContextCount; ++Context)
        {
            bReachable |= Bindings.GetFirstKey(static_cast<ETNWKInputContext>(Context), Action, Kbm).IsValid();
        }
        TestTrue(FString::Printf(TEXT("%s works without a controller"), FTNWKInputActionRegistry::GetInfo(Action).Id), bReachable);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKInputRebindTest, "TNWK.Input.Rebind", TNWKInputLayerTests::Flags)

bool FTNWKInputRebindTest::RunTest(const FString& Parameters)
{
    using namespace TNWKInputLayerTests;
    using EContext = ETNWKInputContext;
    using EAction = ETNWKInputAction;
    FTNWKInputBindingSet Bindings;
    TArray<FTNWKBindingRef> Conflicts;

    TestTrue(TEXT("A free key binds"), Bindings.Rebind(MakeRef(EContext::OnFoot, EAction::Primary, Kbm, 1), EKeys::B,
        ETNWKConflictPolicy::Refuse, &Conflicts) == ETNWKRebindResult::Done);
    TestTrue(TEXT("Both slots work"), Bindings.GetKey(MakeRef(EContext::OnFoot, EAction::Primary, Kbm, 0)) == EKeys::E
        && Bindings.GetKey(MakeRef(EContext::OnFoot, EAction::Primary, Kbm, 1)) == EKeys::B);

    TestTrue(TEXT("A used key is refused"), Bindings.Rebind(MakeRef(EContext::OnFoot, EAction::Primary, Kbm), EKeys::V,
        ETNWKConflictPolicy::Refuse, &Conflicts) == ETNWKRebindResult::Conflict);
    TestTrue(TEXT("The clash names the other action"), Conflicts.Num() == 1 && Conflicts[0].Action == EAction::Camera && Conflicts[0].Context == EContext::Shared);
    TestTrue(TEXT("A refusal changes nothing"), Bindings.GetKey(MakeRef(EContext::OnFoot, EAction::Primary, Kbm)) == EKeys::E);

    TestTrue(TEXT("The same key may serve riding and walking"), Bindings.Rebind(MakeRef(EContext::Riding, EAction::Adjust, Kbm), EKeys::B,
        ETNWKConflictPolicy::Refuse, &Conflicts) == ETNWKRebindResult::Done);

    Bindings.ResetToDefaults();
    TestTrue(TEXT("Changing Use everywhere swaps with the camera"), Bindings.RebindInGameplay(EAction::Primary, Kbm, 0, EKeys::V,
        ETNWKConflictPolicy::Swap, &Conflicts) == ETNWKRebindResult::Done);
    TestTrue(TEXT("Every gameplay context follows"),
        Bindings.GetFirstKey(EContext::OnFoot, EAction::Primary, Kbm) == EKeys::V
        && Bindings.GetFirstKey(EContext::Riding, EAction::Primary, Kbm) == EKeys::V
        && Bindings.GetFirstKey(EContext::Carry, EAction::Primary, Kbm) == EKeys::V);
    TestTrue(TEXT("The menu keeps its own"), Bindings.GetFirstKey(EContext::Menu, EAction::Primary, Kbm) == EKeys::Enter);
    TestTrue(TEXT("The camera takes the old key"), Bindings.GetFirstKey(EContext::Shared, EAction::Camera, Kbm) == EKeys::E);
    TestFalse(TEXT("A swap leaves no clash"), Bindings.HasConflicts(Kbm));

    Bindings.ResetToDefaults();
    TestTrue(TEXT("Swapping one context only can't break another"), Bindings.Rebind(MakeRef(EContext::OnFoot, EAction::Primary, Kbm), EKeys::V,
        ETNWKConflictPolicy::Swap, &Conflicts) == ETNWKRebindResult::Conflict);
    TestTrue(TEXT("A failed swap changes nothing"), Bindings.IsDefault());

    TestTrue(TEXT("Pause can't be left without a key"), Bindings.Rebind(MakeRef(EContext::Shared, EAction::Whistle, Kbm, 1), EKeys::Escape,
        ETNWKConflictPolicy::Swap, &Conflicts) == ETNWKRebindResult::WouldUnbindRequired);
    TestTrue(TEXT("Nor hand Escape over"), Bindings.RebindInGameplay(EAction::Pause, Kbm, 0, EKeys::H, ETNWKConflictPolicy::Swap, &Conflicts) == ETNWKRebindResult::WouldUnbindRequired);
    FTNWKInputBindingSet Moved;
    TestTrue(TEXT("Pause may move to a free key"), Moved.RebindInGameplay(EAction::Pause, Kbm, 0, EKeys::P, ETNWKConflictPolicy::Refuse) == ETNWKRebindResult::Done);
    TestTrue(TEXT("Escape is still nobody else's"), Moved.RebindInGameplay(EAction::Whistle, Kbm, 0, EKeys::Escape, ETNWKConflictPolicy::Swap) == ETNWKRebindResult::KeyNotAllowed
        && Moved.RebindInGameplay(EAction::Whistle, Pad, 0, EKeys::Gamepad_Special_Right, ETNWKConflictPolicy::Swap) != ETNWKRebindResult::Done);
    TestTrue(TEXT("Nor cleared"), Bindings.Clear(MakeRef(EContext::Shared, EAction::Pause, Kbm)) == ETNWKRebindResult::WouldUnbindRequired);
    TestTrue(TEXT("An optional action can be cleared"), Bindings.Clear(MakeRef(EContext::Shared, EAction::Whistle, Kbm)) == ETNWKRebindResult::Done);

    TestTrue(TEXT("Look is not remapped key by key"), Bindings.Rebind(MakeRef(EContext::Shared, EAction::Look, Kbm), EKeys::B,
        ETNWKConflictPolicy::Refuse) == ETNWKRebindResult::NotRemappable);
    TestTrue(TEXT("A controller button can't fill a keyboard slot"), Bindings.Rebind(MakeRef(EContext::OnFoot, EAction::Primary, Kbm),
        EKeys::Gamepad_RightShoulder, ETNWKConflictPolicy::Refuse) == ETNWKRebindResult::KeyNotAllowed);
    TestTrue(TEXT("The console key is reserved"), Bindings.Rebind(MakeRef(EContext::OnFoot, EAction::Primary, Kbm), EKeys::Tilde,
        ETNWKConflictPolicy::Refuse) == ETNWKRebindResult::KeyNotAllowed);

    Bindings.ResetFamily(Kbm);
    TestTrue(TEXT("Reset restores the default layout exactly"), Bindings.IsDefault());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKInputSettingsTest, "TNWK.Input.SettingsRoundTrip", TNWKInputLayerTests::Flags)

bool FTNWKInputSettingsTest::RunTest(const FString& Parameters)
{
    using namespace TNWKInputLayerTests;
    using EContext = ETNWKInputContext;
    using EAction = ETNWKInputAction;

    FTNWKInputBindingSet Bindings;
    Bindings.RebindInGameplay(EAction::Primary, Kbm, 1, EKeys::ThumbMouseButton2, ETNWKConflictPolicy::Refuse);
    Bindings.Clear(MakeRef(EContext::Shared, EAction::Whistle, Pad));
    FTNWKInputTuning Tuning;
    Tuning.MouseDegreesPerCountX = 0.031f;
    Tuning.bInvertMouseY = true;
    Tuning.bSwapSticks = true;
    Tuning.HoldSeconds = 9.0f;
    Tuning.SetHoldMode(EAction::Primary, Kbm, ETNWKHoldMode::Toggle);
    Tuning.SetHoldMode(EAction::Run, Pad, ETNWKHoldMode::Hold);
    Tuning.Sanitise();

    FConfigFile File;
    File.SetString(TEXT("TNWK.PresetSettings"), TEXT("ChosenPreset"), TEXT("1"));
    Bindings.Write(File);
    Tuning.Write(File);

    FTNWKInputBindingSet Loaded;
    Loaded.Read(File);
    TestTrue(TEXT("A changed key comes back in every context"),
        Loaded.GetKey(MakeRef(EContext::Carry, EAction::Primary, Kbm, 1)) == EKeys::ThumbMouseButton2);
    TestTrue(TEXT("Its first key is untouched"), Loaded.GetKey(MakeRef(EContext::Carry, EAction::Primary, Kbm, 0)) == EKeys::E);
    TestFalse(TEXT("A cleared slot stays cleared"), Loaded.GetFirstKey(EContext::Shared, EAction::Whistle, Pad).IsValid());

    FTNWKInputTuning LoadedTuning;
    LoadedTuning.Read(File);
    TestEqual(TEXT("Sensitivity"), LoadedTuning.MouseDegreesPerCountX, 0.031f, 0.0001f);
    TestTrue(TEXT("Invert and stick swap"), LoadedTuning.bInvertMouseY && !LoadedTuning.bInvertMouseX && LoadedTuning.bSwapSticks);
    TestEqual(TEXT("Hold time stays in 0.3 to 2 seconds"), LoadedTuning.HoldSeconds, 2.0f, 0.001f);
    TestTrue(TEXT("Toggle choices"), LoadedTuning.GetHoldMode(EAction::Primary, Kbm) == ETNWKHoldMode::Toggle
        && LoadedTuning.GetHoldMode(EAction::Primary, Pad) == ETNWKHoldMode::Hold
        && LoadedTuning.GetHoldMode(EAction::Run, Pad) == ETNWKHoldMode::Hold);

    FString Preset;
    TestTrue(TEXT("The preset section is left alone"), File.GetString(TEXT("TNWK.PresetSettings"), TEXT("ChosenPreset"), Preset) && Preset == TEXT("1"));

    // Resetting and saving again must also remove what was saved before.
    Bindings.ResetToDefaults();
    Bindings.Write(File);
    Loaded.Read(File);
    TestTrue(TEXT("Reset survives a restart"), Loaded.IsDefault());

    FConfigFile Newer;
    Newer.SetString(TEXT("TNWK.InputBindings"), TEXT("Version"), TEXT("1"));
    Newer.SetString(TEXT("TNWK.InputBindings"), TEXT("Bind.OnFoot.Primary.KBM"), TEXT("V,None"));
    Newer.SetString(TEXT("TNWK.InputBindings"), TEXT("Bind.OnFoot.Dance.KBM"), TEXT("P,None"));
    Loaded.Read(Newer);
    TestTrue(TEXT("The player's key beats a clashing default"), Loaded.GetFirstKey(EContext::OnFoot, EAction::Primary, Kbm) == EKeys::V
        && Loaded.GetFirstKey(EContext::Shared, EAction::Camera, Kbm) == EKeys::MiddleMouseButton && !Loaded.HasConflicts(Kbm));

    AddExpectedError(TEXT("back to its default layout"), EAutomationExpectedErrorFlags::Contains, 1);
    FConfigFile Broken;
    Broken.SetString(TEXT("TNWK.InputBindings"), TEXT("Version"), TEXT("1"));
    Broken.SetString(TEXT("TNWK.InputBindings"), TEXT("Bind.Shared.Pause.KBM"), TEXT("NotAKey,None"));
    Loaded.Read(Broken);
    TestTrue(TEXT("A layout that can't pause goes back to the defaults"), Loaded.IsDefault());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKInputUnitsTest, "TNWK.Input.LookUnits", TNWKInputLayerTests::Flags)

bool FTNWKInputUnitsTest::RunTest(const FString& Parameters)
{
    FTNWKInputTuning Tuning;
    Tuning.MouseDegreesPerCountX = 0.05f;
    Tuning.MouseDegreesPerCountY = 0.025f;

    // The same hand movement, reported in one slow frame or spread over many fast ones.
    const FVector2D OneFrame = FTNWKInputMath::MouseCountsToDegrees(FVector2D(1200.0, -300.0), Tuning);
    FVector2D ManyFrames = FVector2D::ZeroVector;
    for (int32 Frame = 0; Frame < 100; ++Frame)
    {
        ManyFrames += FTNWKInputMath::MouseCountsToDegrees(FVector2D(12.0, -3.0), Tuning);
    }
    TestEqual(TEXT("1200 counts at 0.05 turn 60 degrees"), OneFrame.X, 60.0, 0.001);
    TestEqual(TEXT("Y has its own sensitivity"), OneFrame.Y, -7.5, 0.001);
    TestTrue(TEXT("Frame rate makes no difference to the mouse"), OneFrame.Equals(ManyFrames, 0.001));
    TestEqual(TEXT("One count is never lost to a dead zone or smoothing"), FTNWKInputMath::MouseCountsToDegrees(FVector2D(1.0, 0.0), Tuning).X, 0.05, 0.00001);
    TestEqual(TEXT("A full turn at 1000 counts per inch"), FTNWKInputTuning::CentimetresPerTurn(0.05f, 1000.0f), 18.288f, 0.01f);

    Tuning.bInvertMouseY = true;
    TestEqual(TEXT("Invert flips one axis of one device"), FTNWKInputMath::MouseCountsToDegrees(FVector2D(0.0, -300.0), Tuning).Y, 7.5, 0.001);
    TestTrue(TEXT("The stick is not inverted with the mouse"), FTNWKInputMath::StickToDegrees(FVector2D(0.0, 1.0), Tuning, 0.02f).Y > 0.0);

    FVector2D At30 = FVector2D::ZeroVector;
    FVector2D At60 = FVector2D::ZeroVector;
    for (int32 Frame = 0; Frame < 30; ++Frame)
    {
        At30 += FTNWKInputMath::StickToDegrees(FVector2D(0.6, 0.3), Tuning, 1.0f / 30.0f);
    }
    for (int32 Frame = 0; Frame < 60; ++Frame)
    {
        At60 += FTNWKInputMath::StickToDegrees(FVector2D(0.6, 0.3), Tuning, 1.0f / 60.0f);
    }
    TestTrue(TEXT("The stick turns the same angle in a second at 30 and 60 fps"), At30.Equals(At60, 0.01));
    TestTrue(TEXT("A long hitch doesn't spin the view"), FTNWKInputMath::StickToDegrees(FVector2D(1.0, 0.0), Tuning, 2.0f).X <= 18.01);

    TestTrue(TEXT("Inside the dead zone is nothing"), FTNWKInputMath::ShapeStick(FVector2D(0.1, 0.1), 0.15f, 0.95f, 1.0f).IsZero());
    TestTrue(TEXT("Output starts from zero at the edge"), FTNWKInputMath::ShapeStick(FVector2D(0.16, 0.0), 0.15f, 0.95f, 1.0f).Size() < 0.02);
    TestEqual(TEXT("Full deflection reaches one"), FTNWKInputMath::ShapeStick(FVector2D(0.0, 0.96), 0.15f, 0.95f, 1.7f).Y, 1.0, 0.0001);
    const FVector2D Curved = FTNWKInputMath::ShapeStick(FVector2D(0.6, 0.3), 0.12f, 0.95f, 1.7f);
    TestEqual(TEXT("The curve keeps the direction"), Curved.X / Curved.Y, 2.0, 0.0001);

    TestEqual(TEXT("Diagonal keys are no faster"), FTNWKInputMath::KeysToMove(true, false, false, true).Size(), 1.0, 0.0001);
    TestTrue(TEXT("Opposite keys cancel"), FTNWKInputMath::KeysToMove(true, true, false, false).IsZero());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKInputButtonsTest, "TNWK.Input.HoldAndToggle", TNWKInputLayerTests::Flags)

bool FTNWKInputButtonsTest::RunTest(const FString& Parameters)
{
    using namespace TNWKInputLayerTests;
    using EAction = ETNWKInputAction;
    FTNWKInputTuning Tuning;
    FTNWKInputButtonTracker Tracker;

    TestTrue(TEXT("Hold: down on press"), Step(Tracker, EAction::Primary, Kbm, true, Tuning).bPressed);
    FTNWKButtonState State = Step(Tracker, EAction::Primary, Kbm, true, Tuning);
    TestTrue(TEXT("Hold: one press only"), State.bDown && !State.bPressed);
    State = Step(Tracker, EAction::Primary, Kbm, false, Tuning);
    TestTrue(TEXT("Hold: up on release"), State.bReleased && !State.bDown);

    Tuning.SetHoldMode(EAction::Primary, Kbm, ETNWKHoldMode::Toggle);
    Step(Tracker, EAction::Primary, Kbm, true, Tuning);
    State = Step(Tracker, EAction::Primary, Kbm, false, Tuning);
    TestTrue(TEXT("Toggle: stays on after release"), State.bDown && !State.bReleased);
    State = Step(Tracker, EAction::Primary, Kbm, true, Tuning);
    TestTrue(TEXT("Toggle: the next press ends it and is not a new press"), State.bReleased && !State.bPressed && !State.bDown);
    Step(Tracker, EAction::Primary, Kbm, false, Tuning);
    Step(Tracker, EAction::Primary, Kbm, true, Tuning);
    Tracker.ReleaseToggle(EAction::Primary);
    TestTrue(TEXT("Toggle: a finished action can let go"), Step(Tracker, EAction::Primary, Kbm, true, Tuning).bReleased);

    // The controller's run is a toggle by default. It survives a change of direction, not a stop.
    Step(Tracker, EAction::Run, Pad, true, Tuning);
    TestTrue(TEXT("Run survives a short gap"), Step(Tracker, EAction::Run, Pad, false, Tuning, 0.1f).bDown);
    TestFalse(TEXT("Run ends when standing"), Step(Tracker, EAction::Run, Pad, false, Tuning, 0.5f).bDown);

    // The Escape that closes a menu must not open it again.
    Tracker.IgnoreUntilReleased(EAction::Pause, Kbm);
    TestFalse(TEXT("A key held across a menu does nothing"), Step(Tracker, EAction::Pause, Kbm, true, Tuning).bPressed);
    Step(Tracker, EAction::Pause, Kbm, false, Tuning);
    Tracker.StopIgnoring(EAction::Pause, Kbm);
    TestTrue(TEXT("Pressed again, it works"), Step(Tracker, EAction::Pause, Kbm, true, Tuning).bPressed);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKInputDeviceTest, "TNWK.Input.DeviceSwitch", TNWKInputLayerTests::Flags)

bool FTNWKInputDeviceTest::RunTest(const FString& Parameters)
{
    constexpr float DeadZone = 0.15f;
    FTNWKInputDeviceTracker Tracker;
    TestTrue(TEXT("A controller button switches at once"), Tracker.NoteKey(EKeys::Gamepad_FaceButton_Bottom));
    TestTrue(TEXT("To the controller"), Tracker.GetDevice() == ETNWKInputDevice::DualShock4);
    TestFalse(TEXT("A second press is no change"), Tracker.NoteKey(EKeys::Gamepad_FaceButton_Right));

    TestFalse(TEXT("A nudge is ignored"), Tracker.NoteMouseMove(FVector2D(2.0, 0.0), 10.00));
    TestFalse(TEXT("Slow nudges don't add up"), Tracker.NoteMouseMove(FVector2D(2.0, 0.0), 10.20));
    TestFalse(TEXT("Three counts in a window"), Tracker.NoteMouseMove(FVector2D(1.0, 0.0), 10.22));
    TestTrue(TEXT("Real movement switches"), Tracker.NoteMouseMove(FVector2D(3.0, 0.0), 10.24));

    TestFalse(TEXT("Stick movement in the dead zone"), Tracker.NoteStickAxis(EKeys::Gamepad_LeftX, 0.14f, DeadZone));
    TestFalse(TEXT("The stick's button echo"), Tracker.NoteKey(EKeys::Gamepad_LeftStick_Right));
    TestTrue(TEXT("A real push"), Tracker.NoteStickAxis(EKeys::Gamepad_LeftX, 0.8f, DeadZone));

    TestTrue(TEXT("A key while the stick is held"), Tracker.NoteKey(EKeys::W));
    TestFalse(TEXT("The held stick doesn't take it back"), Tracker.NoteStickAxis(EKeys::Gamepad_LeftX, 0.82f, DeadZone));
    TestFalse(TEXT("Letting go doesn't either"), Tracker.NoteStickAxis(EKeys::Gamepad_LeftX, 0.0f, DeadZone));
    TestTrue(TEXT("A new push does"), Tracker.NoteStickAxis(EKeys::Gamepad_LeftX, 0.8f, DeadZone));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKInputGlyphTest, "TNWK.Input.Glyphs", TNWKInputLayerTests::Flags)

bool FTNWKInputGlyphTest::RunTest(const FString& Parameters)
{
    TestEqual(TEXT("Cross"), FTNWKInputGlyphs::Find(EKeys::Gamepad_FaceButton_Bottom, ETNWKGlyphStyle::DualShock4).GlyphId, FName(TEXT("DS4.Cross")));
    TestEqual(TEXT("A neutral pad"), FTNWKInputGlyphs::Find(EKeys::Gamepad_FaceButton_Bottom, ETNWKGlyphStyle::GenericPad).GlyphId, FName(TEXT("Pad.FaceBottom")));
    const FTNWKInputGlyph Letter = FTNWKInputGlyphs::Find(EKeys::E, ETNWKGlyphStyle::DualShock4);
    TestTrue(TEXT("A letter is a drawn key cap"), Letter.bKeyCap && Letter.GlyphId == FName(TEXT("Key.E")) && !Letter.Label.IsEmpty());
    TestFalse(TEXT("A mouse button has its own picture"), FTNWKInputGlyphs::Find(EKeys::RightMouseButton, ETNWKGlyphStyle::DualShock4).bKeyCap);
    TestFalse(TEXT("No key, no symbol"), FTNWKInputGlyphs::Find(FKey(), ETNWKGlyphStyle::DualShock4).IsValid());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKInputContextSetTest, "TNWK.Input.MappingContexts", TNWKInputLayerTests::Flags)

bool FTNWKInputContextSetTest::RunTest(const FString& Parameters)
{
    using namespace TNWKInputLayerTests;
    using EContext = ETNWKInputContext;
    using EAction = ETNWKInputAction;
    const TStrongObjectPtr<UTNWKInputContextSet> Set(NewObject<UTNWKInputContextSet>(GetTransientPackage()));
    FTNWKInputBindingSet Bindings;

    const auto HasMapping = [&Set](EContext Context, EAction Action, ETNWKInputFamily Family, const FKey& Key)
    {
        bool bFound = false;
        Set->GetMappingContext(Context)->ForEachKeyMapping([&](const FEnhancedActionKeyMapping& Mapping)
        {
            bFound |= Mapping.Action == Set->GetAction(Action, Family) && Mapping.Key == Key;
        });
        return bFound;
    };

    Set->Build(Bindings, false);
    TestTrue(TEXT("Look reads the mouse"), HasMapping(EContext::Shared, EAction::Look, Kbm, EKeys::Mouse2D));
    TestTrue(TEXT("Look is a 2D value"), Set->GetAction(EAction::Look, Kbm)->ValueType == EInputActionValueType::Axis2D);
    TestTrue(TEXT("Both default keys are mapped"), HasMapping(EContext::Shared, EAction::MoveForward, Kbm, EKeys::W)
        && HasMapping(EContext::Shared, EAction::MoveForward, Kbm, EKeys::Up));
    TestTrue(TEXT("Each device has its own action"), HasMapping(EContext::OnFoot, EAction::Primary, Pad, EKeys::Gamepad_FaceButton_Bottom)
        && !HasMapping(EContext::OnFoot, EAction::Primary, Kbm, EKeys::Gamepad_FaceButton_Bottom));

    FTNWKInputBindingSet Paused;
    Paused.RebindInGameplay(EAction::Pause, Kbm, 0, EKeys::P, ETNWKConflictPolicy::Refuse);
    Set->Build(Paused, false);
    TestTrue(TEXT("Escape pauses even when Pause has moved"), HasMapping(EContext::Shared, EAction::Pause, Kbm, EKeys::P) && HasMapping(EContext::Shared, EAction::Pause, Kbm, EKeys::Escape));
    Set->Build(Bindings, false);

    const UInputMappingContext* Before = Set->GetMappingContext(EContext::OnFoot);
    Bindings.RebindInGameplay(EAction::Primary, Kbm, 0, EKeys::B, ETNWKConflictPolicy::Refuse);
    Set->Build(Bindings, true);
    TestTrue(TEXT("A rebind refills the same context"), Set->GetMappingContext(EContext::OnFoot) == Before
        && HasMapping(EContext::OnFoot, EAction::Primary, Kbm, EKeys::B) && !HasMapping(EContext::OnFoot, EAction::Primary, Kbm, EKeys::E));
    TestTrue(TEXT("Swapped sticks"), HasMapping(EContext::Shared, EAction::Move, Pad, EKeys::Gamepad_Right2D)
        && HasMapping(EContext::Shared, EAction::Look, Pad, EKeys::Gamepad_Left2D));
    return true;
}
#endif
