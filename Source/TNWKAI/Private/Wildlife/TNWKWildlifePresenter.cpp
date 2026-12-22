// The Names We Keep: an unofficial fan concept. Original work.

#include "Wildlife/TNWKWildlifePresenter.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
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

    /**
     * The painted sets. A piece is /Game/Art/Meshes/SM_<Name>_<Piece>, with its joint at its origin and 100 cm to one
     * body size. Joints are where art/blender/animals.py cut them, in centimetres; art/blender/look_animals.py reads
     * these rows and checks that they agree. Y is one side's, and is mirrored for the other.
     */
    struct FWildSet
    {
        const TCHAR* Species;
        const TCHAR* Name;
        const TCHAR* Sheet;
        /** Every so many grown animals wear SM_<Other>_<Piece> instead, for each piece that has one. */
        const TCHAR* Other;
        int32 OtherEvery;
        FVector Neck;
        FVector Head;
        FVector LegFront;
        FVector LegHind;
        FVector Tail;
        FVector Wing;
        float Reach;
        float Nod;
    };
    const FWildSet WildSets[] = {
        // Joints in the order of the fields above: Neck, Head, LegFront, LegHind, Tail, Wing; then Reach and Nod.
        { TEXT("mule_deer"), TEXT("Deer"), TEXT("MI_AnimalsA"), TEXT("Buck"), 4, FVector(35, 0, 80), FVector(65, 0, 130), FVector(33, 9.5, 74), FVector(-43, 9.0, 80), FVector(-61, 0, 91), FVector(0, 0, 0), 100.0f, 58.0f },
        { TEXT("pronghorn"), TEXT("Pronghorn"), TEXT("MI_AnimalsA"), nullptr, 0, FVector(36, 0, 81), FVector(63, 0, 124), FVector(34, 9.5, 74), FVector(-42, 9.0, 80), FVector(-58, 0, 92), FVector(0, 0, 0), 104.0f, 67.0f },
        { TEXT("coyote"), TEXT("Coyote"), TEXT("MI_AnimalsA"), nullptr, 0, FVector(34, 0, 79), FVector(63, 0, 104), FVector(33, 8.6, 74), FVector(-42, 8.4, 79), FVector(-59, 0, 89), FVector(0, 0, 0), 92.0f, 32.0f },
        { TEXT("mountain_lion"), TEXT("Lion"), TEXT("MI_AnimalsA"), nullptr, 0, FVector(43, 0, 78), FVector(76, 0, 99), FVector(43, 9.4, 75), FVector(-58, 9.4, 81), FVector(-81, 0, 92), FVector(0, 0, 0), 86.0f, 25.0f },
        { TEXT("jackrabbit"), TEXT("Rabbit"), TEXT("MI_AnimalsB"), nullptr, 0, FVector(0, 0, 0), FVector(44, 0, 65), FVector(40, 11.5, 50), FVector(-34, 15.5, 52), FVector(-66, 0, 60), FVector(0, 0, 0), 60.0f, 0.0f },
        { TEXT("magpie"), TEXT("Magpie"), TEXT("MI_AnimalsB"), nullptr, 0, FVector(0, 0, 0), FVector(0, 0, 0), FVector(0, 0, 0), FVector(0, 0, 0), FVector(0, 0, 0), FVector(18, 7, 25.5), 0.0f, 0.0f },
        { TEXT("crow"), TEXT("Crow"), TEXT("MI_AnimalsB"), nullptr, 0, FVector(0, 0, 0), FVector(0, 0, 0), FVector(0, 0, 0), FVector(0, 0, 0), FVector(0, 0, 0), FVector(8, 8, 25.5), 0.0f, 0.0f },
        { TEXT("red_tailed_hawk"), TEXT("Raptor"), TEXT("MI_AnimalsB"), nullptr, 0, FVector(0, 0, 0), FVector(0, 0, 0), FVector(0, 0, 0), FVector(0, 0, 0), FVector(0, 0, 0), FVector(11, 8.5, 4), 0.0f, 0.0f },
        { TEXT("duck"), TEXT("Waterfowl"), TEXT("MI_AnimalsB"), TEXT("WaterfowlHen"), 2, FVector(0, 0, 0), FVector(0, 0, 0), FVector(0, 0, 0), FVector(0, 0, 0), FVector(0, 0, 0), FVector(4, 8.5, 14), 0.0f, 0.0f },
        { TEXT("pool_fish"), TEXT("Fish"), TEXT("MI_AnimalsB"), nullptr, 0, FVector(0, 0, 0), FVector(0, 0, 0), FVector(0, 0, 0), FVector(0, 0, 0), FVector(-28, 0, 0), FVector(0, 0, 0), 0.0f, 0.0f },
    };

    template <typename AssetType>
    AssetType* FindPainted(const TCHAR* Folder, const FString& Name)
    {
        const FString Package = FString::Printf(TEXT("/Game/Art/%s/%s"), Folder, *Name);
        return FPackageName::DoesPackageExist(Package) ? LoadObject<AssetType>(nullptr, *FString::Printf(TEXT("%s.%s"), *Package, *Name)) : nullptr;
    }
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

int32 ATNWKWildlifePresenter::BucketFor(int32 Shape, int32 Colour, bool bShadow)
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
    Component->SetCastShadow(bShadow);
    Component->SetAffectDistanceFieldLighting(false); // Or each animal shuts out its own sky, and turns black in the shade.
    Component->SetupAttachment(RootComponent);
    Component->RegisterComponent();
    Components.Add(Component);
    return Buckets.Num() - 1;
}

const ATNWKWildlifePresenter::FFigure& ATNWKWildlifePresenter::FigureFor(const FTNWKWildlifeSpecies& Row)
{
    if (const FFigure* Found = Figures.FindByPredicate([&Row](const FFigure& Each) { return Each.Species == Row.SpeciesId && Each.Body == Row.Body; }))
    {
        return *Found;
    }
    FFigure& Figure = Figures.AddDefaulted_GetRef();
    Figure.Species = Row.SpeciesId;
    Figure.Body = Row.Body;
    if (!BuildPainted(Figure))
    {
        BuildGrey(Figure);
    }
    return Figure;
}

bool ATNWKWildlifePresenter::BuildPainted(FFigure& Figure)
{
    static const bool bGreyBox = FParse::Param(FCommandLine::Get(), TEXT("GreyBox"));
    const FWildSet* Set = nullptr;
    for (const FWildSet& Each : WildSets)
    {
        if (Figure.Species == FName(Each.Species)) { Set = &Each; }
    }
    UMaterialInterface* Sheet = Set != nullptr && !bGreyBox ? FindPainted<UMaterialInterface>(TEXT("Materials"), Set->Sheet) : nullptr;
    if (Sheet == nullptr)
    {
        return false;
    }

    struct FPiece
    {
        const TCHAR* Name;
        EJoint Joint;
        EShown Shown;
        FVector Pivot;
        UStaticMesh* Mesh = nullptr;
        UStaticMesh* Other = nullptr;
    };
    TArray<FPiece, TInlineAllocator<12>> Pieces;
    const auto Piece = [&Pieces](const TCHAR* Name, EJoint Joint, EShown Shown, const FVector& Pivot, double Side = 1.0)
    {
        FPiece& Added = Pieces.AddDefaulted_GetRef();
        Added.Name = Name;
        Added.Joint = Joint;
        Added.Shown = Shown;
        Added.Pivot = FVector(Pivot.X, Pivot.Y * Side, Pivot.Z) / 100.0;
    };
    switch (Figure.Body)
    {
    case ETNWKWildlifeBody::Songbird:
    case ETNWKWildlifeBody::Raptor:
    case ETNWKWildlifeBody::Waterfowl:
        Piece(TEXT("BodyGround"), EJoint::Body, EShown::Grounded, FVector::ZeroVector); // Wings folded, on its feet or the water.
        Piece(TEXT("BodyAir"), EJoint::Body, EShown::Airborne, FVector::ZeroVector);
        Piece(TEXT("Wing"), EJoint::WingLeft, EShown::Airborne, Set->Wing, -1.0);
        Piece(TEXT("WingRight"), EJoint::WingRight, EShown::Airborne, Set->Wing);
        break;
    case ETNWKWildlifeBody::Fish:
        Piece(TEXT("Body"), EJoint::Body, EShown::Always, FVector::ZeroVector);
        Piece(TEXT("Tail"), EJoint::Tail, EShown::Always, Set->Tail);
        break;
    default:
        Piece(TEXT("Body"), EJoint::Body, EShown::Near, FVector::ZeroVector);
        Piece(TEXT("LegFront"), EJoint::FrontLeft, EShown::Near, Set->LegFront, -1.0);
        Piece(TEXT("LegFront"), EJoint::FrontRight, EShown::Near, Set->LegFront);
        Piece(TEXT("LegHind"), EJoint::HindLeft, EShown::Near, Set->LegHind, -1.0);
        Piece(TEXT("LegHind"), EJoint::HindRight, EShown::Near, Set->LegHind);
        Piece(TEXT("Tail"), EJoint::Tail, EShown::Near, Set->Tail);
        Piece(TEXT("Far"), EJoint::Body, EShown::Far, FVector::ZeroVector); // Trunk, legs and tail in one.
        if (Figure.Body == ETNWKWildlifeBody::Rabbit)
        {
            Piece(TEXT("Head"), EJoint::Head, EShown::Always, Set->Head);
        }
        else
        {
            Piece(TEXT("Neck"), EJoint::Head, EShown::Always, Set->Neck);
            Piece(TEXT("Head"), EJoint::Skull, EShown::Always, Set->Head);
        }
        break;
    }
    // All of them, or none: a painted head never goes on a grey body.
    for (FPiece& Each : Pieces)
    {
        Each.Mesh = FindPainted<UStaticMesh>(TEXT("Meshes"), FString::Printf(TEXT("SM_%s_%s"), Set->Name, Each.Name));
        if (Each.Mesh == nullptr)
        {
            return false;
        }
        Each.Other = Set->Other != nullptr ? FindPainted<UStaticMesh>(TEXT("Meshes"), FString::Printf(TEXT("SM_%s_%s"), Set->Other, Each.Name)) : nullptr;
    }

    if (Colours.Num() == 0)
    {
        Colours.SetNum(WildColourCount);
    }
    const int32 Colour = Colours.AddUnique(Sheet);
    const auto Add = [this, &Figure, Colour](const FPiece& Each, UStaticMesh* Mesh, EWorn Worn)
    {
        const int32 Shape = Shapes.AddUnique(Mesh);
        FPart& Added = Figure.Parts.AddDefaulted_GetRef();
        Added.Bucket = BucketFor(Shape, Colour, Each.Joint != EJoint::WingLeft && Each.Joint != EJoint::WingRight);
        Added.Joint = Each.Joint;
        Added.Shown = Each.Shown;
        Added.Worn = Worn;
        Added.Pivot = Each.Pivot;
        Added.Local = FTransform(FQuat::Identity, FVector::ZeroVector, FVector(0.01));
    };
    for (const FPiece& Each : Pieces)
    {
        Add(Each, Each.Mesh, Each.Other != nullptr ? EWorn::Most : EWorn::All);
        if (Each.Other != nullptr)
        {
            Add(Each, Each.Other, EWorn::Others);
        }
    }
    Figure.Neck = Set->Neck / 100.0;
    Figure.Reach = Set->Reach;
    Figure.Nod = Set->Nod;
    Figure.OtherEvery = Set->OtherEvery;
    return true;
}

void ATNWKWildlifePresenter::BuildGrey(FFigure& Figure)
{
    Figure.Reach = Figure.Body == ETNWKWildlifeBody::Rabbit ? 60.0f : 118.0f;
    const auto Part = [this, &Figure](ETNWKWildlifeBody Body, EJoint Joint, int32 Shape, int32 Colour, const FVector& Pivot, const FVector& At, const FVector& Size, float Pitch = 0.0f, bool bFine = false)
    {
        if (Body != Figure.Body)
        {
            return;
        }
        const bool bWing = Joint == EJoint::WingLeft || Joint == EJoint::WingRight; // Folded wings are part of the body.
        FPart& Added = Figure.Parts.AddDefaulted_GetRef();
        Added.Bucket = BucketFor(Shape, Colour, Shape != WildBox);
        Added.Joint = Joint;
        Added.Shown = bWing ? EShown::Airborne : bFine ? EShown::Near : EShown::Always;
        Added.Pivot = Pivot;
        Added.Local = FTransform(FRotator(Pitch, 0.0f, 0.0f), At, Size / 100.0);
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

FTransform ATNWKWildlifePresenter::JointTransform(const FPart& Part, const FFigure& Figure, const FTNWKWildlifeAgent& Agent, const FTNWKWildlifeSpecies& Row) const
{
    const float Quick = FMath::Clamp(Agent.Speed / FMath::Max(Row.RunSpeed, 1.0f), 0.0f, 1.0f);
    const bool bRunning = Quick > 0.3f;
    const float Swing = Agent.Speed < 3.0f ? 0.0f : FMath::Lerp(20.0f, 46.0f, Quick);
    const auto Leg = [&](float Walk, float Run) { return FRotator(Swing * FMath::Sin(UE_TWO_PI * (Agent.Phase + (bRunning ? Run : Walk))), 0.0f, 0.0f); };
    const auto Neck = [&]()
    {
        const float Alert = Agent.State == ETNWKWildlifeState::Alert ? 9.0f : 0.0f;
        return FRotator(Alert - Figure.Reach * Agent.HeadDown - 12.0f * Quick + 3.0f * FMath::Sin(Agent.StateTime * 1.7f + Agent.Id), Agent.bLooking ? 38.0f * FMath::Sin(Agent.StateTime * 0.9f + Agent.Id) : 0.0f, 0.0f);
    };
    FRotator Turn = FRotator::ZeroRotator;
    switch (Part.Joint)
    {
    case EJoint::Head:
        if (Row.IsGround())
        {
            Turn = Neck();
        }
        break;
    case EJoint::Skull: // Carried by the neck, and lifted as it goes down, so the mouth meets the grass and not the chest.
        return FTransform(FRotator(Figure.Nod * Agent.HeadDown, 0.0f, 0.0f), Part.Pivot - Figure.Neck) * FTransform(Neck(), Figure.Neck);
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
    const TArray<FTNWKWildlifeSpecies>& Rows = Simulation.GetSpecies();
    if (Figures.Num() == 0)
    {
        for (const FTNWKWildlifeSpecies& Row : Rows) // All at once, before play, so none is loaded as it comes into view.
        {
            FigureFor(Row);
        }
    }
    for (FBucket& Bucket : Buckets)
    {
        Bucket.Used = 0;
    }

    for (const FTNWKWildlifeAgent& Agent : Simulation.GetAgents())
    {
        const FTNWKWildlifeSpecies& Row = Rows[Agent.Species];
        const double DistanceSquared = FVector::DistSquared(Agent.Position, ViewLocation);
        if (DistanceSquared > FMath::Square(static_cast<double>(Row.DrawDistance)))
        {
            continue;
        }
        const bool bNear = DistanceSquared < FMath::Square(Row.DrawDistance * 0.55);
        const FTransform Body = BodyTransform(Agent, Row);
        const FFigure& Figure = FigureFor(Row);
        const bool bOther = Figure.OtherEvery > 0 && Agent.Id % Figure.OtherEvery == 0 && Agent.Scale > 0.8f; // This year's young look like their mothers.
        for (const FPart& Part : Figure.Parts)
        {
            const bool bShown = Part.Shown == EShown::Always || (Part.Shown == EShown::Near && bNear) || (Part.Shown == EShown::Far && !bNear)
                || (Part.Shown == EShown::Airborne && Agent.bAirborne) || (Part.Shown == EShown::Grounded && !Agent.bAirborne);
            if (!bShown || (Part.Worn == EWorn::Most && bOther) || (Part.Worn == EWorn::Others && !bOther))
            {
                continue;
            }
            FBucket& Bucket = Buckets[Part.Bucket];
            if (Bucket.Used == Bucket.Transforms.Num())
            {
                Bucket.Transforms.AddDefaulted();
            }
            // Local sizes are shapes 100 cm across in body sizes, so the body's scale brings them to centimetres.
            const FTransform Joint = JointTransform(Part, Figure, Agent, Row);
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
