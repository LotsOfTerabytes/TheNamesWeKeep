#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Player/TNWKCameraProfile.h"
#include "Player/TNWKCameraRig.h"
#include "Player/TNWKGameplayCameraComponent.h"

namespace TNWKProfileBlendTest
{
    constexpr float Dt = 1.0f / 30.0f;

    uint32 Bit(ETNWKCameraMode Mode)
    {
        return 1u << static_cast<uint32>(Mode);
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
    FTNWKCameraProfileBlendTest,
    "TNWK.Camera.ProfileBlend",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FTNWKCameraProfileBlendTest::RunTest(const FString& Parameters)
{
    using namespace TNWKProfileBlendTest;
    auto NoHit = [](const FVector&, const FVector&, float, float&) -> bool { return false; };

    const FTNWKCameraProfileData OnFoot = TNWKCameraDefaults::MakeDefault(ETNWKPlayableCharacter::Amos, ETNWKCameraMode::OnFoot);
    const FTNWKCameraProfileData Aim = TNWKCameraDefaults::MakeDefault(ETNWKPlayableCharacter::Amos, ETNWKCameraMode::Aim);
    const FTNWKCameraProfileData Interior = TNWKCameraDefaults::MakeDefault(ETNWKPlayableCharacter::Amos, ETNWKCameraMode::Interior);
    const FTNWKCameraProfileData Carry = TNWKCameraDefaults::MakeDefault(ETNWKPlayableCharacter::Amos, ETNWKCameraMode::Carry);

    // Lerp endpoints and midpoint.
    TestTrue(TEXT("Lerp at 0 is the source"), FTNWKCameraProfileData::MaxDifference(FTNWKCameraProfileData::Lerp(OnFoot, Aim, 0.0f), OnFoot) < 1.0e-4f);
    TestTrue(TEXT("Lerp at 1 is the target"), FTNWKCameraProfileData::MaxDifference(FTNWKCameraProfileData::Lerp(OnFoot, Aim, 1.0f), Aim) < 1.0e-4f);
    const FTNWKCameraProfileData Mid = FTNWKCameraProfileData::Lerp(OnFoot, Aim, 0.5f);
    TestNearlyEqual(TEXT("Midpoint boom"), Mid.BoomLength, 0.5f * (OnFoot.BoomLength + Aim.BoomLength), 1.0e-3f);

    // Nell's proposal: 4 degrees wider and 30 cm farther back on foot.
    const FTNWKCameraProfileData Nell = TNWKCameraDefaults::MakeDefault(ETNWKPlayableCharacter::Nell, ETNWKCameraMode::OnFoot);
    TestNearlyEqual(TEXT("Nell FOV offset"), Nell.FOVOffset - OnFoot.FOVOffset, 4.0f, 1.0e-4f);
    TestNearlyEqual(TEXT("Nell boom"), Nell.BoomLength - OnFoot.BoomLength, 30.0f, 1.0e-4f);

    // Criterion 4: the aim profile is reached within 0.25 s.
    FTNWKCameraRig Rig;
    FTNWKCameraRigSettings Settings;
    FTNWKCameraRigInput Input;
    Input.TargetPivot = FVector(0.0, 0.0, 90.0);
    Rig.Reset(OnFoot, Input.TargetPivot, 0.0f, OnFoot.DefaultPitch);
    Rig.Update(Dt, Input, Settings, NoHit);
    Rig.SetTargetProfile(Aim, Aim.BlendInTime);
    float Elapsed = 0.0f;
    while (Elapsed < 0.25f - KINDA_SMALL_NUMBER)
    {
        Rig.Update(Dt, Input, Settings, NoHit);
        Elapsed += Dt;
    }
    TestTrue(TEXT("Aim profile reached within 0.25 s"), FTNWKCameraProfileData::MaxDifference(Rig.GetBlendedProfile(), Aim) < 1.0e-3f);
    TestNearlyEqual(TEXT("Aim FOV is comfort plus offset"), Rig.GetLastView().FieldOfView, Settings.HorizontalFOV + Aim.FOVOffset, 1.0e-3f);

    // An interrupted blend is continuous: Interior, then Carry before Interior completes.
    Rig.Reset(OnFoot, Input.TargetPivot, 0.0f, OnFoot.DefaultPitch);
    Rig.Update(Dt, Input, Settings, NoHit);
    Rig.SetTargetProfile(Interior, Interior.BlendInTime);
    float LastBoom = Rig.GetBlendedProfile().BoomLength;
    float LargestStep = 0.0f;
    for (int32 Frame = 0; Frame < 60; ++Frame)
    {
        if (Frame == 6)
        {
            Rig.SetTargetProfile(Carry, Carry.BlendInTime);
        }
        Rig.Update(Dt, Input, Settings, NoHit);
        const float Boom = Rig.GetBlendedProfile().BoomLength;
        LargestStep = FMath::Max(LargestStep, FMath::Abs(Boom - LastBoom));
        LastBoom = Boom;
    }
    TestTrue(TEXT("No boom step above 40 cm in one frame across an interrupted blend"), LargestStep <= 40.0f);
    TestTrue(TEXT("Carry reached"), FTNWKCameraProfileData::MaxDifference(Rig.GetBlendedProfile(), Carry) < 1.0e-3f);

    // Criterion 3: roll is 0 in every profile.
    for (int32 Index = 0; Index < TNWKCameraModeCount; ++Index)
    {
        for (const ETNWKPlayableCharacter Who : { ETNWKPlayableCharacter::Amos, ETNWKPlayableCharacter::Nell })
        {
            const FTNWKCameraProfileData Profile = TNWKCameraDefaults::MakeDefault(Who, static_cast<ETNWKCameraMode>(Index));
            Rig.Reset(Profile, Input.TargetPivot, 37.0f, 12.0f);
            Rig.AddLook(FVector2D(25.0, -8.0));
            const FTNWKCameraView& View = Rig.Update(Dt, Input, Settings, NoHit);
            TestEqual(FString::Printf(TEXT("Roll is zero in mode %d"), Index), View.Rotation.Roll, 0.0);
        }
    }

    // Memory profile: a level boom keeps the camera at the pivot's height whatever the pitch (CIN-06).
    const FTNWKCameraProfileData Memory = TNWKCameraDefaults::MakeDefault(ETNWKPlayableCharacter::Amos, ETNWKCameraMode::Memory1891);
    Rig.Reset(Memory, Input.TargetPivot, 0.0f, 0.0f);
    const double LevelZ = Rig.Update(Dt, Input, Settings, NoHit).Location.Z;
    Rig.AddLook(FVector2D(0.0, 20.0));
    const double PitchedZ = Rig.Update(Dt, Input, Settings, NoHit).Location.Z;
    TestNearlyEqual(TEXT("Memory camera height ignores pitch"), static_cast<float>(PitchedZ), static_cast<float>(LevelZ), 0.5f);

    // Mode priority.
    TestTrue(TEXT("OnFoot with nothing else"), UTNWKGameplayCameraComponent::ResolveMode(Bit(ETNWKCameraMode::OnFoot)) == ETNWKCameraMode::OnFoot);
    TestTrue(TEXT("Carry beats Interior"), UTNWKGameplayCameraComponent::ResolveMode(Bit(ETNWKCameraMode::Interior) | Bit(ETNWKCameraMode::Carry)) == ETNWKCameraMode::Carry);
    TestTrue(TEXT("Aim beats Mounted"), UTNWKGameplayCameraComponent::ResolveMode(Bit(ETNWKCameraMode::Aim) | Bit(ETNWKCameraMode::Mounted)) == ETNWKCameraMode::Aim);
    TestTrue(TEXT("Close beats Carry"), UTNWKGameplayCameraComponent::ResolveMode(Bit(ETNWKCameraMode::Close) | Bit(ETNWKCameraMode::Carry)) == ETNWKCameraMode::Close);
    TestTrue(TEXT("Memory beats all"), UTNWKGameplayCameraComponent::ResolveMode(0xFFFFu) == ETNWKCameraMode::Memory1891);

    // Shoulder swap on one press, eased over 0.2 s.
    Rig.Reset(Aim, Input.TargetPivot, 0.0f, 0.0f);
    Rig.Update(Dt, Input, Settings, NoHit);
    const float SideBefore = Rig.GetCurrentSide();
    Rig.SwapShoulder();
    for (int32 Frame = 0; Frame < 7; ++Frame)
    {
        Rig.Update(Dt, Input, Settings, NoHit);
    }
    TestNearlyEqual(TEXT("Shoulder swapped within 0.25 s"), Rig.GetCurrentSide(), -SideBefore, 1.0e-3f);

    return true;
}

#endif
