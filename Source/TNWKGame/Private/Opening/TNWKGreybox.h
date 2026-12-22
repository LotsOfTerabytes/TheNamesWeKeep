// The Names We Keep: unofficial fan concept. TEMP grey-box people, horses, vehicles and sets for the early playable.
// Everything here is engine basic shapes, coloured by one parameter. It stands in for the character pipeline
// (US-ANI), horse and wagon art (US-HOR) and set art, and must never ship.

#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Actor.h"
#include "TNWKGreybox.generated.h"

class UCapsuleComponent;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UPointLightComponent;
class UPoseableMeshComponent;
class USkeletalMesh;
class UStaticMesh;
class UStaticMeshComponent;

namespace TNWKGreybox
{
    enum class EShape : uint8 { Cube, Cylinder, Sphere, Cone };
    enum class ESurface : uint8 { Plain, Boards, Earth };

    UStaticMesh* Mesh(EShape Shape);
    /** One dynamic instance per colour and surface. Fixed things take their grain from the world, moving ones from the mesh. */
    UMaterialInterface* Material(const FLinearColor& Colour, ESurface Surface = ESurface::Plain, bool bMoves = false);
    ESurface SurfaceFor(const FLinearColor& Colour);
    /** Lit from inside: lamp glass, a window with a lamp behind it, flames. Glow multiplies the colour. */
    UMaterialInterface* GlowMaterial(const FLinearColor& Colour, float Glow);

    // Muted colours only: ember is reserved for fire.
    inline const FLinearColor Earth(0.23f, 0.19f, 0.13f);
    inline const FLinearColor Road(0.32f, 0.27f, 0.19f);
    inline const FLinearColor Wood(0.30f, 0.21f, 0.13f);
    inline const FLinearColor PaleWood(0.46f, 0.36f, 0.24f);
    inline const FLinearColor DarkWood(0.12f, 0.08f, 0.05f);
    inline const FLinearColor Rock(0.27f, 0.25f, 0.23f);
    inline const FLinearColor Scrub(0.16f, 0.20f, 0.10f);
    inline const FLinearColor Iron(0.05f, 0.05f, 0.06f);
    inline const FLinearColor Paper(0.72f, 0.69f, 0.60f);
    inline const FLinearColor Cloth(0.50f, 0.46f, 0.38f);
    inline const FLinearColor Skin(0.42f, 0.28f, 0.20f);

    /** Adds one shape under Parent. Size is the full size in cm. */
    UStaticMeshComponent* Add(AActor& Owner, USceneComponent* Parent, EShape Shape, const FVector& Location, const FVector& Size,
        const FLinearColor& Colour, const FRotator& Rotation = FRotator::ZeroRotator, bool bCollide = false,
        ESurface Surface = ESurface::Plain, bool bMoves = true);
}

class FTNWKBody;

enum class ETNWKGreyPose : uint8
{
    Stand,
    Sit,
    Ride,
    Carry
};

/** A jointed figure of basic shapes that walks when it moves and nods when it speaks. Feet at the origin, facing +X. */
UCLASS(NotBlueprintable)
class UTNWKGreyboxFigure : public USceneComponent
{
    GENERATED_BODY()

public:
    UTNWKGreyboxFigure();

    /** Art names a finished figure (/Game/Art/Figures/SK_<Art>). With none made, the figure is built of basic shapes. */
    void BuildPerson(const FLinearColor& Coat, bool bHat, bool bSkirt, float HeightScale, const FString& Art = FString());
    void BuildHorse(const FLinearColor& Coat, const FString& Art = FString());

    void SetPose(ETNWKGreyPose InPose) { Pose = InPose; }
    void SetSpeaking(bool bInSpeaking) { bSpeaking = bInSpeaking; }
    bool IsSpeaking() const { return bSpeaking; }
    /** A person's palms on two places in the world, left and right; unset lets them hang and swing. */
    void SetHands(const TOptional<FVector>& Left, const TOptional<FVector>& Right)
    {
        Hands[0] = Left;
        Hands[1] = Right;
    }
    /** What a thing in the hand hangs from: the forearm runs down its -Z, the palm 28 cm along. Null for a horse. */
    USceneComponent* GetForearm(int32 Side) const { return bHorse || !Elbows.IsValidIndex(Side) ? nullptr : Elbows[Side].Get(); }
    USceneComponent* GetTrunk() const { return Spine; }
    /** Eyes on a place in the world; unset looks about. */
    void SetLookAt(const TOptional<FVector>& Where) { LookAt = Where; }

    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
    USceneComponent* Pivot(USceneComponent* Parent, const FVector& Location);
    /** People move by the character department's body (US-ANI-03): planted feet, leans, looks and gestures. */
    void TickPerson(float DeltaTime);

    /** Puts a finished figure over the joints. False when there is no such art. */
    bool WearSkin(USkeletalMesh* Art, const TArray<TPair<FName, USceneComponent*>>& Bones);
    /** The skin takes the joints' pose. */
    void PoseSkin();
    /** A joint's place in this figure's own space, before its scale. */
    FTransform JointPlace(const USceneComponent* Joint) const;

    struct FSkinBone
    {
        int32 Parent = INDEX_NONE;
        FTransform Rest;
        /** From the joint to the bone, as they stood when the skin was put on. */
        FTransform FromJoint;
        TWeakObjectPtr<USceneComponent> Joint;
    };
    TArray<FSkinBone> SkinBones;
    UPROPERTY(Transient)
    TObjectPtr<UPoseableMeshComponent> Worn;

    TSharedPtr<FTNWKBody> Body;
    TOptional<FVector> LookAt;
    TOptional<FVector> Hands[2];

    /** Hips and knees: two for a person, four for a horse (front pair first). */
    UPROPERTY(Transient)
    TArray<TObjectPtr<USceneComponent>> Hips;
    UPROPERTY(Transient)
    TArray<TObjectPtr<USceneComponent>> Knees;
    UPROPERTY(Transient)
    TArray<TObjectPtr<USceneComponent>> Shoulders;
    UPROPERTY(Transient)
    TArray<TObjectPtr<USceneComponent>> Elbows;
    UPROPERTY(Transient)
    TObjectPtr<USceneComponent> Spine;
    UPROPERTY(Transient)
    TObjectPtr<USceneComponent> Neck;

    ETNWKGreyPose Pose = ETNWKGreyPose::Stand;
    FVector LastLocation = FVector::ZeroVector;
    float Speed = 0.0f;
    float Phase = 0.0f;
    float TalkPhase = 0.0f;
    float Breath = 0.0f;
    bool bSpeaking = false;
    bool bHorse = false;
    bool bHasLast = false;
};

/** A collection of shapes with one root: a set, a table, a door. */
UCLASS(NotBlueprintable)
class ATNWKGreyboxSet : public AActor
{
    GENERATED_BODY()

public:
    ATNWKGreyboxSet();

    UStaticMeshComponent* Add(TNWKGreybox::EShape Shape, const FVector& Location, const FVector& Size, const FLinearColor& Colour,
        const FRotator& Rotation = FRotator::ZeroRotator, bool bCollide = false);
    /** How many pieces the set has so far: a mark to give Cover. */
    int32 Mark() const { return Pieces.Num(); }
    /**
     * Puts a finished thing in place of every piece added since Mark. They stay, unseen, for what they stop and hold up.
     * Does nothing when that art isn't made.
     */
    UStaticMeshComponent* Cover(int32 Mark, const TCHAR* Mesh, const FVector& Location = FVector::ZeroVector, const FRotator& Rotation = FRotator::ZeroRotator, const FVector& Scale = FVector::OneVector);
    /** Many copies of one shape, no collision (scrub, stones, fence posts). */
    void Scatter(TNWKGreybox::EShape Shape, const FLinearColor& Colour, const TArray<FTransform>& Transforms);
    /** Never moves: its grain is laid out in the world, so neighbouring pieces match. Set before adding shapes. */
    void SetFixed() { bFixed = true; }

private:
    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> Pieces;
    bool bFixed = false;
};

/**
 * A named person. Walks round what is in the way, and is solid to the player, but gives way to anyone who keeps pushing: nobody
 * blocks a doorway for more than a moment (US-AI-03).
 */
UCLASS(NotBlueprintable)
class ATNWKGreyboxPerson : public AActor
{
    GENERATED_BODY()

public:
    ATNWKGreyboxPerson();
    virtual void Tick(float DeltaSeconds) override;

    void Setup(FName InId, const FText& Name, const FLinearColor& Coat, bool bHat, bool bSkirt, float HeightScale = 1.0f, const FString& Art = FString());

    FName GetPersonId() const { return PersonId; }
    UTNWKGreyboxFigure* GetFigure() const { return Figure; }

    /** Puts the person here at once, standing. Used behind covers and for followers. */
    void Place(const FVector& Location, float Yaw);
    void Sit(const FVector& Location, float Yaw, float SeatHeight = 46.0f);
    void WalkTo(const FVector& Location, float SpeedCmPerSecond = 140.0f);
    /** Stops where they are. */
    void StandStill()
    {
        bWalking = false;
        Way.Reset();
    }
    /** On or off a horse of their own. */
    void SetOnHorse(bool bOnHorse);
    void LookAt(const AActor* Target) { LookTarget = Target; }
    const FText& GetDisplayName() const { return DisplayName; }
    /** Just above the hat, for the HUD's name. */
    FVector GetNameLocation() const { return GetActorLocation() + FVector(0, 0, NameHeight); }
    bool IsWalking() const { return bWalking; }
    bool IsOnHorse() const;
    /** How close another body can come, before they give way. */
    static constexpr float BodyRadius = 24.0f;
    bool IsSeated() const { return bSeated; }

private:
    UPROPERTY(Transient)
    TObjectPtr<UTNWKGreyboxFigure> Figure;
    UPROPERTY(Transient)
    TObjectPtr<UTNWKGreyboxFigure> Horse;
    /** Keeps the engine shapes in packaged builds: everything else here loads them by name. */
    UPROPERTY()
    TArray<TObjectPtr<UObject>> CookedShapes;

    FText DisplayName;
    float NameHeight = 198.0f;
    FName PersonId;
    TWeakObjectPtr<const AActor> LookTarget;
    /** Solid while they are up and about, and let go when they step aside. */
    void TickBody(float DeltaSeconds);

    UPROPERTY(Transient)
    TObjectPtr<UCapsuleComponent> Bulk;
    float Pushed = 0.0f;
    bool bStoodAside = false;
    /** The corners still to turn; the last is the destination. */
    TArray<FVector> Way;
    FVector Destination = FVector::ZeroVector;
    float WalkSpeed = 0.0f;
    bool bWalking = false;
    bool bSeated = false;
};

/**
 * A campfire: a ring of stones that is cold by day. TEMP stand-in for the Fire System (US-GPL), and until that lands the only
 * thing in the game that may light anything in fire's own colour. The flicker is slow and shallow on purpose: it moves about
 * seven percent, under twice a second, so it can never count as a flash.
 */
UCLASS(NotBlueprintable)
class ATNWKGreyboxFire : public AActor
{
    GENERATED_BODY()

public:
    ATNWKGreyboxFire();
    virtual void Tick(float DeltaSeconds) override;

    void Build();
    void SetLit(bool bInLit);
    bool IsLit() const { return bLit; }

private:
    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> Flames;
    UPROPERTY(Transient)
    TObjectPtr<UPointLightComponent> Light;
    float Age = 0.0f;
    bool bLit = false;
};

/** Rosa's freight wagon and the company coach: a box on wheels behind two horses, driven along its own +X. */
UCLASS(NotBlueprintable)
class ATNWKGreyboxWagon : public AActor
{
    GENERATED_BODY()

public:
    ATNWKGreyboxWagon();
    virtual void Tick(float DeltaSeconds) override;

    void Build(bool bCoach);
    /** Seats someone on the driving bench: 0 left, 1 right. */
    void Seat(ATNWKGreyboxPerson* Person, int32 Slot);
    void SetTargetSpeed(float CmPerSecond) { TargetSpeed = CmPerSecond; }
    void StopNow() { TargetSpeed = 0.0f; Speed = 0.0f; }
    float GetSpeed() const { return Speed; }
    /** In front of the lead horses. */
    FVector GetLeadLocation() const { return GetActorLocation() + GetActorForwardVector() * 420.0; }

private:
    UPROPERTY(Transient)
    TArray<TObjectPtr<USceneComponent>> Wheels;

    float TargetSpeed = 0.0f;
    float Speed = 0.0f;
    float BenchHeight = 150.0f;
};
