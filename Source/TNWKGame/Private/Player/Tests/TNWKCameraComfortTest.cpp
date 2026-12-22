#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Player/TNWKCameraComfortSettings.h"
#include "Player/TNWKCameraProfile.h"
#include "Player/TNWKCameraRig.h"
#include "Player/TNWKCameraShakeGate.h"
#include "Player/TNWKGameplayCameraComponent.h"
#include "Player/TNWKMountStub.h"

namespace TNWKComfortTest
{
    constexpr float Dt = 1.0f / 30.0f;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTNWKCameraComfortTest,
    "TNWK.Camera.Comfort",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FTNWKCameraComfortTest::RunTest(const FString& Parameters)
{
    using namespace TNWKComfortTest;
    auto NoHit = [](const FVector&, const FVector&, float, float&) -> bool { return false; };

    // Ranges.
    FTNWKCameraComfort Comfort;
    Comfort.HorizontalFOV = 50.0f;
    Comfort.Sanitise();
    TestNearlyEqual(TEXT("FOV clamps up to 70"), Comfort.HorizontalFOV, 70.0f);
    Comfort.HorizontalFOV = 130.0f;
    Comfort.Sanitise();
    TestNearlyEqual(TEXT("FOV clamps down to 100"), Comfort.HorizontalFOV, 100.0f);
    TestNearlyEqual(TEXT("Default FOV is 80"), FTNWKCameraComfort().HorizontalFOV, 80.0f);

    // Shake off means zero amplitude in the log (criterion 3).
    FTNWKCameraComfort ShakeOff;
    ShakeOff.ShakeMode = ETNWKCameraShakeMode::Off;
    FTNWKShakeLog Log;
    for (int32 Index = 0; Index < 100; ++Index)
    {
        Log.Record(UTNWKCameraShakeGate::ComputeScale(ShakeOff, 1.0f + Index * 0.1f));
    }
    TestEqual(TEXT("Every request logged"), Log.Requests, 100);
    TestEqual(TEXT("No shake played"), Log.Played, 0);
    TestNearlyEqual(TEXT("Zero total amplitude"), Log.TotalAmplitude, 0.0f);
    FTNWKCameraComfort Half;
    Half.ShakeScale = 0.5f;
    TestNearlyEqual(TEXT("Scaled shake"), UTNWKCameraShakeGate::ComputeScale(Half, 2.0f), 1.0f);

    // Invert per device; not applied twice when the source already inverted.
    FTNWKPlayerInputFrame Frame;
    Frame.LookGamepadDegrees = FVector2D(2.0, 3.0);
    Frame.LookMouseDegrees = FVector2D(5.0, 7.0);
    FTNWKCameraComfort Invert;
    Invert.bInvertYGamepad = true;
    Invert.bInvertXMouse = true;
    const FVector2D Look = UTNWKGameplayCameraComponent::ApplyComfortInvert(Invert, Frame);
    TestTrue(TEXT("Gamepad Y and mouse X inverted"), Look.Equals(FVector2D(2.0 - 5.0, -3.0 + 7.0)));
    Frame.bInvertAlreadyApplied = true;
    TestTrue(TEXT("No double invert"), UTNWKGameplayCameraComponent::ApplyComfortInvert(Invert, Frame).Equals(FVector2D(7.0, 10.0)));

    // FOV and distance apply within one frame.
    const FTNWKCameraProfileData OnFoot = TNWKCameraDefaults::MakeDefault(ETNWKPlayableCharacter::Amos, ETNWKCameraMode::OnFoot);
    FTNWKCameraRig Rig;
    FTNWKCameraRigSettings Settings;
    FTNWKCameraRigInput Input;
    Input.TargetPivot = FVector(0.0, 0.0, 90.0);
    Rig.Reset(OnFoot, Input.TargetPivot, 0.0f, 0.0f);
    Rig.Update(Dt, Input, Settings, NoHit);
    Settings.HorizontalFOV = 95.0f;
    TestNearlyEqual(TEXT("FOV applies the next frame"), Rig.Update(Dt, Input, Settings, NoHit).FieldOfView, 95.0f + OnFoot.FOVOffset);
    Settings.DistanceScale = 1.2f;
    Rig.Update(Dt, Input, Settings, NoHit);
    TestNearlyEqual(TEXT("Far distance applies the next frame"), Rig.GetDebug().CurrentArm, OnFoot.BoomLength * 1.2f, 0.01f);
    Settings.DistanceScale = 0.85f;
    Rig.Update(Dt, Input, Settings, NoHit);
    TestNearlyEqual(TEXT("Near distance applies the next frame"), Rig.GetDebug().CurrentArm, OnFoot.BoomLength * 0.85f, 0.01f);

    // Auto-recentre off: the camera never turns without look input (criterion 5).
    Settings = FTNWKCameraRigSettings();
    Settings.bAutoRecentre = false;
    Input.TargetYaw = 90.0f;
    Input.TargetSpeed = 300.0f;
    Rig.Reset(OnFoot, Input.TargetPivot, 0.0f, 0.0f);
    for (int32 Step = 0; Step < 150; ++Step)
    {
        Rig.Update(Dt, Input, Settings, NoHit);
    }
    TestNearlyEqual(TEXT("No turn without look input"), Rig.GetViewYaw(), 0.0f, 1.0e-4f);

    // Auto-recentre on: drifts to the facing after the delay, and yields to look input.
    Settings.bAutoRecentre = true;
    Rig.Reset(OnFoot, Input.TargetPivot, 0.0f, 0.0f);
    const int32 Frames = FMath::CeilToInt((Settings.RecentreDelay + Settings.AutoRecentreTimeConstant * 3.2f) / Dt);
    for (int32 Step = 0; Step < Frames; ++Step)
    {
        Rig.Update(Dt, Input, Settings, NoHit);
    }
    TestTrue(FString::Printf(TEXT("Recentred within 5%% (yaw %.2f)"), Rig.GetViewYaw()), FMath::Abs(FMath::FindDeltaAngleDegrees(Rig.GetViewYaw(), 90.0f)) <= 4.5f);
    Input.TargetYaw = -90.0f;
    for (int32 Step = 0; Step < 60; ++Step)
    {
        Rig.Update(Dt, Input, Settings, NoHit);
    }
    const float Before = Rig.GetViewYaw();
    Rig.AddLook(FVector2D(1.0, 0.0));
    Rig.Update(Dt, Input, Settings, NoHit);
    TestNearlyEqual(TEXT("Look input wins over recentre that frame"), Rig.GetViewYaw(), static_cast<float>(FRotator::NormalizeAxis(Before + 1.0f)), 1.0e-3f);

    // Settings apply the same frame and read back (persistence goes through SaveConfig; not written here).
    UTNWKCameraComfortSettings* Store = UTNWKCameraComfortSettings::Get();
    const FTNWKCameraComfort Original = Store->GetComfort();
    FTNWKCameraComfort Changed = Original;
    Changed.HorizontalFOV = 92.0f;
    Changed.bAutoRecentre = !Original.bAutoRecentre;
    Changed.ShakeMode = ETNWKCameraShakeMode::Off;
    Store->SetComfort(Changed, false);
    TestTrue(TEXT("Comfort reads back at once"), Store->GetComfort() == Changed);
    Store->SetComfort(Original, false);

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTNWKCameraHandoffViewTest,
    "TNWK.Camera.HandoffView",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FTNWKCameraHandoffViewTest::RunTest(const FString& Parameters)
{
    using namespace TNWKComfortTest;
    auto NoHit = [](const FVector&, const FVector&, float, float&) -> bool { return false; };

    const FTNWKCameraProfileData OnFoot = TNWKCameraDefaults::MakeDefault(ETNWKPlayableCharacter::Amos, ETNWKCameraMode::OnFoot);
    FTNWKCameraRig Rig;
    const FTNWKCameraRigSettings Settings;
    FTNWKCameraRigInput Input;
    Input.TargetPivot = FVector(100.0, 50.0, 90.0);
    Rig.Reset(OnFoot, Input.TargetPivot, 20.0f, -10.0f);
    for (int32 Step = 0; Step < 10; ++Step)
    {
        Rig.Update(Dt, Input, Settings, NoHit);
    }

    // The supper scene's final view (P01 test T7), with a roll the gameplay camera must drop.
    FTNWKCameraView SceneView;
    SceneView.Location = FVector(-80.0, 220.0, 170.0);
    SceneView.Rotation = FRotator(-12.0, -55.0, 10.0);
    SceneView.FieldOfView = 72.0f;
    FTNWKCameraView Expected = SceneView;
    Expected.Rotation.Roll = 0.0;

    Rig.ResetToView(SceneView, 0.8f);
    const FTNWKCameraView First = Rig.Update(Dt, Input, Settings, NoHit);
    float Distance = 0.0f;
    float Angle = 0.0f;
    FTNWKCameraView::Difference(First, Expected, Distance, Angle);
    TestTrue(FString::Printf(TEXT("Resume within 0.05 m (%.3f cm)"), Distance), Distance <= 5.0f);
    TestTrue(FString::Printf(TEXT("Resume within 1 degree (%.3f)"), Angle), Angle <= 1.0f);
    TestNearlyEqual(TEXT("Resume FOV"), First.FieldOfView, SceneView.FieldOfView, 0.01f);
    TestEqual(TEXT("Roll dropped"), First.Rotation.Roll, 0.0);
    TestNearlyEqual(TEXT("Player look faces the scene's yaw"), Rig.GetViewYaw(), -55.0f, 1.0e-3f);

    FTNWKCameraView Previous = First;
    float LargestJump = 0.0f;
    for (int32 Step = 0; Step < 40; ++Step)
    {
        const FTNWKCameraView View = Rig.Update(Dt, Input, Settings, NoHit);
        float Jump = 0.0f;
        float Turn = 0.0f;
        FTNWKCameraView::Difference(Previous, View, Jump, Turn);
        LargestJump = FMath::Max(LargestJump, Jump);
        Previous = View;
    }
    TestTrue(FString::Printf(TEXT("Blend back never jumps 0.5 m (%.2f cm)"), LargestJump), LargestJump <= 50.0f);
    TestFalse(TEXT("Blend back finished"), Rig.IsViewBlending());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTNWKCameraMountedTest,
    "TNWK.Camera.Mounted",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FTNWKCameraMountedTest::RunTest(const FString& Parameters)
{
    using namespace TNWKComfortTest;
    auto NoHit = [](const FVector&, const FVector&, float, float&) -> bool { return false; };

    const FTNWKCameraProfileData Mounted = TNWKCameraDefaults::MakeDefault(ETNWKPlayableCharacter::Amos, ETNWKCameraMode::Mounted);
    const ETNWKMountStubGait Gaits[] = { ETNWKMountStubGait::Walk, ETNWKMountStubGait::Trot, ETNWKMountStubGait::Canter, ETNWKMountStubGait::Gallop };

    for (const ETNWKMountStubGait Gait : Gaits)
    {
        const float Speed = ATNWKMountStub::GetGaitSpeed(Gait);
        TestTrue(TEXT("Stub speed within 1.7 to 13 m/s"), Speed >= 170.0f && Speed <= 1300.0f);

        // Head bob off: the caller leaves the bob out of the pivot, exactly as the component does.
        FTNWKCameraRig Rig;
        FTNWKCameraRigSettings Settings;
        Settings.bAutoRecentre = false;
        FTNWKCameraRigInput Input;
        Input.TargetSpeed = Speed;
        Rig.Reset(Mounted, FVector(0.0, 0.0, 160.0), 0.0f, -8.0f);
        float MinPitch = 1000.0f;
        float MaxPitch = -1000.0f;
        float Time = 0.0f;
        for (int32 Step = 0; Step < 180; ++Step)
        {
            Time += Dt;
            Input.TargetPivot = FVector(Speed * Time, 0.0, 160.0);
            Input.TargetYaw = 30.0f * Time; // The mount turns; the camera must not, with recentre off.
            const FTNWKCameraView& View = Rig.Update(Dt, Input, Settings, NoHit);
            MinPitch = FMath::Min(MinPitch, static_cast<float>(View.Rotation.Pitch));
            MaxPitch = FMath::Max(MaxPitch, static_cast<float>(View.Rotation.Pitch));
        }
        TestTrue(TEXT("Horizon pitch varies at most 1 degree"), MaxPitch - MinPitch <= 1.0f);
        TestNearlyEqual(TEXT("No turn without look input while the mount turns"), Rig.GetViewYaw(), 0.0f, 1.0e-4f);

        // Head bob on: the stub's bob reaches the pivot (sanity check that the option does something).
        float MinBob = 1000.0f;
        float MaxBob = -1000.0f;
        for (int32 Step = 0; Step < 60; ++Step)
        {
            const float Bob = ATNWKMountStub::ComputeBob(Gait, Step * Dt);
            MinBob = FMath::Min(MinBob, Bob);
            MaxBob = FMath::Max(MaxBob, Bob);
        }
        TestTrue(TEXT("Gait has bob to remove"), MaxBob - MinBob > 0.5f);
    }
    return true;
}

#endif
