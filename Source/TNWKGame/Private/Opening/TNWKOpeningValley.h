// The Names We Keep: unofficial fan concept. TEMP grey-box ground for the open valley round Mercy (docs/MAP_DESIGN.html).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TNWKOpeningValley.generated.h"

class UProceduralMeshComponent;

/** A named place in the valley. North is +X and east is +Y, the way the sun runs. */
struct FTNWKValleyPlace
{
    FName Id;
    FText Name;
    FVector2D At = FVector2D::ZeroVector;
    /** How near counts as having found it. */
    double Radius = 3000.0;
};

/**
 * The shape of the ground, with no world behind it: one smooth function sampled on an 8 m grid. Everything that
 * stands on the ground asks HeightAt, which reads the same triangles that are drawn and walked on.
 */
struct FTNWKValleyShape
{
    static constexpr double Cell = 800.0;
    static constexpr double MinX = -80000.0;
    static constexpr double MaxX = 92800.0;
    static constexpr double MinY = -57600.0;
    static constexpr double MaxY = 96000.0;
    static constexpr int32 CellsX = 216;
    static constexpr int32 CellsY = 192;

    static const FTNWKValleyShape& Get();

    static const TArray<FTNWKValleyPlace>& Places();
    static const TArray<TArray<FVector2D>>& Roads();
    static const TArray<FVector2D>& Creek();
    static FVector2D Pool() { return FVector2D(44100.0, -7140.0); }
    static FVector2D Bridge() { return FVector2D(-12000.0, -7000.0); }

    double HeightAt(double X, double Y) const;
    double HeightAt(const FVector2D& At) const { return HeightAt(At.X, At.Y); }
    FVector On(double X, double Y, double Above = 0.0) const { return FVector(X, Y, HeightAt(X, Y) + Above); }
    double Vertex(int32 I, int32 J) const { return Heights[I * (CellsY + 1) + J]; }
    FVector NormalAt(int32 I, int32 J) const;

    /** The still water's level where the creek runs nearest. */
    static double WaterAt(const FVector2D& At);
    static double RoadDistance(const FVector2D& At);
    static double CreekDistance(const FVector2D& At);
    /** 0 in the middle of the valley, 1 where the hillside gets too steep to climb. */
    static double Edge(const FVector2D& At);

private:
    FTNWKValleyShape();
    static double Raw(double X, double Y);
    TArray<double> Heights;
};

/** Ground, creek, roads, trees and the few buildings outside Mercy. Built once, off screen, behind the title. */
UCLASS(NotBlueprintable)
class ATNWKOpeningValley : public AActor
{
    GENERATED_BODY()

public:
    ATNWKOpeningValley();
    void Build();

private:
    void BuildGround();
    void BuildWater();
    void BuildGrowth();
    void BuildPlaces();

    UPROPERTY(Transient)
    TArray<TObjectPtr<UProceduralMeshComponent>> Ground;
};
