// The Names We Keep: an unofficial fan concept. Original work.

#include "Wildlife/TNWKWildlifePresenter.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "Wildlife/TNWKWildlifeSimulation.h"

namespace
{
    enum { WildBall, WildRod, WildBox };
    enum { WildTan, WildTawny, WildGrey, WildPale, WildBrown, WildBlack, WildDeep, WildColourCount };

    /** Muted coats only: ember is reserved for fire. */
    const FLinearColor WildColours[WildColourCount] = {
        FLinearColor(0.27f, 0.19f, 0.12f),
        FLinearColor(0.34f, 0.24f, 0.15f),
        FLinearColor(0.24f, 0.21f, 0.17f),
        FLinearColor(0.60f, 0.57f, 0.50f),
        FLinearColor(0.10f, 0.07f, 0.05f),
        FLinearColor(0.018f, 0.018f, 0.022f),
        FLinearColor(0.035f, 0.05f, 0.05f)
    };
}

ATNWKWildlifePresenter::ATNWKWildlifePresenter()
{
    PrimaryActorTick.bCanEverTick = false;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    RootComponent->SetMobility(EComponentMobility::Movable);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Ball(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Rod(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Box(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Plain(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    Shapes.Add(Ball.Object);
    Shapes.Add(Rod.Object);
    Shapes.Add(Box.Object);
    PlainMaterial = Plain.Object;
}

UMaterialInterface* ATNWKWildlifePresenter::MaterialFor(int32 Colour)
{
    if (Colours.Num() == 0)
    {
        Colours.SetNum(WildColourCount);
    }
    if (Colours[Colour] == nullptr)
    {
        // The grey-box sets' material is compiled for instances; the engine's plain one may not be.
        UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Maps/Proof/TEMP_M_Grain.TEMP_M_Grain"));
        if (Base == nullptr)
        {
            Base = PlainMaterial;
        }
        UMaterialInstanceDynamic* Instance = UMaterialInstanceDynamic::Create(Base, this);
        Instance->SetVectorParameterValue(TEXT("Color"), WildColours[Colour]);
        Instance->SetScalarParameterValue(TEXT("Grain"), 0.0f);
        Colours[Colour] = Instance;
    }
    return Colours[Colour];
}

int32 ATNWKWildlifePresenter::BucketFor(int32 Shape, int32 Colour)
{
    const int32 Found = Buckets.IndexOfByPredicate([Shape, Colour](const FBucket& Bucket) { return Bucket.Shape == Shape && Bucket.Colour == Colour; });
    if (Found != INDEX_NONE)
    {
        return Found;
    }
    FBucket& Added = Buckets.AddDefaulted_GetRef();
    Added.Shape = Shape;
    Added.Colour = Colour;

    UInstancedStaticMeshComponent* Component = NewObject<UInstancedStaticMeshComponent>(this);
    Component->SetMobility(EComponentMobility::Movable);
    Component->SetStaticMesh(Shapes[Shape]);
    Component->SetMaterial(0, MaterialFor(Colour));
    Component->SetCollisionProfileName(TEXT("NoCollision"));
    Component->SetCanEverAffectNavigation(false);
    Component->SetCastShadow(Shape != WildBox);
    Component->SetupAttachment(RootComponent);
    Component->RegisterComponent();
    Components.Add(Component);
    return Buckets.Num() - 1;
}

void ATNWKWildlifePresenter::BuildFigures()
{
    const auto Part = [this](ETNWKWildlifeBody Body, EJoint Joint, int32 Shape, int32 Colour, const FVector& Pivot, const FVector& At, const FVector& Size, float Pitch = 0.0f, bool bFine = false)
    {
        FPart& Added = Figures[static_cast<int32>(Body)].AddDefaulted_GetRef();
        Added.Bucket = BucketFor(Shape, Colour);
        Added.Joint = Joint;
        Added.Pivot = Pivot;
        Added.Local = FTransform(FRotator(Pitch, 0.0f, 0.0f), At, Size / 100.0);
        Added.bFine = bFine;
    };

    struct FBeast
    {
        ETNWKWildlifeBody Body;
        int32 Coat;
        int32 Under;
        /** Trunk length, depth and leg length, in shoulder heights. */
        double Long;
        double Deep;
        double Leg;
        /** Where the head is carried, from the shoulders. */
        FVector Head;
        double HeadLong;
        double Ear;
        double TailLong;
        int32 TailColour;
    };
    const FBeast Beasts[] = {
        { ETNWKWildlifeBody::Deer, WildTan, WildPale, 1.25, 0.44, 0.70, FVector(0.40, 0.0, 0.56), 0.36, 0.24, 0.18, WildPale },
        { ETNWKWildlifeBody::Pronghorn, WildTawny, WildPale, 1.20, 0.48, 0.68, FVector(0.34, 0.0, 0.52), 0.36, 0.16, 0.10, WildPale },
        { ETNWKWildlifeBody::Rabbit, WildGrey, WildPale, 1.45, 0.70, 0.42, FVector(0.42, 0.0, 0.36), 0.55, 0.75, 0.16, WildPale },
        { ETNWKWildlifeBody::Coyote, WildGrey, WildPale, 1.35, 0.42, 0.66, FVector(0.42, 0.0, 0.26), 0.48, 0.24, 0.66, WildGrey },
        { ETNWKWildlifeBody::Lion, WildTawny, WildPale, 1.75, 0.46, 0.62, FVector(0.38, 0.0, 0.20), 0.40, 0.12, 1.15, WildTawny },
    };
    for (const FBeast& Beast : Beasts)
    {
        const double Back = 1.0 - Beast.Deep * 0.5;
        const FVector Shoulder(Beast.Long * 0.38, 0.0, Back + Beast.Deep * 0.15);
        const double Neck = Beast.Head.Size();
        const float Tilt = static_cast<float>(-FMath::RadiansToDegrees(FMath::Atan2(Beast.Head.X, Beast.Head.Z)));
        Part(Beast.Body, EJoint::Body, WildBall, Beast.Coat, FVector::ZeroVector, FVector(0.0, 0.0, Back), FVector(Beast.Long, Beast.Deep * 0.86, Beast.Deep));
        Part(Beast.Body, EJoint::Body, WildBall, Beast.Under, FVector::ZeroVector, FVector(-Beast.Long * 0.02, 0.0, Back - Beast.Deep * 0.12), FVector(Beast.Long * 0.8, Beast.Deep * 0.7, Beast.Deep * 0.86), 0.0f, true);
        Part(Beast.Body, EJoint::Head, WildRod, Beast.Coat, Shoulder, Beast.Head * 0.5, FVector(Beast.Deep * 0.40, Beast.Deep * 0.34, Neck * 1.15), Tilt);
        Part(Beast.Body, EJoint::Head, WildBall, Beast.Coat, Shoulder, Beast.Head + FVector(Beast.HeadLong * 0.22, 0.0, 0.0), FVector(Beast.HeadLong, Beast.HeadLong * 0.46, Beast.HeadLong * 0.5), -16.0f);
        for (const double Side : { -1.0, 1.0 })
        {
            Part(Beast.Body, EJoint::Head, WildBall, Beast.Coat, Shoulder, Beast.Head + FVector(-Beast.HeadLong * 0.12, Side * Beast.HeadLong * 0.2, Beast.Ear * 0.55), FVector(Beast.HeadLong * 0.14, Beast.HeadLong * 0.2, Beast.Ear), 12.0f, true);
            const FVector FrontHip(Beast.Long * 0.33, Side * Beast.Deep * 0.27, Beast.Leg);
            const FVector HindHip(-Beast.Long * 0.36, Side * Beast.Deep * 0.27, Beast.Leg);
            const FVector LegSize(Beast.Deep * 0.17, Beast.Deep * 0.17, Beast.Leg);
            Part(Beast.Body, Side < 0.0 ? EJoint::FrontLeft : EJoint::FrontRight, WildRod, Beast.Coat, FrontHip, FVector(0.0, 0.0, -Beast.Leg * 0.5), LegSize, 0.0f, true);
            Part(Beast.Body, Side < 0.0 ? EJoint::HindLeft : EJoint::HindRight, WildRod, Beast.Coat, HindHip, FVector(0.0, 0.0, -Beast.Leg * 0.5), LegSize * FVector(1.2, 1.1, 1.0), 0.0f, true);
        }
        Part(Beast.Body, EJoint::Tail, WildBall, Beast.TailColour, FVector(-Beast.Long * 0.48, 0.0, Back + Beast.Deep * 0.2), FVector(-Beast.TailLong * 0.35, 0.0, -Beast.TailLong * 0.28), FVector(Beast.TailLong, 0.11, 0.13), 40.0f, true);
    }

    struct FFlier
    {
        ETNWKWildlifeBody Body;
        int32 Coat;
        int32 Under;
        int32 Head;
        double Span;
        double Chord;
        double Rise;
        double TailLong;
    };
    const FFlier Fliers[] = {
        { ETNWKWildlifeBody::Songbird, WildBlack, WildBlack, WildBlack, 1.55, 0.34, 0.22, 0.42 },
        { ETNWKWildlifeBody::Raptor, WildBrown, WildPale, WildBrown, 2.30, 0.46, 0.0, 0.34 },
        { ETNWKWildlifeBody::Waterfowl, WildGrey, WildBrown, WildDeep, 1.55, 0.26, 0.10, 0.16 },
    };
    for (const FFlier& Flier : Fliers)
    {
        const FVector Middle(0.0, 0.0, Flier.Rise);
        Part(Flier.Body, EJoint::Body, WildBall, Flier.Coat, FVector::ZeroVector, Middle, FVector(0.62, 0.24, 0.24), 6.0f);
        Part(Flier.Body, EJoint::Body, WildBall, Flier.Under, FVector::ZeroVector, Middle + FVector(0.05, 0.0, -0.03), FVector(0.44, 0.225, 0.21), 6.0f, true);
        Part(Flier.Body, EJoint::Head, WildBall, Flier.Head, Middle + FVector(0.22, 0.0, 0.04), FVector(0.12, 0.0, 0.09), FVector(0.17, 0.14, 0.15), 0.0f, true);
        Part(Flier.Body, EJoint::Body, WildBox, Flier.Coat, FVector::ZeroVector, Middle + FVector(-0.28 - Flier.TailLong * 0.5, 0.0, 0.0), FVector(Flier.TailLong, 0.12, 0.02), 5.0f);
        for (const double Side : { -1.0, 1.0 })
        {
            Part(Flier.Body, Side < 0.0 ? EJoint::WingLeft : EJoint::WingRight, WildBox, Flier.Coat, Middle + FVector(0.04, Side * 0.08, 0.05), FVector(0.0, Side * Flier.Span * 0.25, 0.0), FVector(Flier.Chord, Flier.Span * 0.5, 0.02));
        }
    }

    Part(ETNWKWildlifeBody::Fish, EJoint::Body, WildBall, WildDeep, FVector::ZeroVector, FVector::ZeroVector, FVector(0.8, 0.2, 0.12));
    Part(ETNWKWildlifeBody::Fish, EJoint::Tail, WildBall, WildDeep, FVector(-0.38, 0.0, 0.0), FVector(-0.12, 0.0, 0.0), FVector(0.3, 0.05, 0.14));
}

FTransform ATNWKWildlifePresenter::BodyTransform(const FTNWKWildlifeAgent& Agent, const FTNWKWildlifeSpecies& Row) const
{
    const float Size = Row.Size * Agent.Scale;
    const float Quick = FMath::Clamp(Agent.Speed / FMath::Max(Row.RunSpeed, 1.0f), 0.0f, 1.0f);
    const float Turn = UE_TWO_PI * Agent.Phase;
    float Lift = 0.0f;
    float Pitch = 0.0f;
    float Roll = 0.0f;
    if (Row.IsGround())
    {
        const bool bHops = Row.Body == ETNWKWildlifeBody::Rabbit;
        Lift = bHops ? FMath::Max(0.0f, FMath::Sin(Turn)) * 0.55f * Quick : FMath::Abs(FMath::Sin(Turn)) * 0.16f * Quick;
        Pitch = FMath::Cos(Turn) * (bHops ? 16.0f : 7.0f) * Quick - (Agent.Speed < 40.0f ? Agent.HeadDown * 5.0f : 0.0f);
    }
    else if (Agent.bAirborne)
    {
        Roll = Agent.Bank;
        Pitch = FMath::Clamp(Agent.VerticalSpeed * 0.05f, -25.0f, 32.0f);
    }
    else if (Row.Body == ETNWKWildlifeBody::Waterfowl)
    {
        Pitch = -62.0f * Agent.HeadDown; // Tipped up to feed.
        Lift = 0.03f * FMath::Sin(Turn);
    }
    else if (Row.Body == ETNWKWildlifeBody::Songbird)
    {
        Pitch = 14.0f - 40.0f * Agent.HeadDown * FMath::Max(0.0f, FMath::Sin(Agent.StateTime * 5.0f + Agent.Id));
        Lift = Agent.Speed > 5.0f ? FMath::Abs(FMath::Sin(Turn)) * 0.25f : 0.0f;
    }

    if (Agent.State == ETNWKWildlifeState::Dying || Agent.State == ETNWKWildlifeState::Dead)
    {
        const float Fall = Agent.State == ETNWKWildlifeState::Dead ? 1.0f : FMath::InterpEaseIn(0.0f, 1.0f, FMath::Clamp(Agent.StateTime / 1.1f, 0.0f, 1.0f), 2.0f);
        Roll = (Agent.Id % 2 == 0 ? 86.0f : -86.0f) * Fall;
        Lift = 0.18f * Fall;
        Pitch = 0.0f;
    }
    return FTransform(FRotator(Pitch, Agent.Yaw, Roll), Agent.Position + FVector(0.0, 0.0, Lift * Size), FVector(Size));
}

FTransform ATNWKWildlifePresenter::JointTransform(const FPart& Part, const FTNWKWildlifeAgent& Agent, const FTNWKWildlifeSpecies& Row) const
{
    const float Quick = FMath::Clamp(Agent.Speed / FMath::Max(Row.RunSpeed, 1.0f), 0.0f, 1.0f);
    const bool bRunning = Quick > 0.3f;
    const float Swing = Agent.Speed < 3.0f ? 0.0f : FMath::Lerp(20.0f, 46.0f, Quick);
    const auto Leg = [&](float Walk, float Run) { return FRotator(Swing * FMath::Sin(UE_TWO_PI * (Agent.Phase + (bRunning ? Run : Walk))), 0.0f, 0.0f); };
    FRotator Turn = FRotator::ZeroRotator;
    switch (Part.Joint)
    {
    case EJoint::Head:
        if (Row.IsGround())
        {
            const float Reach = Row.Body == ETNWKWildlifeBody::Rabbit ? 60.0f : 118.0f;
            const float Alert = Agent.State == ETNWKWildlifeState::Alert ? 9.0f : 0.0f;
            Turn = FRotator(Alert - Reach * Agent.HeadDown - 12.0f * Quick + 3.0f * FMath::Sin(Agent.StateTime * 1.7f + Agent.Id), Agent.bLooking ? 38.0f * FMath::Sin(Agent.StateTime * 0.9f + Agent.Id) : 0.0f, 0.0f);
        }
        break;
    case EJoint::FrontLeft: Turn = Leg(0.0f, 0.0f); break;
    case EJoint::FrontRight: Turn = Leg(0.5f, 0.09f); break;
    case EJoint::HindLeft: Turn = Leg(0.75f, 0.52f); break;
    case EJoint::HindRight: Turn = Leg(0.25f, 0.60f); break;
    case EJoint::WingLeft:
    case EJoint::WingRight:
    {
        const bool bHawk = Row.Body == ETNWKWildlifeBody::Raptor;
        const float Beat = bHawk ? 9.0f + 7.0f * FMath::Sin(UE_TWO_PI * Agent.Phase) : 8.0f + 46.0f * FMath::Sin(UE_TWO_PI * Agent.Phase);
        Turn = FRotator(0.0f, 0.0f, Part.Joint == EJoint::WingRight ? -Beat : Beat);
        break;
    }
    case EJoint::Tail:
        Turn = FRotator(0.0f, (Row.Body == ETNWKWildlifeBody::Fish ? 32.0f : 8.0f) * FMath::Sin(UE_TWO_PI * Agent.Phase), 0.0f);
        break;
    default:
        break;
    }
    return FTransform(Turn, Part.Pivot);
}

void ATNWKWildlifePresenter::Draw(const FTNWKWildlifeSimulation& Simulation, const FVector& ViewLocation)
{
    if (Buckets.Num() == 0)
    {
        BuildFigures();
    }
    for (FBucket& Bucket : Buckets)
    {
        Bucket.Used = 0;
    }

    const TArray<FTNWKWildlifeSpecies>& Rows = Simulation.GetSpecies();
    for (const FTNWKWildlifeAgent& Agent : Simulation.GetAgents())
    {
        const FTNWKWildlifeSpecies& Row = Rows[Agent.Species];
        const double DistanceSquared = FVector::DistSquared(Agent.Position, ViewLocation);
        if (DistanceSquared > FMath::Square(static_cast<double>(Row.DrawDistance)))
        {
            continue;
        }
        const bool bFine = DistanceSquared < FMath::Square(Row.DrawDistance * 0.55);
        const FTransform Body = BodyTransform(Agent, Row);
        for (const FPart& Part : Figures[static_cast<int32>(Row.Body)])
        {
            const bool bWing = Part.Joint == EJoint::WingLeft || Part.Joint == EJoint::WingRight;
            if ((Part.bFine && !bFine) || (bWing && !Agent.bAirborne)) // Folded wings are part of the body.
            {
                continue;
            }
            FBucket& Bucket = Buckets[Part.Bucket];
            if (Bucket.Used == Bucket.Transforms.Num())
            {
                Bucket.Transforms.AddDefaulted();
            }
            // Local sizes are shapes 100 cm across in body sizes, so the body's scale brings them to centimetres.
            const FTransform Joint = JointTransform(Part, Agent, Row);
            const FTransform Placed(Joint.TransformRotation(Part.Local.GetRotation()), Joint.TransformPosition(Part.Local.GetLocation()), Part.Local.GetScale3D());
            const FVector Scale = Part.Local.GetScale3D() * Body.GetScale3D().X;
            Bucket.Transforms[Bucket.Used++] = FTransform(Body.TransformRotation(Placed.GetRotation()), Body.TransformPosition(Placed.GetLocation()), Scale);
        }
    }

    for (int32 Index = 0; Index < Buckets.Num(); ++Index)
    {
        FBucket& Bucket = Buckets[Index];
        UInstancedStaticMeshComponent* Component = Components[Index];
        const int32 Existing = Component->GetInstanceCount();
        if (Bucket.Used > Existing)
        {
            TArray<FTransform> Extra;
            Extra.Init(FTransform::Identity, Bucket.Used - Existing);
            Component->AddInstances(Extra, false, false, false);
        }
        // Those shown last frame and not this one shrink to nothing, below ground.
        const int32 Write = FMath::Max(Bucket.Used, Bucket.Shown);
        for (int32 Spare = Bucket.Used; Spare < Write; ++Spare)
        {
            Bucket.Transforms[Spare] = FTransform(FQuat::Identity, ViewLocation - FVector(0.0, 0.0, 20000.0), FVector(0.001));
        }
        if (Write > 0)
        {
            Component->BatchUpdateInstancesTransforms(0, TArrayView<const FTransform>(Bucket.Transforms.GetData(), Write), false, false, true);
        }
        Bucket.Shown = Bucket.Used;
        Component->SetVisibility(Bucket.Used > 0);
    }
}
