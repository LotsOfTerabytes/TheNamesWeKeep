#include "Weather/TNWKPrecipitation.h"

#include "CollisionQueryParams.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "TNWKLog.h"
#include "UObject/ConstructorHelpers.h"

DECLARE_CYCLE_STAT(TEXT("TNWK Precipitation"), STAT_TNWKPrecipitation, STATGROUP_TNWK);

namespace TNWKPrecipitationShape
{
    /** The volume that follows the camera, in cm. */
    constexpr double Radius = 1000.0;
    constexpr double Above = 800.0;
    constexpr double Below = 350.0;
    /** Drops nearer than this would streak across the whole screen. */
    constexpr double Nearest = 70.0;

    constexpr double CellSize = 150.0;
    constexpr double TraceUp = 3000.0;
    constexpr double TraceDown = 2500.0;

    constexpr float RainFall = 900.0f;
    constexpr float SnowFall = 130.0f;
    constexpr float RainLength = 46.0f;
    constexpr float RainWidth = 0.35f;
    constexpr float SnowWidth = 1.3f;
    /** Width per distance that keeps a drop about a pixel and a half wide at 720p, so far ones don't flicker. */
    constexpr double PixelWidth = 0.0019;

    constexpr float SplashSeconds = 0.16f;
    constexpr double SplashReach = 700.0;

    /** The component moves only when the camera has gone this far, so it isn't redrawn as a moving object. */
    constexpr double AnchorStep = 400.0;

    /** Literal values: engine constants may not exist yet while statics start up. */
    const FTransform Hidden(FQuat(0.0, 0.0, 0.0, 1.0), FVector(0.0, 0.0, 0.0), FVector(0.0, 0.0, 0.0));

    double Wrap(double Value, double Centre, double HalfSize)
    {
        const double Size = HalfSize * 2.0;
        const double Offset = Value - Centre + HalfSize;
        return Centre - HalfSize + (Offset - FMath::FloorToDouble(Offset / Size) * Size);
    }

    void Prepare(UInstancedStaticMeshComponent& Component)
    {
        Component.SetMobility(EComponentMobility::Movable);
        Component.SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Component.SetCanEverAffectNavigation(false);
        Component.SetCastShadow(false);
        Component.bReceivesDecals = false;
        Component.bAffectDynamicIndirectLighting = false;
        Component.bAffectDistanceFieldLighting = false;
        Component.BoundsScale = 2.0f;
        Component.SetVisibility(false);
    }
}

ATNWKPrecipitation::ATNWKPrecipitation()
    : Random(1903)
{
    PrimaryActorTick.bCanEverTick = false;
    SetCanBeDamaged(false);

    Drops = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Drops"));
    RootComponent = Drops;
    Splashes = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Splashes"));
    Splashes->SetupAttachment(Drops);
    TNWKPrecipitationShape::Prepare(*Drops);
    TNWKPrecipitationShape::Prepare(*Splashes);

    // Hard references, so the engine's shapes are cooked.
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Surface(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    Drops->SetStaticMesh(Cube.Object);
    Drops->SetMaterial(0, Surface.Object);
    Splashes->SetStaticMesh(Cylinder.Object);
    Splashes->SetMaterial(0, Surface.Object);
}

void ATNWKPrecipitation::EnsureInstances()
{
    if (Drops->GetInstanceCount() == MaxDrops)
    {
        return;
    }
    DropStates.SetNum(MaxDrops);
    SplashStates.SetNum(MaxSplashes);
    DropTransforms.Init(TNWKPrecipitationShape::Hidden, MaxDrops);
    SplashTransforms.Init(TNWKPrecipitationShape::Hidden, MaxSplashes);
    Drops->ClearInstances();
    Splashes->ClearInstances();
    Drops->AddInstances(DropTransforms, false);
    Splashes->AddInstances(SplashTransforms, false);

    if (UMaterialInterface* Surface = Drops->GetMaterial(0))
    {
        UMaterialInstanceDynamic* Pale = UMaterialInstanceDynamic::Create(Surface, this);
        // Lit like everything else, so it dims with the evening by itself.
        Pale->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.62f, 0.66f, 0.70f));
        Drops->SetMaterial(0, Pale);
        Splashes->SetMaterial(0, Pale);
    }
}

void ATNWKPrecipitation::InvalidateShelter()
{
    for (FShelterCell& Cell : Shelter)
    {
        Cell.bStale = true; // The old height stands until the new one is traced, so the rain never blinks.
    }
}

void ATNWKPrecipitation::UpdateShelter(const FVector& ViewLocation)
{
    using namespace TNWKPrecipitationShape;
    UWorld* World = GetWorld();
    const int32 CentreX = FMath::FloorToInt32(ViewLocation.X / CellSize);
    const int32 CentreY = FMath::FloorToInt32(ViewLocation.Y / CellSize);
    FCollisionQueryParams Params(SCENE_QUERY_STAT(TNWKPrecipitationShelter), false, this);
    const FCollisionObjectQueryParams Fixed(ECC_WorldStatic);

    // Round and round the grid; a cell is traced once, then again only when the camera has moved on by a whole grid.
    int32 Traced = 0;
    for (int32 Looked = 0; Looked < GridSize * GridSize && Traced < TracesPerFrame; ++Looked)
    {
        const int32 Index = ShelterCursor;
        ShelterCursor = (ShelterCursor + 1) % (GridSize * GridSize);
        // The world cell nearest the camera that this slot stands for.
        const int32 SlotX = Index % GridSize;
        const int32 SlotY = Index / GridSize;
        const int32 FirstX = CentreX - GridSize / 2;
        const int32 FirstY = CentreY - GridSize / 2;
        const int32 CellX = FirstX + ((SlotX - FirstX) % GridSize + GridSize) % GridSize;
        const int32 CellY = FirstY + ((SlotY - FirstY) % GridSize + GridSize) % GridSize;
        FShelterCell& Cell = Shelter[Index];
        if (Cell.X == CellX && Cell.Y == CellY && !Cell.bStale)
        {
            continue;
        }
        ++Traced;
        const FVector Top((CellX + 0.5) * CellSize, (CellY + 0.5) * CellSize, ViewLocation.Z + TraceUp);
        const FVector Bottom(Top.X, Top.Y, ViewLocation.Z - TraceDown);
        FHitResult Hit;
        const bool bHit = World->LineTraceSingleByObjectType(Hit, Top, Bottom, Fixed, Params);
        Cell.X = CellX;
        Cell.Y = CellY;
        Cell.bStale = false;
        Cell.Height = static_cast<float>(bHit ? Hit.ImpactPoint.Z : Bottom.Z);
    }
}

bool ATNWKPrecipitation::FindShelter(const FVector& Point, float& OutHeight) const
{
    const int32 CellX = FMath::FloorToInt32(Point.X / TNWKPrecipitationShape::CellSize);
    const int32 CellY = FMath::FloorToInt32(Point.Y / TNWKPrecipitationShape::CellSize);
    const int32 SlotX = (CellX % GridSize + GridSize) % GridSize;
    const int32 SlotY = (CellY % GridSize + GridSize) % GridSize;
    const FShelterCell& Cell = Shelter[SlotY * GridSize + SlotX];
    OutHeight = Cell.Height;
    return Cell.X == CellX && Cell.Y == CellY;
}

void ATNWKPrecipitation::Respawn(FDrop& Drop, const FVector& ViewLocation, bool bAnyHeight)
{
    using namespace TNWKPrecipitationShape;
    Drop.Position.X = ViewLocation.X + Random.FRandRange(-Radius, Radius);
    Drop.Position.Y = ViewLocation.Y + Random.FRandRange(-Radius, Radius);
    Drop.Position.Z = ViewLocation.Z + (bAnyHeight ? Random.FRandRange(-Below, Above) : Above);
    Drop.Phase = Random.GetFraction() * UE_TWO_PI;
    Drop.Pace = 0.85f + 0.3f * Random.GetFraction();
}

void ATNWKPrecipitation::Hide()
{
    ShownCount = 0;
    if (bShowing)
    {
        bShowing = false;
        Drops->SetVisibility(false);
        Splashes->SetVisibility(false);
    }
}

void ATNWKPrecipitation::Advance(float DeltaSeconds, const FView& View)
{
    using namespace TNWKPrecipitationShape;
    SCOPE_CYCLE_COUNTER(STAT_TNWKPrecipitation);
    const float Rate = FMath::Max(View.RainRate, View.SnowRate);
    const int32 Wanted = View.bSuppressed ? 0
        : FMath::Clamp(FMath::RoundToInt32(MaxDrops * View.Density * FMath::Min(1.0f, 0.15f + 0.85f * Rate)), 0, MaxDrops);
    if (Rate <= 0.02f || Wanted == 0)
    {
        Hide();
        return;
    }

    EnsureInstances();
    const bool bSnow = View.SnowRate > View.RainRate;
    if (!bShowing || bSnow != bSnowShape)
    {
        for (FDrop& Drop : DropStates)
        {
            Respawn(Drop, View.Location, true);
        }
    }
    bSnowShape = bSnow;

    // A hitch or a cover must not fling the drops: they carry on from where they are.
    const float Seconds = FMath::Min(DeltaSeconds, 0.1f);
    Clock += Seconds;
    UpdateShelter(View.Location);

    const FVector Anchor(FMath::GridSnap(View.Location.X, AnchorStep), FMath::GridSnap(View.Location.Y, AnchorStep), FMath::GridSnap(View.Location.Z, AnchorStep));
    const float Fall = bSnow ? SnowFall : RainFall;
    const FVector Drift = View.Wind.GetVelocity() * (bSnow ? 0.5 : 0.35);
    const FVector Velocity(Drift.X, Drift.Y, -Fall);
    const FQuat Along = FRotationMatrix::MakeFromZ(Velocity.GetSafeNormal()).ToQuat();

    ShownCount = 0;
    for (int32 Index = 0; Index < MaxDrops; ++Index)
    {
        FTransform& Shown = DropTransforms[Index];
        if (Index >= Wanted)
        {
            Shown = Hidden;
            continue;
        }
        FDrop& Drop = DropStates[Index];
        Drop.Position += Velocity * (Seconds * Drop.Pace);
        Drop.Position.X = Wrap(Drop.Position.X, View.Location.X, Radius);
        Drop.Position.Y = Wrap(Drop.Position.Y, View.Location.Y, Radius);

        float Ground = 0.0f;
        const bool bKnown = FindShelter(Drop.Position, Ground);
        const bool bLanded = bKnown && Drop.Position.Z <= Ground;
        const double Away = FVector::Dist(Drop.Position, View.Location);
        if (bLanded || Drop.Position.Z < View.Location.Z - Below || Drop.Position.Z > View.Location.Z + Above + 200.0)
        {
            // Splash where it met a surface this frame, not where the wind blew it in under one.
            if (bLanded && !bSnow && Away < SplashReach && Ground - Drop.Position.Z < Fall * Seconds * 1.5f)
            {
                FSplash& Splash = SplashStates[NextSplash];
                NextSplash = (NextSplash + 1) % MaxSplashes;
                Splash.Position = FVector(Drop.Position.X, Drop.Position.Y, Ground + 0.5);
                Splash.Age = 0.0f;
            }
            Respawn(Drop, View.Location, false);
            Shown = Hidden;
            continue;
        }
        if (!bKnown || Away < Nearest)
        {
            Shown = Hidden;
            continue;
        }

        ++ShownCount;
        FVector At = Drop.Position - Anchor;
        const double Width = FMath::Max(static_cast<double>(bSnow ? SnowWidth : RainWidth), Away * PixelWidth);
        if (bSnow)
        {
            At.X += 14.0 * FMath::Sin(Clock * 0.9f + Drop.Phase);
            At.Y += 14.0 * FMath::Cos(Clock * 0.7f + Drop.Phase * 1.7f);
            Shown.SetComponents(FQuat(FVector::UpVector, Drop.Phase), At, FVector(Width / 100.0));
        }
        else
        {
            Shown.SetComponents(Along, At, FVector(Width / 100.0, Width / 100.0, RainLength * Drop.Pace / 100.0));
        }
    }

    bool bAnySplash = false;
    for (int32 Index = 0; Index < MaxSplashes; ++Index)
    {
        FSplash& Splash = SplashStates[Index];
        Splash.Age += Seconds;
        if (Splash.Age >= SplashSeconds)
        {
            SplashTransforms[Index] = Hidden;
            continue;
        }
        bAnySplash = true;
        const double Spread = 1.5 + 5.0 * (Splash.Age / SplashSeconds);
        SplashTransforms[Index].SetComponents(FQuat::Identity, Splash.Position - Anchor, FVector(Spread / 100.0, Spread / 100.0, 0.004));
    }

    Drops->BatchUpdateInstancesTransforms(0, DropTransforms, false, false, true);
    Splashes->BatchUpdateInstancesTransforms(0, SplashTransforms, false, false, true);
    if (!GetActorLocation().Equals(Anchor, 1.0) || !bShowing)
    {
        SetActorLocation(Anchor, false, nullptr, ETeleportType::TeleportPhysics);
        Drops->UpdateBounds();
        Splashes->UpdateBounds();
    }
    if (!bShowing)
    {
        Drops->SetVisibility(true);
        bShowing = true;
    }
    if (Splashes->IsVisible() != bAnySplash)
    {
        Splashes->SetVisibility(bAnySplash);
    }
}
