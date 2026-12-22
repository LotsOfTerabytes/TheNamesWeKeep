#include "Opening/TNWKSolid.h"

#include "Algo/Reverse.h"
#include "CollisionQueryParams.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

namespace
{
    /** A body from the shin to the brow: what is lower is stepped over. */
    FCollisionShape Body(double Radius) { return FCollisionShape::MakeCapsule(static_cast<float>(Radius), 62.0f); }
    const FVector Middle(0, 0, 108);

    FCollisionResponseParams StillThings()
    {
        FCollisionResponseParams Response;
        Response.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);
        return Response;
    }
}

UBoxComponent* TNWKSolid::Box(USceneComponent* On, const FVector& At, const FVector& Size)
{
    if (!On) { return nullptr; }
    UBoxComponent* Block = NewObject<UBoxComponent>(On->GetOwner());
    Block->SetMobility(EComponentMobility::Movable);
    Block->InitBoxExtent(Size * 0.5);
    Block->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    Block->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
    Block->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
    Block->SetGenerateOverlapEvents(false);
    Block->SetCanEverAffectNavigation(false);
    Block->CanCharacterStepUpOn = ECB_No; // Walked round, never climbed.
    Block->SetupAttachment(On);
    Block->SetRelativeLocation(At);
    Block->RegisterComponent();
    return Block;
}

UBoxComponent* TNWKSolid::Fit(UStaticMeshComponent* Thing, const FVector& Share)
{
    if (!Thing || !Thing->GetStaticMesh()) { return nullptr; }
    const FBox Bounds = Thing->GetStaticMesh()->GetBoundingBox();
    return Box(Thing, Bounds.GetCenter(), Bounds.GetSize() * Share);
}

bool TNWKSolid::IsClear(const UWorld& World, const FVector& Feet, double Radius)
{
    return !World.OverlapBlockingTestByChannel(Feet + Middle, FQuat::Identity, ECC_Pawn, Body(Radius), FCollisionQueryParams(SCENE_QUERY_STAT(TNWKSolidClear), false), StillThings());
}

bool TNWKSolid::IsOpen(const UWorld& World, const FVector& From, const FVector& To, double Radius)
{
    return !World.SweepTestByChannel(From + Middle, To + Middle, FQuat::Identity, ECC_Pawn, Body(Radius), FCollisionQueryParams(SCENE_QUERY_STAT(TNWKSolidOpen), false), StillThings());
}

TArray<FVector> TNWKSolid::FindWay(const UWorld& World, const FVector& From, const FVector& To, double Radius)
{
    if (FVector::Dist2D(From, To) < 40.0 || IsOpen(World, From, To, Radius)) { return { To }; }

    // A search over a loose grid, asking about a square only when it is reached.
    constexpr double Cell = 36.0;
    constexpr int32 MostSquares = 3500;
    const double Reach = 700.0;
    const FBox2D Field(FVector2D(FMath::Min(From.X, To.X) - Reach, FMath::Min(From.Y, To.Y) - Reach), FVector2D(FMath::Max(From.X, To.X) + Reach, FMath::Max(From.Y, To.Y) + Reach));
    const double Floor = FMath::Max(From.Z, To.Z);
    const auto Place = [&From, Floor](const FIntPoint& At) { return FVector(From.X + At.X * Cell, From.Y + At.Y * Cell, Floor); };
    TMap<FIntPoint, bool> Known;
    const auto Clear = [&](const FIntPoint& At)
    {
        if (const bool* Before = Known.Find(At)) { return *Before; }
        const FVector Here = Place(At);
        return Known.Add(At, Field.IsInside(FVector2D(Here)) && IsClear(World, Here, Radius));
    };
    // The nearest square anyone could stand on: a chair, or a place at a table, is inside something.
    const auto Nearest = [&Clear](const FIntPoint& About)
    {
        for (int32 Ring = 0; Ring <= 4; ++Ring)
        {
            for (int32 I = -Ring; I <= Ring; ++I)
            {
                for (int32 J = -Ring; J <= Ring; ++J)
                {
                    if (FMath::Max(FMath::Abs(I), FMath::Abs(J)) == Ring && Clear(About + FIntPoint(I, J))) { return TOptional<FIntPoint>(About + FIntPoint(I, J)); }
                }
            }
        }
        return TOptional<FIntPoint>();
    };
    const TOptional<FIntPoint> Start = Nearest(FIntPoint::ZeroValue);
    const TOptional<FIntPoint> Goal = Nearest(FIntPoint(FMath::RoundToInt32((To.X - From.X) / Cell), FMath::RoundToInt32((To.Y - From.Y) / Cell)));
    if (!Start.IsSet() || !Goal.IsSet()) { return { To }; }

    struct FSquare { double Cost; FIntPoint At; bool operator<(const FSquare& Other) const { return Cost < Other.Cost; } };
    TArray<FSquare> Edge;
    TMap<FIntPoint, double> Walked;
    TMap<FIntPoint, FIntPoint> Came;
    const auto Left = [&Goal](const FIntPoint& At) { return FVector2D(At - Goal.GetValue()).Size(); };
    Edge.HeapPush({ Left(Start.GetValue()), Start.GetValue() });
    Walked.Add(Start.GetValue(), 0.0);
    bool bFound = false;
    while (!Edge.IsEmpty() && Known.Num() < MostSquares)
    {
        FSquare Best;
        Edge.HeapPop(Best, EAllowShrinking::No);
        if (Best.At == Goal.GetValue()) { bFound = true; break; }
        const double Here = Walked[Best.At];
        if (Best.Cost > Here + Left(Best.At) + 0.001) { continue; } // A better way here has been found since.
        for (int32 I = -1; I <= 1; ++I)
        {
            for (int32 J = -1; J <= 1; ++J)
            {
                const FIntPoint Next = Best.At + FIntPoint(I, J);
                if ((I == 0 && J == 0) || !Clear(Next)) { continue; }
                if (I != 0 && J != 0 && (!Clear(Best.At + FIntPoint(I, 0)) || !Clear(Best.At + FIntPoint(0, J)))) { continue; } // No cutting corners.
                const double Cost = Here + (I != 0 && J != 0 ? 1.4142 : 1.0);
                if (const double* Before = Walked.Find(Next); Before && *Before <= Cost) { continue; }
                Walked.Add(Next, Cost);
                Came.Add(Next, Best.At);
                Edge.HeapPush({ Cost + Left(Next), Next });
            }
        }
    }
    if (!bFound) { return { To }; }

    TArray<FVector> Squares;
    for (FIntPoint At = Goal.GetValue(); At != Start.GetValue(); At = Came[At]) { Squares.Add(Place(At)); }
    Squares.Add(Place(Start.GetValue()));
    Algo::Reverse(Squares);
    // Pull it tight: keep only the corners that have to be turned.
    TArray<FVector> Way;
    FVector Stand = Squares[0];
    if (FVector::Dist2D(Stand, From) > 5.0) { Way.Add(Stand); }
    for (int32 Index = 1; Index + 1 < Squares.Num(); ++Index)
    {
        if (!IsOpen(World, Stand, Squares[Index + 1], Radius))
        {
            Stand = Squares[Index];
            Way.Add(Stand);
        }
    }
    if (FVector::Dist2D(Squares.Last(), To) > Cell) { Way.Add(Squares.Last()); }
    Way.Add(To);
    return Way;
}
