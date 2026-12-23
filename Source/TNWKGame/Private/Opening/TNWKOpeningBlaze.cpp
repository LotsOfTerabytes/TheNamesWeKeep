#include "Opening/TNWKOpeningBlaze.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Opening/TNWKArt.h"
#include "Opening/TNWKGreybox.h"


namespace
{
    // The building's own measures (SM_BunkhouseEnd): its wall faces y = 200, the ridge runs back from there to 1600.
    constexpr double BunkWallY = 200.0;
    constexpr double BunkEaveZ = 298.0;
    constexpr double BunkRidgeZ = 548.0;
    constexpr double BunkHalfWide = 580.0;

    double BunkRoofAt(double X) { return FMath::Lerp(BunkRidgeZ, BunkEaveZ, FMath::Min(1.0, FMath::Abs(X) / BunkHalfWide)); }
    /** The eye is open for moonlight here: a fire this size needs very little of its own. */
    constexpr float BlazeDim = 0.058f;
    float BlazeCaught(float Level, float From, float Over = 0.22f) { return FMath::SmoothStep(0.0f, 1.0f, FMath::Clamp((Level - From) / Over, 0.0f, 1.0f)); }
}

ATNWKOpeningBlaze::ATNWKOpeningBlaze()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    RootComponent->SetMobility(EComponentMobility::Movable);
}

void ATNWKOpeningBlaze::Tongue(const FVector& Foot, const FVector& Size, float From, float Glow)
{
    using namespace TNWKGreybox;
    UStaticMeshComponent* Mesh = Add(*this, RootComponent, EShape::Cone, Foot + FVector(0, 0, Size.Z * 0.5), Size, Rock);
    UStaticMesh* const Painted = TNWKArt::Mesh(TEXT("SM_Flame"));
    UMaterialInterface* const Burning = TNWKArt::Material(TEXT("M_Flame"));
    const float Own = 0.37f * Tongues.Num();
    if (Painted && Burning)
    {
        UMaterialInstanceDynamic* Fire = Materials.Add_GetRef(UMaterialInstanceDynamic::Create(Burning, this));
        Fire->SetScalarParameterValue(TEXT("Own"), Own);
        Fire->SetScalarParameterValue(TEXT("Glow"), Glow * BlazeDim);
        Mesh->SetStaticMesh(Painted);
        Mesh->SetMaterial(0, Fire);
    }
    else { Mesh->SetMaterial(0, GlowMaterial(FLinearColor(1.0f, 0.30f, 0.05f), Glow)); }
    Mesh->SetCastShadow(false);
    Tongues.Add({ Mesh, Size, From, Own });
}

void ATNWKOpeningBlaze::Crack(const FVector& At, const FVector& Size, float From, float Glow)
{
    using namespace TNWKGreybox;
    UStaticMeshComponent* Mesh = Add(*this, RootComponent, EShape::Cube, At, Size, Rock);
    UMaterialInstanceDynamic* Lit = Cast<UMaterialInstanceDynamic>(GlowMaterial(FLinearColor(1.0f, 0.36f, 0.07f), 0.0f));
    if (Lit) { Materials.Add(Lit); Mesh->SetMaterial(0, Lit); }
    Mesh->SetCastShadow(false);
    Cracks.Add({ Mesh, Lit, From, Glow });
}

void ATNWKOpeningBlaze::Puff(const FVector& From, float Size, float Life, float Starts)
{
    using namespace TNWKGreybox;
    UMaterialInterface* const Smoke = TNWKArt::Material(TEXT("M_Smoke"));
    UStaticMesh* const Card = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
    if (!Smoke || !Card) { return; }
    UStaticMeshComponent* Mesh = Add(*this, RootComponent, EShape::Cube, From, FVector(Size), Rock);
    Mesh->SetStaticMesh(Card);
    UMaterialInstanceDynamic* Own = Materials.Add_GetRef(UMaterialInstanceDynamic::Create(Smoke, this));
    Own->SetScalarParameterValue(TEXT("Own"), 0.41f * Puffs.Num());
    Mesh->SetMaterial(0, Own);
    Mesh->SetCastShadow(false);
    Puffs.Add({ Mesh, Own, From, Life, Life * FMath::Frac(0.618f * Puffs.Num()), Size, Starts });
}

UPointLightComponent* ATNWKOpeningBlaze::Light(const FVector& At, float Radius, bool bShadow)
{
    UPointLightComponent* Out = NewObject<UPointLightComponent>(this);
    Out->SetMobility(EComponentMobility::Movable);
    Out->SetupAttachment(RootComponent);
    Out->SetRelativeLocation(At);
    Out->SetIntensityUnits(ELightUnits::Lumens);
    Out->SetIntensity(0.0f);
    Out->SetLightColor(FLinearColor(1.0f, 0.46f, 0.15f));
    Out->SetAttenuationRadius(Radius);
    Out->SetSourceRadius(40.0f);
    Out->SetCastShadows(bShadow);
    Out->RegisterComponent();
    return Out;
}

void ATNWKOpeningBlaze::Build()
{
    using namespace TNWKGreybox;
    // The roof, from the far end to the near one. The far rows stand tallest, to show over the gable from Amos's post.
    FRandomStream Chance(1891);
    for (int32 Row = 0; Row < 6; ++Row)
    {
        const double Y = 1500.0 - Row * 235.0;
        const float From = 0.10f + 0.125f * Row;
        for (int32 Across = -2; Across <= 2; ++Across)
        {
            const double X = Across * 215.0 + Chance.FRandRange(-60.0f, 60.0f);
            const double Tall = (Row < 2 ? 1.0 - 0.13 * Row : 0.52) * (Across == 0 ? 920.0 : FMath::Abs(Across) == 1 ? 800.0 : 560.0) * Chance.FRandRange(0.8f, 1.2f);
            Tongue(FVector(X, Y + Chance.FRandRange(-70.0f, 70.0f), BunkRoofAt(X) - 30.0), FVector(Tall * (Row < 2 ? 0.42 : 0.62), Tall * (Row < 2 ? 0.42 : 0.62), Tall), From + 0.03f * FMath::Abs(Across), 0.75f);
        }
    }
    // Licking out over the gable's edge, and round the door's head.
    for (const double X : { -430.0, -290.0, -150.0, -20.0, 130.0, 270.0, 410.0 })
    {
        Tongue(FVector(X, BunkWallY - 4.0, BunkRoofAt(X) - 26.0), FVector(74, 54, Chance.FRandRange(120.0f, 185.0f)), 0.70f + 0.00025f * static_cast<float>(FMath::Abs(X)), 0.70f);
    }
    for (const double X : { -58.0, 6.0, 61.0 }) { Tongue(FVector(X, BunkWallY - 2.0, 205.0), FVector(46, 34, Chance.FRandRange(70.0f, 105.0f)), 0.82f, 0.62f); }

    // Light where the boards don't meet: under the door and round its leaves first, then the wall.
    Crack(FVector(0, 219, 7), FVector(154, 3, 7), 0.32f, 1.5f);
    Crack(FVector(0, 220, 107), FVector(1.8, 3, 196), 0.38f, 1.3f);
    Crack(FVector(-78, 220, 107), FVector(1.6, 3, 196), 0.42f, 1.1f);
    Crack(FVector(78, 220, 107), FVector(1.6, 3, 196), 0.42f, 1.1f);
    Crack(FVector(0, 220, 207), FVector(154, 3, 2), 0.46f, 1.1f);
    for (int32 Board = -21; Board <= 21; ++Board)
    {
        const double X = Board * 26.0 + 13.0;
        if (FMath::Abs(X) < 104.0 || Chance.FRand() < 0.35f) { continue; }
        const double Tall = Chance.FRandRange(40.0f, 170.0f);
        const double Z = Chance.FRandRange(static_cast<float>(Tall * 0.5 + 18.0), static_cast<float>(BunkRoofAt(X) - 30.0 - Tall * 0.5));
        Crack(FVector(X, BunkWallY - 1.5, Z), FVector(Chance.FRandRange(0.7f, 1.5f), 3, Tall), Chance.FRandRange(0.45f, 0.78f), Chance.FRandRange(0.6f, 1.1f));
    }

    for (int32 Each = 0; Each < 11; ++Each)
    {
        const float Back = Each / 10.0f;
        Puff(FVector(Chance.FRandRange(-260.0f, 260.0f), FMath::Lerp(1500.0f, 380.0f, Back), 640.0), FMath::Lerp(1150.0f, 760.0f, Back), Chance.FRandRange(6.0f, 9.0f), 0.05f + 0.5f * Back);
    }
    for (const double X : { -90.0, 0.0, 85.0 }) { Puff(FVector(X, BunkWallY - 22.0, 212.0), 150.0f, 4.2f, 0.36f); } // Over the door.

    // What shows when it stands open: fire, and nothing of the room.
    const auto Open = [this](EShape Shape, const FVector& At, const FVector& Size, const FLinearColor& Colour, const FRotator& Turn)
    {
        return Doorway.Add_GetRef(Add(*this, RootComponent, Shape, At, Size, Colour, Turn));
    };
    UStaticMeshComponent* Heat = Open(EShape::Cube, FVector(0, 221, 104), FVector(156, 2, 204), Rock, FRotator::ZeroRotator);
    Heat->SetMaterial(0, GlowMaterial(FLinearColor(1.0f, 0.24f, 0.03f), 0.7f * BlazeDim));
    Heat->SetCastShadow(false);
    for (const double Side : { -1.0, 1.0 }) { Open(EShape::Cube, FVector(Side * 104.0, 166, 104), FVector(76, 5, 202), DarkWood, FRotator(0, Side * -58.0, 0)); }
    Open(EShape::Cube, FVector(24, 214, 128), FVector(190, 8, 15), Iron, FRotator(38, 0, 0)); // A roof beam, come down across it.
    for (const double X : { -52.0, -14.0, 30.0, 60.0 })
    {
        Tongue(FVector(X, 208, 8), FVector(62, 14, Chance.FRandRange(110.0f, 180.0f)), 2.0f, 0.85f); // Past any level: the open door lights these.
        Doorway.Add(Tongues.Last().Mesh.Get());
    }

    DoorLight = Light(FVector(0, 120, 60), 1500.0f, true);
    RoofLight = Light(FVector(0, 60, 900), 4200.0f, false);
    SetDoorOpen(false);
    SetLevel(0.0f, true);
}

void ATNWKOpeningBlaze::SetLevel(float InLevel, bool bAtOnce)
{
    Wanted = FMath::Clamp(InLevel, 0.0f, 1.0f);
    if (bAtOnce) { Level = Wanted; }
    SetActorTickEnabled(Level > 0.0f || Wanted > 0.0f);
    Show();
}

void ATNWKOpeningBlaze::SetDoorOpen(bool bInOpen)
{
    bOpen = bInOpen;
    for (UStaticMeshComponent* Part : Doorway) { if (Part) { Part->SetVisibility(bOpen); } }
}

void ATNWKOpeningBlaze::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Age += DeltaSeconds;
    Level = FMath::FInterpConstantTo(Level, Wanted, DeltaSeconds, 0.10f);
    for (FPuff& Each : Puffs) { Each.Age = FMath::Fmod(Each.Age + DeltaSeconds, Each.Life); }
    Show();
    if (Level <= 0.0f && Wanted <= 0.0f) { SetActorTickEnabled(false); }
}

void ATNWKOpeningBlaze::Show()
{
    for (int32 Index = 0; Index < Tongues.Num(); ++Index)
    {
        const FTongue& Each = Tongues[Index];
        UStaticMeshComponent* Mesh = Each.Mesh.Get();
        if (!Mesh) { continue; }
        const bool bInDoor = Each.From > 1.0f;
        const float Grown = bInDoor ? (bOpen ? 1.0f : 0.0f) : BlazeCaught(Level, Each.From);
        Mesh->SetVisibility(Grown > 0.02f);
        if (Grown <= 0.02f) { continue; }
        const float T = Age * (bInDoor ? 1.0f : 0.72f) + Index * 1.7f;
        const float Tall = (1.0f + 0.13f * FMath::Sin(T * 4.3f) + 0.08f * FMath::Sin(T * 7.1f + Index)) * Grown;
        // The flame's middle is its origin: keep its foot where it stands while it stretches.
        const FVector Size(Each.Size.X * FMath::Lerp(0.6f, 1.0f, Grown), Each.Size.Y * FMath::Lerp(0.6f, 1.0f, Grown), Each.Size.Z * Tall);
        FVector At = Mesh->GetRelativeLocation();
        At.Z += (Size.Z - Mesh->GetRelativeScale3D().Z * 100.0) * 0.5;
        Mesh->SetRelativeScale3D(Size / 100.0);
        Mesh->SetRelativeLocationAndRotation(At, FRotator(4.0f * FMath::Sin(T * 2.3f), bInDoor ? 0.0f : T * 14.0f, 4.0f * FMath::Sin(T * 1.7f + 1.0f)));
    }
    const float Slow = 1.0f + 0.045f * FMath::Sin(Age * 5.3f) + 0.03f * FMath::Sin(Age * 9.1f);
    for (const FCrack& Each : Cracks)
    {
        const float Grown = BlazeCaught(Level, Each.From, 0.3f);
        if (UStaticMeshComponent* Mesh = Each.Mesh.Get()) { Mesh->SetVisibility(Grown > 0.01f); }
        if (UMaterialInstanceDynamic* Lit = Each.Material.Get()) { Lit->SetScalarParameterValue(TEXT("Glow"), Each.Glow * BlazeDim * Grown * Slow); }
    }
    FVector Eye = GetActorLocation() + FVector(0, -900, 170);
    if (const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr; PC && PC->PlayerCameraManager) { Eye = PC->PlayerCameraManager->GetCameraLocation(); }
    for (const FPuff& Each : Puffs)
    {
        UStaticMeshComponent* Mesh = Each.Mesh.Get();
        if (!Mesh) { continue; }
        const float Grown = BlazeCaught(Level, Each.Starts, 0.3f);
        const float Done = Each.Age / Each.Life;
        Mesh->SetVisibility(Grown > 0.01f);
        if (Grown <= 0.01f) { continue; }
        const FVector At = Each.From + FVector(70.0f * Done * FMath::Sin(Each.From.Y), 0.0, Each.Size * 1.5f * Done);
        const FVector To = Eye - (GetActorLocation() + At);
        Mesh->SetRelativeLocationAndRotation(At, FRotationMatrix::MakeFromZX(To, FVector::UpVector).Rotator());
        Mesh->SetRelativeScale3D(FVector(Each.Size * FMath::Lerp(0.55f, 1.35f, Done) / 100.0f));
        if (UMaterialInstanceDynamic* Own = Each.Material.Get())
        {
            Own->SetScalarParameterValue(TEXT("Fade"), Grown * FMath::Sin(PI * FMath::Min(1.0f, Done * 1.02f)) * 0.95f);
            Own->SetScalarParameterValue(TEXT("Lit"), 1.0f - Done);
        }
    }
    if (DoorLight) { DoorLight->SetIntensity((BlazeCaught(Level, 0.34f, 0.5f) * 16.0f + (bOpen ? 60.0f : 0.0f)) * Slow); }
    if (RoofLight) { RoofLight->SetIntensity(BlazeCaught(Level, 0.08f, 0.9f) * 330.0f * Slow); }
}
