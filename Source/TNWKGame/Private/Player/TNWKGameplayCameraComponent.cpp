#include "Player/TNWKGameplayCameraComponent.h"

#include "Camera/CameraTypes.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Player/TNWKCameraComfortSettings.h"
#include "Player/TNWKCameraTarget.h"
#include "Player/TNWKCameraVolume.h"
#include "TNWKLog.h"

DECLARE_CYCLE_STAT(TEXT("Player camera"), STAT_TNWKPlayerCamera, STATGROUP_TNWK);

namespace
{
    constexpr uint32 ModeBit(ETNWKCameraMode Mode)
    {
        return 1u << static_cast<uint32>(Mode);
    }

    /** Side dead band (cm): a partner or listener nearly in line keeps the previous side. */
    constexpr float SideDeadBand = 30.0f;
}

UTNWKGameplayCameraComponent::UTNWKGameplayCameraComponent(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    PrimaryComponentTick.bCanEverTick = false;
    bUsePawnControlRotation = false;
    SetUsingAbsoluteLocation(true);
    SetUsingAbsoluteRotation(true);
    SetUsingAbsoluteScale(true);
    FieldOfView = 80.0f;
    bConstrainAspectRatio = false;

    for (int32 Index = 0; Index < TNWKCameraModeCount; ++Index)
    {
        ProfileCache[Index] = TNWKCameraDefaults::MakeDefault(ETNWKPlayableCharacter::Amos, static_cast<ETNWKCameraMode>(Index));
    }
}

void UTNWKGameplayCameraComponent::BeginPlay()
{
    Super::BeginPlay();
    if (!bProfilesAssigned)
    {
        RefreshProfileCache(PlayableCharacter, DefaultProfileSet);
    }
    RebuildQueryParams();
}

void UTNWKGameplayCameraComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    for (FFadeSubject& Subject : FadeSubjects)
    {
        if (UPrimitiveComponent* Primitive = Subject.Primitive.Get())
        {
            if (Subject.LastOpacity < 1.0f)
            {
                Primitive->SetCustomPrimitiveDataFloat(FadeCustomDataIndex, 1.0f);
            }
        }
    }
    FadeSubjects.Reset();
    Volumes.Reset();
    Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------------------------------------------------------
// Modes and profiles

ETNWKCameraMode UTNWKGameplayCameraComponent::ResolveMode(uint32 ActiveMask)
{
    static constexpr ETNWKCameraMode Order[] = {
        ETNWKCameraMode::Memory1891,
        ETNWKCameraMode::Close,
        ETNWKCameraMode::Aim,
        ETNWKCameraMode::Talk,
        ETNWKCameraMode::Carry,
        ETNWKCameraMode::Mounted,
        ETNWKCameraMode::Interior,
        ETNWKCameraMode::OnFoot,
    };
    for (const ETNWKCameraMode Mode : Order)
    {
        if ((ActiveMask & ModeBit(Mode)) != 0)
        {
            return Mode;
        }
    }
    return ETNWKCameraMode::OnFoot;
}

void UTNWKGameplayCameraComponent::RefreshProfileCache(ETNWKPlayableCharacter Character, const UTNWKCameraProfileSet* ProfileSet)
{
    const UTNWKCameraProfileSet* Set = ProfileSet ? ProfileSet : DefaultProfileSet.Get();
    for (int32 Index = 0; Index < TNWKCameraModeCount; ++Index)
    {
        const ETNWKCameraMode Mode = static_cast<ETNWKCameraMode>(Index);
        ProfileCache[Index] = Set ? Set->Resolve(Character, Mode) : TNWKCameraDefaults::MakeDefault(Character, Mode);
    }
    if (CloseFraming.bValid)
    {
        ProfileCache[static_cast<int32>(ETNWKCameraMode::Close)] = TNWKCameraDefaults::MakeClose(CloseFraming);
    }
}

void UTNWKGameplayCameraComponent::SetPlayableCharacter(ETNWKPlayableCharacter Character, const UTNWKCameraProfileSet* ProfileSet)
{
    PlayableCharacter = Character;
    bProfilesAssigned = true;
    RefreshProfileCache(Character, ProfileSet);
    // Swaps happen under cover (D-WS-04), so the new profile applies at once.
    if (bRigInitialised)
    {
        Rig.SetTargetProfile(ProfileCache[static_cast<int32>(ActiveMode)], 0.0f);
    }
}

const ATNWKCameraVolume* UTNWKGameplayCameraComponent::GetTopVolume() const
{
    const ATNWKCameraVolume* Top = nullptr;
    for (const TWeakObjectPtr<ATNWKCameraVolume>& Weak : Volumes)
    {
        const ATNWKCameraVolume* Volume = Weak.Get();
        if (Volume && (!Top || Volume->Priority > Top->Priority))
        {
            Top = Volume;
        }
    }
    return Top;
}

void UTNWKGameplayCameraComponent::SetModeActive(ETNWKCameraMode Mode, bool bActive, float BlendTimeOverride)
{
    if (Mode == ETNWKCameraMode::Count || Mode == ETNWKCameraMode::OnFoot)
    {
        return; // OnFoot is the floor and is always active.
    }
    const uint32 Bit = ModeBit(Mode);
    const uint32 NewMask = bActive ? (ModeMask | Bit) : (ModeMask & ~Bit);
    if (NewMask == ModeMask)
    {
        return;
    }
    ModeMask = NewMask;
    ApplyResolvedMode(BlendTimeOverride);
}

void UTNWKGameplayCameraComponent::ApplyResolvedMode(float BlendTimeOverride)
{
    const ETNWKCameraMode NewMode = ResolveMode(ModeMask);
    if (NewMode == ActiveMode)
    {
        return;
    }
    const ETNWKCameraMode OldMode = ActiveMode;
    ActiveMode = NewMode;

    FTNWKCameraProfileData Profile = ProfileCache[static_cast<int32>(NewMode)];
    if (NewMode == ETNWKCameraMode::Interior)
    {
        if (const ATNWKCameraVolume* Volume = GetTopVolume())
        {
            if (Volume->ProfileOverride)
            {
                Profile = Volume->ProfileOverride->Data;
            }
        }
    }

    const float Blend = BlendTimeOverride >= 0.0f ? BlendTimeOverride : Profile.BlendInTime;
    if (!bRigInitialised)
    {
        return;
    }
    if (OldMode == ETNWKCameraMode::Close || NewMode == ETNWKCameraMode::Close)
    {
        // The pivot source changes (character to subject), so blend the view as well as the parameters.
        Rig.BeginViewBlend(Blend);
    }
    Rig.SetTargetProfile(Profile, Blend);
}

void UTNWKGameplayCameraComponent::SetCameraTarget(AActor* NewTarget)
{
    AActor* Owner = GetOwner();
    AActor* Resolved = (NewTarget == Owner) ? nullptr : NewTarget;
    if (CameraTarget.Get() == Resolved)
    {
        return;
    }
    CameraTarget = Resolved;

    bool bMounted = false;
    if (const ITNWKCameraTarget* Target = Cast<ITNWKCameraTarget>(Resolved))
    {
        bMounted = Target->GetPreferredCameraMode() == ETNWKCameraMode::Mounted;
    }
    else
    {
        bMounted = Resolved != nullptr;
    }

    const float Blend = ProfileCache[static_cast<int32>(ETNWKCameraMode::Mounted)].BlendInTime;
    if (bRigInitialised)
    {
        Rig.BeginViewBlend(Blend);
    }
    SetModeActive(ETNWKCameraMode::Mounted, bMounted, Blend);
    RebuildQueryParams();
}

void UTNWKGameplayCameraComponent::BeginCloseView(const FTNWKCameraCloseFraming& Framing, USceneComponent* Subject)
{
    if (!Framing.bValid || !Subject)
    {
        return;
    }
    CloseFraming = Framing;
    CloseSubject = Subject;
    ProfileCache[static_cast<int32>(ETNWKCameraMode::Close)] = TNWKCameraDefaults::MakeClose(Framing);
    SetModeActive(ETNWKCameraMode::Close, true, Framing.BlendTime);
}

void UTNWKGameplayCameraComponent::EndCloseView(float BlendTime)
{
    SetModeActive(ETNWKCameraMode::Close, false, BlendTime);
    CloseSubject.Reset();
    CloseFraming = FTNWKCameraCloseFraming();
}

void UTNWKGameplayCameraComponent::SetRiddenActor(AActor* Ridden)
{
    RiddenActor = Ridden;
    RebuildQueryParams();
}

void UTNWKGameplayCameraComponent::SetCarryPartner(AActor* Partner)
{
    CarryPartner = Partner;
    LastPartnerSide = 0.0f;
    RebuildQueryParams();
}

void UTNWKGameplayCameraComponent::SetListener(AActor* Listener)
{
    ListenerActor = Listener;
    LastListenerSide = 0.0f;
}

void UTNWKGameplayCameraComponent::PushVolume(ATNWKCameraVolume* Volume)
{
    if (!Volume)
    {
        return;
    }
    Volumes.AddUnique(Volume);
    SetModeActive(Volume->Mode, true, Volume->BlendTime);
}

void UTNWKGameplayCameraComponent::PopVolume(ATNWKCameraVolume* Volume)
{
    if (!Volume)
    {
        return;
    }
    Volumes.Remove(Volume);
    bool bModeStillHeld = false;
    for (const TWeakObjectPtr<ATNWKCameraVolume>& Weak : Volumes)
    {
        if (const ATNWKCameraVolume* Other = Weak.Get())
        {
            bModeStillHeld |= Other->Mode == Volume->Mode;
        }
    }
    if (!bModeStillHeld)
    {
        SetModeActive(Volume->Mode, false, Volume->BlendTime);
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Input

FVector2D UTNWKGameplayCameraComponent::ApplyComfortInvert(const FTNWKCameraComfort& Comfort, const FTNWKPlayerInputFrame& Frame)
{
    if (Frame.bInvertAlreadyApplied)
    {
        return Frame.LookGamepadDegrees + Frame.LookMouseDegrees;
    }
    FVector2D Pad = Frame.LookGamepadDegrees;
    FVector2D Mouse = Frame.LookMouseDegrees;
    if (Comfort.bInvertXGamepad)
    {
        Pad.X = -Pad.X;
    }
    if (Comfort.bInvertYGamepad)
    {
        Pad.Y = -Pad.Y;
    }
    if (Comfort.bInvertXMouse)
    {
        Mouse.X = -Mouse.X;
    }
    if (Comfort.bInvertYMouse)
    {
        Mouse.Y = -Mouse.Y;
    }
    return Pad + Mouse;
}

void UTNWKGameplayCameraComponent::AddZoom(float Steps)
{
    if (Steps != 0.0f)
    {
        ZoomWanted = FMath::Clamp(ZoomWanted * FMath::Pow(0.88f, FMath::Clamp(Steps, -4.0f, 4.0f)), MinZoom, MaxZoom);
    }
}

void UTNWKGameplayCameraComponent::AddLookInput(const FTNWKPlayerInputFrame& Frame)
{
    if (Frame.Device != ETNWKInputDevice::Unknown)
    {
        bLookingWithPad = Frame.Device == ETNWKInputDevice::DualShock4;
    }
    if (!Frame.HasLookInput())
    {
        return;
    }
    Rig.AddLook(ApplyComfortInvert(UTNWKCameraComfortSettings::Get()->GetComfort(), Frame));
}

// ---------------------------------------------------------------------------------------------------------------
// Fades and collision

void UTNWKGameplayCameraComponent::AddFadeSubject(UPrimitiveComponent* Primitive)
{
    if (!Primitive || FadeSubjects.Num() >= MaxFadeSubjects)
    {
        return;
    }
    for (const FFadeSubject& Existing : FadeSubjects)
    {
        if (Existing.Primitive.Get() == Primitive)
        {
            return;
        }
    }
    FFadeSubject& Added = FadeSubjects.AddDefaulted_GetRef();
    Added.Primitive = Primitive;
    Added.LastOpacity = 1.0f;
    RebuildQueryParams();
}

void UTNWKGameplayCameraComponent::RemoveFadeSubject(UPrimitiveComponent* Primitive)
{
    for (int32 Index = FadeSubjects.Num() - 1; Index >= 0; --Index)
    {
        if (FadeSubjects[Index].Primitive.Get() == Primitive)
        {
            if (Primitive && FadeSubjects[Index].LastOpacity < 1.0f)
            {
                Primitive->SetCustomPrimitiveDataFloat(FadeCustomDataIndex, 1.0f);
            }
            FadeSubjects.RemoveAtSwap(Index, 1, EAllowShrinking::No);
        }
    }
    RebuildQueryParams();
}

void UTNWKGameplayCameraComponent::RebuildQueryParams()
{
    // Only on change, never per frame.
    QueryParams = FCollisionQueryParams(SCENE_QUERY_STAT(TNWKGameplayCamera), false, GetOwner());
    if (AActor* Target = CameraTarget.Get())
    {
        QueryParams.AddIgnoredActor(Target);
    }
    if (AActor* Ridden = RiddenActor.Get())
    {
        QueryParams.AddIgnoredActor(Ridden);
    }
    if (AActor* Partner = CarryPartner.Get())
    {
        QueryParams.AddIgnoredActor(Partner);
    }
    for (const FFadeSubject& Subject : FadeSubjects)
    {
        if (const UPrimitiveComponent* Primitive = Subject.Primitive.Get())
        {
            QueryParams.AddIgnoredComponent(Primitive);
        }
    }
}

void UTNWKGameplayCameraComponent::UpdateFades(const FVector& LensLocation)
{
    const float Span = FMath::Max(FadeStartDistance - FadeFullDistance, 1.0f);
    for (FFadeSubject& Subject : FadeSubjects)
    {
        UPrimitiveComponent* Primitive = Subject.Primitive.Get();
        if (!Primitive)
        {
            continue;
        }
        const float Distance = FMath::Sqrt(static_cast<float>(Primitive->Bounds.GetBox().ComputeSquaredDistanceToPoint(LensLocation)));
        const float Opacity = Distance >= FadeStartDistance
            ? 1.0f
            : FMath::Lerp(MinFadeOpacity, 1.0f, FMath::Clamp((Distance - FadeFullDistance) / Span, 0.0f, 1.0f));
        const bool bChanged = FMath::Abs(Opacity - Subject.LastOpacity) > 0.01f
            || (Opacity >= 1.0f && Subject.LastOpacity < 1.0f);
        if (bChanged)
        {
            Primitive->SetCustomPrimitiveDataFloat(FadeCustomDataIndex, Opacity);
            Subject.LastOpacity = Opacity;
        }
    }
}

float UTNWKGameplayCameraComponent::SideOf(const AActor* Actor, const FVector& Pivot, float& InOutLastSide) const
{
    if (!Actor)
    {
        InOutLastSide = 0.0f;
        return 0.0f;
    }
    const FVector Right = FRotator(0.0f, Rig.GetViewYaw(), 0.0f).RotateVector(FVector::RightVector);
    const float Lateral = static_cast<float>(FVector::DotProduct(Actor->GetActorLocation() - Pivot, Right));
    if (FMath::Abs(Lateral) >= SideDeadBand || InOutLastSide == 0.0f)
    {
        InOutLastSide = Lateral >= 0.0f ? 1.0f : -1.0f;
    }
    return InOutLastSide;
}

void UTNWKGameplayCameraComponent::GatherTarget(FTNWKCameraRigInput& Out, const FTNWKCameraComfort& Comfort)
{
    AActor* Owner = GetOwner();
    AActor* Target = CameraTarget.IsValid() ? CameraTarget.Get() : Owner;
    FVector Velocity = FVector::ZeroVector;

    if (const ITNWKCameraTarget* AsTarget = Cast<ITNWKCameraTarget>(Target))
    {
        Out.TargetPivot = AsTarget->GetCameraPivotLocation();
        if (Comfort.bHeadBob)
        {
            Out.TargetPivot += AsTarget->GetCameraPivotBob();
        }
        Out.TargetYaw = AsTarget->GetCameraFacingYaw();
        Velocity = AsTarget->GetCameraTargetVelocity();
    }
    else if (Target)
    {
        // Fallback for actors from modules that cannot implement the interface (a horse before its adapter).
        float Radius = 0.0f;
        float HalfHeight = 0.0f;
        Target->GetSimpleCollisionCylinder(Radius, HalfHeight);
        Out.TargetPivot = Target->GetActorLocation() + FVector(0.0, 0.0, HalfHeight * 0.5f);
        Out.TargetYaw = static_cast<float>(Target->GetActorRotation().Yaw);
        Velocity = Target->GetVelocity();
    }

    if (ActiveMode == ETNWKCameraMode::Close)
    {
        if (const USceneComponent* Subject = CloseSubject.Get())
        {
            // The rig adds the profile's pivot offset in target-yaw space; Close profiles carry none.
            Out.TargetPivot = Subject->GetComponentTransform().TransformPosition(CloseFraming.PivotOffset);
            Velocity = FVector::ZeroVector;
        }
    }

    Out.TargetSpeed = static_cast<float>(Velocity.Size2D());
    Out.PartnerSide = SideOf(CarryPartner.Get(), Out.TargetPivot, LastPartnerSide);
    Out.ListenerSide = SideOf(ListenerActor.Get(), Out.TargetPivot, LastListenerSide);
}

// ---------------------------------------------------------------------------------------------------------------
// Per frame

void UTNWKGameplayCameraComponent::GetCameraView(float DeltaTime, FMinimalViewInfo& DesiredView)
{
    SCOPE_CYCLE_COUNTER(STAT_TNWKPlayerCamera);

    const FTNWKCameraComfort& Comfort = UTNWKCameraComfortSettings::Get()->GetComfort();
    RigSettings.HorizontalFOV = Comfort.HorizontalFOV;
    Zoom = FMath::FInterpTo(Zoom, ZoomWanted, DeltaTime, 12.0f);
    RigSettings.DistanceScale = Comfort.GetDistanceScale() * Zoom;
    // With a mouse the hand is always on the view: it only ever turns when the player turns it.
    RigSettings.bAutoRecentre = Comfort.bAutoRecentre && bLookingWithPad;

    FTNWKCameraRigInput Input;
    GatherTarget(Input, Comfort);

    if (!bRigInitialised)
    {
        const FTNWKCameraProfileData& Profile = ProfileCache[static_cast<int32>(ActiveMode)];
        Rig.Reset(Profile, Input.TargetPivot, Input.TargetYaw, Profile.DefaultPitch);
        bRigInitialised = true;
    }

    UWorld* World = GetWorld();
    const FCollisionQueryParams& Params = QueryParams;
    auto Sweep = [World, &Params](const FVector& Start, const FVector& End, float Radius, float& OutFraction) -> bool
    {
        if (!World)
        {
            return false;
        }
        FHitResult Hit;
        if (World->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(Radius), Params))
        {
            OutFraction = Hit.bStartPenetrating ? 0.0f : Hit.Time;
            return true;
        }
        return false;
    };

    FTNWKCameraView View = Rig.Update(DeltaTime, Input, RigSettings, Sweep);

    // An authored close view (pins, card, envelopes) blends over the live rig and back again.
    if (FixedCloseAlpha > 0.0f || FixedCloseTarget > 0.0f)
    {
        const float Step = DeltaTime / FMath::Max(FixedCloseBlendTime, 0.01f);
        FixedCloseAlpha = FMath::Clamp(FixedCloseAlpha + (FixedCloseTarget > FixedCloseAlpha ? Step : -Step), 0.0f, 1.0f);
        if (FMath::Abs(FixedCloseAlpha - FixedCloseTarget) < Step)
        {
            FixedCloseAlpha = FixedCloseTarget;
        }
        View = FTNWKCameraView::Blend(View, FixedCloseView, FMath::SmoothStep(0.0f, 1.0f, FixedCloseAlpha));
    }

    SetWorldLocationAndRotation(View.Location, View.Rotation);
    FieldOfView = View.FieldOfView;
    UpdateFades(View.Location);

    Super::GetCameraView(DeltaTime, DesiredView);
    DesiredView.Rotation.Roll = 0.0;
}

FTNWKCameraView UTNWKGameplayCameraComponent::GetLiveView() const
{
    const APawn* Pawn = Cast<APawn>(GetOwner());
    const APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
    if (PC && PC->PlayerCameraManager && PC->GetViewTarget() == GetOwner())
    {
        const FMinimalViewInfo& Cached = PC->PlayerCameraManager->GetCameraCacheView();
        FTNWKCameraView View;
        View.Location = Cached.Location;
        View.Rotation = Cached.Rotation;
        View.FieldOfView = Cached.FOV;
        return View;
    }
    return Rig.GetLastView();
}

void UTNWKGameplayCameraComponent::ResetToView(const FTNWKCameraView& View, float BlendBackSeconds)
{
    if (!bRigInitialised)
    {
        FTNWKCameraRigInput Input;
        GatherTarget(Input, UTNWKCameraComfortSettings::Get()->GetComfort());
        const FTNWKCameraProfileData& Profile = ProfileCache[static_cast<int32>(ActiveMode)];
        Rig.Reset(Profile, Input.TargetPivot, Input.TargetYaw, Profile.DefaultPitch);
        bRigInitialised = true;
    }
    Rig.ResetToView(View, BlendBackSeconds);

    if (const APawn* Pawn = Cast<APawn>(GetOwner()))
    {
        if (AController* Controller = Pawn->GetController())
        {
            Controller->SetControlRotation(Rig.GetViewRotation());
        }
    }
}

void UTNWKGameplayCameraComponent::BeginFixedCloseView(const FTransform& CameraWorld, float FieldOfViewDegrees, float BlendInSeconds)
{
    FixedCloseView.Location = CameraWorld.GetLocation();
    FixedCloseView.Rotation = CameraWorld.Rotator();
    FixedCloseView.Rotation.Roll = 0.0;
    FixedCloseView.FieldOfView = FMath::Clamp(FieldOfViewDegrees, 5.0f, 110.0f);
    FixedCloseBlendTime = FMath::Max(BlendInSeconds, 0.01f);
    FixedCloseTarget = 1.0f;
}

void UTNWKGameplayCameraComponent::EndFixedCloseView(float BlendOutSeconds)
{
    if (FixedCloseTarget <= 0.0f)
    {
        return;
    }
    FixedCloseBlendTime = FMath::Max(BlendOutSeconds, 0.01f);
    FixedCloseTarget = 0.0f;
}
