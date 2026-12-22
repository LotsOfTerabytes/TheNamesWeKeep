#include "Opening/TNWKOpeningValley.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/PlayerController.h"
#include "Opening/TNWKArt.h"
#include "Opening/TNWKGreybox.h"
#include "Opening/TNWKOpeningPlaces.h"
#include "ProceduralMeshComponent.h"

#define LOCTEXT_NAMESPACE "TNWKOpeningValley"

using TNWKGreybox::EShape;

namespace
{
    double ValleyStep(double From, double To, double Value)
    {
        const double T = FMath::Clamp((Value - From) / (To - From), 0.0, 1.0);
        return T * T * (3.0 - 2.0 * T);
    }

    double ValleyNoise(double X, double Y, double Scale, double Shift)
    {
        return FMath::PerlinNoise2D(FVector2D(X / Scale + Shift, Y / Scale - Shift * 0.7));
    }

    double DistanceToLine(const FVector2D& At, const TArray<FVector2D>& Line)
    {
        double Best = TNumericLimits<double>::Max();
        for (int32 Index = 1; Index < Line.Num(); ++Index)
        {
            const FVector2D From = Line[Index - 1];
            const FVector2D Along = Line[Index] - From;
            const double T = FMath::Clamp(FVector2D::DotProduct(At - From, Along) / Along.SizeSquared(), 0.0, 1.0);
            Best = FMath::Min(Best, FVector2D::DistSquared(At, From + Along * T));
        }
        return FMath::Sqrt(Best);
    }

    /** The broad fall of the land, north to south, that roads and water follow. Level in Mercy's yard. */
    double ValleyFloor(double X, double Y)
    {
        const double Away = ValleyStep(5200.0, 17000.0, FMath::Max(FMath::Abs(X), FMath::Abs(Y)));
        return -4.0 + Away * (X * 0.011 + 620.0 * ValleyNoise(X, Y, 24000.0, 3.7));
    }
}

const TArray<FTNWKValleyPlace>& FTNWKValleyShape::Places()
{
    // Positions from docs/MAP_DESIGN.html at about 4.2 m to a map unit, so a canter to the archive takes its 3 minutes.
    static const TArray<FTNWKValleyPlace> All = {
        { TEXT("mercy"), LOCTEXT("Mercy", "Mercy"), FVector2D(0, 0), 4500.0 },
        { TEXT("sunday_pool"), LOCTEXT("SundayPool", "Sunday Pool"), Pool(), 3600.0 },
        { TEXT("lindqvist_claim"), LOCTEXT("Lindqvist", "Lindqvist claim"), FVector2D(31500, 35700), 3600.0 },
        { TEXT("black_creek_archive"), LOCTEXT("Archive", "Black Creek archive"), FVector2D(-23100, 73500), 3600.0 },
        { TEXT("black_creek_ruins"), LOCTEXT("Ruins", "Black Creek ruins"), FVector2D(-65100, 69300), 4200.0 },
        { TEXT("hollow_pass"), LOCTEXT("HollowPass", "Hollow Pass"), FVector2D(73500, -26460), 4200.0 } };
    return All;
}

const TArray<TArray<FVector2D>>& FTNWKValleyShape::Roads()
{
    static const TArray<TArray<FVector2D>> All = {
        // North past Sunday Pool to Hollow Pass.
        { FVector2D(4300, -2300), FVector2D(12000, -3600), FVector2D(24000, -3200), FVector2D(36000, -2500), FVector2D(50000, -3600), FVector2D(60000, -16000), FVector2D(73500, -26460), FVector2D(90000, -32000) },
        // The Lindqvist claim, on the north slope.
        { FVector2D(4300, 2600), FVector2D(12000, 9000), FVector2D(20000, 21000), FVector2D(30300, 33300) },
        // East down the valley to Black Creek, and on to Riggs Station.
        { FVector2D(-2200, 4600), FVector2D(-6000, 16000), FVector2D(-13000, 34000), FVector2D(-16500, 52000), FVector2D(-20000, 70500), FVector2D(-17500, 94000) },
        { FVector2D(-19800, 69500), FVector2D(-33000, 65500), FVector2D(-50000, 65500), FVector2D(-63000, 67500) },
        // South-west over the creek to Lark Siding.
        { FVector2D(-4600, -1800), FVector2D(-9500, -4700), Bridge(), FVector2D(-14500, -9300), FVector2D(-28000, -14500), FVector2D(-48000, -18000), FVector2D(-78000, -26000) } };
    return All;
}

const TArray<FVector2D>& FTNWKValleyShape::Creek()
{
    static const TArray<FVector2D> Line = { Pool(), FVector2D(36500, -10800), FVector2D(26000, -11500), FVector2D(14000, -9800), FVector2D(3000, -10300), FVector2D(-6000, -10000),
        Bridge(), FVector2D(-19000, -1500), FVector2D(-27000, 7000), FVector2D(-39000, 20000), FVector2D(-52000, 34000), FVector2D(-64000, 50000), FVector2D(-79000, 60000) };
    return Line;
}

double FTNWKValleyShape::RoadDistance(const FVector2D& At)
{
    double Best = TNumericLimits<double>::Max();
    for (const TArray<FVector2D>& Road : Roads()) { Best = FMath::Min(Best, DistanceToLine(At, Road)); }
    return Best;
}

double FTNWKValleyShape::CreekDistance(const FVector2D& At)
{
    // The pool is the creek at its widest.
    return FMath::Max(0.0, FMath::Min(DistanceToLine(At, Creek()), FVector2D::Distance(At, Pool()) - 1500.0));
}

double FTNWKValleyShape::Edge(const FVector2D& At)
{
    const double R = FVector2D((At.X - 6000.0) / 84000.0, (At.Y - 18000.0) / 76000.0).Size();
    // The wall stands back from anywhere people built.
    double Built = 1.0;
    for (const FTNWKValleyPlace& Place : Places()) { Built = FMath::Min(Built, ValleyStep(3800.0, 13000.0, FVector2D::Distance(At, Place.At))); }
    return Built * ValleyStep(0.80, 1.10, R + 0.05 * ValleyNoise(At.X, At.Y, 17000.0, 9.1));
}

double FTNWKValleyShape::Wooded(const FVector2D& At)
{
    const double Stand = ValleyStep(0.02, 0.32, ValleyNoise(At.X, At.Y, 9000.0, 12.5) + 0.12 * ValleyNoise(At.X, At.Y, 1500.0, 3.1));
    return FMath::Max(Stand, ValleyStep(0.05, 0.22, Edge(At))) * ValleyStep(300.0, 900.0, RoadDistance(At)) * ValleyStep(500.0, 1500.0, CreekDistance(At));
}

double FTNWKValleyShape::Patch(const FVector2D& At)
{
    return 0.65 * ValleyNoise(At.X, At.Y, 520.0, 21.3) + 0.5 * ValleyNoise(At.X, At.Y, 1900.0, 6.6);
}

double FTNWKValleyShape::WaterAt(const FVector2D& At)
{
    return ValleyFloor(At.X, At.Y) - 95.0;
}

double FTNWKValleyShape::Raw(double X, double Y)
{
    const FVector2D At(X, Y);
    const double Away = ValleyStep(5200.0, 13000.0, FMath::Max(FMath::Abs(X), FMath::Abs(Y)));
    const double Water = CreekDistance(At);
    const double Beaten = FMath::Min(RoadDistance(At) * 1.1, Water * 0.8);
    const double Wild = Away * ValleyStep(250.0, 5200.0, Beaten);
    double Height = ValleyFloor(X, Y);
    Height += Wild * (520.0 * (ValleyNoise(X, Y, 8200.0, 5.3) + 0.35) + 130.0 * ValleyNoise(X, Y, 2900.0, 1.9));
    const double Hill = Edge(At);
    Height += ValleyStep(600.0, 9000.0, Beaten) * Hill * (15500.0 * Hill + 6500.0 * FMath::Abs(ValleyNoise(X, Y, 14000.0, 2.2)) + 2300.0 * ValleyNoise(X, Y, 4700.0, 7.7));
    Height -= 270.0 * (1.0 - ValleyStep(180.0, 1150.0, Water));
    // Under Mercy's own floor, so the two never fight.
    if (FMath::Max(FMath::Abs(X), FMath::Abs(Y)) < 4900.0) { Height -= 40.0; }
    return Height;
}

FTNWKValleyShape::FTNWKValleyShape()
{
    Heights.SetNumUninitialized((CellsX + 1) * (CellsY + 1));
    for (int32 I = 0; I <= CellsX; ++I)
    {
        for (int32 J = 0; J <= CellsY; ++J)
        {
            Heights[I * (CellsY + 1) + J] = Raw(MinX + I * Cell, MinY + J * Cell);
        }
    }
}

const FTNWKValleyShape& FTNWKValleyShape::Get()
{
    static const FTNWKValleyShape Shape;
    return Shape;
}

double FTNWKValleyShape::HeightAt(double X, double Y) const
{
    if (FMath::Max(FMath::Abs(X), FMath::Abs(Y)) < 5000.0) { return 0.0; } // Mercy's floor.
    const double U = FMath::Clamp((X - MinX) / Cell, 0.0, CellsX - 0.001);
    const double V = FMath::Clamp((Y - MinY) / Cell, 0.0, CellsY - 0.001);
    const int32 I = FMath::FloorToInt32(U);
    const int32 J = FMath::FloorToInt32(V);
    const double S = U - I;
    const double T = V - J;
    const double B = Vertex(I + 1, J);
    const double C = Vertex(I, J + 1);
    if (S + T <= 1.0)
    {
        const double A = Vertex(I, J);
        return A + S * (B - A) + T * (C - A);
    }
    const double D = Vertex(I + 1, J + 1);
    return D + (1.0 - S) * (C - D) + (1.0 - T) * (B - D);
}

FVector FTNWKValleyShape::NormalAt(int32 I, int32 J) const
{
    const double DX = Vertex(FMath::Min(I + 1, CellsX), J) - Vertex(FMath::Max(I - 1, 0), J);
    const double DY = Vertex(I, FMath::Min(J + 1, CellsY)) - Vertex(I, FMath::Max(J - 1, 0));
    return FVector(-DX, -DY, 2.0 * Cell).GetSafeNormal();
}

// ---------------------------------------------------------------------------------------------------------------
// The actor

ATNWKOpeningValley::ATNWKOpeningValley()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    RootComponent->SetMobility(EComponentMobility::Movable);
}

void ATNWKOpeningValley::Build()
{
    BuildGround();
    BuildWater();
    BuildGrowth();
    BuildPlaces();
}

void ATNWKOpeningValley::BuildGround()
{
    using FShape = FTNWKValleyShape;
    const FShape& Land = FShape::Get();
    UMaterialInterface* Earth = TNWKArt::ValleyGround();
    if (Earth) {}
    else if (UMaterialInstanceDynamic* Shared = Cast<UMaterialInstanceDynamic>(TNWKGreybox::Material(TNWKGreybox::Earth, TNWKGreybox::ESurface::Earth)))
    {
        // The colours are painted on the ground itself; the material only adds the grain.
        Earth = Shared;
        if (UMaterialInterface* PaintedBase = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Maps/Proof/TEMP_M_Painted.TEMP_M_Painted")))
        {
            UMaterialInstanceDynamic* Painted = UMaterialInstanceDynamic::Create(PaintedBase, this);
            Painted->CopyParameterOverrides(Shared);
            Earth = Painted;
        }
    }

    const auto Paint = [&Land](int32 I, int32 J)
    {
        const FVector2D At(FShape::MinX + I * FShape::Cell, FShape::MinY + J * FShape::Cell);
        const float Patch = static_cast<float>(FMath::Clamp(0.5 + 0.9 * ValleyNoise(At.X, At.Y, 5200.0, 4.4) + 0.4 * ValleyNoise(At.X, At.Y, 1700.0, 8.8), 0.0, 1.0));
        FLinearColor Colour = FMath::Lerp(FLinearColor(0.145f, 0.165f, 0.070f), FLinearColor(0.265f, 0.225f, 0.115f), Patch);
        Colour = FMath::Lerp(Colour, FLinearColor(0.085f, 0.110f, 0.055f), static_cast<float>(0.7 * FShape::Edge(At))); // Timbered slopes.
        const float Steep = static_cast<float>(ValleyStep(0.90, 0.72, Land.NormalAt(I, J).Z));
        // Broken rock, darker in the gullies, with scrub holding wherever it can.
        const float Broken = static_cast<float>(FMath::Clamp(0.5 + 1.1 * ValleyNoise(At.X, At.Y, 2600.0, 14.2), 0.0, 1.0));
        Colour = FMath::Lerp(Colour, FMath::Lerp(FLinearColor(0.115f, 0.105f, 0.080f), FLinearColor(0.205f, 0.180f, 0.145f), Broken), Steep * 0.85f);
        Colour = FMath::Lerp(FLinearColor(0.12f, 0.105f, 0.075f), Colour, static_cast<float>(ValleyStep(200.0, 1500.0, FShape::CreekDistance(At))));
        return Colour;
    };

    constexpr int32 Chunk = 24;
    for (int32 ChunkI = 0; ChunkI < FShape::CellsX; ChunkI += Chunk)
    {
        for (int32 ChunkJ = 0; ChunkJ < FShape::CellsY; ChunkJ += Chunk)
        {
            TArray<FVector> Vertices;
            TArray<FVector> Normals;
            TArray<FVector2D> UVs;
            TArray<FLinearColor> Colours;
            TArray<int32> Triangles;
            const FVector Corner(FShape::MinX + ChunkI * FShape::Cell, FShape::MinY + ChunkJ * FShape::Cell, 0);
            for (int32 I = 0; I <= Chunk; ++I)
            {
                for (int32 J = 0; J <= Chunk; ++J)
                {
                    Vertices.Add(FVector(I * FShape::Cell, J * FShape::Cell, Land.Vertex(ChunkI + I, ChunkJ + J)));
                    Normals.Add(Land.NormalAt(ChunkI + I, ChunkJ + J));
                    UVs.Add(FVector2D(I, J));
                    Colours.Add(Paint(ChunkI + I, ChunkJ + J));
                    if (I < Chunk && J < Chunk)
                    {
                        const int32 A = I * (Chunk + 1) + J;
                        const int32 B = A + Chunk + 1;
                        Triangles.Append({ A, A + 1, B, B, A + 1, B + 1 });
                    }
                }
            }
            UProceduralMeshComponent* Part = NewObject<UProceduralMeshComponent>(this);
            Part->bUseAsyncCooking = true;
            Part->bUseComplexAsSimpleCollision = true;
            Part->SetupAttachment(RootComponent);
            Part->SetRelativeLocation(Corner);
            Part->SetCollisionProfileName(TEXT("BlockAll"));
            Part->SetCastShadow(false); // The slopes shade themselves; the trees and houses are what cast shadows.
            Part->RegisterComponent();
            Part->CreateMeshSection_LinearColor(0, Vertices, Triangles, Normals, UVs, Colours, TArray<FProcMeshTangent>(), true);
            Part->SetMaterial(0, Earth);
            Ground.Add(Part);
        }
    }
}

void ATNWKOpeningValley::BuildWater()
{
    using FShape = FTNWKValleyShape;
    const FShape& Land = FShape::Get();

    // A ribbon along a line. Roads hug the ground; water lies level across.
    const auto Ribbon = [this, &Land](const TArray<FVector2D>& Line, double HalfWidth, double Above, bool bWater, const FLinearColor& Colour)
    {
        TArray<FVector> Vertices;
        TArray<FVector> Normals;
        TArray<FVector2D> UVs;
        TArray<int32> Triangles;
        constexpr int32 Across = 4;
        double Run = 0.0;
        for (int32 Index = 1; Index < Line.Num(); ++Index)
        {
            const double Length = FVector2D::Distance(Line[Index - 1], Line[Index]);
            const int32 Pieces = FMath::Max(1, FMath::CeilToInt32(Length / 260.0));
            for (int32 Piece = Index == 1 ? 0 : 1; Piece <= Pieces; ++Piece)
            {
                const double T = static_cast<double>(Piece) / Pieces;
                // Bend smoothly through each corner rather than turning on a point.
                const FVector2D In = (Line[Index] - Line[Index - 1]).GetSafeNormal();
                const FVector2D Before = Index > 1 ? (Line[Index - 1] - Line[Index - 2]).GetSafeNormal() : In;
                const FVector2D After = Index + 1 < Line.Num() ? (Line[Index + 1] - Line[Index]).GetSafeNormal() : In;
                const FVector2D Way = (T < 0.5 ? FMath::Lerp((Before + In) * 0.5, In, T * 2.0) : FMath::Lerp(In, (In + After) * 0.5, T * 2.0 - 1.0)).GetSafeNormal();
                const FVector2D Side(-Way.Y, Way.X);
                const FVector2D Middle = FMath::Lerp(Line[Index - 1], Line[Index], T);
                const double Wide = HalfWidth * (1.0 + 0.18 * ValleyNoise(Middle.X, Middle.Y, 900.0, 6.1));
                const int32 First = Vertices.Num();
                for (int32 Step = 0; Step <= Across; ++Step)
                {
                    const FVector2D At = Middle + Side * Wide * (2.0 * Step / Across - 1.0);
                    Vertices.Add(FVector(At.X, At.Y, bWater ? FShape::WaterAt(Middle) : Land.HeightAt(At) + Above));
                    Normals.Add(FVector::UpVector);
                    UVs.Add(FVector2D(static_cast<double>(Step) / Across, Run / 400.0));
                    if (Step < Across && First > 0)
                    {
                        const int32 A = First - (Across + 1) + Step;
                        const int32 B = First + Step;
                        Triangles.Append({ A, A + 1, B, B, A + 1, B + 1 });
                    }
                }
                Run += Length / Pieces;
            }
        }
        UProceduralMeshComponent* Part = NewObject<UProceduralMeshComponent>(this);
        Part->SetupAttachment(RootComponent);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCastShadow(false);
        Part->RegisterComponent();
        Part->CreateMeshSection_LinearColor(0, Vertices, Triangles, Normals, UVs, TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);
        UMaterialInterface* Painted = bWater ? TNWKArt::Material(TEXT("M_Water")) : nullptr;
        Part->SetMaterial(0, Painted ? Painted : TNWKGreybox::Material(Colour, bWater ? TNWKGreybox::ESurface::Plain : TNWKGreybox::ESurface::Earth));
    };
    const FLinearColor Water(0.055f, 0.095f, 0.105f);
    // The painted ground has the roads in it.
    if (!TNWKArt::ValleyGround()) for (const TArray<FVector2D>& Track : FShape::Roads()) { Ribbon(Track, 165.0, 5.0, false, TNWKGreybox::Road); }
    Ribbon(FShape::Creek(), 640.0, 0.0, true, Water);

    ATNWKGreyboxSet* Pond = GetWorld()->SpawnActor<ATNWKGreyboxSet>();
    Pond->SetFixed();
    UStaticMeshComponent* Surface = Pond->Add(EShape::Cylinder, FVector(FShape::Pool().X, FShape::Pool().Y, FShape::WaterAt(FShape::Pool()) - 4.0), FVector(4300, 4300, 10), Water);
    if (UMaterialInterface* Painted = TNWKArt::Material(TEXT("M_Water")))
    {
        UMaterialInstanceDynamic* Calm = UMaterialInstanceDynamic::Create(Painted, this);
        Calm->SetScalarParameterValue(TEXT("Still"), 1.0f);
        Surface->SetMaterial(0, Calm);
    }
}

void ATNWKOpeningValley::BuildGrowth()
{
    using FShape = FTNWKValleyShape;
    const FShape& Land = FShape::Get();
    FRandomStream Random(1903);

    const auto Scatter = [this](EShape Shape, const FLinearColor& Colour, const TArray<FTransform>& At, bool bCollide, double Cull, bool bShadow)
    {
        UInstancedStaticMeshComponent* Instances = NewObject<UInstancedStaticMeshComponent>(this);
        Instances->SetStaticMesh(TNWKGreybox::Mesh(Shape));
        Instances->SetMaterial(0, TNWKGreybox::Material(Colour));
        Instances->SetCollisionProfileName(bCollide ? TEXT("BlockAll") : TEXT("NoCollision"));
        Instances->SetupAttachment(RootComponent);
        Instances->SetCastShadow(bShadow);
        if (Cull > 0.0) { Instances->SetCullDistances(static_cast<int32>(Cull * 0.75), static_cast<int32>(Cull)); }
        Instances->SetVisibility(!(bCollide && TNWKArt::Mesh(TEXT("SM_PineA")))); // Then only its collision counts.
        Instances->RegisterComponent();
        Instances->AddInstances(At, false);
    };
    const bool bArt = TNWKArt::Mesh(TEXT("SM_PineA")) != nullptr;
    TArray<FTransform> Pines;
    TArray<FTransform> Aspens;
    const auto Away = [](const FVector2D& At, double Radius)
    {
        for (const FTNWKValleyPlace& Place : FShape::Places())
        {
            if (FVector2D::Distance(At, Place.At) < (Place.Id == FName(TEXT("mercy")) ? 6400.0 : Radius)) { return false; }
        }
        return true;
    };
    const auto Somewhere = [&Random]() { return FVector2D(Random.FRandRange(-74000.0f, 86000.0f), Random.FRandRange(-52000.0f, 90000.0f)); };

    // Pines: thick on the slopes, in stands on the floor, never on a road or in the water.
    TArray<FTransform> Trunks;
    TArray<FTransform> Low;
    TArray<FTransform> High;
    for (int32 Try = 0; Try < 20000 && Trunks.Num() < 2300; ++Try)
    {
        const FVector2D At = Somewhere();
        const double Hill = FShape::Edge(At);
        const double Stand = ValleyNoise(At.X, At.Y, 9000.0, 12.5);
        if (Hill > 0.75 || Random.FRand() > (Hill > 0.12 ? 0.95 : Stand > 0.18 ? 0.8 : 0.02) || FShape::RoadDistance(At) < 700.0 || FShape::CreekDistance(At) < 1300.0 || !Away(At, 2600.0)) { continue; }
        const double Tall = Random.FRandRange(620.0f, 1350.0f);
        const FVector Foot = Land.On(At.X, At.Y, -25.0);
        const FRotator Turn(0, Random.FRandRange(0.0f, 360.0f), 0);
        Trunks.Add(FTransform(Turn, Foot + FVector(0, 0, Tall * 0.25), FVector(Tall * 0.00035, Tall * 0.00035, Tall * 0.005)));
        Low.Add(FTransform(Turn, Foot + FVector(0, 0, Tall * 0.48), FVector(Tall * 0.0040, Tall * 0.0040, Tall * 0.0056)));
        High.Add(FTransform(Turn, Foot + FVector(0, 0, Tall * 0.77), FVector(Tall * 0.0027, Tall * 0.0027, Tall * 0.0050)));
        Pines.Add(FTransform(Turn, Foot, FVector(Tall * 0.001)));
    }
    Scatter(EShape::Cylinder, TNWKGreybox::DarkWood, Trunks, true, 45000.0, !bArt); // With art, only something to walk into.
    if (!bArt)
    {
        Scatter(EShape::Cone, FLinearColor(0.045f, 0.075f, 0.040f), Low, false, 0.0, true);
        Scatter(EShape::Cone, FLinearColor(0.060f, 0.095f, 0.050f), High, false, 0.0, true);
    }

    // Aspens keep to the water.
    TArray<FTransform> Stems;
    TArray<FTransform> Crowns;
    for (int32 Try = 0; Try < 9000 && Stems.Num() < 190; ++Try)
    {
        const FVector2D At = Somewhere();
        const double Water = FShape::CreekDistance(At);
        if (Water < 1150.0 || Water > 3400.0 || FShape::RoadDistance(At) < 650.0 || !Away(At, 1200.0) || FShape::Edge(At) > 0.5) { continue; }
        const double Tall = Random.FRandRange(520.0f, 860.0f);
        const FVector Foot = Land.On(At.X, At.Y, -20.0);
        Stems.Add(FTransform(FRotator(Random.FRandRange(-3.0f, 3.0f), 0, 0), Foot + FVector(0, 0, Tall * 0.4), FVector(0.17, 0.17, Tall * 0.008)));
        Aspens.Add(FTransform(FRotator(0, Random.GetCurrentSeed() % 360, 0), Foot, FVector(Tall * 0.0011)));
        Crowns.Add(FTransform(FRotator(0, Random.FRandRange(0.0f, 360.0f), 0), Foot + FVector(0, 0, Tall * 0.86), FVector(Tall * 0.0040, Tall * 0.0036, Tall * 0.0052)));
    }
    Scatter(EShape::Cylinder, TNWKGreybox::Cloth, Stems, true, 40000.0, !bArt);
    if (!bArt) { Scatter(EShape::Sphere, FLinearColor(0.150f, 0.195f, 0.075f), Crowns, false, 0.0, true); }

    // Scrub, tufts and stones: most of them where the player rides.
    TArray<FTransform> Bushes;
    TArray<FTransform> Tufts;
    TArray<FTransform> Stones;
    for (int32 Try = 0; Try < 60000 && Tufts.Num() < 12000; ++Try)
    {
        const FVector2D At = Somewhere();
        const double Road = FShape::RoadDistance(At);
        if (Road < 260.0 || FShape::CreekDistance(At) < 800.0 || FMath::Max(FMath::Abs(At.X), FMath::Abs(At.Y)) < 5400.0 || FShape::Edge(At) > 0.6 || Random.FRand() > (Road < 5000.0 ? 1.0 : 0.25)) { continue; }
        const float Kind = Random.FRand();
        const double Size = Random.FRandRange(0.6f, 1.5f);
        const FRotator Turn(Random.FRandRange(-8.0f, 8.0f), Random.FRandRange(0.0f, 360.0f), Random.FRandRange(-8.0f, 8.0f));
        if (Kind < 0.05f && Stones.Num() < 220) { Stones.Add(FTransform(Turn, Land.On(At.X, At.Y, 8.0), FVector(1.5, 1.1, 0.8) * Size)); }
        else if (Kind < 0.16f && Bushes.Num() < 700) { Bushes.Add(FTransform(Turn, Land.On(At.X, At.Y, 22.0 * Size), FVector(1.1, 0.9, 0.7) * Size)); }
        else
        {
            // A few leaning blades rather than one lump.
            for (int32 Blade = 0; Blade < 4; ++Blade)
            {
                const FVector2D By = At + FVector2D(Random.FRandRange(-16.0f, 16.0f), Random.FRandRange(-16.0f, 16.0f));
                const FRotator Lean(Random.FRandRange(-24.0f, 24.0f), Random.FRandRange(0.0f, 360.0f), Random.FRandRange(-24.0f, 24.0f));
                Tufts.Add(FTransform(Lean, Land.On(By.X, By.Y, 15.0 * Size), FVector(0.055, 0.055, Random.FRandRange(0.32f, 0.55f)) * Size));
            }
        }
    }
    if (bArt)
    {
        Scatter(EShape::Sphere, TNWKGreybox::Rock, Stones, true, 30000.0, false);
        BuildArt(Pines, Aspens, Bushes, Stones);
        return;
    }
    Scatter(EShape::Sphere, TNWKGreybox::Rock, Stones, true, 30000.0, true);
    Scatter(EShape::Sphere, TNWKGreybox::Scrub, Bushes, false, 22000.0, false);
    Scatter(EShape::Cone, FLinearColor(0.20f, 0.21f, 0.09f), Tufts, false, 7000.0, false);
}

void ATNWKOpeningValley::BuildArt(const TArray<FTransform>& Pines, const TArray<FTransform>& Aspens, const TArray<FTransform>& Bushes, const TArray<FTransform>& Stones)
{
    using FShape = FTNWKValleyShape;
    const FShape& Land = FShape::Get();
    FRandomStream Random(1904); // Its own numbers, so what stood where it did still does.
    const TCHAR* const PineNames[] = { TEXT("SM_PineA"), TEXT("SM_PineB"), TEXT("SM_PineC") };
    const TCHAR* const AspenNames[] = { TEXT("SM_AspenA"), TEXT("SM_AspenB") };
    const TCHAR* const ScrubNames[] = { TEXT("SM_ScrubA"), TEXT("SM_ScrubB") };
    const TCHAR* const RockNames[] = { TEXT("SM_RockA"), TEXT("SM_RockB"), TEXT("SM_RockC") };
    const TCHAR* const CragNames[] = { TEXT("SM_CragA"), TEXT("SM_CragB") };
    const auto Deal = [this](TArrayView<const TCHAR* const> Names, const TArray<FTransform>& All, bool bShadow, double Cull)
    {
        for (int32 Kind = 0; Kind < Names.Num(); ++Kind)
        {
            TArray<FTransform> Mine;
            for (int32 Index = Kind; Index < All.Num(); Index += Names.Num()) { Mine.Add(All[Index]); }
            TNWKArt::Scatter(*this, RootComponent, Names[Kind], Mine, bShadow, Cull);
        }
    };
    const auto Somewhere = [&Random]() { return FVector2D(Random.FRandRange(-79000.0f, 91800.0f), Random.FRandRange(-56600.0f, 95000.0f)); };
    const auto Turned = [&Random](double Lean) { return FRotator(Random.FRandRange(-Lean, Lean), Random.FRandRange(0.0f, 360.0f), Random.FRandRange(-Lean, Lean)); };

    // The woods on the slopes, thinning towards the rock. Nobody can walk there, so they need no trunks to walk into.
    TArray<FTransform> Woods = Pines;
    for (int32 Try = 0; Try < 60000 && Woods.Num() < Pines.Num() + 4200; ++Try)
    {
        const FVector2D At = Somewhere();
        const double Hill = FShape::Edge(At);
        if (Hill < 0.60 || Random.FRand() > 1.15 - Hill * 0.75 + 0.5 * FShape::Patch(At * 0.12)) { continue; }
        const FVector Foot = Land.On(At.X, At.Y, -40.0);
        const double Steep = FMath::Abs(Land.HeightAt(At.X + 300.0, At.Y) - Land.HeightAt(At.X - 300.0, At.Y)) + FMath::Abs(Land.HeightAt(At.X, At.Y + 300.0) - Land.HeightAt(At.X, At.Y - 300.0));
        if (Steep > 780.0) { continue; }
        Woods.Add(FTransform(Turned(2.0), Foot, FVector(Random.FRandRange(0.6f, 1.35f))));
    }
    Deal(PineNames, Woods, true, 0.0);
    Deal(AspenNames, Aspens, true, 0.0);

    TArray<FTransform> Brush;
    for (const FTransform& Bush : Bushes)
    {
        const FVector At = Bush.GetLocation();
        Brush.Add(FTransform(Turned(4.0), Land.On(At.X, At.Y, -4.0), FVector(Bush.GetScale3D().Z * 1.15)));
    }
    Deal(ScrubNames, Brush, false, 14000.0);

    TArray<FTransform> Rocks;
    for (const FTransform& Stone : Stones) { Rocks.Add(FTransform(Stone.GetRotation(), Stone.GetLocation(), Stone.GetScale3D() * 0.55)); }
    for (int32 Try = 0; Try < 9000 && Rocks.Num() < Stones.Num() + 700; ++Try) // Pebbles and creek stones: too low to trip on.
    {
        const FVector2D At = Somewhere();
        const double Water = FShape::CreekDistance(At);
        if (Water > 1500.0 && Random.FRand() > 0.03f) { continue; }
        if (Water < 420.0 || FShape::RoadDistance(At) < 260.0 || FShape::Edge(At) > 0.6 || FMath::Max(FMath::Abs(At.X), FMath::Abs(At.Y)) < 5400.0) { continue; }
        Rocks.Add(FTransform(Turned(25.0), Land.On(At.X, At.Y, -2.0), FVector(Random.FRandRange(0.14f, 0.42f))));
    }
    Deal(RockNames, Rocks, true, 26000.0);

    // Crags break the outline of the high slopes, above anywhere the player can climb.
    TArray<FTransform> Crags;
    for (int32 Try = 0; Try < 30000 && Crags.Num() < 300; ++Try)
    {
        const FVector2D At = Somewhere();
        if (FShape::Edge(At) < 0.72 || FShape::RoadDistance(At) < 5200.0) { continue; }
        const double Steep = FMath::Abs(Land.HeightAt(At.X + 400.0, At.Y) - Land.HeightAt(At.X - 400.0, At.Y)) + FMath::Abs(Land.HeightAt(At.X, At.Y + 400.0) - Land.HeightAt(At.X, At.Y - 400.0));
        if (Steep < 620.0) { continue; }
        const double Size = Random.FRandRange(0.7f, 2.6f);
        Crags.Add(FTransform(Turned(10.0), Land.On(At.X, At.Y, -330.0 * Size), FVector(Size * 1.5, Size * 1.5, Size * Random.FRandRange(0.9f, 1.5f))));
    }
    Deal(CragNames, Crags, false, 0.0);

    if (UMaterialInterface* Leaf = TNWKArt::Material(TEXT("M_Plant")))
    {
        GrassPaint = UMaterialInstanceDynamic::Create(Leaf, this);
        GrassPaint->SetScalarParameterValue(TEXT("Near"), 5200.0f);
        SetActorTickEnabled(true);
    }
}

namespace
{
    constexpr double GrassTile = 1300.0;
    constexpr int32 GrassReach = 4; // Tiles each way: 52 m, where the last of it has shrunk away.
    const TCHAR* const GrassNames[] = { TEXT("SM_GrassA"), TEXT("SM_GrassB"), TEXT("SM_GrassC"), TEXT("SM_GrassD") };
}

void ATNWKOpeningValley::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const APlayerController* Eyes = GetWorld()->GetFirstPlayerController();
    if (!Eyes || !Eyes->PlayerCameraManager) { return; }
    const FVector From = Eyes->PlayerCameraManager->GetCameraLocation();
    const FIntPoint Here(FMath::FloorToInt32(From.X / GrassTile), FMath::FloorToInt32(From.Y / GrassTile));

    // The squares wanted but not grown, nearest first. A few a frame, or all at once behind a cover's cut.
    TArray<FIntPoint> Wanted;
    for (int32 I = -GrassReach; I <= GrassReach; ++I)
    {
        for (int32 J = -GrassReach; J <= GrassReach; ++J)
        {
            const FIntPoint Tile = Here + FIntPoint(I, J);
            if (!Grass.ContainsByPredicate([&Tile](const FGrassTile& Each) { return Each.At == Tile; })) { Wanted.Add(Tile); }
        }
    }
    if (Wanted.IsEmpty()) { return; }
    Wanted.Sort([&Here](const FIntPoint& A, const FIntPoint& B) { return (A - Here).SizeSquared() < (B - Here).SizeSquared(); });
    const int32 Few = Wanted.Num() > (2 * GrassReach + 1) * 3 ? Wanted.Num() : 2;
    for (int32 Index = 0; Index < FMath::Min(Few, Wanted.Num()); ++Index) { GrowTile(Wanted[Index]); }
}

void ATNWKOpeningValley::GrowTile(const FIntPoint& Tile)
{
    using FShape = FTNWKValleyShape;
    const FShape& Land = FShape::Get();
    const APlayerController* Eyes = GetWorld()->GetFirstPlayerController();
    const FVector From = Eyes->PlayerCameraManager->GetCameraLocation();
    const FIntPoint Here(FMath::FloorToInt32(From.X / GrassTile), FMath::FloorToInt32(From.Y / GrassTile));

    // Take over a square that has been left behind, or make one more.
    FGrassTile* Mine = Grass.FindByPredicate([&Here](const FGrassTile& Each) { return FMath::Max(FMath::Abs(Each.At.X - Here.X), FMath::Abs(Each.At.Y - Here.Y)) > GrassReach; });
    if (!Mine)
    {
        Mine = &Grass.AddDefaulted_GetRef();
        for (const TCHAR* Name : GrassNames)
        {
            UInstancedStaticMeshComponent* Part = NewObject<UInstancedStaticMeshComponent>(this);
            Part->SetMobility(EComponentMobility::Movable);
            Part->SetStaticMesh(TNWKArt::Mesh(Name));
            Part->SetMaterial(0, GrassPaint);
            Part->SetCollisionProfileName(TEXT("NoCollision"));
            Part->SetCanEverAffectNavigation(false);
            Part->SetCastShadow(false);
            Part->SetAffectDistanceFieldLighting(false); // Or each clump shuts out its own sky, and turns black in the shade.
            Part->SetupAttachment(RootComponent);
            Part->RegisterComponent();
            GrassParts.Add(Part);
            Mine->Parts.Add(Part);
        }
    }
    Mine->At = Tile;

    // The same square always grows the same grass.
    FRandomStream Random(static_cast<int32>(HashCombine(GetTypeHash(Tile.X), GetTypeHash(Tile.Y))));
    TArray<FTransform> Blades[UE_ARRAY_COUNT(GrassNames)];
    for (int32 Clump = 0; Clump < 300; ++Clump)
    {
        const FVector2D At((Tile.X + Random.FRand()) * GrassTile, (Tile.Y + Random.FRand()) * GrassTile);
        if (FMath::Abs(At.X - FTNWKOpeningPlaces::CountySeat.X) < 1350.0 && At.Y > FTNWKOpeningPlaces::CountySeat.Y - 450.0 && At.Y < FTNWKOpeningPlaces::CountySeat.Y + 5600.0) { continue; } // A street, trodden bare.
        if (FMath::Abs(At.X - FTNWKOpeningPlaces::PikeRoom.X) < 420.0 && At.Y > FTNWKOpeningPlaces::PikeRoom.Y - 400.0 && At.Y < FTNWKOpeningPlaces::DaneRoom.Y + 400.0) { continue; } // Floors.
        const float Chance = Random.FRand();
        const float Size = Random.FRandRange(0.65f, 1.35f);
        const float Turn = Random.FRandRange(0.0f, 360.0f);
        // The ride maps are level, with one straight road; everything else out here is the valley or nothing.
        const bool bRide = FMath::Abs(At.X - FTNWKOpeningPlaces::Road.X) < 9000.0;
        if (!bRide && (At.X < FShape::MinX || At.X > FShape::MaxX || At.Y < FShape::MinY || At.Y > FShape::MaxY)) { continue; }
        const double Patch = FShape::Patch(At);
        double Thick = 0.62 + 1.1 * Patch;
        if (bRide)
        {
            Thick *= FMath::SmoothStep(170.0, 420.0, FMath::Abs(At.X - FTNWKOpeningPlaces::Road.X)) * (At.Y > FTNWKOpeningPlaces::StationY && At.Y < FTNWKOpeningPlaces::StationY + 1900.0 ? 0.0 : 1.0);
        }
        else
        {
            Thick *= FMath::SmoothStep(170.0, 420.0, FShape::RoadDistance(At)) * FMath::SmoothStep(620.0, 1000.0, FShape::CreekDistance(At));
            Thick *= FMath::SmoothStep(4300.0, 6200.0, FMath::Max(FMath::Abs(At.X), FMath::Abs(At.Y))) * (1.0 - 0.75 * FShape::Wooded(At));
        }
        if (Chance > Thick) { continue; }
        const double DX = bRide ? 0.0 : Land.HeightAt(At.X + 60.0, At.Y) - Land.HeightAt(At.X - 60.0, At.Y);
        const double DY = bRide ? 0.0 : Land.HeightAt(At.X, At.Y + 60.0) - Land.HeightAt(At.X, At.Y - 60.0);
        if (FMath::Abs(DX) + FMath::Abs(DY) > 95.0) { continue; }
        const FQuat Lie = FQuat::FindBetweenNormals(FVector::UpVector, FVector(-DX, -DY, 120.0).GetSafeNormal()) * FQuat(FVector::UpVector, FMath::DegreesToRadians(Turn));
        const int32 Kind = (Patch + Random.FRandRange(-0.35f, 0.35f) > 0.05 ? 0 : 2) + (Random.FRand() < 0.35f ? 1 : 0);
        Blades[Kind].Add(FTransform(Lie, bRide ? FVector(At, 0.0) : Land.On(At.X, At.Y), FVector(Size, Size, Size * Random.FRandRange(0.8f, 1.15f))));
    }
    for (int32 Kind = 0; Kind < Mine->Parts.Num(); ++Kind)
    {
        if (UInstancedStaticMeshComponent* Part = Mine->Parts[Kind].Get())
        {
            Part->ClearInstances();
            if (!Blades[Kind].IsEmpty()) { Part->AddInstances(Blades[Kind], false); }
        }
    }
}

void ATNWKOpeningValley::BuildPlaces()
{
    using namespace TNWKGreybox;
    using FShape = FTNWKValleyShape;
    const FShape& Land = FShape::Get();
    const auto NewSet = [this](double X, double Y, float Yaw)
    {
        ATNWKGreyboxSet* Set = GetWorld()->SpawnActor<ATNWKGreyboxSet>(FTNWKValleyShape::Get().On(X, Y), FRotator(0, Yaw, 0));
        Set->SetFixed();
        return Set;
    };
    const auto Cabin = [&NewSet](double X, double Y, float Yaw, const FVector& Size, const FLinearColor& Walls, const TCHAR* Finished)
    {
        ATNWKGreyboxSet* Set = NewSet(X, Y, Yaw);
        Set->Add(EShape::Cube, FVector(0, 0, Size.Z * 0.5 - 40), FVector(Size.X, Size.Y, Size.Z + 80), Walls, FRotator::ZeroRotator, true);
        const double Slope = Size.Y * 0.36;
        for (const double Side : { -1.0, 1.0 })
        {
            Set->Add(EShape::Cube, FVector(0, Side * Size.Y * 0.27, Size.Z + Slope * 0.36), FVector(Size.X + 90, Size.Y * 0.68, 12), DarkWood, FRotator(0, 0, Side * 33.0));
        }
        Set->Add(EShape::Cube, FVector(0, 0, Size.Z + Slope * 0.32), FVector(Size.X - 20, Size.Y * 0.45, Slope * 0.62), Walls);
        Set->Add(EShape::Cube, FVector(Size.X * 0.18, -Size.Y * 0.5 - 2, 100), FVector(92, 8, 205), DarkWood);
        Set->Add(EShape::Cube, FVector(-Size.X * 0.22, -Size.Y * 0.5 - 2, 150), FVector(90, 6, 80), Iron);
        Set->Add(EShape::Cube, FVector(Size.X * 0.36, Size.Y * 0.2, Size.Z + Slope * 0.75), FVector(70, 70, Slope + 120), Rock);
        Set->Cover(0, Finished);
        return Set;
    };
    const auto Sign = [&NewSet](double X, double Y, float Yaw, const TArray<TPair<FText, float>>& Boards)
    {
        ATNWKGreyboxSet* Set = NewSet(X, Y, Yaw);
        Set->Add(EShape::Cylinder, FVector(0, 0, 120), FVector(14, 14, 250), DarkWood, FRotator::ZeroRotator, true);
        Set->Cover(0, TEXT("SM_SignPost"));
        for (int32 Index = 0; Index < Boards.Num(); ++Index)
        {
            const FRotator Way(0, Boards[Index].Value - Yaw, 0);
            const FVector Middle = Way.RotateVector(FVector(74, 0, 0)) + FVector(0, 0, 214 - 32 * Index);
            const int32 Before = Set->Mark();
            Set->Add(EShape::Cube, Middle, FVector(176, 5, 25), PaleWood, Way);
            Set->Cover(Before, TEXT("SM_SignBoard"), Middle, Way);
            for (const double Face : { -1.0, 1.0 })
            {
                UTextRenderComponent* Letters = NewObject<UTextRenderComponent>(Set);
                Letters->SetupAttachment(Set->GetRootComponent());
                Letters->SetText(Boards[Index].Key);
                Letters->SetHorizontalAlignment(EHTA_Center);
                Letters->SetVerticalAlignment(EVRTA_TextCenter);
                Letters->SetWorldSize(18.0f);
                Letters->SetTextRenderColor(FColor(30, 22, 16));
                Letters->SetRelativeLocationAndRotation(Middle + Way.RotateVector(FVector(0, Face * 3.4, 0)), Way + FRotator(0, Face * 90.0, 0));
                Letters->RegisterComponent();
            }
        }
    };

    // Signs where Mercy's roads leave the yard.
    const FText Pass = LOCTEXT("SignPass", "HOLLOW PASS");
    const FText PoolSign = LOCTEXT("SignPool", "SUNDAY POOL");
    Sign(4700, -1700, 0, { { Pass, 0.0f }, { PoolSign, 0.0f } });
    Sign(4700, 3300, 0, { { LOCTEXT("SignClaim", "LINDQVIST"), 45.0f } });
    Sign(-1700, 5100, 0, { { LOCTEXT("SignCreek", "BLACK CREEK"), 90.0f }, { LOCTEXT("SignRiggs", "RIGGS STATION"), 90.0f } });
    Sign(-4900, -1200, 0, { { LOCTEXT("SignLark", "LARK SIDING"), 205.0f } });
    Sign(-19000, 68600, 0, { { LOCTEXT("SignRiggs2", "RIGGS STATION"), 88.0f }, { LOCTEXT("SignMercy", "MERCY"), 258.0f } });

    // The creek bridge on the Lark Siding road.
    {
        const FVector2D At = FShape::Bridge();
        ATNWKGreyboxSet* Set = GetWorld()->SpawnActor<ATNWKGreyboxSet>(FVector(At.X, At.Y, FShape::WaterAt(At) + 95.0), FRotator(0, 222.7, 0));
        Set->SetFixed();
        Set->Add(EShape::Cube, FVector(0, 0, -8), FVector(3000, 380, 26), PaleWood, FRotator::ZeroRotator, true);
        for (const double Side : { -1.0, 1.0 })
        {
            Set->Add(EShape::Cube, FVector(0, Side * 184, 92), FVector(2700, 10, 12), DarkWood, FRotator::ZeroRotator, true);
            for (int32 Post = -4; Post <= 4; ++Post) { Set->Add(EShape::Cube, FVector(Post * 330, Side * 184, 20), FVector(14, 14, 150), DarkWood, FRotator::ZeroRotator, true); }
            for (const double Along : { -500.0, 500.0 }) { Set->Add(EShape::Cylinder, FVector(Along, Side * 130, -170), FVector(34, 34, 330), DarkWood); }
        }
        Set->Cover(0, TEXT("SM_Bridge"));
    }

    // Mercy's own yard, beyond the proof map's houses: corral, trough, water tower, bunkhouse, cookhouse.
    {
        ATNWKGreyboxSet* Yard = NewSet(0, 0, 0);
        Yard->Add(EShape::Cube, FVector(-1900, 260, 28), FVector(300, 90, 56), Wood, FRotator::ZeroRotator, true);
        const bool bTrough = Yard->Cover(0, TEXT("SM_Trough"), FVector(-1900, 260, 0)) != nullptr;
        UStaticMeshComponent* Drink = Yard->Add(EShape::Cube, FVector(-1900, 260, bTrough ? 41 : 50), FVector(276, 68, 14), FLinearColor(0.055f, 0.095f, 0.105f));
        if (UMaterialInterface* Painted = bTrough ? TNWKArt::Material(TEXT("M_Water")) : nullptr)
        {
            UMaterialInstanceDynamic* Calm = UMaterialInstanceDynamic::Create(Painted, this);
            Calm->SetScalarParameterValue(TEXT("Still"), 1.0f);
            Drink->SetMaterial(0, Calm);
        }
        int32 From = Yard->Mark();
        const FVector Pen(-3200, -1900, 0);
        for (const double Rail : { 60.0, 115.0 })
        {
            Yard->Add(EShape::Cube, Pen + FVector(0, -700, Rail), FVector(1800, 9, 12), PaleWood, FRotator::ZeroRotator, true);
            Yard->Add(EShape::Cube, Pen + FVector(-340, 700, Rail), FVector(1120, 9, 12), PaleWood, FRotator::ZeroRotator, true);
            for (const double Side : { -900.0, 900.0 }) { Yard->Add(EShape::Cube, Pen + FVector(Side, 0, Rail), FVector(9, 1400, 12), PaleWood, FRotator::ZeroRotator, true); }
        }
        for (int32 Post = 0; Post <= 6; ++Post)
        {
            for (const double Side : { -700.0, 700.0 }) { Yard->Add(EShape::Cube, Pen + FVector(-900 + Post * 300, Side, 65), FVector(16, 16, 140), DarkWood); }
        }
        // The finished fence in bays of one post and its rails, stretched a little to come out even.
        const auto Run = [Yard, &From](const FVector& Start, double Yaw, double Length, int32 Bays)
        {
            const FRotator Way(0, Yaw, 0);
            for (int32 Bay = 0; Bay < Bays; ++Bay) { Yard->Cover(From, TEXT("SM_FenceRail"), Start + Way.RotateVector(FVector(Length * Bay / Bays, 0, 0)), Way, FVector(Length / Bays / 300.0, 1, 1)); }
            Yard->Cover(From, TEXT("SM_FencePost"), Start + Way.RotateVector(FVector(Length, 0, 0)), Way);
        };
        Run(Pen + FVector(-900, -700, 0), 0, 1800, 6);
        Run(Pen + FVector(-900, 700, 0), 0, 1120, 4);
        Run(Pen + FVector(-900, -700, 0), 90, 1400, 5);
        Run(Pen + FVector(900, -700, 0), 90, 1400, 5);
        From = Yard->Mark();
        for (const FVector2D& Leg : { FVector2D(-130, -130), FVector2D(130, -130), FVector2D(-130, 130), FVector2D(130, 130) })
        {
            Yard->Add(EShape::Cube, FVector(3000 + Leg.X, 3000 + Leg.Y, 260), FVector(24, 24, 520), DarkWood, FRotator::ZeroRotator, true);
        }
        Yard->Add(EShape::Cylinder, FVector(3000, 3000, 650), FVector(430, 430, 300), Wood);
        Yard->Add(EShape::Cone, FVector(3000, 3000, 860), FVector(480, 480, 130), DarkWood);
        Yard->Cover(From, TEXT("SM_WaterTower"), FVector(3000, 3000, 0));
    }
    Cabin(-2700, 2500, 180.0f, FVector(1100, 560, 270), Wood, TEXT("SM_Bunkhouse"));
    Cabin(2700, -1700, 90.0f, FVector(760, 520, 260), PaleWood, TEXT("SM_Cookhouse"));

    // Sunday Pool: a log to sit on, and flat stones by the water.
    {
        const FVector2D At = FShape::Pool();
        ATNWKGreyboxSet* Set = NewSet(At.X, At.Y + 2750, 0);
        Set->Add(EShape::Cylinder, FVector(0, 0, 22), FVector(48, 48, 330), DarkWood, FRotator(90, 0, 0), true);
        Set->Cover(0, TEXT("SM_FallenLog"), FVector::ZeroVector, FRotator::ZeroRotator, FVector(0.52, 0.88, 0.88));
        const bool bRocks = TNWKArt::Mesh(TEXT("SM_RockB")) != nullptr;
        for (int32 Stone = 0; Stone < 5 && bRocks; ++Stone) { TNWKArt::Place(*Set, Set->GetRootComponent(), TEXT("SM_RockB"), FVector(-430 + 170 * Stone, -330 - 40 * (Stone % 2), -8), FRotator(0, 70.0 * Stone, 0), FVector(0.75, 0.55, 0.35)); }
        for (int32 Stone = 0; Stone < 5 && !bRocks; ++Stone) { Set->Add(EShape::Sphere, FVector(-430 + 170 * Stone, -330 - 40 * (Stone % 2), -4), FVector(130, 95, 34), Rock); }
    }

    // The Lindqvist claim: a cabin, a turned field and a fence going up.
    Cabin(31500, 35900, 135.0f, FVector(720, 500, 250), Wood, TEXT("SM_ClaimCabin"));
    {
        ATNWKGreyboxSet* Field = NewSet(33200, 38200, 45.0f);
        for (int32 Row = 0; Row < 9; ++Row)
        {
            const FVector Along(0, -900 + 225 * Row, 0);
            for (int32 Piece = 0; Piece < 6; ++Piece)
            {
                const FVector World = Field->GetActorRotation().RotateVector(FVector(-1250 + 500 * Piece, Along.Y, 0)) + Field->GetActorLocation();
                Field->Add(EShape::Cube, FVector(-1250 + 500 * Piece, Along.Y, Land.HeightAt(World.X, World.Y) - Field->GetActorLocation().Z + 3), FVector(500, 95, 22), DarkWood * 1.5f);
            }
        }
        for (int32 Post = 0; Post < 12; ++Post)
        {
            const FVector World = Field->GetActorRotation().RotateVector(FVector(-1650 + 300 * Post, -1200, 0)) + Field->GetActorLocation();
            const int32 Before = Field->Mark();
            const double Foot = Land.HeightAt(World.X, World.Y) - Field->GetActorLocation().Z;
            Field->Add(EShape::Cube, FVector(-1650 + 300 * Post, -1200, Foot + 55), FVector(14, 14, 140), PaleWood);
            Field->Cover(Before, TEXT("SM_FencePost"), FVector(-1650 + 300 * Post, -1200, Foot));
        }
    }

    // Black Creek: the brick archive still stands; the settlement below it is chimneys and footings.
    {
        const FLinearColor Brick(0.24f, 0.135f, 0.105f);
        ATNWKGreyboxSet* Archive = Cabin(-23100, 73900, 180.0f, FVector(1500, 900, 460), Brick, TEXT("SM_Archive"));
        for (int32 Window = -1; Window <= 1; ++Window) { if (!TNWKArt::Mesh(TEXT("SM_Archive"))) { Archive->Add(EShape::Cube, FVector(Window * 420.0, 454, 260), FVector(110, 8, 150), DarkWood); } }
        const FVector2D Spots[] = { FVector2D(-65100, 69300), FVector2D(-66900, 71000), FVector2D(-63700, 71600), FVector2D(-67200, 68000) };
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(Spots); ++Index)
        {
            ATNWKGreyboxSet* House = NewSet(Spots[Index].X, Spots[Index].Y, 24.0f * Index);
            House->Add(EShape::Cube, FVector(-380, 0, 190), FVector(150, 170, 460), Brick * 0.8f, FRotator::ZeroRotator, true);
            House->Add(EShape::Cube, FVector(0, -260, 15), FVector(800, 40, 90 - 14 * Index), Rock, FRotator::ZeroRotator, true);
            House->Add(EShape::Cube, FVector(0, 260, 5), FVector(620, 40, 70), Rock, FRotator::ZeroRotator, true);
            House->Add(EShape::Cube, FVector(150, 40, 20), FVector(520, 26, 22), DarkWood * 0.5f, FRotator(9, 30, 0));
            House->Cover(0, TEXT("SM_RuinChimney"), FVector(-380, 0, 0));
            House->Cover(0, TEXT("SM_RuinFooting"), FVector(0, -260, 0));
            House->Cover(0, TEXT("SM_RuinFooting"), FVector(0, 260, 0), FRotator::ZeroRotator, FVector(0.775, 1, 1));
            House->Cover(0, TEXT("SM_CharredBeam"), FVector(150, 40, 20), FRotator(9, 30, 0));
        }
    }

    // The line shack below Hollow Pass.
    Cabin(66500, -23500, -35.0f, FVector(480, 380, 230), DarkWood * 2.0f, TEXT("SM_LineShack"));

    // Where each road leaves the valley: a rail across, so the edge is a thing in the world rather than a wall of air.
    for (const TArray<FVector2D>& Track : FShape::Roads())
    {
        const FVector2D Last = Track.Last();
        if (FShape::Edge(Last) < 0.5) { continue; }
        const FVector2D Way = (Last - Track[Track.Num() - 2]).GetSafeNormal();
        const FVector2D At = Last - Way * 2600.0;
        ATNWKGreyboxSet* Gate = NewSet(At.X, At.Y, static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X))));
        Gate->Add(EShape::Cube, FVector(0, 0, 105), FVector(14, 900, 16), PaleWood, FRotator::ZeroRotator, true);
        Gate->Add(EShape::Cube, FVector(0, 0, 60), FVector(14, 900, 16), PaleWood, FRotator::ZeroRotator, true);
        for (const double Side : { -440.0, 440.0 }) { Gate->Add(EShape::Cube, FVector(0, Side, 70), FVector(22, 22, 170), DarkWood, FRotator::ZeroRotator, true); }
        UStaticMeshComponent* Block = Gate->Add(EShape::Cube, FVector(0, 0, 300), FVector(30, 9000, 1600), DarkWood, FRotator::ZeroRotator, true);
        Block->SetVisibility(false);
        Block->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
    }
}

#undef LOCTEXT_NAMESPACE
