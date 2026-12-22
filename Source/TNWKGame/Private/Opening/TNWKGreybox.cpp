#include "Opening/TNWKGreybox.h"
#include "Locomotion/TNWKBody.h"
#include "Opening/TNWKArt.h"
#include "Opening/TNWKOpeningSound.h"
#include "Opening/TNWKSolid.h"

#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

namespace TNWKGreybox
{
    UStaticMesh* Mesh(EShape Shape)
    {
        switch (Shape)
        {
        case EShape::Cylinder: return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
        case EShape::Sphere: return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
        case EShape::Cone: return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
        default: return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
        }
    }

    /** Which grain a colour gets: browns are boards, tans are earth, everything else is plain. */
    ESurface SurfaceFor(const FLinearColor& Colour)
    {
        const float Warm = Colour.R / FMath::Max(Colour.B, 0.01f);
        const float Pale = Colour.G / FMath::Max(Colour.R, 0.01f);
        return Warm > 1.85f && Pale < 0.81f ? ESurface::Boards : Warm > 1.12f && Warm < 1.9f && Pale > 0.8f && Colour.R < 0.45f ? ESurface::Earth : ESurface::Plain;
    }

    UMaterialInterface* Material(const FLinearColor& Colour, ESurface Surface, bool bMoves)
    {
        // Weak: a map change may collect an instance; it is then made again.
        static TMap<TPair<FColor, int32>, TWeakObjectPtr<UMaterialInstanceDynamic>> Cache;
        const TPair<FColor, int32> Key(Colour.ToFColor(false), static_cast<int32>(Surface) * 2 + (bMoves ? 1 : 0));
        if (const TWeakObjectPtr<UMaterialInstanceDynamic>* Found = Cache.Find(Key); Found && Found->IsValid())
        {
            return Found->Get();
        }
        UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Maps/Proof/TEMP_M_Grain.TEMP_M_Grain"));
        if (!Base)
        {
            Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
        }
        if (!Base)
        {
            return nullptr;
        }
        UMaterialInstanceDynamic* Instance = UMaterialInstanceDynamic::Create(Base, GetTransientPackage());
        Instance->SetVectorParameterValue(TEXT("Color"), Colour);
        const bool bBoards = Surface == ESurface::Boards;
        Instance->SetScalarParameterValue(TEXT("Grain"), Surface == ESurface::Plain ? 0.0f : bBoards ? 0.55f : 0.50f);
        Instance->SetScalarParameterValue(TEXT("Tile"), bBoards ? 170.0f : 900.0f);
        Instance->SetScalarParameterValue(TEXT("MeshUV"), bMoves ? 1.0f : 0.0f); // A grain fixed in the world would swim over a carried table.
        if (UTexture* Texture = LoadObject<UTexture>(nullptr, bBoards ? TEXT("/Game/Maps/Proof/TEMP_T_Boards.TEMP_T_Boards") : TEXT("/Game/Maps/Proof/TEMP_T_Earth.TEMP_T_Earth")))
        {
            Instance->SetTextureParameterValue(TEXT("GrainMap"), Texture);
        }
        Cache.Add(Key, Instance);
        return Instance;
    }

    UMaterialInterface* GlowMaterial(const FLinearColor& Colour, float Glow)
    {
        UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Maps/Proof/TEMP_M_Grain.TEMP_M_Grain"));
        if (!Base) { return Material(Colour); }
        UMaterialInstanceDynamic* Instance = UMaterialInstanceDynamic::Create(Base, GetTransientPackage());
        Instance->SetVectorParameterValue(TEXT("Color"), Colour);
        Instance->SetScalarParameterValue(TEXT("Glow"), Glow);
        return Instance;
    }

    UStaticMeshComponent* Add(AActor& Owner, USceneComponent* Parent, EShape Shape, const FVector& Location, const FVector& Size,
        const FLinearColor& Colour, const FRotator& Rotation, bool bCollide, ESurface Surface, bool bMoves)
    {
        UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(&Owner);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetStaticMesh(Mesh(Shape));
        Part->SetMaterial(0, Material(Colour, Surface, bMoves));
        if (Size.GetMax() < 14.0)
        {
            // Buttons, eyes, hands: not worth a shadow, nor drawing from across the yard.
            Part->SetCastShadow(false);
            Part->SetCullDistance(3500.0f);
        }
        Part->SetCanEverAffectNavigation(false);
        Part->SetCollisionProfileName(bCollide ? TEXT("BlockAll") : TEXT("NoCollision"));
        Part->SetupAttachment(Parent);
        Part->SetRelativeLocationAndRotation(Location, Rotation);
        Part->SetRelativeScale3D(Size / 100.0);
        Part->RegisterComponent();
        return Part;
    }
}

using TNWKGreybox::EShape;

// ---------------------------------------------------------------------------------------------------------------
// Figure

UTNWKGreyboxFigure::UTNWKGreyboxFigure()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

USceneComponent* UTNWKGreyboxFigure::Pivot(USceneComponent* Parent, const FVector& Location)
{
    USceneComponent* Joint = NewObject<USceneComponent>(GetOwner());
    Joint->SetMobility(EComponentMobility::Movable);
    Joint->SetupAttachment(Parent);
    Joint->SetRelativeLocation(Location);
    Joint->RegisterComponent();
    return Joint;
}

FTransform UTNWKGreyboxFigure::JointPlace(const USceneComponent* Joint) const
{
    FTransform Place = FTransform::Identity;
    for (const USceneComponent* Each = Joint; Each && Each != this; Each = Each->GetAttachParent()) { Place = Place * Each->GetRelativeTransform(); }
    return Place;
}

bool UTNWKGreyboxFigure::WearSkin(USkeletalMesh* Art, const TArray<TPair<FName, USceneComponent*>>& Bones)
{
    if (!Art) { return false; }
    Worn = NewObject<UPoseableMeshComponent>(GetOwner());
    Worn->SetMobility(EComponentMobility::Movable);
    Worn->SetSkinnedAssetAndUpdate(Art);
    Worn->SetCollisionProfileName(TEXT("NoCollision"));
    Worn->SetCanEverAffectNavigation(false);
    Worn->SetupAttachment(this);
    Worn->RegisterComponent();

    const FReferenceSkeleton& Frame = Art->GetRefSkeleton();
    TArray<FTransform> Places;
    for (int32 Index = 0; Index < Frame.GetNum(); ++Index)
    {
        FSkinBone& Bone = SkinBones.AddDefaulted_GetRef();
        Bone.Parent = Frame.GetParentIndex(Index);
        Bone.Rest = Frame.GetRefBonePose()[Index];
        Places.Add(Bone.Parent == INDEX_NONE ? Bone.Rest : Bone.Rest * Places[Bone.Parent]);
        const TPair<FName, USceneComponent*>* Mine = Bones.FindByPredicate([&Frame, Index](const TPair<FName, USceneComponent*>& Each) { return Each.Key == Frame.GetBoneName(Index); });
        if (Mine)
        {
            Bone.Joint = Mine->Value;
            Bone.FromJoint = Places[Index] * JointPlace(Mine->Value).Inverse();
        }
    }
    PoseSkin();
    return true;
}

void UTNWKGreyboxFigure::PoseSkin()
{
    if (!Worn || Worn->BoneSpaceTransforms.Num() != SkinBones.Num()) { return; }
    TArray<FTransform, TInlineAllocator<24>> Places;
    for (int32 Index = 0; Index < SkinBones.Num(); ++Index)
    {
        const FSkinBone& Bone = SkinBones[Index];
        const FTransform Parent = Bone.Parent == INDEX_NONE ? FTransform::Identity : Places[Bone.Parent];
        const USceneComponent* Joint = Bone.Joint.Get();
        Places.Add(Joint ? Bone.FromJoint * JointPlace(Joint) : Bone.Rest * Parent);
        Worn->BoneSpaceTransforms[Index] = Places[Index].GetRelativeTransform(Parent);
    }
    Worn->MarkRefreshTransformDirty();

    // How finely to draw it, by how near the camera is: the engine's own guess turns rough far too soon for faces.
    const APlayerController* Eyes = GetWorld()->GetFirstPlayerController();
    if (Eyes && Eyes->PlayerCameraManager)
    {
        const double Far = FVector::Dist(Eyes->PlayerCameraManager->GetCameraLocation(), GetComponentLocation()) * FMath::Tan(FMath::DegreesToRadians(Eyes->PlayerCameraManager->GetFOVAngle() * 0.5));
        const int32 Level = Far < 900.0 ? 1 : Far < 2200.0 ? 2 : Far < 5500.0 ? 3 : 4; // One is the finest: nought would mean no preference.
        if (Worn->GetForcedLOD() != Level) { Worn->SetForcedLOD(Level); }
    }
}

void UTNWKGreyboxFigure::BuildPerson(const FLinearColor& Coat, bool bHat, bool bSkirt, float HeightScale, const FString& Art)
{
    using namespace TNWKGreybox;
    AActor& Owner = *GetOwner();
    USkeletalMesh* const Finished = TNWKArt::Figure(Art);
    const FLinearColor Trousers(0.10f, 0.09f, 0.08f);
    const FLinearColor Boots(0.045f, 0.032f, 0.024f);
    const FLinearColor Hair(0.055f, 0.035f, 0.022f);
    const FLinearColor Shirt = Cloth * 0.95f;
    const auto Part = [&Owner, Finished](USceneComponent* On, EShape Shape, const FVector& At, const FVector& Size, const FLinearColor& Colour, const FRotator& Turn = FRotator::ZeroRotator)
    {
        if (Finished) { return; } // Joints only: the finished figure hangs on them.
        TNWKGreybox::Add(Owner, On, Shape, At, Size, Colour, Turn);
    };

    // Trunk: hips, waist, chest and the round of the shoulders, on a spine that breathes and leans.
    Spine = Pivot(this, FVector(0, 0, 92));
    Part(Spine, EShape::Sphere, FVector(0, 0, -1), FVector(27, 36, 28), bSkirt ? Coat * 0.8f : Trousers);
    Part(Spine, EShape::Cylinder, FVector(0, 0, 14), FVector(24, 33, 28), Coat);
    Part(Spine, EShape::Sphere, FVector(1, 0, 32), FVector(30, 43, 42), Coat);
    Part(Spine, EShape::Sphere, FVector(0, 0, 44), FVector(22, 47, 19), Coat);
    Part(Spine, EShape::Cylinder, FVector(0, 0, 5), FVector(27.5, 36, 5), Boots); // Belt.
    if (bSkirt)
    {
        Part(this, EShape::Cone, FVector(0, 0, 60), FVector(64, 66, 108), Coat * 0.72f);
        Part(this, EShape::Cylinder, FVector(0, 0, 8), FVector(58, 60, 5), Coat * 0.55f); // Hem.
        Part(Spine, EShape::Sphere, FVector(2, 0, 51), FVector(17, 19, 9), Shirt);        // Collar.
    }
    else
    {
        Part(Spine, EShape::Cylinder, FVector(-1, 0, -8), FVector(30, 39, 26), Coat * 0.92f); // Coat skirts.
        Part(Spine, EShape::Sphere, FVector(9, 0, 33), FVector(16, 15, 36), Shirt);
        Part(Spine, EShape::Sphere, FVector(3, 0, 51), FVector(18, 19, 9), Coat * 0.45f);     // Neckerchief.
        Part(Spine, EShape::Cube, FVector(14, 0, 5), FVector(2, 5, 4), Paper * 0.7f);
    }

    Neck = Pivot(Spine, FVector(0, 0, 52));
    Part(Neck, EShape::Cylinder, FVector(0, 0, 3), FVector(10, 10, 12), Skin * 0.9f);
    Part(Neck, EShape::Sphere, FVector(1, 0, 17), FVector(20, 16.5, 24), Skin);
    Part(Neck, EShape::Sphere, FVector(4, 0, 10), FVector(13, 12, 11), Skin);                 // Jaw.
    Part(Neck, EShape::Sphere, FVector(11.5, 0, 15.5), FVector(4.5, 3.2, 6), Skin * 0.95f);   // Nose.
    Part(Neck, EShape::Cube, FVector(10.2, 0, 9.6), FVector(1.6, 5, 0.9), Skin * 0.45f);      // Mouth.
    for (const double Side : { -1.0, 1.0 })
    {
        Part(Neck, EShape::Sphere, FVector(9.6, 3.7 * Side, 18.5), FVector(2.4, 2.9, 2.2), Iron * 0.5f);
        Part(Neck, EShape::Cube, FVector(10.0, 3.8 * Side, 21), FVector(1.6, 4.2, 1.0), Hair);
        Part(Neck, EShape::Sphere, FVector(0, 8.2 * Side, 16.5), FVector(4, 2.4, 6), Skin * 0.9f);
    }
    Part(Neck, EShape::Sphere, FVector(-2, 0, 20.5), FVector(21, 18.5, 20), Hair);
    if (bSkirt) { Part(Neck, EShape::Sphere, FVector(-11, 0, 19), FVector(10, 11, 10), Hair); } // Pinned up.
    if (bHat)
    {
        Part(Neck, EShape::Cylinder, FVector(0, 0, 25.5), FVector(41, 36, 1.6), DarkWood * 1.3f);
        Part(Neck, EShape::Cylinder, FVector(-0.5, 0, 31), FVector(21, 18.5, 11), DarkWood * 1.3f);
        Part(Neck, EShape::Sphere, FVector(-0.5, 0, 36), FVector(20.5, 18, 9), DarkWood * 1.3f);
        Part(Neck, EShape::Cylinder, FVector(-0.5, 0, 27.8), FVector(21.8, 19.2, 3), Boots);
    }

    for (const double Side : { -1.0, 1.0 })
    {
        USceneComponent* Hip = Pivot(this, FVector(0, 9 * Side, 88));
        USceneComponent* Knee = Pivot(Hip, FVector(0, 0, -43));
        if (!bSkirt)
        {
            Part(Hip, EShape::Cylinder, FVector(0, 0, -20), FVector(16, 15.5, 44), Trousers);
            Part(Knee, EShape::Sphere, FVector::ZeroVector, FVector(14.5, 14, 15), Trousers);
        }
        Part(Knee, EShape::Cylinder, FVector(-0.5, 0, -14), FVector(12.5, 12, 30), Trousers);
        Part(Knee, EShape::Cylinder, FVector(-0.5, 0, -29), FVector(12.5, 12, 18), Boots);
        Part(Knee, EShape::Sphere, FVector(5, 0, -40), FVector(26, 10.5, 10), Boots);
        Hips.Add(Hip);
        Knees.Add(Knee);

        USceneComponent* Shoulder = Pivot(Spine, FVector(0, 22.5 * Side, 44));
        Part(Shoulder, EShape::Sphere, FVector(0, 0, -1), FVector(14.5, 13, 15), Coat * 0.94f);
        Part(Shoulder, EShape::Cylinder, FVector(0, 0, -14), FVector(11.5, 11, 28), Coat * 0.94f);
        USceneComponent* Elbow = Pivot(Shoulder, FVector(0, 0, -28));
        Part(Elbow, EShape::Sphere, FVector::ZeroVector, FVector(11, 10.5, 11), Coat * 0.94f);
        Part(Elbow, EShape::Cylinder, FVector(0, 0, -11), FVector(9.5, 9, 23), Coat * 0.94f);
        Part(Elbow, EShape::Cylinder, FVector(0, 0, -22), FVector(9.2, 8.8, 3), Shirt);
        Part(Elbow, EShape::Sphere, FVector(0.5, 0, -28), FVector(8, 5.5, 12), Skin);
        Shoulders.Add(Shoulder);
        Elbows.Add(Elbow);
    }
    if (Finished)
    {
        WearSkin(Finished, { { TEXT("spine"), Spine }, { TEXT("neck"), Neck }, { TEXT("hip_l"), Hips[0] }, { TEXT("hip_r"), Hips[1] }, { TEXT("knee_l"), Knees[0] }, { TEXT("knee_r"), Knees[1] },
            { TEXT("shoulder_l"), Shoulders[0] }, { TEXT("shoulder_r"), Shoulders[1] }, { TEXT("elbow_l"), Elbows[0] }, { TEXT("elbow_r"), Elbows[1] } });
    }
    Phase = FMath::FRandRange(0.0f, 6.0f); // Nobody breathes in step.
    Breath = FMath::FRandRange(0.0f, 6.0f);
    SetRelativeScale3D(FVector(HeightScale));
    FTNWKFigureProportions Lengths;
    Lengths.Scale = HeightScale;
    Body = MakeShared<FTNWKBody>(Lengths, FMath::Rand());
}

void UTNWKGreyboxFigure::BuildHorse(const FLinearColor& Coat, const FString& Art)
{
    using namespace TNWKGreybox;
    AActor& Owner = *GetOwner();
    USkeletalMesh* const Finished = TNWKArt::Figure(Art);
    bHorse = true;
    Phase = FMath::FRandRange(0.0f, 6.0f);
    const FLinearColor Dark = Coat * 0.45f;
    const auto Part = [&Owner, Finished](USceneComponent* On, EShape Shape, const FVector& At, const FVector& Size, const FLinearColor& Colour, const FRotator& Turn = FRotator::ZeroRotator)
    {
        if (Finished) { return; }
        TNWKGreybox::Add(Owner, On, Shape, At, Size, Colour, Turn);
    };
    Part(this, EShape::Sphere, FVector(0, 0, 118), FVector(150, 56, 62), Coat);
    Part(this, EShape::Sphere, FVector(50, 0, 118), FVector(68, 52, 68), Coat);   // Chest.
    Part(this, EShape::Sphere, FVector(-50, 0, 124), FVector(76, 58, 66), Coat);  // Rump.
    Part(this, EShape::Cylinder, FVector(-6, 0, 143), FVector(74, 58, 12), Cloth * 0.55f); // Blanket.
    Part(this, EShape::Sphere, FVector(-8, 0, 152), FVector(56, 36, 14), DarkWood);        // Saddle.
    Part(this, EShape::Sphere, FVector(-32, 0, 157), FVector(12, 32, 16), DarkWood);
    Part(this, EShape::Cylinder, FVector(17, 0, 160), FVector(6, 6, 12), DarkWood);
    Neck = Pivot(this, FVector(62, 0, 132));
    Part(Neck, EShape::Cylinder, FVector(22, 0, 26), FVector(34, 21, 80), Coat, FRotator(-40, 0, 0));
    Part(Neck, EShape::Sphere, FVector(46, 0, 56), FVector(36, 21, 30), Coat, FRotator(-30, 0, 0));
    Part(Neck, EShape::Cylinder, FVector(64, 0, 45), FVector(20, 16, 40), Coat, FRotator(58, 0, 0));
    Part(Neck, EShape::Sphere, FVector(79, 0, 36), FVector(20, 16, 17), Dark);    // Muzzle.
    Part(Neck, EShape::Cube, FVector(6, 0, 40), FVector(9, 5, 78), Dark, FRotator(-40, 0, 0)); // Mane.
    for (const double Side : { -1.0, 1.0 })
    {
        Part(Neck, EShape::Cone, FVector(39, 6 * Side, 73), FVector(6, 5, 13), Coat, FRotator(-8, 0, 0));
        Part(Neck, EShape::Sphere, FVector(55, 9 * Side, 56), FVector(4, 3, 4), Iron * 0.4f);
    }
    Part(this, EShape::Sphere, FVector(-90, 0, 108), FVector(16, 13, 74), Dark, FRotator(-12, 0, 0)); // Tail.
    for (const double End : { 54.0, -58.0 })
    {
        for (const double Side : { -1.0, 1.0 })
        {
            USceneComponent* Hip = Pivot(this, FVector(End, 17 * Side, 100));
            Part(Hip, EShape::Sphere, FVector(0, 0, -8), FVector(27, 19, 52), Coat);
            Part(Hip, EShape::Cylinder, FVector(0, 0, -32), FVector(14, 12, 34), Coat);
            USceneComponent* Knee = Pivot(Hip, FVector(0, 0, -48));
            Part(Knee, EShape::Sphere, FVector::ZeroVector, FVector(13, 11, 14), Coat * 0.8f);
            Part(Knee, EShape::Cylinder, FVector(0, 0, -21), FVector(8.5, 8, 42), Dark);
            Part(Knee, EShape::Cone, FVector(1, 0, -43), FVector(17, 15, 22), Iron);
            Hips.Add(Hip);
            Knees.Add(Knee);
        }
    }
    // Front pair first, left before right.
    WearSkin(Finished, { { TEXT("neck"), Neck }, { TEXT("hip_fl"), Hips[0] }, { TEXT("hip_fr"), Hips[1] }, { TEXT("hip_bl"), Hips[2] }, { TEXT("hip_br"), Hips[3] },
        { TEXT("knee_fl"), Knees[0] }, { TEXT("knee_fr"), Knees[1] }, { TEXT("knee_bl"), Knees[2] }, { TEXT("knee_br"), Knees[3] } });
}

void UTNWKGreyboxFigure::TickPerson(float DeltaTime)
{
    FTNWKBodyInput In;
    In.DeltaSeconds = DeltaTime;
    In.Location = GetComponentLocation();
    In.YawDegrees = GetComponentRotation().Yaw;
    In.Pose = Pose == ETNWKGreyPose::Sit ? ETNWKBodyPose::Sit : Pose == ETNWKGreyPose::Ride ? ETNWKBodyPose::Ride : ETNWKBodyPose::OnFoot;
    In.bSpeaking = bSpeaking;
    In.bLook = LookAt.IsSet();
    if (LookAt.IsSet()) { In.LookAt = LookAt.GetValue(); }
    // Only the player walks the hills; everyone else keeps to level ground.
    const FTNWKWorldGroundProbe Ground(GetWorld(), GetOwner());
    if (GetOwner()->IsA<APawn>()) { In.Ground = &Ground; }
    if (Pose == ETNWKGreyPose::Carry)
    {
        In.LoadKg = 24.0;
        In.LoadSize = ETNWKSizeClass::HeavyLong;
        for (int32 Side = 0; Side < 2; ++Side)
        {
            In.bHold[Side] = true;
            In.HoldAt[Side] = GetComponentTransform().TransformPosition(FVector(38.0, Side == 0 ? -24.0 : 24.0, 82.0));
        }
    }
    for (int32 Side = 0; Side < 2; ++Side)
    {
        if (!Hands[Side].IsSet()) { continue; }
        In.bHold[Side] = true;
        In.HoldAt[Side] = Hands[Side].GetValue();
    }
    const FTNWKBodyOutput& Now = Body->Tick(In);

    FTNWKFigureJoints Joints;
    Joints.Spine = Spine;
    Joints.Neck = Neck;
    for (int32 Side = 0; Side < 2; ++Side)
    {
        Joints.Hip[Side] = Hips[Side];
        Joints.Knee[Side] = Knees[Side];
        Joints.Shoulder[Side] = Shoulders[Side];
        Joints.Elbow[Side] = Elbows[Side];
        if (Now.bFootDown[Side] && In.Pose == ETNWKBodyPose::OnFoot)
        {
            if (UTNWKOpeningSound* Sound = UTNWKOpeningSound::Get(GetWorld()))
            {
                const FVector At = Now.FootAt[Side];
                const bool bBoards = FMath::Abs(At.X) < 400.0 && FMath::Abs(At.Y - 1200.0) < 300.0; // The reading room's floor.
                Sound->PlayAt(bBoards ? ETNWKSynthSound::StepWood : ETNWKSynthSound::StepDirt, At, 0.32f * FMath::Lerp(0.6f, 1.0f, FMath::Clamp(Now.FootWeight[Side], 0.0f, 1.0f)));
            }
        }
    }
    Joints.Wear(Now.Pose);
    PoseSkin();
}

void UTNWKGreyboxFigure::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    if (DeltaTime <= 0.0f || Hips.IsEmpty())
    {
        return;
    }
    const FVector Now = GetComponentLocation();
    const float Measured = bHasLast ? static_cast<float>(FVector::Dist2D(Now, LastLocation)) / DeltaTime : 0.0f;
    LastLocation = Now;
    bHasLast = true;
    if (GetOwner()->IsHidden() || (bHorse && !IsVisible()))
    {
        return; // Nobody is looking: a crowd in another set costs nothing.
    }
    if (Body.IsValid())
    {
        TickPerson(DeltaTime);
        return;
    }
    Speed = FMath::FInterpTo(Speed, Measured > 2500.0f ? 0.0f : Measured, DeltaTime, 10.0f); // A teleport is not a sprint.

    const bool bOnFoot = bHorse || Pose == ETNWKGreyPose::Stand || Pose == ETNWKGreyPose::Carry;
    const float Pace = bOnFoot ? Speed : 0.0f;
    const float Stride = bHorse ? 230.0f : 145.0f;
    const float Before = Phase;
    Phase += Pace / Stride * PI * DeltaTime;
    const float Swing = FMath::Clamp(Pace / (bHorse ? 350.0f : 260.0f), 0.0f, 1.0f) * (bHorse ? 28.0f : 34.0f);
    if (Pace > 35.0f)
    {
        // A foot lands twice a cycle; a trotting horse puts down a pair each time, a hair apart.
        if (FMath::FloorToInt32(Before / PI) != FMath::FloorToInt32(Phase / PI))
        {
            if (UTNWKOpeningSound* Sound = UTNWKOpeningSound::Get(GetWorld()))
            {
                const bool bBoards = FMath::Abs(Now.X) < 400.0 && FMath::Abs(Now.Y - 1200.0) < 300.0; // The reading room's floor.
                Sound->PlayAt(bHorse ? ETNWKSynthSound::Hoof : bBoards ? ETNWKSynthSound::StepWood : ETNWKSynthSound::StepDirt, Now,
                    (bHorse ? 0.50f : 0.32f) * FMath::GetMappedRangeValueClamped(FVector2f(35.0f, 300.0f), FVector2f(0.6f, 1.0f), Pace));
            }
        }
    }
    if (Phase > 200.0f * PI) { Phase -= 200.0f * PI; }

    const float Ease = 1.0f - FMath::Exp(-9.0f * DeltaTime); // Limbs settle into a new pose instead of snapping.
    const auto Move = [Ease](USceneComponent* Joint, const FRotator& To)
    {
        if (Joint) { Joint->SetRelativeRotation(FQuat::Slerp(Joint->GetRelativeRotation().Quaternion(), To.Quaternion(), Ease)); }
    };
    for (int32 Index = 0; Index < Hips.Num(); ++Index)
    {
        // Diagonal pairs move together: two legs alternate, four legs trot.
        const bool bOdd = bHorse ? (Index == 1 || Index == 2) : (Index == 1);
        const float Wave = FMath::Sin(Phase + (bOdd ? PI : 0.0f));
        FRotator Hip(Wave * Swing, 0.0f, 0.0f);
        float Knee = -Swing * 1.1f * FMath::Max(0.0f, FMath::Cos(Phase + (bOdd ? PI : 0.0f)));
        if (!bHorse && Pose == ETNWKGreyPose::Sit)
        {
            Hip = FRotator(86.0f, 0.0f, Index == 0 ? 6.0f : -6.0f);
            Knee = -84.0f;
        }
        else if (!bHorse && Pose == ETNWKGreyPose::Ride)
        {
            Hip = FRotator(42.0f, 0.0f, Index == 0 ? 32.0f : -32.0f);
            Knee = -58.0f;
        }
        const bool bStriding = Swing > 2.0f && bOnFoot;
        if (bStriding)
        {
            Hips[Index]->SetRelativeRotation(Hip);
            Knees[Index]->SetRelativeRotation(FRotator(Knee, 0.0f, 0.0f));
        }
        else
        {
            Move(Hips[Index], Hip);
            Move(Knees[Index], FRotator(Knee, 0.0f, 0.0f));
        }
    }
    TalkPhase += DeltaTime * 7.0f;
    Breath += DeltaTime * 1.5f;
    for (int32 Index = 0; Index < Shoulders.Num(); ++Index)
    {
        const float Out = Index == 0 ? 5.0f : -5.0f;
        float Pitch = -FMath::Sin(Phase + (Index == 1 ? PI : 0.0f)) * Swing * 0.75f + 2.0f * FMath::Sin(Breath);
        float Bend = 12.0f + Swing * 0.7f;
        float Roll = Out;
        switch (Pose)
        {
        case ETNWKGreyPose::Carry: Pitch = 24.0f; Bend = 52.0f; break;
        case ETNWKGreyPose::Ride: Pitch = 22.0f; Bend = 58.0f; break;
        case ETNWKGreyPose::Sit: Pitch = 30.0f; Bend = 58.0f; Roll = -Out; break;
        default: break;
        }
        // One hand moves with the talk, so it is plain who is speaking.
        if (bSpeaking && Index == 1 && Pose != ETNWKGreyPose::Carry)
        {
            Pitch = 26.0f + 9.0f * FMath::Sin(TalkPhase * 0.55f);
            Bend = 66.0f + 20.0f * FMath::Sin(TalkPhase * 0.7f + 0.6f);
        }
        Move(Shoulders[Index], FRotator(Pitch, 0.0f, Roll));
        Move(Elbows[Index], FRotator(Bend, 0.0f, 0.0f));
    }
    if (Spine)
    {
        const float Lean = Pose == ETNWKGreyPose::Carry ? -5.0f : bSpeaking && Pose == ETNWKGreyPose::Sit ? -7.0f : -Swing * 0.12f;
        Move(Spine, FRotator(Lean + 0.8f * FMath::Sin(Breath), 0.0f, 0.0f));
        Spine->SetRelativeLocation(FVector(0, 0, 92.0 + (Swing > 2.0f ? 1.6 * FMath::Abs(FMath::Sin(Phase)) : 0.0) + 0.35 * FMath::Sin(Breath)));
    }
    if (Neck)
    {
        const float Nod = bSpeaking ? 5.0f * FMath::Sin(TalkPhase) : 1.2f * FMath::Sin(Breath * 0.6f);
        const float Glance = bSpeaking ? 5.0f * FMath::Sin(TalkPhase * 0.31f) : 4.0f * FMath::Sin(Breath * 0.23f);
        Neck->SetRelativeRotation(FRotator(bHorse ? FMath::Sin(Phase * 2.0f) * Swing * 0.18f + 2.0f * FMath::Sin(Breath * 0.4f) : Nod, bHorse ? 0.0f : Glance, 0.0f));
    }
    PoseSkin();
}

// ---------------------------------------------------------------------------------------------------------------
// Set

ATNWKGreyboxSet::ATNWKGreyboxSet()
{
    PrimaryActorTick.bCanEverTick = false;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    RootComponent->SetMobility(EComponentMobility::Movable);
}

UStaticMeshComponent* ATNWKGreyboxSet::Add(EShape Shape, const FVector& Location, const FVector& Size, const FLinearColor& Colour,
    const FRotator& Rotation, bool bCollide)
{
    return Pieces.Add_GetRef(TNWKGreybox::Add(*this, RootComponent, Shape, Location, Size, Colour, Rotation, bCollide, TNWKGreybox::SurfaceFor(Colour), !bFixed));
}

UStaticMeshComponent* ATNWKGreyboxSet::Cover(int32 From, const TCHAR* Mesh, const FVector& Location, const FRotator& Rotation, const FVector& Scale)
{
    UStaticMeshComponent* Finished = TNWKArt::Place(*this, RootComponent, Mesh, Location, Rotation, Scale);
    for (int32 Index = From; Finished && Index < Pieces.Num(); ++Index) { Pieces[Index]->SetVisibility(false); }
    return Finished;
}

void ATNWKGreyboxSet::Scatter(EShape Shape, const FLinearColor& Colour, const TArray<FTransform>& Transforms)
{
    UInstancedStaticMeshComponent* Instances = NewObject<UInstancedStaticMeshComponent>(this);
    Instances->SetMobility(EComponentMobility::Movable);
    Instances->SetStaticMesh(TNWKGreybox::Mesh(Shape));
    Instances->SetMaterial(0, TNWKGreybox::Material(Colour));
    Instances->SetCollisionProfileName(TEXT("NoCollision"));
    Instances->SetupAttachment(RootComponent);
    Instances->RegisterComponent();
    Instances->AddInstances(Transforms, false);
}

// ---------------------------------------------------------------------------------------------------------------
// Person

ATNWKGreyboxPerson::ATNWKGreyboxPerson()
{
    PrimaryActorTick.bCanEverTick = true;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    RootComponent->SetMobility(EComponentMobility::Movable);
    Figure = CreateDefaultSubobject<UTNWKGreyboxFigure>(TEXT("Figure"));
    Figure->SetupAttachment(RootComponent);
    Bulk = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Bulk"));
    Bulk->SetupAttachment(RootComponent);
    Bulk->InitCapsuleSize(BodyRadius, 84.0f);
    Bulk->SetRelativeLocation(FVector(0, 0, 86));
    Bulk->SetCollisionObjectType(ECC_Pawn);
    Bulk->SetCollisionResponseToAllChannels(ECR_Ignore);
    Bulk->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
    Bulk->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Bulk->SetGenerateOverlapEvents(false);
    Bulk->SetCanEverAffectNavigation(false);
    Bulk->CanCharacterStepUpOn = ECB_No;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone.Cone"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Base(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    CookedShapes = { Cube.Object, Cylinder.Object, Sphere.Object, Cone.Object, Plane.Object, Base.Object };
}

void ATNWKGreyboxPerson::Setup(FName InId, const FText& Name, const FLinearColor& Coat, bool bHat, bool bSkirt, float HeightScale, const FString& Art)
{
    PersonId = InId;
    DisplayName = Name;
    const FString Id = InId.ToString();
    Figure->BuildPerson(Coat, bHat, bSkirt, HeightScale, Art.IsEmpty() ? Id.Left(1).ToUpper() + Id.Mid(1).ToLower() : Art);
}

void ATNWKGreyboxPerson::Place(const FVector& Location, float Yaw)
{
    if (GetAttachParentActor())
    {
        DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
    }
    bWalking = false;
    bSeated = false;
    SetActorLocationAndRotation(Location, FRotator(0, Yaw, 0));
    Figure->SetPose(Horse && Horse->IsVisible() ? ETNWKGreyPose::Ride : ETNWKGreyPose::Stand);
}

void ATNWKGreyboxPerson::Sit(const FVector& Location, float Yaw, float SeatHeight)
{
    SetOnHorse(false);
    Place(Location + FVector(0, 0, SeatHeight - 80.0), Yaw);
    bSeated = true;
    Figure->SetPose(ETNWKGreyPose::Sit);
}

void ATNWKGreyboxPerson::WalkTo(const FVector& Location, float SpeedCmPerSecond)
{
    if (bSeated)
    {
        Place(FVector(GetActorLocation().X, GetActorLocation().Y, Location.Z), GetActorRotation().Yaw);
    }
    // Someone followed or chased asks again every frame: a small change moves the end of the way, and no more.
    const bool bSameWay = bWalking && !Way.IsEmpty() && FVector::Dist2D(Location, Destination) < 60.0;
    Destination = Location;
    WalkSpeed = SpeedCmPerSecond;
    bWalking = true;
    if (bSameWay) { Way.Last() = Location; }
    else if (IsOnHorse()) { Way = { Location }; } // Riders keep to open country.
    else { Way = TNWKSolid::FindWay(*GetWorld(), GetActorLocation(), Location, BodyRadius - 2.0); }
}

bool ATNWKGreyboxPerson::IsOnHorse() const
{
    return Horse && Horse->IsVisible();
}

void ATNWKGreyboxPerson::TickBody(float DeltaSeconds)
{
    const ACharacter* Amos = GetWorld()->GetFirstPlayerController() ? Cast<ACharacter>(GetWorld()->GetFirstPlayerController()->GetPawn()) : nullptr;
    const double Apart = Amos ? FVector::Dist2D(Amos->GetActorLocation(), GetActorLocation()) : 1.0e6;
    const double Touching = BodyRadius + (Amos ? Amos->GetSimpleCollisionRadius() : 0.0f) + 7.0;
    const bool bPushing = Apart < Touching && (bWalking || !Amos->GetCharacterMovement()->GetCurrentAcceleration().IsNearlyZero());
    Pushed = bPushing ? Pushed + DeltaSeconds : 0.0f;
    if (Pushed > 0.7f) { bStoodAside = true; } // Long enough to feel a person there; short enough never to be shut in.
    else if (bStoodAside && Apart > Touching + 35.0) { bStoodAside = false; }
    const bool bSolid = !IsHidden() && !GetAttachParentActor() && !IsOnHorse() && !bStoodAside;
    if (bSolid != (Bulk->GetCollisionEnabled() != ECollisionEnabled::NoCollision))
    {
        // Never close on someone already standing here: a scene may have put them so.
        if (!bSolid || Apart > Touching - 6.0) { Bulk->SetCollisionEnabled(bSolid ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision); }
    }
    Bulk->SetCapsuleRadius(bSeated ? 17.0f : BodyRadius);
}

void ATNWKGreyboxPerson::SetOnHorse(bool bOnHorse)
{
    if (bOnHorse && !Horse)
    {
        Horse = NewObject<UTNWKGreyboxFigure>(this);
        Horse->SetupAttachment(RootComponent);
        Horse->RegisterComponent();
        Horse->BuildHorse(FLinearColor(0.16f, 0.10f, 0.06f), GetTypeHash(PersonId.ToString()) % 2 == 0 ? TEXT("HorseDark") : TEXT("HorseDun"));
    }
    if (Horse)
    {
        Horse->SetVisibility(bOnHorse, true);
    }
    Figure->SetRelativeLocation(FVector(-8, 0, bOnHorse ? 66 : 0));
    Figure->SetPose(bOnHorse ? ETNWKGreyPose::Ride : ETNWKGreyPose::Stand);
    NameHeight = (bOnHorse ? 264.0f : 198.0f);
}

void ATNWKGreyboxPerson::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    TickBody(DeltaSeconds);
    const AActor* Watched = LookTarget.Get();
    const ATNWKGreyboxPerson* WatchedPerson = Cast<ATNWKGreyboxPerson>(Watched);
    Figure->SetLookAt(!Watched || Watched == this || bWalking || FVector::Dist2D(Watched->GetActorLocation(), GetActorLocation()) > 1200.0 ? TOptional<FVector>()
        : WatchedPerson ? WatchedPerson->GetNameLocation() - FVector(0, 0, 32) : Watched->GetActorLocation() + FVector(0, 0, 64));
    double WantYaw = GetActorRotation().Yaw;
    if (bWalking)
    {
        const FVector Here = GetActorLocation();
        const FVector Step = (Way.IsEmpty() ? Destination : Way[0]) - Here;
        const double Move = WalkSpeed * DeltaSeconds;
        if (Step.Size2D() <= Move)
        {
            SetActorLocation(Way.IsEmpty() ? Destination : Way[0]);
            if (!Way.IsEmpty()) { Way.RemoveAt(0); }
            bWalking = !Way.IsEmpty();
        }
        else
        {
            SetActorLocation(Here + Step.GetSafeNormal2D() * Move);
            WantYaw = Step.Rotation().Yaw;
        }
    }
    else if (const AActor* Target = LookTarget.Get(); Target && Target != this && !bSeated && !GetAttachParentActor())
    {
        WantYaw = (Target->GetActorLocation() - GetActorLocation()).Rotation().Yaw;
    }
    if (!bSeated && !GetAttachParentActor())
    {
        SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0, WantYaw, 0), DeltaSeconds, 6.0f));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Wagon

ATNWKGreyboxWagon::ATNWKGreyboxWagon()
{
    PrimaryActorTick.bCanEverTick = true;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    RootComponent->SetMobility(EComponentMobility::Movable);
}

void ATNWKGreyboxWagon::Build(bool bCoach)
{
    using namespace TNWKGreybox;
    const FLinearColor Paint = bCoach ? FLinearColor(0.05f, 0.10f, 0.16f) : Wood;
    const bool bArt = TNWKArt::Place(*this, RootComponent, bCoach ? TEXT("SM_CoachBody") : TEXT("SM_WagonBody")) != nullptr;
    if (bArt) { TNWKArt::Place(*this, RootComponent, TEXT("SM_PoleAndTrees")); }
    const auto Part = [this, bArt](EShape Shape, const FVector& Location, const FVector& Size, const FLinearColor& Colour, const FRotator& Rotation = FRotator::ZeroRotator)
    {
        if (bArt) { return; }
        TNWKGreybox::Add(*this, RootComponent, Shape, Location, Size, Colour, Rotation, false, SurfaceFor(Colour), true);
    };
    Part(EShape::Cube, FVector(0, 0, 78), FVector(280, 120, 14), Paint);
    if (bCoach)
    {
        Part(EShape::Cube, FVector(-30, 0, 145), FVector(170, 116, 120), Paint);
        Part(EShape::Cube, FVector(-30, 0, 160), FVector(80, 120, 50), FLinearColor(0.02f, 0.02f, 0.03f));
        Part(EShape::Cube, FVector(-30, 0, 210), FVector(190, 126, 8), Iron);
        BenchHeight = 160.0f;
    }
    else
    {
        Part(EShape::Cube, FVector(0, 62, 105), FVector(280, 6, 44), PaleWood);
        Part(EShape::Cube, FVector(0, -62, 105), FVector(280, 6, 44), PaleWood);
        Part(EShape::Cube, FVector(-140, 0, 105), FVector(6, 120, 44), PaleWood);
        Part(EShape::Cube, FVector(-50, 20, 102), FVector(70, 60, 36), Cloth);
    }
    Part(EShape::Cube, FVector(105, 0, BenchHeight - 22), FVector(34, 116, 8), PaleWood);
    Part(EShape::Cube, FVector(105, 0, (BenchHeight + 60) * 0.5), FVector(10, 90, BenchHeight - 80), DarkWood);
    Part(EShape::Cube, FVector(260, 0, 78), FVector(260, 8, 8), DarkWood); // Pole.
    for (const double X : { -95.0, 95.0 })
    {
        for (const double Y : { -74.0, 74.0 })
        {
            USceneComponent* Wheel = NewObject<USceneComponent>(this);
            Wheel->SetMobility(EComponentMobility::Movable);
            Wheel->SetupAttachment(RootComponent);
            Wheel->SetRelativeLocation(FVector(X, Y, 52));
            Wheel->RegisterComponent();
            Wheels.Add(Wheel);
            // Made for the right side; the left one is the same wheel turned about.
            if (TNWKArt::Place(*this, Wheel, bCoach ? TEXT("SM_CoachWheel") : TEXT("SM_Wheel"), FVector::ZeroVector, FRotator(0, Y > 0 ? 0 : 180, 0))) { continue; }
            TNWKGreybox::Add(*this, Wheel, EShape::Cylinder, FVector::ZeroVector, FVector(104, 104, 8), DarkWood, FRotator(0, 0, 90));
            TNWKGreybox::Add(*this, Wheel, EShape::Cube, FVector::ZeroVector, FVector(96, 12, 8), PaleWood);
            TNWKGreybox::Add(*this, Wheel, EShape::Cube, FVector::ZeroVector, FVector(8, 12, 96), PaleWood);
        }
    }
    // The bed and its wheels, the pole, and each horse from nose to tail.
    TNWKSolid::Box(RootComponent, FVector(5, 0, bCoach ? 115 : 88), FVector(300, 150, bCoach ? 200 : 145));
    for (const double Y : { -48.0, 48.0 }) { TNWKSolid::Box(RootComponent, FVector(300, Y, 95), FVector(215, 52, 150)); }
    for (const double Y : { -48.0, 48.0 })
    {
        UTNWKGreyboxFigure* Horse = NewObject<UTNWKGreyboxFigure>(this);
        Horse->SetupAttachment(RootComponent);
        Horse->SetRelativeLocation(FVector(290, Y, 0));
        Horse->RegisterComponent();
        Horse->BuildHorse(Y < 0 ? FLinearColor(0.12f, 0.07f, 0.04f) : FLinearColor(0.22f, 0.16f, 0.10f), Y < 0 ? TEXT("TeamBrown") : TEXT("TeamGrey"));
    }
}

void ATNWKGreyboxWagon::Seat(ATNWKGreyboxPerson* Person, int32 Slot)
{
    if (Person)
    {
        Person->Sit(FVector::ZeroVector, 0.0f);
        Person->AttachToActor(this, FAttachmentTransformRules::KeepRelativeTransform);
        Person->SetActorRelativeLocation(FVector(100, Slot == 0 ? -28 : 28, BenchHeight - 80.0));
        Person->SetActorRelativeRotation(FRotator::ZeroRotator);
    }
}

void ATNWKGreyboxWagon::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Speed = FMath::FInterpConstantTo(Speed, TargetSpeed, DeltaSeconds, 220.0f);
    if (Speed > 0.0f)
    {
        SetActorLocation(GetActorLocation() + GetActorForwardVector() * Speed * DeltaSeconds);
        const float Degrees = FMath::RadiansToDegrees(Speed * DeltaSeconds / 52.0f);
        for (USceneComponent* Wheel : Wheels)
        {
            Wheel->AddLocalRotation(FRotator(-Degrees, 0, 0));
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Campfire

ATNWKGreyboxFire::ATNWKGreyboxFire()
{
    PrimaryActorTick.bCanEverTick = true;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    RootComponent->SetMobility(EComponentMobility::Movable);
}

void ATNWKGreyboxFire::Build()
{
    using namespace TNWKGreybox;
    TNWKSolid::Box(RootComponent, FVector(0, 0, 35), FVector(100, 100, 70)); // Nobody walks into a fire.
    const bool bArt = TNWKArt::Place(*this, RootComponent, TEXT("SM_Campfire")) != nullptr;
    for (int32 Stone = 0; Stone < 11 && !bArt; ++Stone)
    {
        const double Angle = 2.0 * PI * Stone / 11.0;
        const double Big = 20.0 + 5.0 * FMath::Sin(Stone * 2.3);
        Add(*this, RootComponent, EShape::Sphere, FVector(FMath::Cos(Angle) * 52.0, FMath::Sin(Angle) * 52.0, 6.0), FVector(Big * 1.2, Big, Big * 0.8), Rock * 0.8f, FRotator(0, Stone * 47.0, 0));
    }
    if (!bArt) { Add(*this, RootComponent, EShape::Cylinder, FVector(0, 0, 1), FVector(86, 86, 2), Iron); } // Ash.
    for (int32 Stick = 0; Stick < 5 && !bArt; ++Stick)
    {
        const double Turn = Stick * 72.0;
        Add(*this, RootComponent, EShape::Cylinder, FRotator(0, Turn, 0).RotateVector(FVector(16, 0, 15)), FVector(8, 8, 52), DarkWood, FRotator(58, Turn, 0));
    }
    // A pale heart inside a deeper sheath, and tongues round it.
    struct FTongue { FVector At; FVector Size; FLinearColor Colour; float Glow; };
    const FTongue Tongues[] = {
        { FVector(0, 0, 40), FVector(30, 30, 72), FLinearColor(1.0f, 0.30f, 0.05f), 0.9f },
        { FVector(2, 1, 30), FVector(19, 19, 50), FLinearColor(1.0f, 0.62f, 0.20f), 1.8f },
        { FVector(14, 6, 28), FVector(17, 17, 46), FLinearColor(1.0f, 0.26f, 0.04f), 0.8f },
        { FVector(-12, 9, 26), FVector(16, 16, 40), FLinearColor(1.0f, 0.34f, 0.06f), 0.8f },
        { FVector(-2, -14, 24), FVector(15, 15, 38), FLinearColor(1.0f, 0.28f, 0.05f), 0.8f }
    };
    for (const FTongue& Tongue : Tongues)
    {
        UStaticMeshComponent* Flame = Add(*this, RootComponent, EShape::Cone, Tongue.At, Tongue.Size, Rock);
        UStaticMesh* const Painted = TNWKArt::Mesh(TEXT("SM_Flame"));
        UMaterialInterface* const Burning = TNWKArt::Material(TEXT("M_Flame"));
        if (Painted && Burning)
        {
            UMaterialInstanceDynamic* Fire = UMaterialInstanceDynamic::Create(Burning, this);
            Fire->SetScalarParameterValue(TEXT("Own"), 0.37f * Flames.Num());
            Fire->SetScalarParameterValue(TEXT("Glow"), Tongue.Glow * 0.42f);
            Flame->SetStaticMesh(Painted);
            Flame->SetMaterial(0, Fire);
        }
        else { Flame->SetMaterial(0, GlowMaterial(Tongue.Colour, Tongue.Glow)); }
        Flame->SetCastShadow(false);
        Flames.Add(Flame);
    }
    Light = NewObject<UPointLightComponent>(this);
    Light->SetMobility(EComponentMobility::Movable);
    Light->SetupAttachment(RootComponent);
    Light->SetRelativeLocation(FVector(0, 0, 78));
    Light->SetIntensityUnits(ELightUnits::Lumens);
    Light->SetLightColor(FLinearColor(1.0f, 0.52f, 0.20f));
    Light->SetAttenuationRadius(1700.0f);
    Light->SetSourceRadius(16.0f);
    Light->SetCastShadows(true);
    Light->RegisterComponent();
    SetLit(false);
}

void ATNWKGreyboxFire::SetLit(bool bInLit)
{
    bLit = bInLit;
    for (UStaticMeshComponent* Flame : Flames) { Flame->SetVisibility(bLit); }
    if (Light) { Light->SetVisibility(bLit); }
    SetActorTickEnabled(bLit);
}

void ATNWKGreyboxFire::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Age += DeltaSeconds;
    for (int32 Index = 0; Index < Flames.Num(); ++Index)
    {
        // Each tongue leans and stretches in its own time.
        const float T = Age + Index * 1.7f;
        const float Tall = 1.0f + 0.14f * FMath::Sin(T * 5.3f) + 0.09f * FMath::Sin(T * 8.9f + Index);
        Flames[Index]->SetRelativeRotation(FRotator(7.0f * FMath::Sin(T * 3.1f), T * 40.0f, 7.0f * FMath::Sin(T * 2.3f + 1.0f)));
        FVector Scale = Flames[Index]->GetRelativeScale3D();
        Scale.Z = Scale.X * (Index == 0 ? 2.4 : 2.6) * Tall;
        Flames[Index]->SetRelativeScale3D(Scale);
    }
    if (Light) { Light->SetIntensity((TNWKArt::Mesh(TEXT("SM_Campfire")) ? 78.0f : 125.0f) * /* Low for a real fire: the eye is opened for moonlight here. */ (1.0f + 0.045f * FMath::Sin(Age * 6.1f) + 0.025f * FMath::Sin(Age * 10.7f))); }
}
