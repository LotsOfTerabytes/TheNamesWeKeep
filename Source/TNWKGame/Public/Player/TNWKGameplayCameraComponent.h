#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraComponent.h"
#include "CollisionQueryParams.h"
#include "Player/TNWKCameraProfile.h"
#include "Player/TNWKCameraRig.h"
#include "Player/TNWKPlayerTypes.h"
#include "TNWKGameplayCameraComponent.generated.h"

class ATNWKCameraVolume;
class UPrimitiveComponent;
struct FTNWKCameraComfort;

/**
 * The player's gameplay camera (US-GPL-07): profiles per mode and playable character, collision with a sphere
 * sweep, predictive whiskers and dithered fades, no roll, comfort options, and the contract calls
 * GetLiveView, ResetToView and GetCameraFacing.
 *
 * The camera does its work inside GetCameraView, which the player camera manager calls once per frame after
 * movement, so it never ticks on its own. Cost is tracked under STAT_TNWKPlayerCamera.
 *
 * Fades: player, partner and load primitives within 0.5 m of the lens get a dither opacity in custom primitive
 * data at FadeCustomDataIndex. Their existing masked materials read it with a dither (no translucency, no
 * extra pass). rendering-lighting owns the material function; the index is a proposal for them.
 */
UCLASS(ClassGroup = (TNWK), meta = (BlueprintSpawnableComponent))
class TNWKGAME_API UTNWKGameplayCameraComponent : public UCameraComponent
{
    GENERATED_BODY()

public:
    UTNWKGameplayCameraComponent(const FObjectInitializer& ObjectInitializer);

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void GetCameraView(float DeltaTime, FMinimalViewInfo& DesiredView) override;

    // ---- Player pawn and camera contract ----

    /** The view being rendered: the camera manager's cached view when this camera is the view target, else the rig's last view. */
    UFUNCTION(BlueprintPure, Category = "TNWK|Camera")
    FTNWKCameraView GetLiveView() const;

    /**
     * Hand-back from a scene (US-CIN-02): the next rendered frame is exactly View, then the camera eases to its
     * live framing over BlendBackSeconds. The player's look faces View's yaw and pitch. Roll is dropped.
     */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Camera")
    void ResetToView(const FTNWKCameraView& View, float BlendBackSeconds = 0.8f);

    /** Camera facing (yaw and pitch, no roll): movement, focus, audio listener and AI read it. */
    UFUNCTION(BlueprintPure, Category = "TNWK|Camera")
    FRotator GetCameraFacing() const { return Rig.GetViewRotation(); }

    // ---- Input ----

    /** Applies look in the frame it is sampled, with the comfort invert unless the source already applied it. */
    void AddLookInput(const FTNWKPlayerInputFrame& Frame);

    /** Mouse wheel: each notch brings the camera an eighth closer, or further back. Eased, and kept until changed. */
    void AddZoom(float Steps);
    static constexpr float MinZoom = 0.55f;
    static constexpr float MaxZoom = 1.9f;
    float GetZoom() const { return ZoomWanted; }

    UFUNCTION(BlueprintCallable, Category = "TNWK|Camera")
    void RequestRecentre() { Rig.RequestRecentre(); }

    UFUNCTION(BlueprintCallable, Category = "TNWK|Camera")
    void SwapShoulder() { Rig.SwapShoulder(); }

    /** Look degrees after the comfort invert for the frame's devices. Pure, for tests. */
    static FVector2D ApplyComfortInvert(const FTNWKCameraComfort& Comfort, const FTNWKPlayerInputFrame& Frame);

    // ---- Modes ----

    /** Turn a mode request on or off. The highest-priority active request wins (see ResolveMode). */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Camera")
    void SetModeActive(ETNWKCameraMode Mode, bool bActive, float BlendTimeOverride = -1.0f);

    UFUNCTION(BlueprintPure, Category = "TNWK|Camera")
    ETNWKCameraMode GetActiveMode() const { return ActiveMode; }

    /** Priority: Memory1891, Close, Aim, Talk, Carry, Mounted, Interior, OnFoot. Pure, for tests. */
    static ETNWKCameraMode ResolveMode(uint32 ActiveMask);

    /** Called by the character on a protagonist swap (under cover) to load that character's profiles. */
    void SetPlayableCharacter(ETNWKPlayableCharacter Character, const UTNWKCameraProfileSet* ProfileSet);

    /** Follow another target (a mount). Null follows the owner. The target's preferred mode is requested. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Camera")
    void SetCameraTarget(AActor* NewTarget);

    /** Frame an interactable's CloseView on Subject; EndCloseView returns to the previous mode. */
    void BeginCloseView(const FTNWKCameraCloseFraming& Framing, USceneComponent* Subject);
    void EndCloseView(float BlendTime = 0.5f);

    /**
     * Frame an interactable's authored CloseView: a fixed world camera and FOV from character-animation's
     * GetCloseView (US-ANI-02/08). Blends in over BlendInSeconds; roll is dropped. The rig keeps running underneath,
     * so EndFixedCloseView blends back to the live gameplay framing.
     */
    void BeginFixedCloseView(const FTransform& CameraWorld, float FieldOfViewDegrees, float BlendInSeconds);
    void EndFixedCloseView(float BlendOutSeconds = 0.5f);
    bool IsFixedCloseViewActive() const { return FixedCloseTarget > 0.0f; }

    /** The carry partner (P01's Nell): biases the carry shoulder away from them and fades them near the lens. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Camera")
    void SetCarryPartner(AActor* Partner);

    /** The horse being ridden (null on foot): it never blocks the camera behind its own rider. */
    void SetRiddenActor(AActor* Ridden);

    /** The listener in a stationary conversation: the talk profile favours them in frame. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Camera")
    void SetListener(AActor* Listener);

    /** Add a primitive that fades near the lens (player mesh, partner, load). Also ignored by camera collision. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Camera")
    void AddFadeSubject(UPrimitiveComponent* Primitive);

    UFUNCTION(BlueprintCallable, Category = "TNWK|Camera")
    void RemoveFadeSubject(UPrimitiveComponent* Primitive);

    /** Camera volumes call these on overlap with the owner. */
    void PushVolume(ATNWKCameraVolume* Volume);
    void PopVolume(ATNWKCameraVolume* Volume);

    const FTNWKCameraRig& GetRig() const { return Rig; }
    FTNWKCameraRigSettings& GetRigSettings() { return RigSettings; }

    /** Custom primitive data slot carrying fade opacity (1 opaque .. MinFadeOpacity). */
    UPROPERTY(EditAnywhere, Category = "Camera|Fade")
    int32 FadeCustomDataIndex = 7;

    /** Fade starts at this lens distance (cm): 0.5 m per US-GPL-07. */
    UPROPERTY(EditAnywhere, Category = "Camera|Fade")
    float FadeStartDistance = 50.0f;

    /** Fade is fullest at this lens distance (cm). */
    UPROPERTY(EditAnywhere, Category = "Camera|Fade")
    float FadeFullDistance = 15.0f;

    UPROPERTY(EditAnywhere, Category = "Camera|Fade", meta = (ClampMin = "0", ClampMax = "1"))
    float MinFadeOpacity = 0.15f;

    /** Fallback profile set when the character definition has none. */
    UPROPERTY(EditAnywhere, Category = "Camera")
    TObjectPtr<UTNWKCameraProfileSet> DefaultProfileSet;

    /** Most simultaneous fade subjects. */
    static constexpr int32 MaxFadeSubjects = 8;

private:
    struct FFadeSubject
    {
        TWeakObjectPtr<UPrimitiveComponent> Primitive;
        float LastOpacity = 1.0f;
    };

    void RefreshProfileCache(ETNWKPlayableCharacter Character, const UTNWKCameraProfileSet* ProfileSet);
    void ApplyResolvedMode(float BlendTimeOverride);
    void RebuildQueryParams();
    void UpdateFades(const FVector& LensLocation);
    void GatherTarget(FTNWKCameraRigInput& Out, const FTNWKCameraComfort& Comfort);
    float SideOf(const AActor* Actor, const FVector& Pivot, float& InOutLastSide) const;
    const ATNWKCameraVolume* GetTopVolume() const;

    FTNWKCameraRig Rig;
    FTNWKCameraRigSettings RigSettings;
    float Zoom = 1.0f;
    float ZoomWanted = 1.0f;
    bool bLookingWithPad = false;
    FCollisionQueryParams QueryParams;
    bool bRigInitialised = false;
    bool bProfilesAssigned = false;

    FTNWKCameraProfileData ProfileCache[TNWKCameraModeCount];
    ETNWKPlayableCharacter PlayableCharacter = ETNWKPlayableCharacter::Amos;
    uint32 ModeMask = 1u << static_cast<uint32>(ETNWKCameraMode::OnFoot);
    ETNWKCameraMode ActiveMode = ETNWKCameraMode::OnFoot;

    TWeakObjectPtr<AActor> CameraTarget;
    TWeakObjectPtr<AActor> CarryPartner;
    TWeakObjectPtr<AActor> RiddenActor;
    TWeakObjectPtr<AActor> ListenerActor;
    TWeakObjectPtr<USceneComponent> CloseSubject;
    FTNWKCameraCloseFraming CloseFraming;

    TArray<TWeakObjectPtr<ATNWKCameraVolume>, TInlineAllocator<8>> Volumes;
    TArray<FFadeSubject, TInlineAllocator<MaxFadeSubjects>> FadeSubjects;

    /** Last side seen for the partner and listener, held through a dead band so the shoulder does not flip. */
    float LastPartnerSide = 0.0f;
    float LastListenerSide = 0.0f;

    /** Fixed close view: target view, blend position 0..1, goal (0 or 1) and blend time. */
    FTNWKCameraView FixedCloseView;
    float FixedCloseAlpha = 0.0f;
    float FixedCloseTarget = 0.0f;
    float FixedCloseBlendTime = 0.5f;
};
