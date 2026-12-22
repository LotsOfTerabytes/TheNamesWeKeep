#pragma once

#include "CoreMinimal.h"
#include "Templates/Function.h"
#include "Player/TNWKCameraProfile.h"
#include "Player/TNWKPlayerTypes.h"

/**
 * A sphere sweep from Start to End. Returns true on a blocking hit and writes the first-contact fraction (0..1).
 * The component wraps UWorld::SweepSingleByChannel on ECC_Camera; tests pass analytic geometry.
 * TFunctionRef never allocates.
 */
using FTNWKCameraSweepFn = TFunctionRef<bool(const FVector& Start, const FVector& End, float Radius, float& OutFraction)>;

/** What the rig needs from the world each frame. */
struct TNWKGAME_API FTNWKCameraRigInput
{
    /** The camera target's stabilised pivot (bob already added or removed by the caller). */
    FVector TargetPivot = FVector::ZeroVector;

    /** The target's facing yaw: the recentre goal. */
    float TargetYaw = 0.0f;

    /** Horizontal speed of the target (cm/s). Auto-recentre waits for movement. */
    float TargetSpeed = 0.0f;

    bool bRecentreRequested = false;

    /** Side of the view the carry partner is on: -1 left, +1 right, 0 none. */
    float PartnerSide = 0.0f;

    /** Side of the view the conversation listener is on: -1 left, +1 right, 0 none. */
    float ListenerSide = 0.0f;
};

/** Tuning that is not per profile. Comfort options arrive here each frame. */
struct TNWKGAME_API FTNWKCameraRigSettings
{
    float HorizontalFOV = 80.0f;
    float DistanceScale = 1.0f;
    bool bAutoRecentre = true;

    /** Seconds without look input before auto-recentre may start. */
    float RecentreDelay = 2.5f;
    /** Exponential time constant for the recentre button: 0.2 s reaches 95% in 0.6 s, the story's recentre ease. */
    float RecentreTimeConstant = 0.2f;
    /** The camera drifting round by itself is far gentler, so it never feels like the view being taken away. */
    float AutoRecentreTimeConstant = 0.9f;
    /** Walking towards the camera must not swing it round: past this angle auto-recentre leaves it alone. */
    float AutoRecentreMaxAngle = 110.0f;
    float RecentreMinSpeed = 50.0f;

    /** Probe radius (cm). 18 cm covers the near plane's corners at 10 cm and up to 110 degrees FOV. */
    float ProbeRadius = 18.0f;
    /** Gap kept between the probe and a surface (cm). */
    float SurfaceMargin = 1.0f;
    /**
     * Gap kept when the shoulder point is pushed off a wall (cm). Larger than SurfaceMargin so a boom nearly
     * parallel to a jamb does not swing its hit distance by more than the 0.5 m frame limit.
     */
    float ShoulderMargin = 10.0f;

    /** Predictive whiskers: pairs either side of the boom, by yaw (degrees) and pull-in weight. */
    static constexpr int32 MaxWhiskerPairs = 3;
    int32 NumWhiskerPairs = 2;
    float WhiskerYawDeg[MaxWhiskerPairs] = { 16.0f, 32.0f, 48.0f };
    float WhiskerWeight[MaxWhiskerPairs] = { 0.55f, 0.25f, 0.1f };
    float WhiskerRadiusScale = 0.75f;

    /** Soft pull-in and recovery rates (cm/s). Hard hits pull in at once so the near plane never clips. */
    float PullInSpeed = 700.0f;
    float RecoverSpeed = 420.0f;

    float ShoulderSwapTime = 0.2f;
    float MaxPivotLag = 60.0f;
    float MinFOV = 40.0f;
    float MaxFOV = 115.0f;
};

/** Per-frame values for tests and the debug view. */
struct TNWKGAME_API FTNWKCameraRigDebug
{
    float DesiredArm = 0.0f;
    float HardArm = 0.0f;
    float SoftArm = 0.0f;
    float CurrentArm = 0.0f;
    FVector ShoulderPoint = FVector::ZeroVector;
    bool bMainHit = false;
    bool bShoulderHit = false;
    bool bWhiskerHit = false;
};

/**
 * The gameplay camera's state and maths with no UObject or world dependency, so automation tests drive it
 * directly. One instance per player camera; no heap allocation after construction.
 */
class TNWKGAME_API FTNWKCameraRig
{
public:
    /** Snap to a profile, pivot and orientation with no blend. */
    void Reset(const FTNWKCameraProfileData& Profile, const FVector& TargetPivot, float Yaw, float Pitch);

    /** Blend the profile parameters to a new profile over BlendTime seconds (0 snaps). Interrupting is continuous. */
    void SetTargetProfile(const FTNWKCameraProfileData& Profile, float BlendTime);

    /** Look input in degrees (X yaw right, Y pitch up), applied immediately: the same frame it is sampled. */
    void AddLook(const FVector2D& DeltaDegrees);

    void RequestRecentre() { bRecentreRequested = true; }

    /** One press swaps the shoulder; the side eases over ShoulderSwapTime. */
    void SwapShoulder() { ShoulderSign = -ShoulderSign; }

    /** Blend the output from the last view to the live rig, for pivot-source changes such as a close view. */
    void BeginViewBlend(float BlendTime);

    /**
     * Hand-back from a scene: the next output is exactly View (roll dropped), then the rig blends to its live
     * framing over BlendBackTime with the player's look facing View's yaw and pitch.
     */
    void ResetToView(const FTNWKCameraView& View, float BlendBackTime);

    /** Advance one frame. Returns the view to render. */
    const FTNWKCameraView& Update(float DeltaSeconds, const FTNWKCameraRigInput& Input, const FTNWKCameraRigSettings& Settings, FTNWKCameraSweepFn Sweep);

    const FTNWKCameraProfileData& GetBlendedProfile() const { return Current; }
    bool IsProfileBlending() const { return BlendAlpha < 1.0f; }
    bool IsViewBlending() const { return ViewBlendAlpha < 1.0f; }
    bool IsRecentring() const { return bRecentring; }
    float GetViewYaw() const { return ViewYaw; }
    float GetViewPitch() const { return ViewPitch; }
    FRotator GetViewRotation() const { return FRotator(ViewPitch, ViewYaw, 0.0f); }
    float GetShoulderSign() const { return ShoulderSign; }
    float GetCurrentSide() const { return CurrentSide; }
    const FTNWKCameraView& GetLastView() const { return LastView; }
    bool HasView() const { return bHasView; }
    const FTNWKCameraRigDebug& GetDebug() const { return Debug; }

private:
    void UpdateRecentre(float Dt, const FTNWKCameraRigInput& Input, const FTNWKCameraRigSettings& Settings);
    void ClampPitch();

    FTNWKCameraProfileData Current;
    FTNWKCameraProfileData BlendFrom;
    FTNWKCameraProfileData BlendTo;
    float BlendAlpha = 1.0f;
    float BlendDuration = 0.0f;

    float ViewYaw = 0.0f;
    float ViewPitch = -10.0f;
    bool bLookThisFrame = false;
    float TimeSinceLook = 0.0f;

    bool bRecentreRequested = false;
    bool bRecentring = false;
    bool bManualRecentre = false;

    float ShoulderSign = 1.0f;
    float CurrentSide = 1.0f;

    FVector SmoothedPivot = FVector::ZeroVector;
    bool bHasPivot = false;

    float CurrentArm = -1.0f;
    float LastDesiredArm = 0.0f;

    FTNWKCameraView LastView;
    bool bHasView = false;

    FTNWKCameraView ViewBlendFrom;
    float ViewBlendAlpha = 1.0f;
    float ViewBlendDuration = 0.0f;

    FTNWKCameraRigDebug Debug;
};
