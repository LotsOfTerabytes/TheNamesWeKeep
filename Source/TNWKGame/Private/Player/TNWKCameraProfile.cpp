#include "Player/TNWKCameraProfile.h"

FTNWKCameraProfileData FTNWKCameraProfileData::Lerp(const FTNWKCameraProfileData& A, const FTNWKCameraProfileData& B, float Alpha)
{
    const float T = FMath::Clamp(Alpha, 0.0f, 1.0f);
    FTNWKCameraProfileData Out;
    Out.PivotOffset = FMath::Lerp(A.PivotOffset, B.PivotOffset, static_cast<double>(T));
    Out.ShoulderOffset = FMath::Lerp(A.ShoulderOffset, B.ShoulderOffset, T);
    Out.HeightOffset = FMath::Lerp(A.HeightOffset, B.HeightOffset, T);
    Out.BoomLength = FMath::Lerp(A.BoomLength, B.BoomLength, T);
    Out.BoomScaleLookingDown = FMath::Lerp(A.BoomScaleLookingDown, B.BoomScaleLookingDown, T);
    Out.BoomScaleLookingUp = FMath::Lerp(A.BoomScaleLookingUp, B.BoomScaleLookingUp, T);
    Out.LevelBoom = FMath::Lerp(A.LevelBoom, B.LevelBoom, T);
    Out.FOVOffset = FMath::Lerp(A.FOVOffset, B.FOVOffset, T);
    Out.PitchMin = FMath::Lerp(A.PitchMin, B.PitchMin, T);
    Out.PitchMax = FMath::Lerp(A.PitchMax, B.PitchMax, T);
    Out.DefaultPitch = FMath::Lerp(A.DefaultPitch, B.DefaultPitch, T);
    Out.PivotLagSpeed = FMath::Lerp(A.PivotLagSpeed, B.PivotLagSpeed, T);
    Out.VerticalLagSpeed = FMath::Lerp(A.VerticalLagSpeed, B.VerticalLagSpeed, T);
    Out.BlendInTime = FMath::Lerp(A.BlendInTime, B.BlendInTime, T);
    Out.RecentreAllowed = FMath::Lerp(A.RecentreAllowed, B.RecentreAllowed, T);
    Out.PartnerSideBias = FMath::Lerp(A.PartnerSideBias, B.PartnerSideBias, T);
    Out.ListenerSideBias = FMath::Lerp(A.ListenerSideBias, B.ListenerSideBias, T);
    return Out;
}

float FTNWKCameraProfileData::GetBoomScaleForPitch(float Pitch) const
{
    if (Pitch >= 0.0f)
    {
        const float Range = FMath::Max(PitchMax, 1.0f);
        return FMath::Lerp(1.0f, BoomScaleLookingUp, FMath::Clamp(Pitch / Range, 0.0f, 1.0f));
    }
    const float Range = FMath::Max(-PitchMin, 1.0f);
    return FMath::Lerp(1.0f, BoomScaleLookingDown, FMath::Clamp(-Pitch / Range, 0.0f, 1.0f));
}

float FTNWKCameraProfileData::MaxDifference(const FTNWKCameraProfileData& A, const FTNWKCameraProfileData& B)
{
    float M = static_cast<float>((A.PivotOffset - B.PivotOffset).GetAbsMax());
    M = FMath::Max(M, FMath::Abs(A.ShoulderOffset - B.ShoulderOffset));
    M = FMath::Max(M, FMath::Abs(A.HeightOffset - B.HeightOffset));
    M = FMath::Max(M, FMath::Abs(A.BoomLength - B.BoomLength));
    M = FMath::Max(M, FMath::Abs(A.BoomScaleLookingDown - B.BoomScaleLookingDown));
    M = FMath::Max(M, FMath::Abs(A.BoomScaleLookingUp - B.BoomScaleLookingUp));
    M = FMath::Max(M, FMath::Abs(A.LevelBoom - B.LevelBoom));
    M = FMath::Max(M, FMath::Abs(A.FOVOffset - B.FOVOffset));
    M = FMath::Max(M, FMath::Abs(A.PitchMin - B.PitchMin));
    M = FMath::Max(M, FMath::Abs(A.PitchMax - B.PitchMax));
    M = FMath::Max(M, FMath::Abs(A.DefaultPitch - B.DefaultPitch));
    M = FMath::Max(M, FMath::Abs(A.PivotLagSpeed - B.PivotLagSpeed));
    M = FMath::Max(M, FMath::Abs(A.VerticalLagSpeed - B.VerticalLagSpeed));
    M = FMath::Max(M, FMath::Abs(A.BlendInTime - B.BlendInTime));
    M = FMath::Max(M, FMath::Abs(A.RecentreAllowed - B.RecentreAllowed));
    M = FMath::Max(M, FMath::Abs(A.PartnerSideBias - B.PartnerSideBias));
    M = FMath::Max(M, FMath::Abs(A.ListenerSideBias - B.ListenerSideBias));
    return M;
}

FTNWKCameraProfileData UTNWKCameraProfileSet::Resolve(ETNWKPlayableCharacter Character, ETNWKCameraMode Mode) const
{
    if (const TObjectPtr<UTNWKCameraProfile>* Found = Profiles.Find(Mode))
    {
        if (*Found)
        {
            return (*Found)->Data;
        }
    }
    return TNWKCameraDefaults::MakeDefault(Character, Mode);
}

namespace TNWKCameraDefaults
{
    FTNWKCameraProfileData MakeDefault(ETNWKPlayableCharacter Character, ETNWKCameraMode Mode)
    {
        FTNWKCameraProfileData P;
        switch (Mode)
        {
        case ETNWKCameraMode::OnFoot:
            P.BlendInTime = 0.5f;
            if (Character == ETNWKPlayableCharacter::Nell)
            {
                // Proposal in US-GPL-07 (VISUAL_REQUIREMENTS.html, C3_01): Nell's view is wider and farther back.
                P.FOVOffset = 4.0f;
                P.BoomLength += 30.0f;
            }
            break;

        case ETNWKCameraMode::Interior:
            // Mercy's reading room: short boom, tight shoulder, lower ceiling allowance.
            P.BoomLength = 190.0f;
            P.ShoulderOffset = 32.0f;
            P.HeightOffset = 8.0f;
            P.PitchMax = 40.0f;
            P.BlendInTime = 0.4f;
            P.PivotLagSpeed = 18.0f;
            break;

        case ETNWKCameraMode::Carry:
            // Raised 40 cm on the side away from the partner so the doorway problem reads from behind (INT-05).
            P.BoomLength = 330.0f;
            P.HeightOffset = 50.0f;
            P.ShoulderOffset = 45.0f;
            P.FOVOffset = 5.0f;
            P.DefaultPitch = -15.0f;
            P.PartnerSideBias = 1.0f;
            P.BlendInTime = 0.6f;
            P.PivotLagSpeed = 10.0f;
            break;

        case ETNWKCameraMode::Mounted:
            P.PivotOffset = FVector(0.0, 0.0, 40.0);
            P.BoomLength = 450.0f;
            P.ShoulderOffset = 0.0f;
            P.HeightOffset = 30.0f;
            P.FOVOffset = 5.0f;
            P.PivotLagSpeed = 8.0f;
            P.VerticalLagSpeed = 4.0f;
            P.BlendInTime = 0.6f;
            break;

        case ETNWKCameraMode::Aim:
            // Reached within 0.25 s (criterion 4); no slow motion, no snap.
            P.BoomLength = 140.0f;
            P.ShoulderOffset = 55.0f;
            P.HeightOffset = 5.0f;
            P.FOVOffset = -15.0f;
            P.BoomScaleLookingUp = 0.85f;
            P.RecentreAllowed = 0.0f;
            P.PivotLagSpeed = 24.0f;
            P.VerticalLagSpeed = 20.0f;
            P.BlendInTime = 0.2f;
            break;

        case ETNWKCameraMode::Talk:
            P.BoomLength = 220.0f;
            P.ShoulderOffset = 45.0f;
            P.HeightOffset = 5.0f;
            P.RecentreAllowed = 0.0f;
            P.ListenerSideBias = 1.0f;
            P.BlendInTime = 0.8f;
            break;

        case ETNWKCameraMode::Memory1891:
            // CIN-06: the camera stays at Amos's eye height. Pivot about 165 cm above the ground.
            P.PivotOffset = FVector(0.0, 0.0, 75.0);
            P.BoomLength = 120.0f;
            P.ShoulderOffset = 25.0f;
            P.HeightOffset = 0.0f;
            P.LevelBoom = 1.0f;
            P.PitchMin = -25.0f;
            P.PitchMax = 25.0f;
            P.DefaultPitch = 0.0f;
            P.BoomScaleLookingDown = 1.0f;
            P.BoomScaleLookingUp = 1.0f;
            P.BlendInTime = 0.0f; // Entered under cover only.
            break;

        case ETNWKCameraMode::Close:
            return MakeClose(FTNWKPlayerCloseViewFraming());

        default:
            break;
        }
        return P;
    }

    FTNWKCameraProfileData MakeClose(const FTNWKPlayerCloseViewFraming& Framing)
    {
        FTNWKCameraProfileData P;
        // The close pivot comes from the subject, so the pivot offset is applied by the component.
        P.PivotOffset = FVector::ZeroVector;
        P.BoomLength = Framing.Distance;
        P.ShoulderOffset = 0.0f;
        P.HeightOffset = 0.0f;
        P.FOVOffset = Framing.FOVOffset;
        P.PitchMin = -70.0f;
        P.PitchMax = 30.0f;
        P.DefaultPitch = -35.0f;
        P.BoomScaleLookingDown = 1.0f;
        P.BoomScaleLookingUp = 1.0f;
        P.RecentreAllowed = 0.0f;
        P.PivotLagSpeed = 0.0f;
        P.VerticalLagSpeed = 0.0f;
        P.BlendInTime = Framing.BlendTime;
        return P;
    }
}
