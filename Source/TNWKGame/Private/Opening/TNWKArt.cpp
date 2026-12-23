#include "Opening/TNWKArt.h"

#include "Async/ParallelFor.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Opening/TNWKOpeningValley.h"
#include "UObject/Package.h"

namespace
{
    template <typename AssetType>
    AssetType* Find(const TCHAR* Folder, const TCHAR* Name)
    {
        const FString Package = FString::Printf(TEXT("/Game/Art/%s/%s"), Folder, Name);
        return TNWKArt::IsOn() && FPackageName::DoesPackageExist(Package) ? LoadObject<AssetType>(nullptr, *FString::Printf(TEXT("%s.%s"), *Package, Name)) : nullptr;
    }

    /**
     * R: how far to the nearest road, to 16 m. G: to the creek, to 24 m. B: how wooded. A: how trodden, round where people live.
     * Distances blend smoothly between points, so 1.7 m a point still gives a crisp roadside.
     */
    UTexture2D* PaintMap()
    {
        using FShape = FTNWKValleyShape;
        constexpr int32 Side = 1024;
        TArray<FColor> Points;
        Points.SetNumUninitialized(Side * Side);
        ParallelFor(Side, [&Points](int32 J)
        {
            for (int32 I = 0; I < Side; ++I)
            {
                const FVector2D At(FShape::MinX + (I + 0.5) / Side * (FShape::MaxX - FShape::MinX), FShape::MinY + (J + 0.5) / Side * (FShape::MaxY - FShape::MinY));
                double Trodden = 1.0 - FMath::SmoothStep(3600.0, 6000.0, FVector2D(At.X * 0.95, At.Y).Size());
                for (const FTNWKValleyPlace& Place : FShape::Places())
                {
                    if (Place.Id != FName(TEXT("mercy"))) { Trodden = FMath::Max(Trodden, 0.7 * (1.0 - FMath::SmoothStep(500.0, 1700.0, FVector2D::Distance(At, Place.At)))); }
                }
                const auto Byte = [](double Value) { return static_cast<uint8>(FMath::RoundToInt32(255.0 * FMath::Clamp(Value, 0.0, 1.0))); };
                Points[J * Side + I] = FColor(Byte(FShape::RoadDistance(At) / 1600.0), Byte(FShape::CreekDistance(At) / 2400.0), Byte(FShape::Wooded(At)), Byte(Trodden));
            }
        });
        UTexture2D* Map = UTexture2D::CreateTransient(Side, Side, PF_B8G8R8A8);
        Map->SRGB = false;
        Map->AddressX = Map->AddressY = TA_Clamp;
        Map->Filter = TF_Bilinear;
        FTexture2DMipMap& Mip = Map->GetPlatformData()->Mips[0];
        FMemory::Memcpy(Mip.BulkData.Lock(LOCK_READ_WRITE), Points.GetData(), Points.Num() * sizeof(FColor));
        Mip.BulkData.Unlock();
        Map->UpdateResource();
        return Map;
    }
}

bool TNWKArt::IsOn()
{
    static const bool bOn = !FParse::Param(FCommandLine::Get(), TEXT("GreyBox"));
    return bOn;
}

UStaticMesh* TNWKArt::Mesh(const TCHAR* Name)
{
    return Find<UStaticMesh>(TEXT("Meshes"), Name);
}

UMaterialInterface* TNWKArt::Material(const TCHAR* Name)
{
    return Find<UMaterialInterface>(TEXT("Materials"), Name);
}

USkeletalMesh* TNWKArt::Figure(const FString& Name)
{
    if (Name.IsEmpty()) { return nullptr; }
    // A second go at somebody stands beside the first, which is committed and stays as it is.
    USkeletalMesh* const Better = Find<USkeletalMesh>(TEXT("Figures"), *(TEXT("SK_") + Name + TEXT("V2")));
    return Better ? Better : Find<USkeletalMesh>(TEXT("Figures"), *(TEXT("SK_") + Name));
}

UMaterialInstanceDynamic* TNWKArt::ValleyGround()
{
    static TWeakObjectPtr<UMaterialInstanceDynamic> Shared; // Weak: a map change may collect it, and it is then made again.
    if (Shared.IsValid()) { return Shared.Get(); }
    UMaterialInterface* Base = Material(TEXT("M_Valley"));
    if (!Base) { return nullptr; }
    UMaterialInstanceDynamic* Made = UMaterialInstanceDynamic::Create(Base, GetTransientPackage());
    Made->SetTextureParameterValue(TEXT("Splat"), PaintMap());
    using FShape = FTNWKValleyShape;
    Made->SetVectorParameterValue(TEXT("Area"), FLinearColor(FShape::MinX, FShape::MinY, FShape::MaxX - FShape::MinX, FShape::MaxY - FShape::MinY));
    Shared = Made;
    return Made;
}

UMaterialInstanceDynamic* TNWKArt::RoadsideGround(double RoadX)
{
    UMaterialInterface* Base = Material(TEXT("M_Valley"));
    if (!Base) { return nullptr; }
    UMaterialInstanceDynamic* Made = UMaterialInstanceDynamic::Create(Base, GetTransientPackage());
    Made->SetVectorParameterValue(TEXT("Strip"), FLinearColor(RoadX, 1.0f, 0.0f));
    return Made;
}

UStaticMeshComponent* TNWKArt::Place(AActor& Owner, USceneComponent* Parent, const TCHAR* Name, const FVector& Location, const FRotator& Rotation, const FVector& Scale)
{
    UStaticMesh* Shape = Mesh(Name);
    if (!Shape) { return nullptr; }
    UStaticMeshComponent* Thing = NewObject<UStaticMeshComponent>(&Owner);
    Thing->SetMobility(EComponentMobility::Movable);
    Thing->SetStaticMesh(Shape);
    Thing->SetCollisionProfileName(TEXT("NoCollision"));
    Thing->SetCanEverAffectNavigation(false);
    Thing->SetupAttachment(Parent);
    Thing->SetRelativeTransform(FTransform(Rotation, Location, Scale));
    Thing->RegisterComponent();
    return Thing;
}

UInstancedStaticMeshComponent* TNWKArt::Scatter(AActor& Owner, USceneComponent* Parent, const TCHAR* Name, const TArray<FTransform>& At, bool bShadow, double Cull)
{
    UStaticMesh* Shape = Mesh(Name);
    if (!Shape) { return nullptr; }
    UHierarchicalInstancedStaticMeshComponent* Many = NewObject<UHierarchicalInstancedStaticMeshComponent>(&Owner);
    Many->SetMobility(EComponentMobility::Movable);
    Many->SetStaticMesh(Shape);
    Many->SetCollisionProfileName(TEXT("NoCollision"));
    Many->SetCanEverAffectNavigation(false);
    Many->SetupAttachment(Parent);
    Many->SetCastShadow(bShadow);
    Many->SetAffectDistanceFieldLighting(false); // Leaves would shut out their own sky, and go black in the shade.
    if (Cull > 0.0) { Many->SetCullDistances(static_cast<int32>(Cull * 0.75), static_cast<int32>(Cull)); }
    Many->RegisterComponent();
    Many->AddInstances(At, false);
    return Many;
}
