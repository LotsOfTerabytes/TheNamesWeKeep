#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Player/TNWKCameraProfile.h"
#include "Player/TNWKCameraRig.h"
#include "TNWKCameraTestGeometry.h"

namespace TNWKCollisionTest
{
    constexpr float Dt = 1.0f / 30.0f;

    /** A grey-box of the reading-room doorway: an 86 cm (34 in) passage, walls 20 cm thick, a back wall, a floor. */
    FTNWKTestGeometry MakeDoorway()
    {
        FTNWKTestGeometry Geo;
        const double HalfGap = 43.0;
        Geo.Boxes.Add(FBox(FVector(-260.0, HalfGap, -10.0), FVector(400.0, HalfGap + 20.0, 300.0)));   // Right jamb and wall.
        Geo.Boxes.Add(FBox(FVector(-260.0, -HalfGap - 20.0, -10.0), FVector(400.0, -HalfGap, 300.0))); // Left jamb and wall.
        Geo.Boxes.Add(FBox(FVector(-280.0, -200.0, -10.0), FVector(-260.0, 200.0, 300.0)));            // Back wall.
        Geo.Boxes.Add(FBox(FVector(-600.0, -600.0, -30.0), FVector(600.0, 600.0, -10.0)));            // Floor.
        return Geo;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTNWKCameraCollisionSweepTest,
    "TNWK.Camera.CollisionSweep",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FTNWKCameraCollisionSweepTest::RunTest(const FString& Parameters)
{
    using namespace TNWKCollisionTest;

    const FTNWKCameraRigSettings Settings;
    const float MinClearance = Settings.ProbeRadius - 0.5f;

    // 1. Criterion 2: 1,000 poses turning a full circle and pitching in the doorway during a carry.
    {
        FTNWKTestGeometry Geo = MakeDoorway();
        auto Sweep = [&Geo](const FVector& S, const FVector& E, float R, float& F) { return Geo.Sweep(S, E, R, F); };

        const FTNWKCameraProfileData Carry = TNWKCameraDefaults::MakeDefault(ETNWKPlayableCharacter::Amos, ETNWKCameraMode::Carry);
        FTNWKCameraRig Rig;
        FTNWKCameraRigInput Input;
        Input.TargetPivot = FVector(-150.0, 0.0, 90.0); // Where the walk below starts, so pose 0 is not a teleport.
        Input.PartnerSide = 0.0f;
        Rig.Reset(Carry, Input.TargetPivot, 0.0f, Carry.DefaultPitch);

        FTNWKCameraView Previous = Rig.Update(Dt, Input, Settings, Sweep);
        float WorstClearance = TNumericLimits<float>::Max();
        float LargestJump = 0.0f;
        float LargestTurn = 0.0f;
        FString JumpDetail;
        FTNWKCameraRigDebug Before = Rig.GetDebug();
        for (int32 Pose = 0; Pose < 1000; ++Pose)
        {
            // 0.36 degrees of yaw per frame, with a slow pitch sweep; the character edges forward through the door.
            const float PitchWave = 0.3f * FMath::Sin(Pose * 0.02f);
            Rig.AddLook(FVector2D(0.36, PitchWave));
            Input.TargetPivot.X = -150.0 + 300.0 * (Pose / 999.0);
            const FTNWKCameraView View = Rig.Update(Dt, Input, Settings, Sweep);

            WorstClearance = FMath::Min(WorstClearance, Geo.Clearance(View.Location));
            float Jump = 0.0f;
            float Turn = 0.0f;
            FTNWKCameraView::Difference(Previous, View, Jump, Turn);
            const FTNWKCameraRigDebug& After = Rig.GetDebug();
            if (Jump > LargestJump)
            {
                LargestJump = Jump;
                JumpDetail = FString::Printf(TEXT("pose %d yaw %.1f pivot x %.0f, arm %.1f to %.1f, hard %.1f to %.1f, soft %.1f to %.1f, shoulder %s to %s"),
                    Pose, View.Rotation.Yaw, Input.TargetPivot.X, Before.CurrentArm, After.CurrentArm, Before.HardArm, After.HardArm,
                    Before.SoftArm, After.SoftArm, *Before.ShoulderPoint.ToCompactString(), *After.ShoulderPoint.ToCompactString());
            }
            Before = After;
            LargestTurn = FMath::Max(LargestTurn, Turn);
            Previous = View;
        }
        TestTrue(FString::Printf(TEXT("Lens never closer than the probe radius to collision (worst %.2f cm)"), WorstClearance), WorstClearance >= MinClearance);
        TestTrue(FString::Printf(TEXT("No jump above 50 cm between frames (largest %.2f cm: %s)"), LargestJump, *JumpDetail), LargestJump <= 50.0f);
        TestTrue(FString::Printf(TEXT("No turn above 15 degrees between frames (largest %.2f)"), LargestTurn), LargestTurn <= 15.0f);
    }

    // 2. A wall behind pulls the camera in at once; when it goes, the camera recovers at a limited rate.
    {
        FTNWKTestGeometry Geo;
        Geo.Boxes.Add(FBox(FVector(-170.0, -300.0, -100.0), FVector(-150.0, 300.0, 400.0)));
        auto Sweep = [&Geo](const FVector& S, const FVector& E, float R, float& F) { return Geo.Sweep(S, E, R, F); };

        const FTNWKCameraProfileData OnFoot = TNWKCameraDefaults::MakeDefault(ETNWKPlayableCharacter::Amos, ETNWKCameraMode::OnFoot);
        FTNWKCameraRig Rig;
        FTNWKCameraRigInput Input;
        Input.TargetPivot = FVector(0.0, 0.0, 90.0);
        Rig.Reset(OnFoot, Input.TargetPivot, 0.0f, 0.0f);
        const FTNWKCameraView& Pulled = Rig.Update(Dt, Input, Settings, Sweep);
        TestTrue(TEXT("Main sweep hit the wall"), Rig.GetDebug().bMainHit);
        TestTrue(TEXT("Arm shorter than desired"), Rig.GetDebug().CurrentArm < Rig.GetDebug().DesiredArm - 100.0f);
        TestTrue(TEXT("Lens clear of the wall"), Geo.Clearance(Pulled.Location) >= MinClearance);

        Geo.Boxes.Reset();
        float LastArm = Rig.GetDebug().CurrentArm;
        float LargestGrowth = 0.0f;
        for (int32 Frame = 0; Frame < 90; ++Frame)
        {
            Rig.Update(Dt, Input, Settings, Sweep);
            LargestGrowth = FMath::Max(LargestGrowth, Rig.GetDebug().CurrentArm - LastArm);
            LastArm = Rig.GetDebug().CurrentArm;
        }
        TestTrue(TEXT("Recovery is rate limited"), LargestGrowth <= Settings.RecoverSpeed * Dt + 0.01f);
        TestNearlyEqual(TEXT("Recovered to full boom"), Rig.GetDebug().CurrentArm, Rig.GetDebug().DesiredArm, 0.5f);
    }

    // 3. Whiskers predict: a wall off to one side behind starts a soft pull-in before the boom touches it.
    {
        FTNWKTestGeometry Geo;
        // A pillar behind and to the right: the boom (straight back) misses it; the 16-degree whisker does not.
        Geo.Boxes.Add(FBox(FVector(-260.0, 60.0, -100.0), FVector(-220.0, 120.0, 400.0)));
        auto Sweep = [&Geo](const FVector& S, const FVector& E, float R, float& F) { return Geo.Sweep(S, E, R, F); };

        FTNWKCameraProfileData Centred = TNWKCameraDefaults::MakeDefault(ETNWKPlayableCharacter::Amos, ETNWKCameraMode::OnFoot);
        Centred.ShoulderOffset = 0.0f;
        Centred.HeightOffset = 0.0f;
        FTNWKCameraRig Rig;
        FTNWKCameraRigInput Input;
        Input.TargetPivot = FVector(0.0, 0.0, 90.0);
        Rig.Reset(Centred, Input.TargetPivot, 0.0f, 0.0f);
        Rig.Update(Dt, Input, Settings, Sweep);
        float LastArm = Rig.GetDebug().CurrentArm;
        for (int32 Frame = 0; Frame < 10; ++Frame)
        {
            Rig.Update(Dt, Input, Settings, Sweep);
            const float Arm = Rig.GetDebug().CurrentArm;
            TestTrue(TEXT("Soft pull-in is rate limited"), LastArm - Arm <= Settings.PullInSpeed * Dt + 0.01f);
            LastArm = Arm;
        }
        TestFalse(TEXT("Main sweep is clear"), Rig.GetDebug().bMainHit);
        TestTrue(TEXT("A whisker sees the pillar"), Rig.GetDebug().bWhiskerHit);
        TestTrue(TEXT("The camera has started to come in"), Rig.GetDebug().CurrentArm < Rig.GetDebug().DesiredArm - 1.0f);
    }

    // 4. The shoulder point itself is swept: a wall at the shoulder keeps the lens out of it.
    {
        FTNWKTestGeometry Geo;
        Geo.Boxes.Add(FBox(FVector(-400.0, 30.0, -100.0), FVector(400.0, 60.0, 400.0)));
        auto Sweep = [&Geo](const FVector& S, const FVector& E, float R, float& F) { return Geo.Sweep(S, E, R, F); };

        const FTNWKCameraProfileData Aim = TNWKCameraDefaults::MakeDefault(ETNWKPlayableCharacter::Amos, ETNWKCameraMode::Aim);
        FTNWKCameraRig Rig;
        FTNWKCameraRigInput Input;
        Input.TargetPivot = FVector(0.0, 0.0, 90.0);
        Rig.Reset(Aim, Input.TargetPivot, 0.0f, 0.0f);
        const FTNWKCameraView& View = Rig.Update(Dt, Input, Settings, Sweep);
        TestTrue(TEXT("Shoulder sweep hit"), Rig.GetDebug().bShoulderHit);
        TestTrue(TEXT("Lens clear of the shoulder wall"), Geo.Clearance(View.Location) >= MinClearance);
    }

    return true;
}

#endif
