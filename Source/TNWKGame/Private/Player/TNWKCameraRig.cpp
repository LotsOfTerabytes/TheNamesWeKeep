#include "Player/TNWKCameraRig.h"

namespace
{
    float SmoothAlpha(float Rate, float Dt)
    {
        return Rate > 0.0f ? 1.0f - FMath::Exp(-Rate * Dt) : 1.0f;
    }

    float Ease(float Alpha)
    {
        return FMath::SmoothStep(0.0f, 1.0f, FMath::Clamp(Alpha, 0.0f, 1.0f));
    }

    /** Distance along a sweep of Length that keeps the probe SurfaceMargin clear of the hit. */
    float SafeLength(float Fraction, float Length, float Margin)
    {
        return FMath::Max(0.0f, FMath::Clamp(Fraction, 0.0f, 1.0f) * Length - Margin);
    }
}

void FTNWKCameraRig::Reset(const FTNWKCameraProfileData& Profile, const FVector& TargetPivot, float Yaw, float Pitch)
{
    Current = Profile;
    BlendFrom = Profile;
    BlendTo = Profile;
    BlendAlpha = 1.0f;
    BlendDuration = 0.0f;
    ViewYaw = static_cast<float>(FRotator::NormalizeAxis(Yaw));
    ViewPitch = Pitch;
    ClampPitch();
    bLookThisFrame = false;
    TimeSinceLook = 0.0f;
    bRecentreRequested = false;
    bRecentring = false;
    bManualRecentre = false;
    CurrentSide = ShoulderSign;
    SmoothedPivot = TargetPivot;
    bHasPivot = false;
    CurrentArm = -1.0f;
    LastDesiredArm = 0.0f;
    bHasView = false;
    ViewBlendAlpha = 1.0f;
    ViewBlendDuration = 0.0f;
    Debug = FTNWKCameraRigDebug();
}

void FTNWKCameraRig::SetTargetProfile(const FTNWKCameraProfileData& Profile, float BlendTime)
{
    BlendFrom = Current;
    BlendTo = Profile;
    if (BlendTime <= KINDA_SMALL_NUMBER)
    {
        Current = Profile;
        BlendAlpha = 1.0f;
        BlendDuration = 0.0f;
    }
    else
    {
        BlendAlpha = 0.0f;
        BlendDuration = BlendTime;
    }
}

void FTNWKCameraRig::AddLook(const FVector2D& DeltaDegrees)
{
    if (DeltaDegrees.IsNearlyZero(1.0e-5))
    {
        return;
    }
    ViewYaw = static_cast<float>(FRotator::NormalizeAxis(ViewYaw + static_cast<float>(DeltaDegrees.X)));
    ViewPitch += static_cast<float>(DeltaDegrees.Y);
    ClampPitch();
    bLookThisFrame = true;
    bRecentring = false;
    bManualRecentre = false;
}

void FTNWKCameraRig::BeginViewBlend(float BlendTime)
{
    if (!bHasView || BlendTime <= KINDA_SMALL_NUMBER)
    {
        ViewBlendAlpha = 1.0f;
        return;
    }
    ViewBlendFrom = LastView;
    ViewBlendAlpha = 0.0f;
    ViewBlendDuration = BlendTime;
}

void FTNWKCameraRig::ResetToView(const FTNWKCameraView& View, float BlendBackTime)
{
    ViewBlendFrom = View;
    ViewBlendFrom.Rotation.Roll = 0.0;
    ViewYaw = static_cast<float>(FRotator::NormalizeAxis(static_cast<float>(View.Rotation.Yaw)));
    ViewPitch = static_cast<float>(FRotator::NormalizeAxis(static_cast<float>(View.Rotation.Pitch)));
    ClampPitch();
    ViewBlendAlpha = 0.0f;
    ViewBlendDuration = FMath::Max(BlendBackTime, 0.01f);
    LastView = ViewBlendFrom;
    bHasView = true;
    bHasPivot = false;
    CurrentArm = -1.0f;
    bRecentreRequested = false;
    bRecentring = false;
    bManualRecentre = false;
    TimeSinceLook = 0.0f;
}

void FTNWKCameraRig::ClampPitch()
{
    const float Lo = FMath::Min(Current.PitchMin, Current.PitchMax);
    const float Hi = FMath::Max(Current.PitchMin, Current.PitchMax);
    ViewPitch = FMath::Clamp(ViewPitch, Lo, Hi);
}

void FTNWKCameraRig::UpdateRecentre(float Dt, const FTNWKCameraRigInput& Input, const FTNWKCameraRigSettings& Settings)
{
    if (bLookThisFrame)
    {
        // Recentring never fights look input.
        TimeSinceLook = 0.0f;
        bRecentring = false;
        bManualRecentre = false;
        bRecentreRequested = false;
        return;
    }

    TimeSinceLook += Dt;
    if (bRecentreRequested || Input.bRecentreRequested)
    {
        bRecentreRequested = false;
        bManualRecentre = true;
        bRecentring = true;
    }

    if (!bManualRecentre)
    {
        bRecentring = Settings.bAutoRecentre
            && Current.RecentreAllowed >= 0.5f
            && Input.TargetSpeed >= Settings.RecentreMinSpeed
            && TimeSinceLook >= Settings.RecentreDelay;
    }

    if (!bRecentring)
    {
        return;
    }

    const float DeltaYaw = FMath::FindDeltaAngleDegrees(ViewYaw, Input.TargetYaw);
    if (!bManualRecentre && FMath::Abs(DeltaYaw) > Settings.AutoRecentreMaxAngle)
    {
        bRecentring = false;
        return;
    }
    const float K = 1.0f - FMath::Exp(-Dt / FMath::Max(bManualRecentre ? Settings.RecentreTimeConstant : Settings.AutoRecentreTimeConstant, 1.0e-3f));
    ViewYaw = static_cast<float>(FRotator::NormalizeAxis(ViewYaw + DeltaYaw * K));

    if (bManualRecentre)
    {
        const float DeltaPitch = Current.DefaultPitch - ViewPitch;
        ViewPitch += DeltaPitch * K;
        ClampPitch();
        if (FMath::Abs(DeltaYaw) < 0.5f && FMath::Abs(DeltaPitch) < 0.5f)
        {
            bManualRecentre = false;
            bRecentring = false;
        }
    }
}

const FTNWKCameraView& FTNWKCameraRig::Update(float DeltaSeconds, const FTNWKCameraRigInput& Input, const FTNWKCameraRigSettings& Settings, FTNWKCameraSweepFn Sweep)
{
    const float Dt = FMath::Clamp(DeltaSeconds, 0.0f, 0.25f);
    Debug = FTNWKCameraRigDebug();

    // 1. Profile parameters.
    if (BlendAlpha < 1.0f)
    {
        BlendAlpha = BlendDuration > 0.0f ? FMath::Min(1.0f, BlendAlpha + Dt / BlendDuration) : 1.0f;
        Current = FTNWKCameraProfileData::Lerp(BlendFrom, BlendTo, Ease(BlendAlpha));
    }
    ClampPitch();

    // 2. Recentre (yaw toward the target's facing; never while looking).
    UpdateRecentre(Dt, Input, Settings);

    // 3. Shoulder side: player choice, biased away from a carry partner or toward framing a listener.
    float DesiredSide = ShoulderSign;
    if (Input.PartnerSide != 0.0f && Current.PartnerSideBias > 0.0f)
    {
        DesiredSide = FMath::Lerp(DesiredSide, -FMath::Sign(Input.PartnerSide), Current.PartnerSideBias);
    }
    if (Input.ListenerSide != 0.0f && Current.ListenerSideBias > 0.0f)
    {
        DesiredSide = FMath::Lerp(DesiredSide, -FMath::Sign(Input.ListenerSide), Current.ListenerSideBias);
    }
    const float SideRate = 2.0f / FMath::Max(Settings.ShoulderSwapTime, 0.01f);
    CurrentSide = FMath::FInterpConstantTo(CurrentSide, DesiredSide, Dt, SideRate);

    // 4. Pivot with lag, clamped so the character never leaves frame.
    const FRotator TargetYawRot(0.0f, Input.TargetYaw, 0.0f);
    const FVector DesiredPivot = Input.TargetPivot + TargetYawRot.RotateVector(Current.PivotOffset);
    if (!bHasPivot)
    {
        SmoothedPivot = DesiredPivot;
        bHasPivot = true;
    }
    else
    {
        const float H = SmoothAlpha(Current.PivotLagSpeed, Dt);
        const float V = SmoothAlpha(Current.VerticalLagSpeed, Dt);
        SmoothedPivot.X = FMath::Lerp(SmoothedPivot.X, DesiredPivot.X, static_cast<double>(H));
        SmoothedPivot.Y = FMath::Lerp(SmoothedPivot.Y, DesiredPivot.Y, static_cast<double>(H));
        SmoothedPivot.Z = FMath::Lerp(SmoothedPivot.Z, DesiredPivot.Z, static_cast<double>(V));
        const FVector Lag = SmoothedPivot - DesiredPivot;
        const double LagSize = Lag.Size();
        if (LagSize > Settings.MaxPivotLag)
        {
            SmoothedPivot = DesiredPivot + Lag * (Settings.MaxPivotLag / LagSize);
        }
    }

    const float Radius = Settings.ProbeRadius;
    const float Margin = Settings.SurfaceMargin;

    // 5. Shoulder point, swept from the true (unlagged) pivot so a lagging pivot can never sit inside a wall.
    const FRotator ViewYawRot(0.0f, ViewYaw, 0.0f);
    const FVector ShoulderTarget = SmoothedPivot + ViewYawRot.RotateVector(FVector(0.0, Current.ShoulderOffset * CurrentSide, Current.HeightOffset));
    FVector Shoulder = ShoulderTarget;
    {
        float Fraction = 1.0f;
        const float Length = static_cast<float>(FVector::Distance(DesiredPivot, ShoulderTarget));
        if (Length > KINDA_SMALL_NUMBER && Sweep(DesiredPivot, ShoulderTarget, Radius, Fraction))
        {
            const FVector Dir = (ShoulderTarget - DesiredPivot) / Length;
            Shoulder = DesiredPivot + Dir * SafeLength(Fraction, Length, FMath::Max(Margin, Settings.ShoulderMargin));
            Debug.bShoulderHit = true;
        }
    }
    Debug.ShoulderPoint = Shoulder;

    // 6. Boom direction: pitched, or level for the memory profile.
    const FVector BackPitched = -FRotator(ViewPitch, ViewYaw, 0.0f).Vector();
    const FVector BackLevel = -ViewYawRot.Vector();
    FVector Back = FMath::Lerp(BackPitched, BackLevel, static_cast<double>(FMath::Clamp(Current.LevelBoom, 0.0f, 1.0f))).GetSafeNormal();
    if (Back.IsNearlyZero())
    {
        Back = BackLevel;
    }
    const float DesiredArm = FMath::Max(0.0f, Current.BoomLength * Current.GetBoomScaleForPitch(ViewPitch) * Settings.DistanceScale);

    // 7. Main sweep: the hard limit, applied at once.
    float HardArm = DesiredArm;
    if (DesiredArm > KINDA_SMALL_NUMBER)
    {
        float Fraction = 1.0f;
        if (Sweep(Shoulder, Shoulder + Back * DesiredArm, Radius, Fraction))
        {
            HardArm = SafeLength(Fraction, DesiredArm, Margin);
            Debug.bMainHit = true;
        }
    }

    // 8. Whiskers: predictive, so a wall the camera is turning toward starts a soft pull-in before contact.
    float SoftArm = DesiredArm;
    if (DesiredArm > KINDA_SMALL_NUMBER)
    {
        const int32 Pairs = FMath::Clamp(Settings.NumWhiskerPairs, 0, FTNWKCameraRigSettings::MaxWhiskerPairs);
        for (int32 Pair = 0; Pair < Pairs; ++Pair)
        {
            for (int32 SideIndex = 0; SideIndex < 2; ++SideIndex)
            {
                const float Yaw = SideIndex == 0 ? Settings.WhiskerYawDeg[Pair] : -Settings.WhiskerYawDeg[Pair];
                const FVector Dir = FRotator(0.0f, Yaw, 0.0f).RotateVector(Back);
                float Fraction = 1.0f;
                if (Sweep(Shoulder, Shoulder + Dir * DesiredArm, Radius * Settings.WhiskerRadiusScale, Fraction))
                {
                    const float WhiskerArm = SafeLength(Fraction, DesiredArm, Margin);
                    SoftArm = FMath::Min(SoftArm, FMath::Lerp(DesiredArm, WhiskerArm, Settings.WhiskerWeight[Pair]));
                    Debug.bWhiskerHit = true;
                }
            }
        }
    }

    // 9. Arm smoothing: hard limits are instant; soft pull-in and recovery are rate limited.
    const float TargetArm = FMath::Min(HardArm, SoftArm);
    const bool bFree = !Debug.bMainHit && !Debug.bWhiskerHit;
    if (CurrentArm < 0.0f)
    {
        CurrentArm = TargetArm;
    }
    else if (HardArm < CurrentArm)
    {
        CurrentArm = HardArm;
    }
    else if (bFree && CurrentArm >= LastDesiredArm - 0.5f)
    {
        // Unobstructed: follow profile blends and comfort distance changes directly.
        CurrentArm = DesiredArm;
    }
    else if (TargetArm < CurrentArm)
    {
        CurrentArm = FMath::Max(TargetArm, CurrentArm - Settings.PullInSpeed * Dt);
    }
    else
    {
        CurrentArm = FMath::Min(TargetArm, CurrentArm + Settings.RecoverSpeed * Dt);
    }
    LastDesiredArm = DesiredArm;

    Debug.DesiredArm = DesiredArm;
    Debug.HardArm = HardArm;
    Debug.SoftArm = SoftArm;
    Debug.CurrentArm = CurrentArm;

    // 10. Compose. Roll is always zero.
    FTNWKCameraView Live;
    Live.Location = Shoulder + Back * CurrentArm;
    Live.Rotation = FRotator(ViewPitch, ViewYaw, 0.0f);
    Live.FieldOfView = FMath::Clamp(Settings.HorizontalFOV + Current.FOVOffset, Settings.MinFOV, Settings.MaxFOV);

    // 11. View blend (scene hand-back or pivot change). The first frame after ResetToView is exactly the scene view.
    if (ViewBlendAlpha < 1.0f)
    {
        FTNWKCameraView Out = FTNWKCameraView::Blend(ViewBlendFrom, Live, Ease(ViewBlendAlpha));
        if (ViewBlendAlpha > 0.0f)
        {
            // Keep the blended lens out of walls: sweep from the safe shoulder point.
            float Fraction = 1.0f;
            const float Length = static_cast<float>(FVector::Distance(Shoulder, Out.Location));
            if (Length > KINDA_SMALL_NUMBER && Sweep(Shoulder, Out.Location, Radius, Fraction))
            {
                const FVector Dir = (Out.Location - Shoulder) / Length;
                Out.Location = Shoulder + Dir * SafeLength(Fraction, Length, Margin);
            }
        }
        ViewBlendAlpha = ViewBlendDuration > 0.0f ? FMath::Min(1.0f, ViewBlendAlpha + Dt / ViewBlendDuration) : 1.0f;
        LastView = Out;
    }
    else
    {
        LastView = Live;
    }

    LastView.Rotation.Roll = 0.0;
    bHasView = true;
    bLookThisFrame = false;
    return LastView;
}
