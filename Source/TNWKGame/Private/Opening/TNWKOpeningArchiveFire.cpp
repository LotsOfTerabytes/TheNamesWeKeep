#include "Opening/TNWKOpeningArchiveFire.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Opening/TNWKArt.h"
#include "Opening/TNWKGreybox.h"

namespace
{
    // The building's own measures (SM_Archive): its front wall faces y = -450, and the ridge runs along x.
    constexpr double C5ArchiveWallY = -450.0;
    constexpr double C5ArchiveEaveZ = 462.0;
    constexpr double C5ArchiveRidgeZ = 762.0;
    constexpr double C5ArchiveHalfDeep = 450.0;
    constexpr double C5ArchiveWindows[] = { -557.0, -330.0, -5.0, 545.0 };

    double C5ArchiveRoofAt(double Y) { return FMath::Lerp(C5ArchiveRidgeZ, C5ArchiveEaveZ, FMath::Min(1.0, FMath::Abs(Y) / C5ArchiveHalfDeep)); }
    /** As the bunkhouse's: the eye is open for moonlight here, and a fire this size needs very little of its own. */
    constexpr float C5ArchiveDim = 0.058f;
    float C5ArchiveCaught(float Level, float From, float Over = 0.22f) { return FMath::SmoothStep(0.0f, 1.0f, FMath::Clamp((Level - From) / Over, 0.0f, 1.0f)); }
}

ATNWKOpeningArchiveFire::ATNWKOpeningArchiveFire()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    RootComponent->SetMobility(EComponentMobility::Movable);
}

void ATNWKOpeningArchiveFire::Tongue(const FVector& Foot, const FVector& Size, float From, float Glow)
{
    UStaticMeshComponent* Mesh = TNWKGreybox::Add(*this, RootComponent, TNWKGreybox::EShape::Cone, Foot + FVector(0, 0, Size.Z * 0.5), Size, TNWKGreybox::Rock);
    UStaticMesh* const Painted = TNWKArt::Mesh(TEXT("SM_Flame"));
    UMaterialInterface* const Burning = TNWKArt::Material(TEXT("M_Flame"));
    if (Painted && Burning)
    {
        UMaterialInstanceDynamic* Fire = Materials.Add_GetRef(UMaterialInstanceDynamic::Create(Burning, this));
        Fire->SetScalarParameterValue(TEXT("Own"), 0.37f * Tongues.Num());
        Fire->SetScalarParameterValue(TEXT("Glow"), Glow * C5ArchiveDim);
        Mesh->SetStaticMesh(Painted);
        Mesh->SetMaterial(0, Fire);
    }
    else { Mesh->SetMaterial(0, TNWKGreybox::GlowMaterial(FLinearColor(1.0f, 0.30f, 0.05f), Glow)); }
    Mesh->SetCastShadow(false);
    Tongues.Add({ Mesh, Size, From });
}

void ATNWKOpeningArchiveFire::Crack(const FVector& At, const FVector& Size, float From, float Glow)
{
    UStaticMeshComponent* Mesh = TNWKGreybox::Add(*this, RootComponent, TNWKGreybox::EShape::Cube, At, Size, TNWKGreybox::Rock);
    UMaterialInstanceDynamic* Lit = Cast<UMaterialInstanceDynamic>(TNWKGreybox::GlowMaterial(FLinearColor(1.0f, 0.36f, 0.07f), 0.0f));
    if (Lit) { Materials.Add(Lit); Mesh->SetMaterial(0, Lit); }
    Mesh->SetCastShadow(false);
    Cracks.Add({ Mesh, Lit, From, Glow });
}

void ATNWKOpeningArchiveFire::Puff(const FVector& From, float Size, float Life, float Starts, const FVector& Drift)
{
    UMaterialInterface* const Smoke = TNWKArt::Material(TEXT("M_Smoke"));
    UStaticMesh* const Card = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
    if (!Smoke || !Card) { return; }
    UStaticMeshComponent* Mesh = TNWKGreybox::Add(*this, RootComponent, TNWKGreybox::EShape::Cube, From, FVector(Size), TNWKGreybox::Rock);
    Mesh->SetStaticMesh(Card);
    UMaterialInstanceDynamic* Own = Materials.Add_GetRef(UMaterialInstanceDynamic::Create(Smoke, this));
    Own->SetScalarParameterValue(TEXT("Own"), 0.41f * Puffs.Num());
    Mesh->SetMaterial(0, Own);
    Mesh->SetCastShadow(false);
    Puffs.Add({ Mesh, Own, From, Life, Life * FMath::Frac(0.618f * Puffs.Num()), Size, Starts, Drift });
}

UPointLightComponent* ATNWKOpeningArchiveFire::Light(const FVector& At, float Radius, bool bShadow)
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

void ATNWKOpeningArchiveFire::BuildOutside()
{
    FRandomStream Chance(1903);
    // Along the roof, from the far gable to the one by the door. The far ones stand tallest.
    for (int32 Along = 0; Along < 7; ++Along)
    {
        const double X = -660.0 + Along * 215.0;
        const float From = 0.12f + 0.105f * Along;
        for (const double Y : { -330.0, -170.0, 0.0, 210.0 })
        {
            const double Tall = (Along < 2 ? 1.0 - 0.14 * Along : 0.56) * (Y == 0.0 ? 860.0 : Y < -300.0 ? 520.0 : 700.0) * Chance.FRandRange(0.8f, 1.2f);
            const double Wide = Tall * (Along < 2 ? 0.42 : 0.60);
            Tongue(FVector(X + Chance.FRandRange(-60.0f, 60.0f), Y + Chance.FRandRange(-40.0f, 40.0f), C5ArchiveRoofAt(Y) - 34.0), FVector(Wide, Wide, Tall), From + 0.0002f * static_cast<float>(FMath::Abs(Y)), 0.75f);
        }
    }
    // Out from under the eaves, the windows' heads and the door's.
    for (const double X : { -640.0, -450.0, -215.0, 95.0, 260.0, 400.0, 660.0 })
    {
        Tongue(FVector(X, C5ArchiveWallY - 26.0, C5ArchiveEaveZ - 24.0), FVector(82, 56, Chance.FRandRange(120.0f, 190.0f)), 0.45f + 0.0003f * static_cast<float>(X + 640.0), 0.70f);
    }
    int32 Window = 0;
    for (const double X : C5ArchiveWindows)
    {
        const float From = 0.18f + 0.15f * Window++;
        Crack(FVector(X, C5ArchiveWallY + 9.0, 260), FVector(108, 2, 148), From, 0.85f);
        for (const double Bar : { -18.0, 18.0 }) { TNWKGreybox::Add(*this, RootComponent, TNWKGreybox::EShape::Cube, FVector(X + Bar, C5ArchiveWallY + 7.0, 260), FVector(3, 3, 148), TNWKGreybox::Iron); }
        for (const double Bar : { -37.0, 0.0, 37.0 }) { TNWKGreybox::Add(*this, RootComponent, TNWKGreybox::EShape::Cube, FVector(X, C5ArchiveWallY + 7.0, 260 + Bar), FVector(108, 3, 3), TNWKGreybox::Iron); }
        for (const double Side : { -26.0, 22.0 }) { Tongue(FVector(X + Side, C5ArchiveWallY - 8.0, 300), FVector(58, 40, Chance.FRandRange(130.0f, 185.0f)), From + 0.22f, 0.66f); }
        Puff(FVector(X, C5ArchiveWallY - 40.0, 350), 210.0f, 4.6f, From - 0.16f, FVector(30, -60, 330));
    }
    for (const double X : { -30.0, 8.0, 38.0 }) { Tongue(DoorAt + FVector(X, -4, 203), FVector(40, 32, Chance.FRandRange(60.0f, 95.0f)), 0.86f, 0.62f); }

    // Light where the leaf doesn't meet its frame.
    Crack(DoorAt + FVector(0, -2, 14), FVector(90, 3, 5), 0.28f, 1.4f);
    Crack(DoorAt + FVector(-46, -2, 104), FVector(2, 3, 196), 0.32f, 1.2f);
    Crack(DoorAt + FVector(46, -2, 104), FVector(2, 3, 196), 0.32f, 1.2f);
    Crack(DoorAt + FVector(0, -2, 203), FVector(90, 3, 2), 0.36f, 1.1f);

    for (int32 Each = 0; Each < 11; ++Each)
    {
        const float Near = Each / 10.0f;
        const float Size = FMath::Lerp(1150.0f, 780.0f, Near);
        Puff(FVector(FMath::Lerp(-660.0f, 520.0f, Near), Chance.FRandRange(-220.0f, 160.0f), 830.0), Size, Chance.FRandRange(6.0f, 9.0f), 0.02f + 0.55f * Near, FVector(110, 40, Size * 1.5f));
    }
    for (const double X : { -40.0, 5.0, 44.0 }) { Puff(DoorAt + FVector(X, -26, 208), 140.0f, 4.2f, 0.30f, FVector(20, -40, 210)); }

    // What shows when it stands open: light and heat, and nothing of the room.
    UStaticMeshComponent* Heat = Doorway.Add_GetRef(TNWKGreybox::Add(*this, RootComponent, TNWKGreybox::EShape::Cube, DoorAt + FVector(0, -3, 107), FVector(94, 2, 196), TNWKGreybox::Rock));
    Heat->SetMaterial(0, TNWKGreybox::GlowMaterial(FLinearColor(1.0f, 0.24f, 0.03f), 0.55f * C5ArchiveDim));
    Heat->SetCastShadow(false);
    if (UStaticMeshComponent* Leaf = TNWKArt::Place(*this, RootComponent, TEXT("SM_Door"), DoorAt + FVector(-48, -8, 10), FRotator(0, -112, 0), FVector(1.08, 1, 1))) { Doorway.Add(Leaf); }
    else { Doorway.Add(TNWKGreybox::Add(*this, RootComponent, TNWKGreybox::EShape::Cube, DoorAt + FVector(-64, -50, 112), FVector(90, 5, 202), TNWKGreybox::DarkWood, FRotator(0, -112, 0))); }

    NearLight = Light(DoorAt + FVector(0, -90, 70), 1500.0f, true);
    HighLight = Light(FVector(-160, -640, 900), 4400.0f, false);
    SetDoorOpen(false);
    SetLevel(0.0f, true);
}

void ATNWKOpeningArchiveFire::BuildInside(const FVector& Inner)
{
    bInside = true;
    FRandomStream Chance(20);
    const double Far = -Inner.X * 0.5;
    const double Half = Inner.Y * 0.5;
    // The far wall, then along both sides, then what has fallen in the front aisle.
    for (int32 Each = 0; Each < 7; ++Each)
    {
        const double Y = FMath::Lerp(-Half + 50.0, Half - 50.0, Each / 6.0);
        Tongue(FVector(Far + 40.0, Y, 4), FVector(130, 130, Chance.FRandRange(190.0f, 290.0f)), 0.05f + 0.05f * (Each % 3), 0.62f);
    }
    for (int32 Each = 0; Each < 4; ++Each)
    {
        Tongue(FVector(Far + 120.0 + 75.0 * Each, -Half + 34.0, 4), FVector(90, 80, Chance.FRandRange(130.0f, 210.0f)), 0.30f + 0.09f * Each, 0.60f);
        Tongue(FVector(Far + 100.0 + 62.0 * Each, Half - 30.0, 120), FVector(74, 60, Chance.FRandRange(110.0f, 170.0f)), 0.40f + 0.10f * Each, 0.58f);
    }
    for (const double X : { -70.0, 0.0, 66.0 }) { Tongue(FVector(X - 40.0, -Half + 118.0, 8), FVector(70, 64, Chance.FRandRange(90.0f, 135.0f)), 0.62f, 0.60f); }
    // Under the ceiling, rolling towards the door.
    for (int32 Each = 0; Each < 12; ++Each)
    {
        Puff(FVector(Far + 90.0 + Chance.FRandRange(0.0f, 420.0f), Chance.FRandRange(static_cast<float>(-Half + 90.0), static_cast<float>(Half - 90.0)), Inner.Z - 52.0), 250.0f, Chance.FRandRange(5.0f, 8.0f), 0.0f + 0.035f * Each, FVector(330, 20, 8));
    }
    NearLight = Light(FVector(Far + 130.0, -40, 130), 1500.0f, true);
    SetLevel(0.0f, true);
}

void ATNWKOpeningArchiveFire::SetLevel(float InLevel, bool bAtOnce)
{
    Wanted = FMath::Clamp(InLevel, 0.0f, 1.0f);
    if (bAtOnce) { Level = Wanted; }
    SetActorTickEnabled(Level > 0.0f || Wanted > 0.0f || bSmoulder);
    Show();
}

void ATNWKOpeningArchiveFire::SetDoorOpen(bool bInOpen)
{
    bOpen = bInOpen;
    for (UStaticMeshComponent* Part : Doorway) { if (Part) { Part->SetVisibility(bOpen); } }
}

void ATNWKOpeningArchiveFire::SetSmoulder(bool bOn)
{
    bSmoulder = bOn;
    SetLevel(Wanted, true);
}

void ATNWKOpeningArchiveFire::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Age += DeltaSeconds;
    Level = FMath::FInterpConstantTo(Level, Wanted, DeltaSeconds, 0.10f);
    for (FPuff& Each : Puffs) { Each.Age = FMath::Fmod(Each.Age + DeltaSeconds, Each.Life); }
    Show();
    if (Level <= 0.0f && Wanted <= 0.0f && !bSmoulder) { SetActorTickEnabled(false); }
}

void ATNWKOpeningArchiveFire::Show()
{
    for (int32 Index = 0; Index < Tongues.Num(); ++Index)
    {
        const FTongue& Each = Tongues[Index];
        UStaticMeshComponent* Mesh = Each.Mesh.Get();
        if (!Mesh) { continue; }
        const float Grown = C5ArchiveCaught(Level, Each.From);
        Mesh->SetVisibility(Grown > 0.02f);
        if (Grown <= 0.02f) { continue; }
        const float T = Age * 0.72f + Index * 1.7f;
        const float Tall = (1.0f + 0.13f * FMath::Sin(T * 4.3f) + 0.08f * FMath::Sin(T * 7.1f + Index)) * Grown;
        // The flame's middle is its origin: keep its foot where it stands while it stretches.
        const FVector Size(Each.Size.X * FMath::Lerp(0.6f, 1.0f, Grown), Each.Size.Y * FMath::Lerp(0.6f, 1.0f, Grown), Each.Size.Z * Tall);
        FVector At = Mesh->GetRelativeLocation();
        At.Z += (Size.Z - Mesh->GetRelativeScale3D().Z * 100.0) * 0.5;
        Mesh->SetRelativeScale3D(Size / 100.0);
        Mesh->SetRelativeLocationAndRotation(At, FRotator(4.0f * FMath::Sin(T * 2.3f), T * 14.0f, 4.0f * FMath::Sin(T * 1.7f + 1.0f)));
    }
    const float Slow = 1.0f + 0.045f * FMath::Sin(Age * 5.3f) + 0.03f * FMath::Sin(Age * 9.1f);
    for (const FCrack& Each : Cracks)
    {
        const float Grown = C5ArchiveCaught(Level, Each.From, 0.3f);
        if (UStaticMeshComponent* Mesh = Each.Mesh.Get()) { Mesh->SetVisibility(Grown > 0.01f); }
        if (UMaterialInstanceDynamic* Lit = Each.Material.Get()) { Lit->SetScalarParameterValue(TEXT("Glow"), Each.Glow * C5ArchiveDim * Grown * Slow); }
    }
    FVector Eye = GetActorLocation() + FVector(0, -1400, 170);
    if (const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr; PC && PC->PlayerCameraManager) { Eye = PC->PlayerCameraManager->GetCameraLocation(); }
    for (const FPuff& Each : Puffs)
    {
        UStaticMeshComponent* Mesh = Each.Mesh.Get();
        if (!Mesh) { continue; }
        const float Grown = bSmoulder ? (Each.Size > 400.0f ? 0.55f : 0.3f) : C5ArchiveCaught(Level, Each.Starts, 0.3f);
        const float Done = Each.Age / Each.Life;
        Mesh->SetVisibility(Grown > 0.01f);
        if (Grown <= 0.01f) { continue; }
        const FVector At = Each.From + Each.Drift * Done + FVector(50.0f * Done * FMath::Sin(Each.From.X), 0, 0);
        const FVector To = Eye - (GetActorLocation() + At);
        Mesh->SetRelativeLocationAndRotation(At, FRotationMatrix::MakeFromZX(To, FVector::UpVector).Rotator());
        Mesh->SetRelativeScale3D(FVector(Each.Size * FMath::Lerp(0.55f, 1.35f, Done) / 100.0f));
        if (UMaterialInstanceDynamic* Own = Each.Material.Get())
        {
            // Indoors a card the lens is almost inside would fill the screen: it thins as it comes near.
            const float Near = bInside ? FMath::Clamp(static_cast<float>((To.Size() - 120.0) / 260.0), 0.0f, 1.0f) * 0.6f : 1.0f;
            Own->SetScalarParameterValue(TEXT("Fade"), Grown * Near * FMath::Sin(PI * FMath::Min(1.0f, Done * 1.02f)) * 0.95f);
            Own->SetScalarParameterValue(TEXT("Lit"), bSmoulder ? 0.0f : 1.0f - Done);
        }
    }
    if (NearLight) { NearLight->SetIntensity((bInside ? C5ArchiveCaught(Level, 0.0f, 0.9f) * 150.0f : C5ArchiveCaught(Level, 0.30f, 0.5f) * 16.0f + (bOpen && Level > 0.0f ? 55.0f : 0.0f)) * Slow); }
    if (HighLight) { HighLight->SetIntensity(C5ArchiveCaught(Level, 0.08f, 0.9f) * 330.0f * Slow); }
}

// ---------------------------------------------------------------------------------------------------------------
// Snow and ash

namespace
{
    const FVector C5SnowField(2400, 2400, 900);
}

ATNWKOpeningSnowfall::ATNWKOpeningSnowfall()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    RootComponent->SetMobility(EComponentMobility::Movable);
}

void ATNWKOpeningSnowfall::Build()
{
    FRandomStream Chance(11);
    Pieces = NewObject<UInstancedStaticMeshComponent>(this);
    Pieces->SetMobility(EComponentMobility::Movable);
    Pieces->SetStaticMesh(TNWKGreybox::Mesh(TNWKGreybox::EShape::Cube));
    Pieces->SetMaterial(0, TNWKGreybox::Material(FLinearColor(0.82f, 0.86f, 0.92f)));
    Pieces->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Pieces->SetCastShadow(false);
    Pieces->SetCanEverAffectNavigation(false);
    Pieces->SetupAttachment(RootComponent);
    Pieces->RegisterComponent();
    Pieces->SetVisibility(false);
    for (int32 Each = 0; Each < 620; ++Each)
    {
        Flakes.Add({ FVector(Chance.FRand() * C5SnowField.X, Chance.FRand() * C5SnowField.Y, Chance.FRand() * C5SnowField.Z), static_cast<float>(Chance.FRandRange(0.0f, 6.28f)), static_cast<float>(Chance.FRandRange(70.0f, 125.0f)), static_cast<float>(Chance.FRandRange(1.3f, 2.7f)) });
        Places.Add(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector));
    }
    Pieces->AddInstances(Places, false);
}

void ATNWKOpeningSnowfall::SetFall(float InAmount, bool bInAsh)
{
    Amount = FMath::Clamp(InAmount, 0.0f, 1.0f);
    if (Pieces)
    {
        if (bAsh != bInAsh) { Pieces->SetMaterial(0, TNWKGreybox::Material(bInAsh ? FLinearColor(0.34f, 0.34f, 0.36f) : FLinearColor(0.82f, 0.86f, 0.92f))); }
        Pieces->SetVisibility(Amount > 0.0f);
    }
    bAsh = bInAsh;
    SetActorTickEnabled(Amount > 0.0f);
}

void ATNWKOpeningSnowfall::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
    if (!Pieces || !PC || !PC->PlayerCameraManager) { return; }
    Age += DeltaSeconds;
    const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
    const FVector Corner = Eye - C5SnowField * 0.5;
    const float Slow = bAsh ? 0.45f : 1.0f;
    const int32 Falling = FMath::RoundToInt32(Amount * Flakes.Num());
    for (int32 Index = 0; Index < Flakes.Num(); ++Index)
    {
        FFlake& Each = Flakes[Index];
        Each.At += FVector(26.0f + 22.0f * FMath::Sin(Age * 0.7f + Each.Sway), 14.0f * FMath::Cos(Age * 0.9f + Each.Sway), -Each.Speed) * Slow * DeltaSeconds;
        // Wrapped into the field round the eye, so riding fast never leaves the snow behind.
        FVector At;
        for (int32 Axis = 0; Axis < 3; ++Axis)
        {
            const double Wide = C5SnowField[Axis];
            const double In = FMath::Fmod(Each.At[Axis] - Corner[Axis], Wide);
            At[Axis] = Corner[Axis] + (In < 0.0 ? In + Wide : In);
        }
        const bool bShow = Index < Falling && !(Roof.IsValid && Roof.IsInside(At)) && FVector::DistSquared(At, Eye) > FMath::Square(70.0);
        Places[Index].SetComponents(FRotator(Age * 60.0f + Index * 31.0f, Index * 47.0f, 0).Quaternion(), At, bShow ? FVector(Each.Size, Each.Size, Each.Size * 0.45f) * (bAsh ? 0.9f : 1.0f) / 100.0 : FVector::ZeroVector);
    }
    Pieces->BatchUpdateInstancesTransforms(0, Places, true, true, true);
}
