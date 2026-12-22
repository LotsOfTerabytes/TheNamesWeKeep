// TEMP grey-box sets for the early playable: Mercy's dressing, the Riggs road, Black Creek 1891 and the dry pass.

#include "Opening/TNWKOpeningDirector.h"

#include "Atmosphere/TNWKLocationVolume.h"
#include "Components/BrushComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Horse/TNWKHorse.h"
#include "Components/SkeletalMeshComponent.h"
#include "Math/RandomStream.h"
#include "Opening/TNWKArt.h"
#include "Opening/TNWKGreybox.h"
#include "Opening/TNWKOpeningValley.h"
#include "Opening/TNWKOpeningBlaze.h"
#include "Opening/TNWKOpeningPlaces.h"
#include "Opening/TNWKSolid.h"
#include "PhysicsEngine/BodySetup.h"

using FPlaces = FTNWKOpeningPlaces;
using TNWKGreybox::EShape;

namespace
{
    /** Scrub and stones either side of a road that runs along +Y for Length cm. */
    void DressRoadside(ATNWKGreyboxSet& Set, double Length, int32 Seed)
    {
        FRandomStream Random(Seed);
        TArray<FTransform> Bushes;
        TArray<FTransform> Stones;
        TArray<FTransform> Posts;
        for (double Y = -4000.0; Y < Length + 5000.0; Y += 210.0)
        {
            for (const double Side : { -1.0, 1.0 })
            {
                const double Off = Random.FRandRange(750.0f, 5200.0f);
                const float Scale = Random.FRandRange(0.5f, 1.6f);
                Bushes.Add(FTransform(FRotator(0, Random.FRandRange(0.0f, 360.0f), 0), FVector(Side * Off, Y, 22 * Scale), FVector(1.1, 0.9, 0.6) * Scale));
                if (Random.FRand() < 0.4f)
                {
                    Stones.Add(FTransform(FRotator(Random.FRandRange(-20.0f, 20.0f), Random.FRandRange(0.0f, 360.0f), 0), FVector(Side * (Off + 170), Y + 90, 14), FVector(0.8, 0.6, 0.45) * Scale));
                }
            }
        }
        for (double Y = -1000.0; Y < Length; Y += 420.0)
        {
            Posts.Add(FTransform(FRotator::ZeroRotator, FVector(-620, Y, 55), FVector(0.1, 0.1, 1.1)));
        }
        if (TNWKArt::Mesh(TEXT("SM_PineA")))
        {
            FRandomStream Wild(Seed + 100);
            const auto Deal = [&Set](TArrayView<const TCHAR* const> Names, const TArray<FTransform>& All, bool bShadow)
            {
                for (int32 Kind = 0; Kind < Names.Num(); ++Kind)
                {
                    TArray<FTransform> Mine;
                    for (int32 Index = Kind; Index < All.Num(); Index += Names.Num()) { Mine.Add(All[Index]); }
                    TNWKArt::Scatter(Set, Set.GetRootComponent(), Names[Kind], Mine, bShadow);
                }
            };
            for (FTransform& Bush : Bushes) { Bush.SetLocation(Bush.GetLocation() * FVector(1, 1, 0)); Bush.SetScale3D(FVector(Bush.GetScale3D().Z * 1.6)); }
            for (FTransform& Stone : Stones) { Stone.SetScale3D(Stone.GetScale3D() * 0.6); }
            // Pines stand back from the road in groups, thicker with distance, and hide the foot of the hills.
            TArray<FTransform> Pines;
            for (int32 Try = 0; Try < 5200; ++Try)
            {
                const FVector2D At(Wild.FRandRange(-24000.0f, 24000.0f), Wild.FRandRange(-9000.0f, static_cast<float>(Length + 12000.0)));
                const double Off = FMath::Abs(At.X);
                if (Off < 3400.0 && At.Y > Length - 900.0 && At.Y < Length + 2600.0) { continue; } // Clear of whatever stands at the road's end.
                const double Group = FMath::PerlinNoise2D(FVector2D(At.X / 2600.0 + Seed, At.Y / 3400.0));
                if (Off < 1700.0 || Wild.FRand() > FMath::GetMappedRangeValueClamped(FVector2D(1700.0, 16000.0), FVector2D(0.05, 0.75), Off) + Group) { continue; }
                Pines.Add(FTransform(FRotator(0, Wild.FRandRange(0.0f, 360.0f), 0), FVector(At.X, At.Y, -25.0), FVector(Wild.FRandRange(0.6f, 1.4f))));
            }
            const TCHAR* const PineNames[] = { TEXT("SM_PineA"), TEXT("SM_PineB"), TEXT("SM_PineC") };
            const TCHAR* const ScrubNames[] = { TEXT("SM_ScrubA"), TEXT("SM_ScrubB") };
            const TCHAR* const RockNames[] = { TEXT("SM_RockA"), TEXT("SM_RockB"), TEXT("SM_RockC") };
            Deal(PineNames, Pines, true);
            // Trunks and boulders to ride round, near enough to the road to be reached.
            TArray<FTransform> Trunks;
            for (const FTransform& Pine : Pines)
            {
                if (FMath::Abs(Pine.GetLocation().X) < 9000.0) { Trunks.Add(FTransform(FQuat::Identity, Pine.GetLocation() + FVector(0, 0, 200), FVector(0.36, 0.36, 4.5) * FVector(Pine.GetScale3D().X, Pine.GetScale3D().X, 1.0))); }
            }
            TArray<FTransform> Boulders;
            for (const FTransform& Stone : Stones)
            {
                if (Stone.GetScale3D().X > 0.45) { Boulders.Add(FTransform(FQuat::Identity, Stone.GetLocation(), Stone.GetScale3D() * 1.5)); }
            }
            const auto Unseen = [&Set](EShape Shape, const TArray<FTransform>& At)
            {
                UInstancedStaticMeshComponent* Many = NewObject<UInstancedStaticMeshComponent>(&Set);
                Many->SetMobility(EComponentMobility::Movable);
                Many->SetStaticMesh(TNWKGreybox::Mesh(Shape));
                Many->SetVisibility(false);
                Many->SetCollisionProfileName(TEXT("BlockAll"));
                Many->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
                Many->SetCanEverAffectNavigation(false);
                Many->SetupAttachment(Set.GetRootComponent());
                Many->RegisterComponent();
                Many->AddInstances(At, false);
            };
            Unseen(EShape::Cylinder, Trunks);
            Unseen(EShape::Sphere, Boulders);
            Deal(ScrubNames, Bushes, false);
            Deal(RockNames, Stones, true);
        }
        else
        {
            Set.Scatter(EShape::Sphere, TNWKGreybox::Scrub, Bushes);
            Set.Scatter(EShape::Sphere, TNWKGreybox::Rock, Stones);
        }
        if (TNWKArt::Mesh(TEXT("SM_FencePost")))
        {
            for (FTransform& Post : Posts) { Post = FTransform(FRotator(0, Post.GetLocation().Y * 0.7, 0), Post.GetLocation() * FVector(1, 1, 0)); }
            TNWKArt::Scatter(Set, Set.GetRootComponent(), TEXT("SM_FencePost"), Posts, true);
        }
        else { Set.Scatter(EShape::Cylinder, TNWKGreybox::DarkWood, Posts); }
    }

    void AddHills(ATNWKGreyboxSet& Set, const FVector2D& Centre, double Radius, int32 Seed)
    {
        FRandomStream Random(Seed);
        TArray<FTransform> Hills;
        for (int32 Index = 0; Index < 26; ++Index)
        {
            const double Angle = 2.0 * PI * (Index + Random.FRandRange(-0.3f, 0.3f)) / 26.0;
            const double Wide = Random.FRandRange(90.0f, 190.0f);
            Hills.Add(FTransform(FRotator(0, Random.FRandRange(0.0f, 360.0f), 0),
                FVector(Centre.X + FMath::Cos(Angle) * Radius, Centre.Y + FMath::Sin(Angle) * Radius, -200.0),
                FVector(Wide, Wide * 0.7, Random.FRandRange(22.0f, 62.0f))));
        }
        if (TNWKArt::Mesh(TEXT("SM_CragA")))
        {
            // Two broken ridges, the farther one higher, so the skyline has peaks and gaps.
            TArray<FTransform> Kinds[2];
            for (int32 Index = 0; Index < 64; ++Index)
            {
                const double Angle = 2.0 * PI * (Index + Random.FRandRange(-0.35f, 0.35f)) / 64.0;
                const bool bFar = Index % 2 == 1;
                const double Out = Radius * (bFar ? 1.35 : 1.0) * Random.FRandRange(0.94f, 1.08f);
                const double Wide = Random.FRandRange(9.0f, 15.0f) * (bFar ? 1.5 : 1.0);
                const double High = Random.FRandRange(4.0f, 8.5f) * (bFar ? 1.7 : 1.0);
                const FVector At = Set.GetActorLocation() + FVector(Centre.X + FMath::Cos(Angle) * Out, Centre.Y + FMath::Sin(Angle) * Out, 0);
                // The two ride maps lie end to end: the far ridge of one must not come down on the road of the other.
                if (bFar && FMath::Abs(At.X - FPlaces::Road.X) < 17000.0 && At.Y > -6000.0 && At.Y < 100000.0) { continue; }
                Kinds[(Index / 2) % 2].Add(FTransform(FRotator(Random.FRandRange(-6.0f, 6.0f), Random.FRandRange(0.0f, 360.0f), Random.FRandRange(-6.0f, 6.0f)),
                    FVector(Centre.X + FMath::Cos(Angle) * Out, Centre.Y + FMath::Sin(Angle) * Out, -120.0 * High), FVector(Wide, Wide, High)));
            }
            TNWKArt::Scatter(Set, Set.GetRootComponent(), TEXT("SM_CragA"), Kinds[0], false);
            TNWKArt::Scatter(Set, Set.GetRootComponent(), TEXT("SM_CragB"), Kinds[1], false);
            return;
        }
        Set.Scatter(EShape::Sphere, TNWKGreybox::Rock * 0.8f, Hills);
    }
}

void ATNWKOpeningDirector::BuildSets()
{
    using namespace TNWKGreybox;
    UWorld* World = GetWorld();

    // The horizon: one wide plane just below every set, and hills around each place.
    ATNWKGreyboxSet* Land = NewSet(FVector::ZeroVector);
    Land->SetFixed();
    // The painted ground, where there is some. Its own road runs through it, so the grey-box road isn't laid.
    const auto Paint = [](UStaticMeshComponent* Floor, double RoadX)
    {
        UMaterialInterface* Painted = TNWKArt::RoadsideGround(RoadX);
        if (Painted) { Floor->SetMaterial(0, Painted); }
        return Painted != nullptr;
    };
    for (const double Far : { FPlaces::Road.X, FPlaces::Bunkhouse.X }) { Paint(Land->Add(EShape::Cube, FVector(Far, 30000, -62), FVector(300000, 400000, 100), Earth), Far == FPlaces::Road.X ? FPlaces::Road.X : 1.0e7); }
    GetWorld()->SpawnActor<ATNWKOpeningValley>()->Build();
    AddHills(*Land, FVector2D(FPlaces::Bunkhouse), 20000.0, 14);

    // ---- Mercy ----
    ATNWKGreyboxSet* Mercy = NewSet(FVector::ZeroVector);
    Mercy->SetFixed();
    // Stove, coffee shelf, bedroll, Archie's crate and the calendar page.
    int32 From = Mercy->Mark();
    Mercy->Add(EShape::Cube, FPlaces::StoveAt + FVector(0, 0, 45), FVector(70, 60, 90), Iron, FRotator::ZeroRotator, true);
    Mercy->Cover(From, TEXT("SM_Stove"), FPlaces::StoveAt);
    From = Mercy->Mark();
    Mercy->Add(EShape::Cylinder, FPlaces::StoveAt + FVector(15, 0, 190), FVector(14, 14, 220), Iron);
    Mercy->Cover(From, TEXT("SM_StovePipe"), FPlaces::StoveAt + FVector(15, 0, 90));
    From = Mercy->Mark();
    Mercy->Add(EShape::Cylinder, FPlaces::StoveAt + FVector(-10, 8, 101), FVector(18, 18, 22), Cloth * 0.6f);
    Mercy->Cover(From, TEXT("SM_CoffeePot"), FPlaces::StoveAt + FVector(-10, 8, 90));
    From = Mercy->Mark();
    Mercy->Add(EShape::Cube, FPlaces::Bedroll + FVector(0, 0, 8), FVector(80, 190, 14), Cloth);
    Mercy->Cover(From, TEXT("SM_Bedroll"), FPlaces::Bedroll);
    From = Mercy->Mark();
    Mercy->Add(EShape::Cube, FPlaces::Calendar + FVector(0, 7, 0), FVector(46, 2, 62), Paper);
    for (int32 Row = 0; Row < 4; ++Row)
    {
        Mercy->Add(EShape::Cube, FPlaces::Calendar + FVector(0, 5.4, 12 - 12 * Row), FVector(40, 1, 1), DarkWood);
        Mercy->Add(EShape::Cube, FPlaces::Calendar + FVector(-18 + 12 * Row, 5.4, -8), FVector(1, 1, 44), DarkWood);
    }
    Mercy->Cover(From, TEXT("SM_CalendarPage"), FPlaces::Calendar + FVector(0, 7, 0));
    // Things people have left about: against walls and out of every path the missions walk.
    struct FLeft { const TCHAR* Mesh; FVector At; double Yaw; double Size; };
    const FLeft LeftAbout[] = {
        { TEXT("SM_Shelf"), FVector(-250, 1484, 150), 0, 1 }, { TEXT("SM_Crate"), FVector(-345, 1440, 0.8), 12, 1 }, { TEXT("SM_Barrel"), FVector(-350, 960, 0.8), 40, 0.9 },
        { TEXT("SM_WoodStack"), FVector(345, 1105, 0.8), 90, 0.55 }, { TEXT("SM_Bucket"), FVector(362, 1000, 0.8), 0, 1 },
        { TEXT("SM_WoodStack"), FVector(-452, 1330, 0), 90, 1 }, { TEXT("SM_Barrel"), FVector(-452, 1060, 0), 15, 1 }, { TEXT("SM_Bucket"), FVector(-458, 995, 0), 70, 1 },
        { TEXT("SM_LogPile"), FVector(700, 480, 0), 24, 1 }, { TEXT("SM_Crate"), FVector(1108, 205, 0), 82, 1 }, { TEXT("SM_Barrel"), FVector(1105, 1010, 0), 0, 1 },
        { TEXT("SM_Coil"), FVector(-1120, -560, 0), 0, 1 }, { TEXT("SM_Crate"), FVector(-1390, -560, 0), -14, 1 }, { TEXT("SM_WoodStack"), FVector(1112, 1390, 0), 90, 1 } };
    for (const FLeft& Each : LeftAbout)
    {
        UStaticMeshComponent* Thing = TNWKArt::Place(*Mercy, Mercy->GetRootComponent(), Each.Mesh, Each.At, FRotator(0, Each.Yaw, 0), FVector(Each.Size));
        const FString Kind(Each.Mesh);
        if (Kind != TEXT("SM_Shelf") && Kind != TEXT("SM_Coil") && Kind != TEXT("SM_Bucket")) { TNWKSolid::Fit(Thing); } // Those are over the head or underfoot.
    }
    CalendarMark = NewSet(FPlaces::Calendar + FVector(12, 4.6, -4));
    CalendarMark->Add(EShape::Cylinder, FVector::ZeroVector, FVector(9, 9, 1), Iron, FRotator(0, 0, 90));
    CalendarMark->SetActorHiddenInGame(true);

    Door = NewSet(FPlaces::Doorway);
    Door->Add(EShape::Cube, FVector(42, 0, 104), FVector(84, 5, 206), DarkWood);
    Door->Add(EShape::Cube, FVector(42, -3, 50), FVector(78, 3, 12), Wood);
    Door->Add(EShape::Cube, FVector(42, -3, 160), FVector(78, 3, 12), Wood);
    Door->Add(EShape::Sphere, FVector(76, -6, 100), FVector(7, 7, 7), Iron);
    Door->Cover(0, TEXT("SM_Door"));

    // The table: 180 x 80, two dollars and forty cents, one short leg.
    Table = NewSet(FPlaces::TableStart, 90.0f);
    Table->Add(EShape::Cube, FVector(0, 0, 73), FVector(180, 80, 5), PaleWood);
    Table->Add(EShape::Cube, FVector(0, 0, 66), FVector(160, 62, 9), Wood);
    for (const double X : { -80.0, 80.0 })
    {
        for (const double Y : { -31.0, 31.0 })
        {
            Table->Add(EShape::Cube, FVector(X, Y, 35), FVector(8, 8, 70), Wood);
        }
    }
    Table->Cover(0, TEXT("SM_Table"));
    TableBlock = TNWKSolid::Box(Table->GetRootComponent(), FVector(0, 0, 40), FVector(172, 72, 80));
    SupperThings = NewSet(FPlaces::TableHome, 90.0f);
    SupperThings->Add(EShape::Cylinder, FVector(0, 0, 86), FVector(32, 32, 20), Iron);
    SupperThings->Cover(0, TEXT("SM_StewPot"), FVector(0, 0, 75.5));
    const auto Stool = [this](const FVector& At)
    {
        const int32 Before = SupperThings->Mark();
        SupperThings->Add(EShape::Cylinder, At + FVector(0, 0, 21), FVector(34, 34, 42), DarkWood);
        SupperThings->Cover(Before, TEXT("SM_Stool"), At, FRotator(0, At.X * 3.1 + At.Y, 0));
    };
    for (int32 Place = 0; Place < 8; ++Place)
    {
        const double Along = Place < 6 ? -62.0 + 62.0 * (Place % 3) : (Place == 6 ? -80.0 : 80.0);
        const double Across = Place < 6 ? (Place < 3 ? -28.0 : 28.0) : 0.0;
        int32 Before = SupperThings->Mark();
        SupperThings->Add(EShape::Cylinder, FVector(Along, Across, 78), FVector(18, 18, 5), Cloth);
        SupperThings->Cover(Before, TEXT("SM_Bowl"), FVector(Along, Across, 75.5));
        Before = SupperThings->Mark();
        SupperThings->Add(EShape::Cylinder, FVector(Along + 14, Across * 0.75, 80), FVector(7, 7, 9), Iron);
        SupperThings->Cover(Before, TEXT("SM_Cup"), FVector(Along + 14, Across * 0.75, 75.5), FRotator(0, Place * 70.0, 0));
    }
    // Stools travel with supper.
    for (int32 Seat = 0; Seat < 6; ++Seat)
    {
        Stool(FVector(-65.0 + 65.0 * (Seat % 3), Seat < 3 ? -85.0 : 85.0, 0));
    }
    Stool(FVector(-125, 0, 0));
    Stool(FVector(125, 0, 0));
    SupperThings->SetActorHiddenInGame(true);

    // A shaded lantern. Paler than the campfire on purpose: fire has its own colour.
    Lamp = NewSet(FVector(-210, 1190, 0));
    Lamp->Add(EShape::Cylinder, FVector(0, 0, 232), FVector(16, 16, 22), Paper);
    Lamp->Add(EShape::Cylinder, FVector(0, 0, 280), FVector(2, 2, 76), Iron);
    if (Lamp->Cover(0, TEXT("SM_HangingLamp"), FVector(0, 0, 232)))
    {
        if (UStaticMeshComponent* Glass = TNWKArt::Place(*Lamp, Lamp->GetRootComponent(), TEXT("SM_HangingLampGlass"), FVector(0, 0, 232)))
        {
            Glass->SetMaterial(0, GlowMaterial(FLinearColor(1.0f, 0.86f, 0.62f), 1.0f));
            Glass->SetCastShadow(false);
        }
    }
    UPointLightComponent* Glow = NewObject<UPointLightComponent>(Lamp);
    Glow->SetMobility(EComponentMobility::Movable);
    Glow->SetupAttachment(Lamp->GetRootComponent());
    // Under a real roof the light can come from higher up: hung at the lamp, it burned white whoever sat nearest.
    const bool bHighLamp = TNWKArt::Mesh(TEXT("SM_ReadingRoomRoof")) != nullptr;
    Glow->SetRelativeLocation(FVector(0, 0, bHighLamp ? 296 : 212));
    Glow->SetIntensityUnits(ELightUnits::Lumens);
    Glow->SetIntensity(bHighLamp ? 185.0f : 150.0f);
    LampGlow = Glow;
    Glow->SetLightColor(bHighLamp ? FLinearColor(1.0f, 0.87f, 0.70f) : FLinearColor(1.0f, 0.93f, 0.82f));
    Glow->SetAttenuationRadius(1400.0f);
    Glow->SetSourceRadius(12.0f);
    Glow->SetCastShadows(false);
    Glow->RegisterComponent();
    Lamp->SetActorHiddenInGame(true);
    if (bHighLamp)
    {
        // Reaches the walls and no farther, so none of it falls outside.
        DayGlow = NewObject<UPointLightComponent>(Mercy);
        DayGlow->SetMobility(EComponentMobility::Movable);
        DayGlow->SetupAttachment(Mercy->GetRootComponent());
        DayGlow->SetRelativeLocation(FVector(60, 1130, 285));
        DayGlow->SetIntensityUnits(ELightUnits::Candelas);
        DayGlow->SetLightColor(FLinearColor(0.93f, 0.96f, 1.0f));
        DayGlow->SetAttenuationRadius(640.0f);
        DayGlow->SetSourceRadius(120.0f);
        DayGlow->SetSpecularScale(0.0f);
        DayGlow->SetCastShadows(false);
        DayGlow->RegisterComponent();
    }

    // The yard's fire, with places to sit, and lamps where people live.
    Fire = GetWorld()->SpawnActor<ATNWKGreyboxFire>(FPlaces::Fire, FRotator::ZeroRotator);
    Fire->Build();
    for (const FVector& Seat : { FPlaces::FireSeat, FPlaces::Fire + FVector(-150, 85, 0), FPlaces::Fire + FVector(120, 125, 0) })
    {
        const int32 Before = Mercy->Mark();
        Mercy->Add(EShape::Cylinder, Seat + FVector(0, 0, 20), FVector(36, 36, 40), DarkWood);
        Mercy->Cover(Before, TEXT("SM_LogSeat"), Seat, FRotator(0, Seat.X * 1.7, 0));
        TNWKSolid::Box(Mercy->GetRootComponent(), Seat + FVector(0, 0, 30), FVector(30, 30, 60));
    }
    NightLamps = NewSet(FVector::ZeroVector);
    const auto Lantern = [this, Mercy](const FVector& At, float Lumens, float Radius)
    {
        const int32 Before = NightLamps->Mark();
        UStaticMeshComponent* Glass = NightLamps->Add(EShape::Cylinder, At, FVector(13, 13, 19), Paper);
        Glass->SetMaterial(0, GlowMaterial(FLinearColor(1.0f, 0.86f, 0.62f), 1.0f));
        Glass->SetCastShadow(false);
        NightLamps->Add(EShape::Cone, At + FVector(0, 0, 14), FVector(22, 22, 10), Iron);
        NightLamps->Add(EShape::Cube, At + FVector(0, 0, 22), FVector(6, 6, 8), Iron);
        // The lantern itself hangs there by day too; only its light comes out at night.
        if (UStaticMeshComponent* Lit = TNWKArt::Place(*Mercy, Mercy->GetRootComponent(), TEXT("SM_Lantern"), At) ? NightLamps->Cover(Before, TEXT("SM_LanternGlass"), At) : nullptr)
        {
            Lit->SetMaterial(0, GlowMaterial(FLinearColor(1.0f, 0.86f, 0.62f), 1.0f));
            Lit->SetCastShadow(false);
            TNWKArt::Place(*Mercy, Mercy->GetRootComponent(), TEXT("SM_LanternGlass"), At, FRotator::ZeroRotator, FVector(0.97));
        }
        UPointLightComponent* Shine = NewObject<UPointLightComponent>(NightLamps);
        Shine->SetMobility(EComponentMobility::Movable);
        Shine->SetupAttachment(NightLamps->GetRootComponent());
        Shine->SetRelativeLocation(At + FVector(0, 0, -16));
        Shine->SetIntensityUnits(ELightUnits::Lumens);
        Shine->SetIntensity(Lumens);
        Shine->SetLightColor(FLinearColor(1.0f, 0.88f, 0.70f));
        Shine->SetAttenuationRadius(Radius);
        Shine->SetSourceRadius(10.0f);
        Shine->SetCastShadows(false);
        Shine->RegisterComponent();
    };
    Lantern(FVector(110, 835, 236), 9.0f, 1300.0f); // By the reading-room door.
    Lantern(FPlaces::MercyWagon + FVector(-60, 95, 205), 22.0f, 1400.0f); // On Rosa's wagon.
    for (const FVector& Post : { FVector(-470, -130, 0), FVector(-960, -390, 0) }) // Along the way to the wagon.
    {
        const int32 Before = NightLamps->Mark();
        NightLamps->Add(EShape::Cylinder, Post + FVector(0, 0, 118), FVector(11, 11, 236), DarkWood);
        NightLamps->Add(EShape::Cube, Post + FVector(16, 0, 232), FVector(44, 7, 7), DarkWood);
        TNWKSolid::Box(Mercy->GetRootComponent(), Post + FVector(0, 0, 118), FVector(13, 13, 236));
        if (NightLamps->Cover(Before, TEXT("SM_LampPost"), Post)) { TNWKArt::Place(*Mercy, Mercy->GetRootComponent(), TEXT("SM_LampPost"), Post); } // By day as well.
        Lantern(Post + FVector(32, 0, 204), 13.0f, 1300.0f);
    }
    for (const double HouseY : { 0.0, 800.0, 1600.0 })
    {
        Lantern(FVector(1095, HouseY - 40, 228), 10.0f, 1400.0f);
        for (const double Side : { -140.0, 90.0 })
        {
            const bool bFramed = TNWKArt::Mesh(TEXT("SM_CompanyHouse")) != nullptr; // The finished house has sashes of its own.
            UStaticMeshComponent* Pane = NightLamps->Add(EShape::Cube, FVector(1148, HouseY + Side, 155), FVector(3, 74, 84), Paper);
            Pane->SetMaterial(0, GlowMaterial(FLinearColor(1.0f, 0.80f, 0.50f), Side < 0.0 ? 0.32f : 0.22f));
            Pane->SetCastShadow(false);
            if (bFramed) { continue; }
            NightLamps->Add(EShape::Cube, FVector(1146, HouseY + Side, 155), FVector(4, 4, 84), DarkWood);
            NightLamps->Add(EShape::Cube, FVector(1146, HouseY + Side, 155), FVector(4, 74, 4), DarkWood);
        }
    }
    NightLamps->SetActorHiddenInGame(true);

    // Tells the Atmosphere Director when the camera is indoors by lamplight, so its interior exposure applies.
    // Built in code, so it has no brush: its shape is a plain box.
    LampRoom = GetWorld()->SpawnActor<ATNWKLocationVolume>(FVector(0, 1200, 0), FRotator::ZeroRotator);
    if (UBrushComponent* Shape = LampRoom ? LampRoom->GetBrushComponent() : nullptr)
    {
        FKBoxElem Box(840.0f, 620.0f, 700.0f);
        Shape->BrushBodySetup = NewObject<UBodySetup>(Shape);
        Shape->BrushBodySetup->CollisionTraceFlag = CTF_UseSimpleAsComplex;
        Shape->BrushBodySetup->AggGeom.BoxElems.Add(Box);
        Shape->BrushBodySetup->CreatePhysicsMeshes();
        Shape->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Shape->SetCollisionResponseToAllChannels(ECR_Ignore);
        Shape->RecreatePhysicsState();
        LampRoom->LocationType = ETNWKAtmosphereLocation::Valley;
    }

    // ---- The road to Riggs Station ----
    ATNWKGreyboxSet* RoadSet = NewSet(FPlaces::Road);
    RoadSet->SetFixed();
    if (!Paint(RoadSet->Add(EShape::Cube, FVector(0, 16000, -50), FVector(16000, 48000, 100), Earth, FRotator::ZeroRotator, true), FPlaces::Road.X))
    {
        RoadSet->Add(EShape::Cube, FVector(0, 15000, 0.5), FVector(640, 37000, 2), Road);
    }
    DressRoadside(*RoadSet, FPlaces::StationY, 21);
    AddHills(*RoadSet, FVector2D(0, 15000), 33000.0, 12);
    // Riggs: a platform along the rails, the depot and its post counter.
    const double Y = FPlaces::StationY;
    RoadSet->Add(EShape::Cube, FVector(0, Y + 1500, 6), FVector(12000, 14, 14), Iron);
    RoadSet->Add(EShape::Cube, FVector(0, Y + 1650, 6), FVector(12000, 14, 14), Iron);
    From = RoadSet->Mark();
    RoadSet->Add(EShape::Cube, FVector(900, Y + 900, 10), FVector(1500, 800, 20), PaleWood, FRotator::ZeroRotator, true);
    RoadSet->Cover(From, TEXT("SM_Platform"), FVector(900, Y + 900, 0));
    From = RoadSet->Mark();
    RoadSet->Add(EShape::Cube, FVector(1100, Y + 1050, 180), FVector(700, 260, 320), Wood, FRotator::ZeroRotator, true);
    RoadSet->Add(EShape::Cube, FVector(1100, Y + 1000, 350), FVector(820, 520, 12), DarkWood);
    if (RoadSet->Cover(From, TEXT("SM_Depot"), FVector(1100, Y + 1050, 20)))
    {
        for (const double Post : { -385.0, 60.0, 385.0 }) { TNWKSolid::Box(RoadSet->GetRootComponent(), FVector(1100 + Post, Y + 760, 170), FVector(18, 18, 300)); } // The canopy's posts.
    }
    From = RoadSet->Mark();
    RoadSet->Add(EShape::Cube, FVector(950, Y + 830, 70), FVector(260, 46, 100), PaleWood, FRotator::ZeroRotator, true); // The post counter.
    RoadSet->Cover(From, TEXT("SM_PostCounter"), FVector(950, Y + 830, 20));
    RoadSet->Add(EShape::Cube, FVector(950, Y + 830, 124), FVector(20, 14, 6), Paper);
    From = RoadSet->Mark();
    RoadSet->Add(EShape::Cylinder, FVector(-500, Y + 1100, 400), FVector(340, 340, 260), DarkWood); // Water tank.
    RoadSet->Add(EShape::Cylinder, FVector(-500, Y + 1100, 135), FVector(220, 220, 270), Wood, FRotator::ZeroRotator, true);
    RoadSet->Cover(From, TEXT("SM_WaterTank"), FVector(-500, Y + 1100, 0));

    Log = NewSet(FPlaces::Road + FVector(0, FPlaces::LogY, 0));
    Log->Add(EShape::Cylinder, FVector(0, 0, 27), FVector(54, 54, 640), DarkWood, FRotator(90, 0, 0), true);
    Log->Cover(0, TEXT("SM_FallenLog"));
    Sack = NewSet(FPlaces::Road + FVector(0, Y, 0) + FPlaces::FlourAt);
    Sack->Add(EShape::Sphere, FVector(0, 0, 22), FVector(48, 70, 46), Cloth);
    Sack->Cover(0, TEXT("SM_FlourSack"));

    // ---- Black Creek, 1891 ----
    ATNWKGreyboxSet* Creek = NewSet(FPlaces::Bunkhouse);
    Creek->SetFixed();
    const FLinearColor Frost(0.16f, 0.18f, 0.21f);
    Creek->Add(EShape::Cube, FVector(0, 0, -50), FVector(9000, 9000, 100), Frost, FRotator::ZeroRotator, true);
    From = Creek->Mark();
    Creek->Add(EShape::Cube, FVector(-330, 900, 150), FVector(500, 1400, 300), DarkWood, FRotator::ZeroRotator, true);
    Creek->Add(EShape::Cube, FVector(330, 900, 150), FVector(500, 1400, 300), DarkWood, FRotator::ZeroRotator, true);
    Creek->Add(EShape::Cube, FVector(0, 915, 255), FVector(170, 1400, 90), DarkWood);
    Creek->Add(EShape::Cube, FVector(0, 230, 105), FVector(160, 10, 210), Wood, FRotator::ZeroRotator, true); // The east door.
    Creek->Add(EShape::Cube, FVector(0, 900, 330), FVector(1260, 1500, 30), Frost * 0.7f);
    for (const double X : { -98.0, 98.0 })
    {
        Creek->Add(EShape::Cube, FVector(X, 190, 112), FVector(12, 22, 8), Iron); // Stirrups for the bar.
        Creek->Add(EShape::Cube, FVector(X, 180, 124), FVector(12, 4, 22), Iron);
    }
    Creek->Cover(From, TEXT("SM_BunkhouseEnd"));
    Bar = NewSet(FPlaces::Bunkhouse + FVector(-190, 170, 0));
    Bar->Add(EShape::Cube, FVector::ZeroVector, FVector(236, 12, 14), PaleWood);
    Bar->Cover(0, TEXT("SM_DoorBar"));
    Blaze = GetWorld()->SpawnActor<ATNWKOpeningBlaze>(FPlaces::Bunkhouse, FRotator::ZeroRotator);
    Blaze->Build();
    // Moonlight on frost: a high, cold, unshadowed fill so the memory reads without any fire on screen.
    UPointLightComponent* Moon = NewObject<UPointLightComponent>(Creek);
    Moon->SetMobility(EComponentMobility::Movable);
    Moon->SetupAttachment(Creek->GetRootComponent());
    Moon->SetRelativeLocation(FVector(-300, -700, 700));
    Moon->SetIntensityUnits(ELightUnits::Lumens);
    Moon->SetIntensity(260.0f);
    Moon->SetLightColor(FLinearColor(0.62f, 0.75f, 1.0f));
    Moon->SetAttenuationRadius(3500.0f);
    Moon->SetCastShadows(false);
    Moon->RegisterComponent();

    // ---- Blackwater's end of the county road; its street is in TNWKOpeningChapterOne.cpp ----
    ATNWKGreyboxSet* Seat = NewSet(FPlaces::CountySeat + FVector(0, -10000, 0));
    Seat->SetFixed();
    if (!Paint(Seat->Add(EShape::Cube, FVector(0, 6000, -50), FVector(16000, 32000, 100), Earth, FRotator::ZeroRotator, true), FPlaces::CountySeat.X))
    {
        Seat->Add(EShape::Cube, FVector(0, 6000, 0.5), FVector(640, 24000, 2), Road);
    }
    DressRoadside(*Seat, 4200.0, 41); // Nothing wild past the first house.
    AddHills(*Seat, FVector2D(0, 9000), 27000.0, 42);

    // ---- The dry pass ----
    ATNWKGreyboxSet* PassSet = NewSet(FPlaces::Pass);
    PassSet->SetFixed();
    if (!Paint(PassSet->Add(EShape::Cube, FVector(0, 13000, -50), FVector(16000, 42000, 100), Road * 0.9f, FRotator::ZeroRotator, true), FPlaces::Pass.X))
    {
        PassSet->Add(EShape::Cube, FVector(0, 13500, 0.5), FVector(560, 34000, 2), Road);
    }
    DressRoadside(*PassSet, 26000.0, 31);
    AddHills(*PassSet, FVector2D(0, 13000), 32000.0, 13);
    FRandomStream Random(32);
    const bool bCrags = TNWKArt::Mesh(TEXT("SM_CragA")) != nullptr;
    FRandomStream Broken(33); // Its own numbers: the walls stay where they were.
    TArray<FTransform> Cliffs[2];
    for (double Along = 6000.0; Along < 25000.0; Along += 900.0) // The walls of the pass.
    {
        for (const double Side : { -1.0, 1.0 })
        {
            const double High = Random.FRandRange(500.0f, 1300.0f);
            UStaticMeshComponent* Wall = PassSet->Add(EShape::Cube, FVector(Side * Random.FRandRange(1700.0f, 2300.0f), Along, High * 0.4), FVector(1000, 1100, High), Rock * Random.FRandRange(0.8f, 1.15f), FRotator(Random.FRandRange(-6.0f, 6.0f), Random.FRandRange(-25.0f, 25.0f), 0), true);
            if (bCrags)
            {
                // The block stays, unseen, as something to ride into. Rock stands over it, and higher rock behind.
                Wall->SetVisibility(false);
                const FVector At = Wall->GetRelativeLocation() * FVector(1, 1, 0);
                Cliffs[Broken.RandRange(0, 1)].Add(FTransform(FRotator(Broken.FRandRange(-7.0f, 7.0f), Broken.FRandRange(0.0f, 360.0f), 0), At - FVector(0, 0, 90), FVector(1.55, 1.55, High / 480.0)));
                Cliffs[Broken.RandRange(0, 1)].Add(FTransform(FRotator(Broken.FRandRange(-7.0f, 7.0f), Broken.FRandRange(0.0f, 360.0f), 0),
                    At + FVector(Side * Broken.FRandRange(900.0f, 1700.0f), Broken.FRandRange(-400.0f, 400.0f), -120), FVector(2.3, 2.3, High / 480.0 * Broken.FRandRange(1.4f, 2.4f))));
            }
        }
    }
    TNWKArt::Scatter(*PassSet, PassSet->GetRootComponent(), TEXT("SM_CragA"), Cliffs[0], true);
    TNWKArt::Scatter(*PassSet, PassSet->GetRootComponent(), TEXT("SM_CragB"), Cliffs[1], true);
    From = PassSet->Mark();
    PassSet->Add(EShape::Cube, FVector(0, 300, 30), FVector(170, 130, 60), Rock, FRotator(0, 12, 0), true); // The flat rock.
    PassSet->Cover(From, TEXT("SM_RockA"), FVector(0, 300, 14), FRotator(0, 12, 0), FVector(1.0, 1.0, 0.86));
    for (int32 Pebble = 0; Pebble < 6; ++Pebble)
    {
        PassSet->Add(EShape::Sphere, FVector(-45 + 18 * Pebble, 290 + (Pebble % 2) * 24, 63), FVector(8, 8, 6), Pebble == 5 ? Iron : Paper);
    }
    Tree = NewSet(FPlaces::Pass + FVector(-520, FPlaces::TreeY, 0));
    Tree->Add(EShape::Cylinder, FVector(0, 0, 420), FVector(46, 46, 840), DarkWood);
    for (int32 Branch = 0; Branch < 7; ++Branch)
    {
        Tree->Add(EShape::Cylinder, FVector(FMath::Cos(Branch * 2.1) * 55, FMath::Sin(Branch * 2.1) * 55, 480 + 52 * Branch), FVector(12, 12, 190), DarkWood, FRotator(48, Branch * 120.0f, 0));
    }
    Tree->Cover(0, TEXT("SM_PineB"), FVector::ZeroVector, FRotator::ZeroRotator, FVector(0.9));

    Strongbox = NewSet(FPlaces::Pass);
    Strongbox->Add(EShape::Cube, FVector(0, 0, 18), FVector(62, 40, 36), Iron);
    Strongbox->Add(EShape::Cube, FVector(0, 0, 38), FVector(40, 24, 5), Paper);
    Strongbox->Cover(0, TEXT("SM_StrongboxOpen"));
    Strongbox->SetActorHiddenInGame(true);

    // ---- Horses, wagon, coach ----
    FActorSpawnParameters Always;
    Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    Horse = World->SpawnActor<ATNWKHorse>(FPlaces::MercyWagon + FVector(400, -300, 99), FRotator(0, 90, 0), Always);
    UTNWKGreyboxFigure* Body = NewObject<UTNWKGreyboxFigure>(Horse);
    Body->SetupAttachment(Horse->GetBodyPivot()); // Leans, rears and steps with the horse.
    Body->SetRelativeLocation(FVector(0, 0, -95));
    Body->RegisterComponent();
    Body->BuildHorse(FLinearColor(0.26f, 0.13f, 0.07f), TEXT("HorseBay"));
    // Riders attach to the horse's (empty) mesh; lift it so they sit on this back.
    Horse->GetMesh()->SetRelativeLocation(FVector(-8, 0, 62));

    Wagon = World->SpawnActor<ATNWKGreyboxWagon>(FPlaces::MercyWagon, FRotator(0, 90, 0));
    Wagon->Build(false);
    Coach = World->SpawnActor<ATNWKGreyboxWagon>(FPlaces::Pass + FVector(0, FPlaces::CoachStartY, 0), FRotator(0, -90, 0));
    Coach->Build(true);
}

ATNWKGreyboxSet* ATNWKOpeningDirector::MakeGround(FName Id, const FVector& Centre, double Length, int32 Seed, double HillsRadius)
{
    using namespace TNWKGreybox;
    ATNWKGreyboxSet* Set = NewSet(Centre);
    Set->SetFixed();
    UMaterialInterface* const Painted = TNWKArt::RoadsideGround(FMath::Abs(Centre.X - FPlaces::Road.X) < 9000.0 ? FPlaces::Road.X : 1.0e7);
    // A near floor to stand on, and a far one just under it, out to the hills.
    UStaticMeshComponent* const Near = Set->Add(EShape::Cube, FVector(0, Length * 0.5, -50), FVector(16000, Length + 14000.0, 100), Earth, FRotator::ZeroRotator, true);
    UStaticMeshComponent* const Far = Set->Add(EShape::Cube, FVector(0, Length * 0.5, -62), FVector(HillsRadius * 3.4, HillsRadius * 3.4 + Length, 100), Earth);
    if (Painted) { Near->SetMaterial(0, Painted); Far->SetMaterial(0, Painted); }
    if (Length > 0.0) { DressRoadside(*Set, Length, Seed); }
    AddHills(*Set, FVector2D(0, Length * 0.5), HillsRadius, Seed + 1);
    Things.Add(Id, Set);
    return Set;
}
