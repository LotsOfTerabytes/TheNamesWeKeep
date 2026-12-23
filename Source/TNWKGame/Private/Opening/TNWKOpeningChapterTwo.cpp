// Chapter Two: C2_01 to C2_05, one function per mission. How to write one: docs/MISSION_SCRIPTING.md. Lines come from
// docs/DIALOGUE_DRAFT.md by ID; stages, choices and dates come from the records (world-state/data). TEMP staging; captions,
// objectives and answers written here are new text for the writers.

#include "Opening/TNWKOpeningDirector.h"

#include "Atmosphere/TNWKAtmosphereTypes.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Cover/TNWKCoverSubsystem.h"
#include "Engine/StaticMesh.h"
#include "Horse/TNWKHorse.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Opening/TNWKArt.h"
#include "Opening/TNWKGreybox.h"
#include "Opening/TNWKOpeningBlaze.h"
#include "Opening/TNWKOpeningPlaces.h"
#include "Opening/TNWKOpeningSound.h"
#include "Opening/TNWKOpeningValley.h"
#include "Opening/TNWKSolid.h"
#include "Play/TNWKPlayHudSubsystem.h"
#include "Player/TNWKGameplayCameraComponent.h"
#include "Player/TNWKPlayerCharacter.h"
#include "Player/TNWKPlayerController.h"
#include "Script/TNWKMissionDirector.h"
#include "WorldState/StoryJournalState.h"
#include "WorldState/TNWKStorySubsystem.h"

#define LOCTEXT_NAMESPACE "TNWKOpeningC2"

using TNWKGreybox::EShape;

namespace
{
    // Two places of their own, and the clerk's room, which is nowhere near either.
    const FVector C2Row(300000, -200000, 0);
    const FVector C2Strawberry(300000, -290000, 0);
    const FVector C2Clerk(360000, -245000, 0);
    /** Inside Mercy's corral, by its gate. */
    const FVector C2Corral(-2700, -1650, 0);

    // The Lindqvist claim: the cabin stands at (31500, 35900), turned so that its door looks north-east.
    const FVector2D C2ClaimDoor(31585, 36169);
    const FVector2D C2ClaimOut(0.7071, 0.7071);
    const FVector2D C2ClaimAlong(-0.7071, 0.7071);
    const FVector2D C2ClaimShed(31146, 36338);
    /** The road out there, and round to the front of the cabin. */
    const FVector2D C2ClaimWay[] = { { 25800, 27930 }, { 30300, 33300 }, { 31500, 34450 }, { 32300, 35250 }, { 32420, 35800 }, { 32300, 36280 } };

    // The table in the reading room, by the side Amos sits on and the side he looks at.
    const FVector C2Across(-295, 1190, 0);
    const FVector C2TableEnd(-210, 1065, 0);

    FVector C2ClaimSpot(double Along, double Out)
    {
        const FVector2D At = C2ClaimDoor + C2ClaimAlong * Along + C2ClaimOut * Out;
        return FTNWKValleyShape::Get().On(At.X, At.Y);
    }

    /** A place on the claim's road, and which way it runs there. */
    FVector C2OnWay(double Along, float& OutYaw)
    {
        constexpr int32 Last = UE_ARRAY_COUNT(C2ClaimWay) - 1;
        for (int32 Index = 0; Index < Last; ++Index)
        {
            const double Length = FVector2D::Distance(C2ClaimWay[Index], C2ClaimWay[Index + 1]);
            if (Along > Length && Index + 1 < Last) { Along -= Length; continue; }
            const FVector2D Way = (C2ClaimWay[Index + 1] - C2ClaimWay[Index]) / Length;
            const FVector2D At = C2ClaimWay[Index] + Way * FMath::Min(Along, Length);
            OutYaw = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X)));
            return FTNWKValleyShape::Get().On(At.X, At.Y);
        }
        return FVector::ZeroVector;
    }

    double C2WayLength()
    {
        double Out = 0.0;
        for (int32 Index = 1; Index < UE_ARRAY_COUNT(C2ClaimWay); ++Index) { Out += FVector2D::Distance(C2ClaimWay[Index - 1], C2ClaimWay[Index]); }
        return Out;
    }

    /** Lamplight, paler than any fire. */
    UPointLightComponent* C2Lamp(ATNWKGreyboxSet& Set, const FVector& At, float Lumens, float Radius)
    {
        UPointLightComponent* Out = NewObject<UPointLightComponent>(&Set);
        Out->SetMobility(EComponentMobility::Movable);
        Out->SetupAttachment(Set.GetRootComponent());
        Out->SetRelativeLocation(At);
        Out->SetIntensityUnits(ELightUnits::Lumens);
        Out->SetIntensity(Lumens);
        Out->SetLightColor(FLinearColor(1.0f, 0.88f, 0.70f));
        Out->SetAttenuationRadius(Radius);
        Out->SetSourceRadius(10.0f);
        Out->SetCastShadows(false);
        Out->RegisterComponent();
        return Out;
    }

    /** A lantern that is lit: its glass, its cap and its light. */
    void C2Lantern(ATNWKGreyboxSet& Set, const FVector& At, float Lumens, float Radius)
    {
        using namespace TNWKGreybox;
        const int32 Before = Set.Mark();
        UStaticMeshComponent* Glass = Set.Add(EShape::Cylinder, At, FVector(13, 13, 19), Paper);
        Set.Add(EShape::Cone, At + FVector(0, 0, 14), FVector(22, 22, 10), Iron);
        if (UStaticMeshComponent* Lit = TNWKArt::Place(Set, Set.GetRootComponent(), TEXT("SM_Lantern"), At) ? Set.Cover(Before, TEXT("SM_LanternGlass"), At) : nullptr) { Glass = Lit; }
        Glass->SetMaterial(0, GlowMaterial(FLinearColor(1.0f, 0.86f, 0.62f), 1.0f));
        Glass->SetCastShadow(false);
        C2Lamp(Set, At + FVector(0, 0, -16), Lumens, Radius);
    }

    void C2Letters(ATNWKGreyboxSet& Set, const FText& Text, const FVector& At, const FRotator& Turn, float Size, const FColor& Ink = FColor(30, 22, 16))
    {
        UTextRenderComponent* Out = NewObject<UTextRenderComponent>(&Set);
        Out->SetupAttachment(Set.GetRootComponent());
        Out->SetText(Text);
        Out->SetHorizontalAlignment(EHTA_Center);
        Out->SetVerticalAlignment(EVRTA_TextCenter);
        Out->SetWorldSize(Size);
        Out->SetTextRenderColor(Ink);
        Out->SetRelativeLocationAndRotation(At, Turn);
        Out->RegisterComponent();
    }

    /** Smoke off a pot: cards that rise, spread and thin out, always square to the eye. No flame and no light. */
    void C2BuildSmoke(ATNWKGreyboxSet& Set, int32 Cards)
    {
        UMaterialInterface* const Smoke = TNWKArt::Material(TEXT("M_Smoke"));
        UStaticMesh* const Card = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
        for (int32 Index = 0; Index < Cards && Smoke && Card; ++Index)
        {
            UStaticMeshComponent* Part = Set.Add(EShape::Cube, FVector::ZeroVector, FVector(40), TNWKGreybox::Rock);
            Part->SetStaticMesh(Card);
            UMaterialInstanceDynamic* Own = UMaterialInstanceDynamic::Create(Smoke, &Set);
            Own->SetScalarParameterValue(TEXT("Own"), 0.41f * Index);
            Part->SetMaterial(0, Own);
            Part->SetCastShadow(false);
        }
    }

    void C2Drift(const ATNWKGreyboxSet& Set, const FVector& Eye, float Age, float Strength)
    {
        TInlineComponentArray<UStaticMeshComponent*> Parts(&Set);
        for (int32 Index = 0; Index < Parts.Num(); ++Index)
        {
            const float Done = FMath::Frac(Age / (3.2f + 0.35f * Index) + 0.618f * Index);
            const FVector At(16.0 * FMath::Sin(Index * 2.1 + Done * 1.7), 14.0 * FMath::Cos(Index * 1.3 + Done), 210.0 * Done * (0.5 + 0.5 * Strength));
            Parts[Index]->SetRelativeLocationAndRotation(At, FRotationMatrix::MakeFromZX(Eye - (Set.GetActorLocation() + At), FVector::UpVector).Rotator());
            Parts[Index]->SetRelativeScale3D(FVector(FMath::Lerp(0.35f, 1.5f, Done) * (0.55f + 0.6f * Strength)));
            if (UMaterialInstanceDynamic* Own = Cast<UMaterialInstanceDynamic>(Parts[Index]->GetMaterial(0)))
            {
                Own->SetScalarParameterValue(TEXT("Fade"), Strength * FMath::Sin(PI * Done) * 0.9f);
                Own->SetScalarParameterValue(TEXT("Lit"), 0.15f);
            }
        }
    }

    /** One cast, from the rod going back to the fish on the bank. */
    struct FC2Cast
    {
        enum class EPart : uint8 { Ready, Flying, Waiting, Biting, Landing, Landed };
        EPart Part = EPart::Ready;
        float For = 0.0f;
        float Bite = 5.0f;
        float Held = 0.0f;
        float Home = 0.0f;
        bool bWorking = false;
        FVector Bank = FVector::ZeroVector;
        FVector Spot = FVector::ZeroVector;
    };
}

void ATNWKOpeningDirector::ChapterTwoMissions(TArray<FStoryMission>& Out)
{
    FStoryMission& MC2_01 = Out.AddDefaulted_GetRef();
    MC2_01.Id = TEXT("C2_01");
    MC2_01.Build = &ATNWKOpeningDirector::BuildC2_01;
    MC2_01.Number = LOCTEXT("C2Number", "Chapter Two");
    MC2_01.Chapter = LOCTEXT("C2Title", "The People on the Paper");
    MC2_01.Title = LOCTEXT("C2_01Title", "Names in the Margin");
    MC2_01.When = LOCTEXT("C2_01When", "Below Riggs Station, June 1903");
    MC2_01.Giver = TEXT("nell");
    MC2_01.Ready = LOCTEXT("C2_01Ready", "I'll ride down there with you.");
    MC2_01.DayLine = LOCTEXT("C2_01Day", "Nell has found a name in the Black Creek file, and a street. Talk to her when you are ready to go");
    MC2_01.Notice = LOCTEXT("C2_01Notice", "This mission goes back, for a few seconds, to the fire of 1891. It is shown at night, without flashing light, and the people inside are heard, not seen.");

    FStoryMission& MC2_02 = Out.AddDefaulted_GetRef();
    MC2_02.Id = TEXT("C2_02");
    MC2_02.Build = &ATNWKOpeningDirector::BuildC2_02;
    MC2_02.Title = LOCTEXT("C2_02Title", "Paid in Full");
    MC2_02.When = LOCTEXT("C2_02When", "Mercy and the Lindqvist claim, June 1903");
    MC2_02.Giver = TEXT("tom");
    MC2_02.Ready = LOCTEXT("C2_02Ready", "Show me the stove.");
    MC2_02.DayLine = LOCTEXT("C2_02Day", "Tom has found a stove you once helped take from the Lindqvists. Talk to him about returning it");

    FStoryMission& MC2_03 = Out.AddDefaulted_GetRef();
    MC2_03.Id = TEXT("C2_03");
    MC2_03.Build = &ATNWKOpeningDirector::BuildC2_03;
    MC2_03.Title = LOCTEXT("C2_03Title", "A Borrowed Sunday");
    MC2_03.When = LOCTEXT("C2_03When", "Sunday Pool, June 1903. Nobody needs anything");
    MC2_03.Giver = TEXT("nell");
    MC2_03.Ready = LOCTEXT("C2_03Ready", "I'll get the rods.");
    MC2_03.DayLine = LOCTEXT("C2_03Day", "It is Sunday, and Nell wants to go fishing. Talk to her");

    FStoryMission& MC2_04 = Out.AddDefaulted_GetRef();
    MC2_04.Id = TEXT("C2_04");
    MC2_04.Build = &ATNWKOpeningDirector::BuildC2_04;
    MC2_04.Title = LOCTEXT("C2_04Title", "The Clerk's Copy");
    MC2_04.When = LOCTEXT("C2_04When", "Strawberry, June 1903");
    MC2_04.Giver = TEXT("nell");
    MC2_04.Ready = LOCTEXT("C2_04Ready", "Let's find your clerk.");
    MC2_04.DayLine = LOCTEXT("C2_04Day", "Nell has traced the clerk who kept the Black Creek books. Talk to her when you are ready to ride to Strawberry");

    FStoryMission& MC2_05 = Out.AddDefaulted_GetRef();
    MC2_05.Id = TEXT("C2_05");
    MC2_05.Build = &ATNWKOpeningDirector::BuildC2_05;
    MC2_05.Title = LOCTEXT("C2_05Title", "The Name He Signed");
    MC2_05.When = LOCTEXT("C2_05When", "Mercy, that evening");
    MC2_05.Giver = TEXT("nell");
    MC2_05.Ready = LOCTEXT("C2_05Ready", "I'll come in.");
    MC2_05.DayLine = LOCTEXT("C2_05Day", "Nell has read the roster. She wants you at the table tonight. Tell her when you will come in");
    MC2_05.Choices = { { TEXT("c2_05.manner"), TEXT("answer") } };
}

// ---------------------------------------------------------------------------------------------------------------
// Places, things and people

void ATNWKOpeningDirector::BuildSetsC2()
{
    using namespace TNWKGreybox;
    AddPerson(TEXT("bertha"), LOCTEXT("Bertha", "Bertha Kells"), FLinearColor(0.23f, 0.25f, 0.29f), false, true, 0.95f, TEXT("Bertha"));
    AddPerson(TEXT("washerwoman"), LOCTEXT("Washerwoman", "Washerwoman"), FLinearColor(0.33f, 0.30f, 0.25f), false, true, 0.96f, TEXT("WorkerWoman"));
    AddPerson(TEXT("old_hand"), LOCTEXT("OldHand", "Old man"), FLinearColor(0.22f, 0.21f, 0.19f), true, false, 0.96f, TEXT("Worker"));
    AddPerson(TEXT("greta"), LOCTEXT("Greta", "Greta Lindqvist"), FLinearColor(0.30f, 0.33f, 0.36f), false, true, 0.97f, TEXT("Greta"));
    AddPerson(TEXT("anders"), LOCTEXT("Anders", "Anders Lindqvist"), FLinearColor(0.27f, 0.24f, 0.18f), true, false, 1.02f, TEXT("Anders"));
    AddPerson(TEXT("moody"), LOCTEXT("Moody", "Ezra Moody"), FLinearColor(0.18f, 0.18f, 0.20f), false, false, 0.95f, TEXT("Moody"));
    AddPerson(TEXT("storekeeper"), LOCTEXT("Storekeeper", "Storekeeper"), FLinearColor(0.40f, 0.40f, 0.37f), false, false, 1.0f, TEXT("Clerk"));

    const auto Building = [](ATNWKGreyboxSet& Set, const TCHAR* Mesh, const FVector& At, float Yaw, const FVector& Size, const FLinearColor& Colour)
    {
        const int32 From = Set.Mark();
        Set.Add(EShape::Cube, At + FVector(0, 0, Size.Z * 0.5), Size, Colour, FRotator(0, Yaw, 0), true);
        Set.Cover(From, Mesh, At, FRotator(0, Yaw, 0));
    };
    const auto Piece = [](ATNWKGreyboxSet& Set, EShape Shape, const TCHAR* Mesh, const FVector& At, float Yaw, const FVector& Size, const FLinearColor& Colour, bool bSolid = false)
    {
        const int32 From = Set.Mark();
        Set.Add(Shape, At + FVector(0, 0, Size.Z * 0.5), Size, Colour, FRotator(0, Yaw, 0), bSolid);
        Set.Cover(From, Mesh, At, FRotator(0, Yaw, 0));
    };
    /** Two posts and a rope between them, along x. */
    const auto Rope = [](ATNWKGreyboxSet& Set, const FVector& At, float Yaw, double Length)
    {
        const FRotator Way(0, Yaw, 0);
        for (const double Side : { -0.5, 0.5 }) { Set.Add(EShape::Cylinder, At + Way.RotateVector(FVector(Side * Length, 0, 95)), FVector(9, 9, 190), DarkWood); }
        Set.Add(EShape::Cube, At + FVector(0, 0, 183), FVector(Length, 1.6, 1.6), Cloth, Way);
    };

    // ---- Cinder Row: a lane of company houses let to whoever is left ----
    MakeGround(TEXT("c2_row_ground"), C2Row, 3000.0, 71);
    ATNWKGreyboxSet* Row = NewSet(C2Row);
    Row->SetFixed();
    for (const double Y : { 3350.0, 4080.0, 4810.0 })
    {
        Building(*Row, TEXT("SM_WorkerHouse"), FVector(-790, Y, 0), 90.0f, FVector(500, 420, 380), Wood);
        if (Y < 4500.0) { Building(*Row, TEXT("SM_WorkerHouse"), FVector(790, Y, 0), -90.0f, FVector(500, 420, 380), PaleWood * 0.8f); }
    }
    Building(*Row, TEXT("SM_WorkerHouse"), FVector(-180, 5680, 0), 0.0f, FVector(500, 420, 380), PaleWood * 0.8f); // Bertha's.
    Building(*Row, TEXT("SM_TrackShed"), FVector(960, 5180, 0), -90.0f, FVector(500, 400, 320), DarkWood * 1.6f); // The wash-house.
    const auto Washing = [&Rope, Row](const FVector& At, float Yaw, int32 Kind)
    {
        const int32 From = Row->Mark();
        Rope(*Row, At, Yaw, 400.0);
        const FRotator Way(0, Yaw, 0);
        const FLinearColor Cloths[] = { Paper, Cloth, Paper * 0.8f, Cloth * 0.7f };
        for (int32 Each = 0; Each < 4; ++Each)
        {
            const double High = 78.0 + 17.0 * ((Each * 5 + Kind) % 4);
            Row->Add(EShape::Cube, At + Way.RotateVector(FVector(-140.0 + 94.0 * Each, 0, 181.0 - High * 0.5)), FVector(66.0 + 7.0 * ((Each + Kind) % 3), 1.5, High), Cloths[(Each + Kind) % 4], Way);
        }
        Row->Cover(From, TEXT("SM_WashLine"), At, Way);
    };
    Washing(FVector(-470, 3230, 0), 90.0f, 0);
    Washing(FVector(-480, 4320, 0), 90.0f, 1);
    Washing(FVector(480, 3820, 0), 90.0f, 2);
    Washing(FVector(700, 6240, 0), 12.0f, 3);
    Rope(*Row, FVector(620, 5800, 0), 0.0f, 470.0); // The line that is still empty.
    Piece(*Row, EShape::Cube, TEXT("SM_Bench"), FVector(470, 3260, 0), -90.0f, FVector(180, 40, 46), Wood);
    Piece(*Row, EShape::Cube, TEXT("SM_OfficeTable"), FVector(200, 4980, 0), 0.0f, FVector(120, 65, 76), Wood, true);
    Piece(*Row, EShape::Cube, TEXT("SM_ChairPlain"), FVector(200, 5055, 0), 0.0f, FVector(45, 45, 46), Wood);
    Piece(*Row, EShape::Cube, TEXT("SM_Crate"), FVector(-190, 4980, 0), 8.0f, FVector(62, 47, 41), Wood);
    Piece(*Row, EShape::Cylinder, TEXT("SM_Washtub"), FVector(-300, 5010, 0), 30.0f, FVector(60, 60, 30), Iron * 2.0f);
    Piece(*Row, EShape::Cylinder, TEXT("SM_Barrel"), FVector(700, 5420, 0), 0.0f, FVector(60, 60, 90), DarkWood, true);
    Piece(*Row, EShape::Cylinder, TEXT("SM_Bucket"), FVector(-110, 5040, 0), 0.0f, FVector(30, 30, 32), Iron * 2.0f);
    Piece(*Row, EShape::Cube, TEXT("SM_WoodStack"), FVector(-560, 5400, 0), 90.0f, FVector(160, 50, 90), DarkWood);
    MakeThing(TEXT("c2_tub"), C2Row + FVector(-190, 4980, 41), 0.0f, EShape::Cylinder, FVector(60, 60, 30), Iron * 2.0f, TEXT("SM_Washtub"));
    for (const TCHAR* Sheet_ : { TEXT("c2_sheet_a"), TEXT("c2_sheet_b") })
    {
        MakeThing(Sheet_, C2Row, 0.0f, EShape::Cube, FVector(168, 1.5, 128), Paper, TEXT("SM_SheetHung"));
        ShowThing(Sheet_, false);
    }

    // ---- The corral by night: a lantern on its gatepost ----
    ATNWKGreyboxSet* Gate = NewSet(FVector(-2980, -1225, 0));
    C2Lantern(*Gate, FVector(0, -14, 118), 15.0f, 1300.0f);
    Things.Add(TEXT("c2_gate_lamp"), Gate);

    // ---- What was taken from the Lindqvists, and what it costs ----
    MakeThing(TEXT("c2_stove"), FVector::ZeroVector, 0.0f, EShape::Cube, FVector(70, 60, 90), Iron, TEXT("SM_Stove"));
    MakeThing(TEXT("c2_tools"), FVector::ZeroVector, 0.0f, EShape::Cube, FVector(110, 80, 60), Wood, TEXT("SM_CargoTools"));
    ATNWKGreyboxSet* Plough = NewSet(FVector::ZeroVector);
    Plough->Add(EShape::Cube, FVector(0, 0, 34), FVector(150, 9, 11), Wood);
    for (const double Side : { -1.0, 1.0 }) { Plough->Add(EShape::Cube, FVector(-92, Side * 16, 58), FVector(96, 6, 6), Wood, FRotator(-34, Side * 12, 0)); }
    Plough->Add(EShape::Cube, FVector(14, 6, 15), FVector(46, 5, 30), Iron * 2.0f, FRotator(0, 24, 18));
    Plough->Add(EShape::Cylinder, FVector(78, 0, 14), FVector(28, 28, 5), Iron, FRotator(0, 0, 90));
    Plough->Cover(0, TEXT("SM_Plough"));
    Things.Add(TEXT("c2_plough"), Plough);
    MakeThing(TEXT("c2_box"), FVector::ZeroVector, 0.0f, EShape::Cube, FVector(62, 47, 41), Wood, TEXT("SM_Crate"));
    ATNWKGreyboxSet* Jar = NewSet(FVector::ZeroVector);
    Jar->Add(EShape::Cylinder, FVector(0, 0, 13), FVector(18, 18, 26), FLinearColor(0.30f, 0.38f, 0.36f));
    Jar->Add(EShape::Cylinder, FVector(0, 0, 27), FVector(15, 15, 3), Iron * 2.0f);
    Jar->Cover(0, TEXT("SM_FundJar"));
    Things.Add(TEXT("c2_jar"), Jar);
    MakeThing(TEXT("c2_money"), FVector::ZeroVector, 0.0f, EShape::Cube, FVector(17, 8, 3), Scrub * 1.6f, nullptr);
    {
        // The claim's own shed, and a pipe and a pot for the stove once it is home.
        const FTNWKValleyShape& Land = FTNWKValleyShape::Get();
        ATNWKGreyboxSet* Shed = NewSet(Land.On(C2ClaimShed.X, C2ClaimShed.Y, -10.0), 135.0f);
        Shed->SetFixed();
        const int32 From = Shed->Mark();
        Shed->Add(EShape::Cube, FVector(0, 0, 95), FVector(300, 230, 190), Wood, FRotator::ZeroRotator, true);
        if (Shed->Cover(From, TEXT("SM_TrackShed"), FVector::ZeroVector, FRotator::ZeroRotator, FVector(0.62, 0.62, 0.72)) == nullptr)
        {
            Shed->Add(EShape::Cube, FVector(0, -10, 206), FVector(340, 280, 12), DarkWood, FRotator(0, 0, -8));
            Shed->Add(EShape::Cube, FVector(0, -116, 85), FVector(120, 4, 168), DarkWood * 0.5f);
        }
        ATNWKGreyboxSet* Cooking = NewSet(C2ClaimSpot(-165, 62), 315.0f);
        int32 Before = Cooking->Mark();
        Cooking->Add(EShape::Cylinder, FVector(15, 0, 170), FVector(14, 14, 160), Iron);
        Cooking->Cover(Before, TEXT("SM_StovePipe"), FVector(15, 0, 90), FRotator::ZeroRotator, FVector(1, 1, 0.42));
        Before = Cooking->Mark();
        Cooking->Add(EShape::Cylinder, FVector(-12, 6, 101), FVector(24, 24, 20), Iron);
        Cooking->Cover(Before, TEXT("SM_StewPot"), FVector(-12, 6, 92), FRotator::ZeroRotator, FVector(0.8));
        Things.Add(TEXT("c2_cooking"), Cooking);
    }

    // ---- Sunday: rods, a creel, three pots and a pack of cards ----
    for (const TCHAR* Rod : { TEXT("c2_rod"), TEXT("c2_rod_nell") })
    {
        // Along +x from the grip, so that it can be pointed.
        ATNWKGreyboxSet* One = NewSet(FVector::ZeroVector);
        One->Add(EShape::Cube, FVector(60, 0, 0), FVector(150, 2.4, 2.4), Wood);
        One->Add(EShape::Cube, FVector(190, 0, 0), FVector(130, 1.3, 1.3), PaleWood);
        One->Add(EShape::Cylinder, FVector(-6, 0, -4), FVector(7, 7, 4), Iron, FRotator(0, 0, 90));
        One->Cover(0, TEXT("SM_FishingRod"));
        Things.Add(Rod, One);
        MakeThing(FName(FString(Rod) + TEXT("_line")), FVector::ZeroVector, 0.0f, EShape::Cube, FVector(100, 0.7, 0.7), Paper, nullptr);
        MakeThing(FName(FString(Rod) + TEXT("_float")), FVector::ZeroVector, 0.0f, EShape::Sphere, FVector(13, 13, 15), FLinearColor(0.62f, 0.10f, 0.10f), nullptr);
    }
    MakeThing(TEXT("c2_creel"), FVector::ZeroVector, 0.0f, EShape::Cube, FVector(38, 26, 26), PaleWood, TEXT("SM_Creel"));
    for (const TCHAR* Stump : { TEXT("c2_stump_a"), TEXT("c2_stump_b") }) { MakeThing(Stump, FVector::ZeroVector, 40.0f, EShape::Cylinder, FVector(38, 38, 40), DarkWood, TEXT("SM_LogSeat")); }
    for (const TCHAR* Fish : { TEXT("c2_fish"), TEXT("c2_fish_nell") })
    {
        const double Big = Fish == FString(TEXT("c2_fish")) ? 0.46 : 0.27;
        ATNWKGreyboxSet* One = NewSet(FVector::ZeroVector);
        One->Add(EShape::Sphere, FVector(0, 0, 6), FVector(70, 13, 20) * Big, FLinearColor(0.30f, 0.33f, 0.30f));
        One->Cover(0, TEXT("SM_Fish_Body"), FVector::ZeroVector, FRotator(0, 0, 82), FVector(Big));
        TNWKArt::Place(*One, One->GetRootComponent(), TEXT("SM_Fish_Tail"), FVector(-28.0 * Big, 0, 0), FRotator(0, 0, 82), FVector(Big));
        Things.Add(Fish, One);
    }
    for (const TCHAR* Pot : { TEXT("c2_pot_nell"), TEXT("c2_pot_silas"), TEXT("c2_pot_tom") }) { MakeThing(Pot, FVector::ZeroVector, 0.0f, EShape::Cylinder, FVector(32, 32, 28), Iron, TEXT("SM_StewPot")); }
    MakeThing(TEXT("c2_tin_a"), FVector::ZeroVector, 0.0f, EShape::Cylinder, FVector(12, 12, 16), Iron * 3.0f, nullptr);
    MakeThing(TEXT("c2_tin_b"), FVector::ZeroVector, 30.0f, EShape::Cylinder, FVector(12, 12, 16), Iron * 2.4f, nullptr);
    MakeThing(TEXT("c2_pan"), FVector::ZeroVector, 0.0f, EShape::Cylinder, FVector(34, 34, 6), Iron, TEXT("SM_FryingPan"));
    MakeThing(TEXT("c2_step"), FVector(0, 842, 0), 0.0f, EShape::Cube, FVector(150, 42, 26), PaleWood, TEXT("SM_DoorStep"));
    MakeThing(TEXT("c2_wash"), FVector::ZeroVector, 0.0f, EShape::Cylinder, FVector(60, 60, 30), Iron * 2.0f, TEXT("SM_Washtub"));
    ATNWKGreyboxSet* Smoke = NewSet(FVector::ZeroVector);
    C2BuildSmoke(*Smoke, 9);
    Things.Add(TEXT("c2_smoke"), Smoke);

    ATNWKGreyboxSet* Seats = NewSet(FTNWKOpeningPlaces::TableHome); // Three places, for a talk; the others for an evening.
    ATNWKGreyboxSet* More = NewSet(FTNWKOpeningPlaces::TableHome);
    const auto Stool = [&Piece](ATNWKGreyboxSet& Set, const FVector& At) { Piece(Set, EShape::Cylinder, TEXT("SM_Stool"), At - FTNWKOpeningPlaces::TableHome, static_cast<float>(At.X + At.Y), FVector(34, 34, 42), DarkWood); };
    for (const FVector& At : { FTNWKOpeningPlaces::AmosSeat, C2Across, C2TableEnd }) { Stool(*Seats, At); }
    for (const FVector& At : { FVector(-125, 1255, 0), FVector(-295, 1125, 0), FVector(-295, 1255, 0), FVector(-210, 1315, 0) }) { Stool(*More, At); }
    for (const FVector& At : { FVector(20, 22, 75.5), FVector(-18, -20, 75.5), FVector(24, -78, 75.5) }) { Piece(*Seats, EShape::Cylinder, TEXT("SM_Cup"), At, static_cast<float>(At.Y * 3), FVector(7, 7, 9), Iron); }
    Things.Add(TEXT("c2_seats"), Seats);
    Things.Add(TEXT("c2_seats_more"), More);
    ATNWKGreyboxSet* Cards = NewSet(FTNWKOpeningPlaces::TableHome + FVector(0, 0, 75.8));
    for (int32 Each = 0; Each < 5; ++Each) { Cards->Add(EShape::Cube, FVector(24 - 1.5 * Each, -13 + 7 * Each, 0.25 + 0.12 * Each), FVector(9, 6.2, 0.2), Paper, FRotator(0, -14 + 7 * Each, 0)); }
    Cards->Cover(0, TEXT("SM_Cards"));
    for (int32 Each = 0; Each < 9; ++Each) { Cards->Add(EShape::Cube, FVector(-30 + (Each % 3) * 2, -8 + 2.6 * Each, 0.4), FVector(5, 0.5, 0.5), PaleWood, FRotator(0, Each * 37, 0)); }
    Things.Add(TEXT("c2_cards"), Cards);
    MakeThing(TEXT("c2_coat"), FVector::ZeroVector, 90.0f, EShape::Cube, FVector(48, 34, 9), FLinearColor(0.47f, 0.40f, 0.27f), TEXT("SM_WorkCoat"));
    MakeThing(TEXT("c2_coat_hung"), FVector(-392, 1040, 62), 90.0f, EShape::Cube, FVector(46, 10, 104), FLinearColor(0.47f, 0.40f, 0.27f), TEXT("SM_WorkCoatHung"));
    MakeThing(TEXT("c2_bedding"), FVector(-330, 1395, 1), 90.0f, EShape::Cube, FVector(80, 190, 14), Cloth, TEXT("SM_Bedroll"));

    // ---- Strawberry: one street, after dark ----
    MakeGround(TEXT("c2_strawberry_ground"), C2Strawberry, 2600.0, 81);
    ATNWKGreyboxSet* Street = NewSet(C2Strawberry);
    Street->SetFixed();
    int32 Next = 0;
    for (const double Y : { 2700.0, 3560.0, 4420.0 })
    {
        for (const double Side : { -1.0, 1.0 })
        {
            Building(*Street, Next++ % 2 ? TEXT("SM_SeatShopA") : TEXT("SM_SeatShopB"), FVector(Side * 900, Y, 0), Side < 0 ? 90.0f : -90.0f, FVector(700, 600, 520), Next % 2 ? PaleWood : Wood);
        }
    }
    Building(*Street, TEXT("SM_CompanyHouse"), FVector(80, 5750, 0), 90.0f, FVector(560, 560, 420), PaleWood);
    for (const double Side : { -1.0, 1.0 })
    {
        for (double Y = 2700.0; Y < 4700.0; Y += 800.0)
        {
            const int32 From = Street->Mark();
            Street->Add(EShape::Cube, FVector(Side * 480, Y, 11), FVector(800, 220, 22), PaleWood, FRotator(0, 90, 0), true);
            Street->Cover(From, TEXT("SM_Boardwalk"), FVector(Side * 480, Y, 0), FRotator(0, 90, 0));
        }
    }
    Piece(*Street, EShape::Cube, TEXT("SM_HitchingRail"), FVector(330, 2560, 0), 90.0f, FVector(200, 10, 100), Wood);
    for (const FVector& Post : { FVector(-345, 2950, 0), FVector(345, 3760, 0), FVector(-345, 4500, 0) })
    {
        const bool bRight = Post.X > 0.0;
        Piece(*Street, EShape::Cylinder, TEXT("SM_LampPost"), Post, bRight ? 180.0f : 0.0f, FVector(11, 11, 236), DarkWood, true);
        C2Lantern(*Street, Post + FVector(bRight ? -32 : 32, 0, 204), 24.0f, 1700.0f);
    }
    C2Lantern(*Street, FVector(-560, 3560, 236), 12.0f, 1200.0f); // By the shop with a clerk over it.
    ATNWKGreyboxSet* Notice = NewSet(C2Strawberry + FVector(-300, 3130, 0), 25.0f);
    Notice->Add(EShape::Cube, FVector(0, 0, 80), FVector(10, 10, 160), DarkWood, FRotator::ZeroRotator, true);
    Notice->Add(EShape::Cube, FVector(0, -6, 140), FVector(70, 3, 56), PaleWood);
    Notice->Add(EShape::Cube, FVector(0, -8, 140), FVector(38, 1, 46), Paper);
    C2Letters(*Notice, LOCTEXT("FreightTitle", "FREIGHT TONIGHT"), FVector(0, -9, 156), FRotator(0, -90, 0), 4.6f);
    C2Letters(*Notice, LOCTEXT("FreightLine", "Records, one load\nE. Moody to Meridian"), FVector(0, -9, 139), FRotator(0, -90, 0), 3.4f);
    // The sash at the back of the shop.
    Piece(*Street, EShape::Cube, TEXT("SM_WindowSash"), FVector(-1216, 3560, 96), 90.0f, FVector(100, 8, 100), Iron);
    Piece(*Street, EShape::Cube, TEXT("SM_Crate"), FVector(-1262, 3560, 0), 90.0f, FVector(62, 47, 41), Wood);

    // ---- Moody's room: letter-books to the ceiling ----
    ATNWKGreyboxSet* Office = MakeRoom(TEXT("c2_clerk_room"), C2Clerk, FVector(460, 400, 260), TEXT("SM_ClerkRoom"), true);
    Piece(*Office, EShape::Cube, TEXT("SM_OfficeTable"), FVector(20, 70, 0), 0.0f, FVector(120, 65, 76), Wood, true);
    Piece(*Office, EShape::Cube, TEXT("SM_ChairPlain"), FVector(20, 142, 0), 0.0f, FVector(45, 45, 46), Wood);
    Piece(*Office, EShape::Cube, TEXT("SM_WindowSash"), FVector(222, 60, 96), -90.0f, FVector(100, 6, 100), Iron);
    C2Lantern(*Office, FVector(62, 78, 97), 5.0f, 500.0f);
    FRandomStream Shelves(1891);
    const auto Books = [&](const FVector& At, float Yaw, int32 High)
    {
        // Stacks of letter-books: bound backs in dull cloth, none of them quite straight.
        const FLinearColor Backs[] = { FLinearColor(0.20f, 0.07f, 0.06f), FLinearColor(0.08f, 0.12f, 0.10f), FLinearColor(0.16f, 0.12f, 0.08f), FLinearColor(0.09f, 0.10f, 0.14f) };
        for (int32 Book = 0; Book < High; ++Book)
        {
            Office->Add(EShape::Cube, At + FVector(0, 0, 5.5 + 11.0 * Book), FVector(30, 40, 10), Backs[Shelves.RandRange(0, 3)], FRotator(0, Yaw + Shelves.FRandRange(-7.0f, 7.0f), 0));
        }
    };
    for (const FVector& Stack : { FVector(-205, -120, 0), FVector(-205, -72, 0), FVector(-205, 108, 0), FVector(-205, 156, 0) }) { Books(Stack, 0.0f, Shelves.RandRange(13, 19)); }
    for (const FVector& Stack : { FVector(-120, 178, 0), FVector(-74, 178, 0), FVector(112, 178, 0), FVector(158, 178, 0) }) { Books(Stack, 90.0f, Shelves.RandRange(12, 19)); }
    Books(FVector(205, -60, 0), 0.0f, 9);
    // The copying press: a plate, a wheel and a bar across it.
    const int32 Pressed = Office->Mark();
    Office->Add(EShape::Cube, FVector(-24, 70, 79), FVector(34, 28, 6), Iron);
    Office->Add(EShape::Cube, FVector(-24, 70, 92), FVector(6, 26, 22), Iron);
    Office->Add(EShape::Cylinder, FVector(-24, 70, 106), FVector(30, 30, 3), Iron * 1.6f);
    Office->Cover(Pressed, TEXT("SM_CopyPress"), FVector(-24, 70, 76));

    ATNWKGreyboxSet* Roster = NewSet(FVector::ZeroVector);
    Roster->Add(EShape::Cube, FVector(0, 0, 0.3), FVector(32, 42, 0.6), Paper);
    for (int32 Line = 0; Line < 7; ++Line) { Roster->Add(EShape::Cube, FVector(0, -10 + 4.4 * Line, 0.65), FVector(28, 0.25, 0.1), Iron); }
    C2Letters(*Roster, LOCTEXT("RosterTitle", "DUTY ROSTER"), FVector(0, -16, 0.9), FRotator(90, 90, 0), 4.0f);
    C2Letters(*Roster, LOCTEXT("RosterLine", "East door      A. Rook"), FVector(0, 1.4, 0.9), FRotator(90, 90, 0), 2.8f);
    Things.Add(TEXT("c2_roster"), Roster);
    MakeThing(TEXT("c2_copies"), FVector::ZeroVector, 0.0f, EShape::Cube, FVector(34, 26, 8), FLinearColor(0.10f, 0.15f, 0.24f), TEXT("SM_PaperBundle"));
    MakeWagon(TEXT("c2_records"), C2Strawberry + FVector(0, 1600, 0), -90.0f);
    const TCHAR* const Boxes[] = { TEXT("c2_records_a"), TEXT("c2_records_b"), TEXT("c2_records_c") };
    for (int32 Each = 0; Each < 3; ++Each)
    {
        ATNWKGreyboxSet* Box = MakeThing(Boxes[Each], FVector::ZeroVector, 0.0f, EShape::Cube, FVector(45, 35, 30), PaleWood, TEXT("SM_RecordBox"));
        Box->AttachToActor(OtherWagon(TEXT("c2_records")), FAttachmentTransformRules::KeepWorldTransform);
        Box->SetActorRelativeLocation(FVector(Each == 1 ? -118 : -112, -50.0 + 50.0 * Each, 86));
        Box->SetActorRelativeRotation(FRotator(0, 90 + 6 * Each, 0));
    }

    // ---- After: a name by a door across the yard ----
    ATNWKGreyboxSet* Board = NewSet(FVector(1108, 905, 168));
    Board->Add(EShape::Cube, FVector::ZeroVector, FVector(3, 74, 24), PaleWood);
    C2Letters(*Board, LOCTEXT("DuarteBoard", "N. DUARTE"), FVector(-2.2, 0, 0), FRotator(0, 180, 0), 13.0f);
    Things.Add(TEXT("c2_board"), Board);
}

/** Chapter Two's things as the story has left them. */
void ATNWKOpeningDirector::DressC2()
{
    if (!Things.Contains(TEXT("c2_board"))) { return; }
    static const TCHAR* const Away[] = { TEXT("c2_sheet_a"), TEXT("c2_sheet_b"), TEXT("c2_gate_lamp"), TEXT("c2_stove"), TEXT("c2_tools"), TEXT("c2_plough"), TEXT("c2_box"), TEXT("c2_jar"), TEXT("c2_money"),
        TEXT("c2_rod"), TEXT("c2_rod_line"), TEXT("c2_rod_float"), TEXT("c2_rod_nell"), TEXT("c2_rod_nell_line"), TEXT("c2_rod_nell_float"), TEXT("c2_creel"), TEXT("c2_stump_a"), TEXT("c2_stump_b"),
        TEXT("c2_fish"), TEXT("c2_fish_nell"), TEXT("c2_pot_nell"), TEXT("c2_pot_silas"), TEXT("c2_pot_tom"), TEXT("c2_tin_a"), TEXT("c2_tin_b"), TEXT("c2_wash"), TEXT("c2_pan"), TEXT("c2_step"), TEXT("c2_smoke"),
        TEXT("c2_seats"), TEXT("c2_seats_more"), TEXT("c2_cards"), TEXT("c2_coat"), TEXT("c2_roster"), TEXT("c2_copies") };
    for (const TCHAR* Each : Away)
    {
        Thing(Each)->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
        ShowThing(Each, false);
    }
    const bool bReturned = IsDone(TEXT("C2_02"));
    if (bReturned) { PlaceThing(TEXT("c2_stove"), C2ClaimSpot(-165, 62), 315.0f); } // In use, out of the heat of the house.
    ShowThing(TEXT("c2_cooking"), bReturned);
    const bool bLeft = IsDone(TEXT("C2_05"));
    Thing(TEXT("c2_bedding"))->SetActorScale3D(FVector::OneVector);
    PlaceThing(TEXT("c2_bedding"), FVector(-330, 1395, 1), 90.0f);
    ShowThing(TEXT("c2_bedding"), !bLeft); // Nell sleeps here until then.
    ShowThing(TEXT("c2_board"), bLeft);
    ShowThing(TEXT("c2_coat_hung"), bLeft && !IsEpilogue()); // Nobody wears it now.
}

// ---------------------------------------------------------------------------------------------------------------
// C2_01 Names in the Margin

void ATNWKOpeningDirector::BuildC2_01(FName Stage)
{
    const FVector Row = C2Row;
    ATNWKGreyboxPerson* Nell = Person(TEXT("nell"));
    ATNWKGreyboxPerson* Bertha = Person(TEXT("bertha"));
    const FVector SheetA = Row + FVector(520, 5800, 54);
    const FVector SheetB = Row + FVector(712, 5800, 54);
    const auto Lane = [this, Row]()
    {
        ShowPerson(TEXT("washerwoman"), Row + FVector(-330, 3330, 0), -40.0f);
        ShowPerson(TEXT("old_hand"), Row + FVector(455, 3260, 0), 180.0f)->Sit(Row + FVector(455, 3260, 0), 180.0f);
        ShowPerson(TEXT("bertha"), Row + FVector(-190, 5060, 0), -90.0f);
        PlaceThing(TEXT("c2_tub"), Row + FVector(-190, 4980, 41));
        PlaceHorse(Row + FVector(150, 2500, 0), 90.0f);
    };

    if (Stage == TEXT("visit"))
    {
        StageMercy(true, true);
        SetTime(15, 10);
        Lane();
        PlacePlayer(Row + FVector(80, -5900, 0), 90.0f);
        PlaceHorse(Row + FVector(230, -5650, 0), 90.0f);
        ShowPerson(TEXT("nell"), Row + FVector(-190, -5350, 0), 90.0f)->SetOnHorse(true);
        Add(MountUp(LOCTEXT("MountRow", "Mount up. Nell knows the way")));
        Add(Do([this, Nell, Row]()
        {
            Escort = [this, Nell, Row](float)
            {
                const FVector Want(Row.X - 210.0, FMath::Min(PlayerLocation().Y + 190.0, Row.Y + 2760.0), 0);
                const double Behind = Want.Y - Nell->GetActorLocation().Y;
                if (Behind > 90.0) { Nell->WalkTo(Want, static_cast<float>(FMath::Clamp(Behind * 0.9, 170.0, 1100.0))); }
            };
        }));
        Add(RideTo(LOCTEXT("RideRow", "Ride with Nell to Cinder Row, where the Black Creek people went"), Row + FVector(120, 2560, 0), 380.0f,
            { TEXT("c2_01_nell_0010"), TEXT("c2_01_amos_0010"), TEXT("c2_01_nell_0020"), TEXT("c2_01_amos_0020"), TEXT("c2_01_nell_0030"), TEXT("c2_01_amos_0030"), TEXT("c2_01_nell_0040") }));
        Add(GetDown(LOCTEXT("DownRow", "Get down at the end of the row")));
        Add(Do([this, Nell, Row]()
        {
            Escort = nullptr;
            Nell->SetOnHorse(false);
            Nell->WalkTo(Row + FVector(-150, 3170, 0), 175.0f);
        }));
        FTNWKOpeningTarget Woman;
        Woman.Location = Row + FVector(-330, 3330, 110);
        Woman.Verb = LOCTEXT("AskWoman", "Ask for the Black Creek people");
        Woman.Range = 230.0f;
        FTNWKOpeningTarget Man = Woman;
        Man.Location = Row + FVector(455, 3260, 100);
        Man.Verb = LOCTEXT("AskMan", "Ask the old man about Black Creek");
        const auto Asked = [this, Row]()
        {
            Add(Say({ TEXT("c2_01_washerwoman_0010"), TEXT("c2_01_nell_0050"), TEXT("c2_01_washerwoman_0020") }));
        };
        Add(UseOneOf(LOCTEXT("AskRow", "Ask along the row for anybody who lived at Black Creek"), { Woman, Man }, [this, Woman, Row, Asked](int32 Option)
        {
            if (Option == 1)
            {
                Add(Do([this, Row]()
                {
                    ATNWKGreyboxPerson* Old = Person(TEXT("old_hand"));
                    Old->LookAt(nullptr);
                    Old->WalkTo(Row + FVector(555, 3450, 0), 105.0f);
                    Caption(LOCTEXT("OldMan", "[At \"Black Creek\" the old man gets up, goes in, and shuts his door.]"), 5.0f);
                }));
                Add(Wait(4.6f));
                Add(Do([this]() { Person(TEXT("old_hand"))->SetActorHiddenInGame(true); }));
                Add(Use(LOCTEXT("AskWomanNow", "Ask the woman at the washing line"), Woman.Location, Woman.Verb, 0.0f, Woman.Range));
            }
            Asked();
            Add(Do([this, Row]() { Person(TEXT("nell"))->WalkTo(Row + FVector(70, 4850, 0), 165.0f); }));
            Add(RideTo(LOCTEXT("EndOfRow", "Go with Nell to the last house in the row"), Row + FVector(-120, 4760, 0), 190.0f, { TEXT("c2_01_nell_0060"), TEXT("c2_01_amos_0040") }));
            Add(WaitFor(TEXT("nell"), Row + FVector(70, 4850, 0), 165.0f, 7.0f));
            Add(Do([this]() { for (const TCHAR* Who : { TEXT("bertha"), TEXT("nell") }) { Person(Who)->LookAt(Player()); } }));
            Add(TurnToPerson(TEXT("bertha")));
            Add(Say({ TEXT("c2_01_nell_0070"), TEXT("c2_01_bertha_0010"), TEXT("c2_01_nell_0080"), TEXT("c2_01_bertha_0020") }));
            Add(Wait(1.4f)); // She looks at him a beat longer than anybody has.
            Add(Say({ TEXT("c2_01_amos_0050"), TEXT("c2_01_nell_0090"), TEXT("c2_01_bertha_0030") }));
        }));
    }
    else if (Stage == TEXT("bertha"))
    {
        if (CoverApi->IsCovered())
        {
            StageMercy(true, true);
            SetTime(15, 30);
            Lane();
            Person(TEXT("old_hand"))->SetActorHiddenInGame(true);
            PlacePlayer(Row + FVector(-120, 4760, 0), 100.0f);
            ShowPerson(TEXT("nell"), Row + FVector(70, 4850, 0), 90.0f);
        }
        const FVector Line = Row + FVector(500, 5690, 0);
        Add(Do([Nell, Row]() { Nell->WalkTo(Row + FVector(110, 5050, 0), 150.0f); }));
        Add(Say({ TEXT("c2_01_bertha_0040") }));
        const FText Carry = LOCTEXT("CarryTub", "Carry Bertha's washing round to the empty line");
        Add(Use(Carry, Row + FVector(-190, 4980, 75), LOCTEXT("TakeWash", "Take the tub"), 0.0f, 190.0f));
        Add(TakeUp(Thing(TEXT("c2_tub")), FVector(44, 0, -8)));
        Add(Do([this, Nell, Bertha, Row]()
        {
            Nell->LookAt(nullptr);
            Nell->Sit(Row + FVector(200, 5055, 0), -90.0f);
            Bertha->LookAt(nullptr);
            Bertha->WalkTo(Row + FVector(870, 5830, 0), 190.0f);
            Caption(LOCTEXT("NellWrites", "[Nell writes the names down. She doesn't look up.]"), 4.5f);
        }));
        Add(Use(FText(), Line + FVector(-20, 0, 60), LOCTEXT("SetTub", "Set it down"), 0.0f, 170.0f));
        Add(PutDown(Thing(TEXT("c2_tub")), nullptr, Row + FVector(400, 5760, 0)));
        Add(Until(FText(), [Bertha, Waited = MakeShared<float>(0.0f)](float DeltaSeconds) { return !Bertha->IsWalking() || (*Waited += DeltaSeconds) > 9.0f; }));
        Add(Do([this, Bertha]() { Bertha->LookAt(Player()); }));
        Add(TurnToPerson(TEXT("bertha")));
        Add(Say({ TEXT("c2_01_bertha_0050"), TEXT("c2_01_amos_0060"), TEXT("c2_01_bertha_0060") }));
        Add(Wait(2.6f));
        const auto Hang = [this](const TCHAR* Which, const FVector& At)
        {
            Add(Do([this, Which, At]()
            {
                PlaceThing(Which, At);
                Sound->PlayAt(ETNWKSynthSound::Paper, At + FVector(0, 0, 60), 0.4f, 0.6f);
            }));
        };
        Add(Use(LOCTEXT("HangOne", "Hang up the washing"), SheetA + FVector(0, -30, 70), LOCTEXT("HangA", "Hang a sheet"), 1.5f, 180.0f));
        Hang(TEXT("c2_sheet_a"), SheetA);
        Add(Say({ TEXT("c2_01_bertha_0070") }));
        Add(Use(FText(), SheetB + FVector(0, -30, 70), LOCTEXT("HangB", "Hang the other"), 1.5f, 180.0f));
        Hang(TEXT("c2_sheet_b"), SheetB);
        Add(TurnToPerson(TEXT("bertha")));
        Add(Say({ TEXT("c2_01_amos_0070"), TEXT("c2_01_bertha_0080") }));
        Add(Do([this, Nell, Bertha, Row]()
        {
            Bertha->LookAt(nullptr);
            Bertha->WalkTo(Row + FVector(520, 6060, 0), 110.0f);
            Nell->Place(Row + FVector(110, 5060, 0), 40.0f);
            Nell->LookAt(Player());
        }));
        Add(GoTo(LOCTEXT("BackToNell", "Go back to Nell"), Row + FVector(200, 5230, 0), 150.0f));
        Add(Say({ TEXT("c2_01_nell_0100"), TEXT("c2_01_amos_0080"), TEXT("c2_01_nell_0110") }));
        Add(Wait(1.0f));
    }
    else if (Stage == TEXT("night"))
    {
        const auto Corral = [this]()
        {
            StageMercy(true, true);
            SetTime(22, 40);
            ShowThing(TEXT("c2_gate_lamp"), true);
            PlaceHorse(C2Corral + FVector(-60, 130, 0), 0.0f);
            PlacePlayer(C2Corral + FVector(-60, -60, 0), 78.0f);
        };
        if (CoverApi->IsCovered()) { Corral(); }
        else
        {
            FTNWKCoverCard Card;
            Card.Kind = ETNWKCoverCardKind::Dated;
            Card.Title = LOCTEXT("CorralTitle", "Mercy's corral");
            Card.Line = LOCTEXT("CorralLine", "That night. Nell has gone to bed");
            Add(Cover(Card, Corral));
        }
        const FText Brush = LOCTEXT("BrushHim", "See to your horse");
        Add(Use(Brush, C2Corral + FVector(-60, 130, 120), LOCTEXT("BrushVerb", "Brush him down"), 2.4f, 250.0f));
        Add(Wait(1.2f));
        Add(Say({ TEXT("c2_01_amos_0090") }));
        Add(Wait(1.2f));

        // The same night, the same post and the same seconds as before (P02). Nothing in it can be done differently.
        const FVector Here = FTNWKOpeningPlaces::Bunkhouse;
        const FVector DoorAt = Here + FVector(0, 200, 115);
        FTNWKCoverCard Then;
        Then.Kind = ETNWKCoverCardKind::Dated;
        Then.Title = LOCTEXT("MemoryTitle", "Black Creek, 1891");
        Add(Cover(Then, [this, Here, DoorAt]()
        {
            StageMercy(true, true);
            SetTime(23, 0);
            PlacePlayer(Here + FVector(-60, -660, 0), 86.0f);
            if (People.Contains(TEXT("foreman"))) { ShowPerson(TEXT("foreman"), Here + FVector(215, -40, 0), -150.0f); }
            Bar->SetActorLocationAndRotation(Here + FVector(0, 188, 123), FRotator::ZeroRotator);
            Blaze->SetLevel(0.70f, true);
            Blaze->SetLevel(0.78f);
            Escort = [this, Here, DoorAt, Next = MakeShared<float>(0.0f), Shake = MakeShared<float>(0.0f)](float DeltaSeconds)
            {
                *Shake = FMath::Max(0.0f, *Shake - DeltaSeconds * 5.0f);
                if ((*Next -= DeltaSeconds) <= 0.0f)
                {
                    *Next = FMath::FRandRange(0.28f, 0.75f);
                    *Shake = 1.0f;
                    Sound->PlayAt(ETNWKSynthSound::Knock, DoorAt, FMath::FRandRange(0.35f, 0.6f), FMath::FRandRange(0.7f, 0.95f));
                }
                Bar->SetActorLocation(Here + FVector(0, 188.0 - 2.5 * *Shake, 123.0 + 2.0 * *Shake));
            };
        }));
        Add(Do([this]() { Caption(LOCTEXT("MemoryVoices", "[They beat on the door. Men shout in two languages.]"), 5.0f); }));
        Add(Until(LOCTEXT("MemoryPost", "Hold your post"), [Left = MakeShared<float>(6.5f)](float DeltaSeconds) { return (*Left -= DeltaSeconds) <= 0.0f; }));
        Add(Cover(FTNWKCoverCard(), [this, Corral]()
        {
            Escort = nullptr;
            Corral();
            Hud->ClearObjective();
        }));
        Add(Do([this]()
        {
            Caption(LOCTEXT("Hands", "[He looks at his hands.]"), 4.5f);
            Escort = [this](float)
            {
                const FTransform& At = PlayerFigure->GetComponentTransform();
                PlayerFigure->SetHands(At.TransformPosition(FVector(34, -12, 112)), At.TransformPosition(FVector(34, 12, 112)));
                PlayerFigure->SetLookAt(At.TransformPosition(FVector(40, 0, 100)));
            };
        }));
        Add(Wait(5.0f));
        Add(Do([this]()
        {
            Escort = nullptr;
            PlayerFigure->SetHands({}, {});
        }));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// C2_02 Paid in Full

void ATNWKOpeningDirector::BuildC2_02(FName Stage)
{
    ATNWKGreyboxPerson* Tom = Person(TEXT("tom"));
    ATNWKGreyboxPerson* Greta = Person(TEXT("greta"));
    ATNWKGreyboxPerson* Anders = Person(TEXT("anders"));
    const FVector StoveOn(-18, -30, 86), PloughOn(-62, 34, 86), ToolsOn(-112, -22, 86);
    const auto Aboard = [this](const TCHAR* What, const FVector& At, float Yaw)
    {
        ShowThing(What, true);
        Thing(What)->AttachToActor(Wagon, FAttachmentTransformRules::KeepWorldTransform);
        Thing(What)->SetActorRelativeLocation(At);
        Thing(What)->SetActorRelativeRotation(FRotator(0, Yaw, 0));
    };

    if (Stage == TEXT("load"))
    {
        const FVector By = FTNWKOpeningPlaces::MercyWagon;
        const FVector Stove = By + FVector(520, -260, 0);
        const FVector Tools = By + FVector(560, -90, 0);
        const FVector Plough = By + FVector(440, -470, 0);
        const FVector Box = By + FVector(420, 210, 0);
        StageMercy(true, true);
        SetSky(10, 0, ETNWKAtmosphereWeather::Overcast);
        PlaceHorse(By + FVector(-420, 300, 0), 90.0f);
        PlaceThing(TEXT("c2_stove"), Stove, 190.0f);
        ShowThing(TEXT("c2_cooking"), false);
        PlaceThing(TEXT("c2_tools"), Tools, 20.0f);
        PlaceThing(TEXT("c2_plough"), Plough, 65.0f);
        PlaceThing(TEXT("c2_box"), Box, -12.0f);
        PlaceThing(TEXT("c2_jar"), Box + FVector(8, 6, 41));
        PlacePlayer(Box + FVector(260, -110, 0), 170.0f);
        ShowPerson(TEXT("tom"), Stove + FVector(-110, 90, 0), 60.0f)->LookAt(Player());
        ShowPerson(TEXT("bea"), Box + FVector(-70, 75, 0), -20.0f)->LookAt(Player());
        Add(Until(LOCTEXT("HearTom", "Hear what Tom has found"), nullptr));
        Add(Say({ TEXT("c2_02_tom_0010"), TEXT("c2_02_amos_0010"), TEXT("c2_02_tom_0020"), TEXT("c2_02_amos_0020") }));
        Add(Say({ TEXT("c2_02_bea_0010"), TEXT("c2_02_tom_0030"), TEXT("c2_02_bea_0020"), TEXT("c2_02_amos_0030"), TEXT("c2_02_bea_0030") }));
        Add(Use(LOCTEXT("PayDealer", "Pay the dealer's sixty dollars out of Mercy's jar"), Box + FVector(8, 6, 62), LOCTEXT("CountOut", "Count out sixty dollars"), 2.6f, 190.0f));
        Add(Do([this, Box]()
        {
            PlaceThing(TEXT("c2_money"), Box + FVector(-14, -10, 41), 20.0f);
            Sound->PlayAt(ETNWKSynthSound::Paper, Box + FVector(0, 0, 50), 0.6f);
            Caption(LOCTEXT("JarLow", "[Sixty dollars, out of Mercy's own money. What is left doesn't cover the bottom of the jar.]"), 6.0f);
        }));
        Add(Wait(1.2f));
        Add(Say({ TEXT("c2_02_bea_0040") }));
        Add(Do([Tom, Stove]() { Tom->LookAt(nullptr); Tom->WalkTo(Stove + FVector(-95, -10, 0), 130.0f); }));
        const FText Load = LOCTEXT("LoadClaim", "Load the stove, the tools and the plough on the wagon");
        Add(Use(Load, Stove + FVector(0, 0, 80), LOCTEXT("TakeStove", "Take one end of the stove"), 0.0f, 200.0f));
        Add(Do([this, Tom]() { Talk({ TEXT("c2_02_tom_0040"), TEXT("c2_02_amos_0040"), TEXT("c2_02_tom_0050") }); }));
        Add(TakeUp(Thing(TEXT("c2_stove")), FVector(78, 0, -62)));
        Add(Do([this, Tom]()
        {
            Tom->StandStill();
            Escort = [this, Tom](float)
            {
                // The other end is Tom's.
                const FRotator Facing(0, Player()->GetActorRotation().Yaw, 0);
                const FVector At = Player()->GetActorLocation() + Facing.RotateVector(FVector(152, 0, 0));
                Tom->SetActorLocationAndRotation(FVector(At.X, At.Y, 0), FRotator(0, Facing.Yaw + 180.0, 0));
                Tom->GetFigure()->SetPose(ETNWKGreyPose::Carry);
            };
        }));
        Add(UseOn(FText(), Wagon, FVector(-120, -10, 100), LOCTEXT("LiftStove", "Lift it aboard"), 300.0f, 85.0));
        Add(Do([this, Tom, By]()
        {
            Escort = nullptr;
            Tom->Place(Tom->GetActorLocation() * FVector(1, 1, 0), static_cast<float>(Tom->GetActorRotation().Yaw));
            Tom->WalkTo(By + FVector(230, -210, 0), 120.0f);
        }));
        Add(PutDown(Thing(TEXT("c2_stove")), Wagon, StoveOn, 90.0f));
        Add(Use(Load, Tools + FVector(0, 0, 60), LOCTEXT("TakeTools", "Pick up the tools"), 0.0f, 180.0f));
        Add(TakeUp(Thing(TEXT("c2_tools")), FVector(62, 0, -22)));
        Add(UseOn(FText(), Wagon, FVector(-120, -10, 100), LOCTEXT("PutAboard", "Put them aboard"), 280.0f, 85.0));
        Add(PutDown(Thing(TEXT("c2_tools")), Wagon, ToolsOn, 90.0f));
        Add(Use(Load, Plough + FVector(0, 0, 60), LOCTEXT("TakePlough", "Pick up the plough"), 0.0f, 180.0f));
        Add(TakeUp(Thing(TEXT("c2_plough")), FVector(46, 0, -30)));
        Add(UseOn(FText(), Wagon, FVector(-120, -10, 100), LOCTEXT("PutPlough", "Put it aboard"), 280.0f, 85.0));
        Add(PutDown(Thing(TEXT("c2_plough")), Wagon, PloughOn, 0.0f));
        Add(Do([this, Tom]() { Tom->LookAt(Player()); }));
        Add(Say({ TEXT("c2_02_tom_0060"), TEXT("c2_02_amos_0050"), TEXT("c2_02_tom_0070") }));
        Add(UseOn(LOCTEXT("GoClaim", "Get up on the wagon and take them home"), Wagon, FVector(100, 40, 110), LOCTEXT("ClimbUp", "Climb up"), 260.0f, 85.0));
    }
    else if (Stage == TEXT("deliver"))
    {
        const double Length = C2WayLength();
        const auto Drive = [this](double Along)
        {
            // The team follows the road and the lie of the ground; Amos goes where the bench goes.
            float Yaw = 0.0f, NextYaw = 0.0f;
            const FVector Here = C2OnWay(Along, Yaw);
            const FVector Ahead = C2OnWay(Along + 330.0, NextYaw);
            const FVector Way = (Ahead - Here).GetSafeNormal();
            const FRotator Turn = FMath::RInterpTo(Wagon->GetActorRotation(), Way.IsNearlyZero() ? FRotator(0, Yaw, 0) : Way.Rotation(), 0.05f, 1.6f);
            Wagon->SetActorLocationAndRotation(Here, FRotator(Turn.Pitch, Turn.Yaw, 0));
            const FVector Bench = Wagon->GetActorTransform().TransformPosition(FVector(100, 0, 150));
            SeatPlayer(Bench - FVector(0, 0, 150), static_cast<float>(Turn.Yaw), 150.0f);
        };
        const auto Claim = [this, Drive, Aboard, StoveOn, PloughOn, ToolsOn](double Along)
        {
            StageMercy(true, true);
            SetSky(12, 0, ETNWKAtmosphereWeather::Overcast); // Flat noon: no shadow, and nothing flattered.
            ShowThing(TEXT("c2_cooking"), false);
            Aboard(TEXT("c2_stove"), StoveOn, 90.0f);
            Aboard(TEXT("c2_tools"), ToolsOn, 90.0f);
            Aboard(TEXT("c2_plough"), PloughOn, 0.0f);
            float Yaw = 0.0f;
            const FVector At = C2OnWay(Along, Yaw);
            Wagon->SetActorLocationAndRotation(At, FRotator(0, Yaw, 0));
            Drive(Along);
            bCameraStale = true;
            ShowPerson(TEXT("greta"), C2ClaimSpot(-10, 120), 45.0f)->LookAt(Player());
            ShowPerson(TEXT("anders"), C2ClaimSpot(125, 105), 45.0f)->LookAt(Player());
        };
        if (CoverApi->IsCovered()) { Claim(0.0); }
        else
        {
            FTNWKCoverCard Card;
            Card.Kind = ETNWKCoverCardKind::Dated;
            Card.Title = LOCTEXT("ClaimTitle", "The Lindqvist claim");
            Card.Line = LOCTEXT("ClaimLine", "Noon. He knows the road");
            Add(Cover(Card, [Claim]() { Claim(0.0); }));
        }
        Add(Do([this]() { Caption(LOCTEXT("OtherWay", "[He drove this road in ninety-two, the other way, with the same stove.]"), 6.0f); }));
        const TSharedRef<double> Along = MakeShared<double>(0.0);
        Add(Until(LOCTEXT("DriveClaim", "Drive the wagon to the Lindqvists' cabin: hold forward"), [this, Along, Length, Drive](float DeltaSeconds)
        {
            // The camera's own way counts: forward is forward.
            const FVector2D Push = Input().Move;
            const double Left = Length - *Along;
            const bool bGo = Push.Y > 0.25 || (AutoOption != INDEX_NONE && Push.Size() > 0.2);
            const float Brake = static_cast<float>(FMath::Sqrt(FMath::Max(0.0, 2.0 * 200.0 * (Left - 30.0))));
            Wagon->SetTargetSpeed(FMath::Min(bGo ? 430.0f : 0.0f, Brake));
            *Along += Wagon->GetSpeed() * DeltaSeconds;
            Drive(FMath::Min(*Along, Length));
            float Yaw = 0.0f;
            Goal.MoveTo = C2OnWay(*Along + 900.0, Yaw) + Wagon->GetActorForwardVector() * 400.0;
            Goal.StopWithin = 20.0f;
            if (Left > 45.0) { return false; }
            Goal = FTNWKOpeningGoal();
            Wagon->StopNow();
            return true;
        }));
        Add(Do([this, Greta, Anders]()
        {
            const FVector Beside = Wagon->GetActorTransform().TransformPosition(FVector(-40, 190, 0));
            StandPlayer(FTNWKValleyShape::Get().On(Beside.X, Beside.Y), static_cast<float>(Wagon->GetActorRotation().Yaw + 90.0));
            Greta->LookAt(Player());
            Anders->LookAt(Player());
        }));
        Add(GoTo(LOCTEXT("FaceThem", "Speak to the Lindqvists"), C2ClaimSpot(10, 360), 170.0f));
        Add(TurnToPerson(TEXT("greta")));
        Add(Say({ TEXT("c2_02_greta_0010"), TEXT("c2_02_amos_0060"), TEXT("c2_02_greta_0020"), TEXT("c2_02_amos_0070"), TEXT("c2_02_anders_0010"), TEXT("c2_02_amos_0080"), TEXT("c2_02_greta_0030") }));
        const FVector Tail(-150, 0, 100);
        const FVector Wall = C2ClaimSpot(-165, 62);
        const FVector ShedFront = C2ClaimSpot(610, 65);
        Add(UseOn(LOCTEXT("StoveWall", "Put the stove by the wall"), Wagon, Tail, LOCTEXT("StoveDown", "Take the stove down"), 280.0f, 85.0));
        Add(TakeUp(Thing(TEXT("c2_stove")), FVector(66, 0, -58)));
        Add(Use(FText(), Wall + FVector(0, 0, 60), LOCTEXT("SetDown", "Set it down"), 0.8f, 190.0f));
        Add(PutDown(Thing(TEXT("c2_stove")), nullptr, Wall, 315.0f));
        Add(UseOn(LOCTEXT("ToolsShed", "Put the tools and the plough in the shed"), Wagon, Tail, LOCTEXT("ToolsDown", "Take the tools down"), 280.0f, 85.0));
        Add(TakeUp(Thing(TEXT("c2_tools")), FVector(62, 0, -22)));
        Add(Do([Anders]() { Anders->LookAt(nullptr); Anders->WalkTo(C2ClaimSpot(430, 95), 120.0f); }));
        Add(Use(FText(), ShedFront + FVector(0, 0, 50), LOCTEXT("SetDown", "Set it down"), 0.0f, 190.0f));
        Add(PutDown(Thing(TEXT("c2_tools")), nullptr, C2ClaimSpot(650, -10), 135.0f));
        Add(Do([this, Anders]() { Anders->LookAt(Player()); }));
        Add(TurnToPerson(TEXT("anders")));
        Add(Say({ TEXT("c2_02_anders_0020"), TEXT("c2_02_amos_0090") }));
        Add(Do([this]() { Caption(LOCTEXT("ItIs", "[Anders lifts the plane and looks. It is.]"), 4.0f); }));
        Add(UseOn(FText(), Wagon, Tail, LOCTEXT("PloughDown", "Take the plough down"), 280.0f, 85.0));
        Add(TakeUp(Thing(TEXT("c2_plough")), FVector(46, 0, -30)));
        Add(Use(FText(), ShedFront + FVector(0, 0, 50), LOCTEXT("SetDown", "Set it down"), 0.0f, 190.0f));
        Add(PutDown(Thing(TEXT("c2_plough")), nullptr, C2ClaimSpot(520, 20), 60.0f));
        Add(Do([this, Greta, Anders]()
        {
            for (ATNWKGreyboxPerson* Each : { Greta, Anders }) { Each->LookAt(nullptr); }
            Greta->WalkTo(C2ClaimSpot(0, 45), 110.0f);
            Anders->WalkTo(C2ClaimSpot(10, 60), 130.0f);
            Caption(LOCTEXT("GoneIn", "[They go in to their dinner. Nobody watches him leave.]"), 5.5f);
        }));
        Add(UseOn(LOCTEXT("GoNow", "Go"), Wagon, FVector(60, 110, 110), LOCTEXT("ClimbUp", "Climb up"), 260.0f, 85.0));
        Add(Do([this, Greta, Anders, Drive, Length]()
        {
            for (ATNWKGreyboxPerson* Each : { Greta, Anders }) { Each->SetActorHiddenInGame(true); }
            Drive(Length);
        }));
        Add(Wait(2.0f));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// C2_03 A Borrowed Sunday

void ATNWKOpeningDirector::BuildC2_03(FName Stage)
{
    ATNWKGreyboxPerson* Nell = Person(TEXT("nell"));
    const bool bHonoured = FlagOf(TEXT("c1_02.farewell")) != TEXT("pressured");
    const FTNWKValleyShape& Land = FTNWKValleyShape::Get();

    if (Stage == TEXT("fishing"))
    {
        // Where the bank comes down to the water, facing the low sun.
        const FVector2D Pool = FTNWKValleyShape::Pool();
        const double Level = FTNWKValleyShape::WaterAt(Pool) + 1.0;
        double Shore = Pool.Y + 2600.0;
        while (Shore > Pool.Y && Land.HeightAt(Pool.X - 60.0, Shore) > Level) { Shore -= 20.0; }
        const FVector Mine = Land.On(Pool.X - 90.0, Shore + 95.0);
        const FVector Hers = Land.On(Pool.X + 150.0, Shore + 80.0);
        const FVector Creel = Land.On(Pool.X + 5.0, Shore + 70.0);
        StageMercy(true, true);
        SetTime(18, 25);
        PlaceThing(TEXT("c2_stump_a"), Mine, 30.0f);
        PlaceThing(TEXT("c2_stump_b"), Hers, 75.0f);
        PlaceThing(TEXT("c2_creel"), Creel, 15.0f);
        PlaceHorse(Land.On(Pool.X - 900.0, Shore + 1300.0), 120.0f);
        SeatPlayer(Mine, -90.0f, 42.0f);
        bCameraStale = true;
        ShowPerson(TEXT("nell"), Hers, -90.0f)->Sit(Hers, -90.0f, 42.0f);
        for (const TCHAR* Each : { TEXT("c2_rod"), TEXT("c2_rod_line"), TEXT("c2_rod_float"), TEXT("c2_rod_nell"), TEXT("c2_rod_nell_line"), TEXT("c2_rod_nell_float") }) { ShowThing(Each, true); }

        /** Rod in both hands, its tip Bent towards the water, and a line down to the float. */
        const auto Hold = [this](const TCHAR* Rod, const FVector& Seat, double Lift, const FVector& Float)
        {
            const FVector Grip = Seat + FVector(4, -38, 76);
            const FRotator Aim(Lift, -90.0 + 0.4 * FMath::Clamp((Float.X - Seat.X) * 0.12, -30.0, 30.0), 0.0);
            Thing(Rod)->SetActorLocationAndRotation(Grip, Aim);
            const FVector Tip = Grip + Aim.RotateVector(FVector(254, 0, 0));
            ATNWKGreyboxSet* Line = Thing(FName(FString(Rod) + TEXT("_line")));
            Line->SetActorLocationAndRotation((Tip + Float) * 0.5, (Float - Tip).Rotation());
            Line->SetActorScale3D(FVector(FVector::Dist(Tip, Float) / 100.0, 1, 1));
            Thing(FName(FString(Rod) + TEXT("_float")))->SetActorLocation(Float - FVector(0, 0, 7));
            return Grip;
        };
        const FVector HerFloat(Hers.X + 60.0, Hers.Y - 560.0, Level);
        const TSharedRef<FC2Cast> Cast = MakeShared<FC2Cast>();
        Cast->Bank = FVector(Mine.X, Shore - 30.0, Level);
        Cast->Spot = FVector(Mine.X - 40.0, Mine.Y - 640.0, Level);
        Add(Do([this, Cast, Hold, Mine, Hers, HerFloat, Nell]()
        {
            Escort = [this, Cast, Hold, Mine, Hers, HerFloat, Nell, Age = MakeShared<float>(0.0f)](float DeltaSeconds)
            {
                *Age += DeltaSeconds;
                FC2Cast& C = *Cast;
                const double Bob = 1.6 * FMath::Sin(*Age * 2.1);
                FVector Float = C.Bank + FVector(0, 20, 55);
                double Lift = 38.0;
                switch (C.Part)
                {
                case FC2Cast::EPart::Ready: Lift = 38.0 + 24.0 * FMath::Clamp(C.Held / 0.7f, 0.0f, 1.0f); break;
                case FC2Cast::EPart::Flying:
                {
                    const float Gone = FMath::Clamp(C.For / 0.8f, 0.0f, 1.0f);
                    Float = FMath::Lerp(C.Bank + FVector(0, 40, 230), C.Spot, Gone) + FVector(0, 0, 150.0 * FMath::Sin(PI * Gone));
                    Lift = FMath::Lerp(62.0, 16.0, Gone);
                    break;
                }
                case FC2Cast::EPart::Waiting:
                    // Two nibbles before the real thing.
                    Float = C.Spot + FVector(0, 0, Bob - (C.For > C.Bite - 1.6f && FMath::Fmod(C.For, 0.8f) < 0.22f ? 6.0 : 0.0));
                    Lift = 18.0;
                    break;
                case FC2Cast::EPart::Biting: Float = C.Spot + FVector(6.0 * FMath::Sin(*Age * 9.0), 0, -13.0); Lift = 13.0; break;
                case FC2Cast::EPart::Landing: Float = FMath::Lerp(C.Spot, C.Bank, C.Home) + FVector(70.0 * FMath::Sin(*Age * 2.6) * (1.0 - C.Home), 0, -8.0); Lift = 34.0 + 5.0 * FMath::Sin(*Age * 6.0); break;
                default: break;
                }
                const FVector Mine_ = Hold(TEXT("c2_rod"), Mine, Lift, Float);
                PlayerFigure->SetHands(Mine_ + FVector(-7, -16, 3), Mine_ + FVector(7, 2, 0));
                const FVector Hers_ = Hold(TEXT("c2_rod_nell"), Hers, 20.0, HerFloat + FVector(0, 0, 1.6 * FMath::Sin(*Age * 1.8 + 1.0)));
                Nell->GetFigure()->SetHands(Hers_ + FVector(-7, -16, 3), Hers_ + FVector(7, 2, 0));
            };
        }));
        const FText Fishing = LOCTEXT("Fishing", "Fish with Nell. There is nothing else to do today");
        /** From wherever the cast is, until it reaches Until. Nothing here can be lost: a fish that goes leaves the rest of the pool. */
        const auto Fish = [this, Cast, Fishing](FC2Cast::EPart UntilPart, float WaitFor)
        {
            return Until(Fishing, [this, Cast, UntilPart, WaitFor](float DeltaSeconds)
            {
                using EPart = FC2Cast::EPart;
                FC2Cast& C = *Cast;
                const auto Go = [&C](EPart Next) { C.Part = Next; C.For = 0.0f; C.Held = 0.0f; C.bWorking = false; };
                C.For += DeltaSeconds;
                Hud->ClearPrompt();
                FTNWKPlayPrompt Prompt;
                switch (C.Part)
                {
                case EPart::Ready:
                {
                    const float Needs = HoldTime(0.7f);
                    C.Held = IsWorking(C.bWorking) ? C.Held + DeltaSeconds : 0.0f;
                    Prompt.Verb = LOCTEXT("CastVerb", "Cast");
                    Prompt.bHold = true;
                    Prompt.Progress = FMath::Min(1.0f, C.Held / Needs);
                    Hud->SetPrompt(Prompt);
                    Goal.bHoldPrimary = true;
                    if (C.Held >= Needs)
                    {
                        Hud->ClearPrompt();
                        Go(EPart::Flying);
                    }
                    break;
                }
                case EPart::Flying:
                    if (C.For > 0.8f)
                    {
                        Sound->PlayAt(ETNWKSynthSound::Pour, C.Spot, 0.22f, 1.5f);
                        C.Bite = FMath::FRandRange(3.4f, 5.4f);
                        Go(EPart::Waiting);
                    }
                    break;
                case EPart::Waiting:
                    if (UntilPart == EPart::Waiting && C.For > WaitFor) { C.For = 0.0f; return true; }
                    if (UntilPart != EPart::Waiting && C.For > C.Bite)
                    {
                        Sound->PlayAt(ETNWKSynthSound::Pour, C.Spot, 0.3f, 1.2f);
                        Go(EPart::Biting);
                    }
                    break;
                case EPart::Biting:
                    Prompt.Verb = LOCTEXT("Strike", "Lift the rod");
                    Hud->SetPrompt(Prompt);
                    Goal.bTapPrimary = true;
                    if (Input().bPrimaryPressed)
                    {
                        Hud->ClearPrompt();
                        C.Home = 0.0f;
                        Go(EPart::Landing);
                    }
                    else if (C.For > 4.0f)
                    {
                        Hud->ClearPrompt();
                        Caption(LOCTEXT("Gone", "[It took the bait and left. There are others.]"), 3.5f);
                        Go(EPart::Ready);
                    }
                    break;
                case EPart::Landing:
                {
                    // It runs every so often: let it, and then bring it on. Holding through a run only gives it line.
                    const bool bRuns = FMath::Fmod(C.For, 3.0f) > 1.9f;
                    const bool bPull = IsWorking(C.bWorking);
                    C.Home = FMath::Clamp(C.Home + DeltaSeconds * (bRuns ? (bPull ? -0.12f : 0.0f) : bPull ? 0.30f : -0.04f), 0.0f, 1.0f);
                    Prompt.Verb = bRuns ? LOCTEXT("LetRun", "Let it run") : LOCTEXT("BringIn", "Bring it in");
                    Prompt.bHold = !bRuns;
                    Prompt.Progress = C.Home;
                    Hud->SetPrompt(Prompt);
                    Goal.bHoldPrimary = !bRuns;
                    if (C.Home >= 1.0f)
                    {
                        Hud->ClearPrompt();
                        Sound->PlayAt(ETNWKSynthSound::Pour, C.Bank, 0.4f);
                        Go(EPart::Landed);
                    }
                    break;
                }
                default: break;
                }
                return C.Part == UntilPart && UntilPart != EPart::Waiting;
            });
        };
        Add(Until(Fishing, nullptr));
        Add(Say({ TEXT("c2_03_nell_0010"), TEXT("c2_03_amos_0010") }));
        Add(Fish(FC2Cast::EPart::Waiting, 3.0f));
        Add(Do([this, Creel]() { PlaceThing(TEXT("c2_fish_nell"), Creel + FVector(42, 6, 1), 30.0f); }));
        Add(Say({ TEXT("c2_03_nell_0020"), TEXT("c2_03_amos_0020"), TEXT("c2_03_nell_0030") }));
        Add(Fish(FC2Cast::EPart::Landed, 0.0f));
        Add(Do([this, Creel]() { PlaceThing(TEXT("c2_fish"), Creel + FVector(-46, 0, 1), 160.0f); }));
        Add(Say({ TEXT("c2_03_nell_0040"), TEXT("c2_03_amos_0030"), TEXT("c2_03_nell_0050") }));
        Add(Use(FText(), Creel + FVector(0, 0, 40), LOCTEXT("Creel", "Put it in the creel"), 0.0f, 260.0f));
        Add(Do([this]() { ShowThing(TEXT("c2_fish"), false); ShowThing(TEXT("c2_fish_nell"), false); }));
        Add(Say({ TEXT("c2_03_nell_0060"), TEXT("c2_03_amos_0040"), TEXT("c2_03_nell_0070") }));
        Add(Do([this, Nell]()
        {
            Escort = nullptr;
            PlayerFigure->SetHands({}, {});
            Nell->GetFigure()->SetHands({}, {});
        }));
    }
    else if (Stage == TEXT("cooking"))
    {
        const FVector At = FTNWKOpeningPlaces::YardTable;
        const FVector Over = FTNWKOpeningPlaces::Fire;
        const FVector Wash = FVector(20, -150, 0);
        const auto Contest = [this, At, Over, Wash]()
        {
            StageMercy(true, true);
            SetTime(19, 5);
            Fire->SetLit(true);
            Table->SetActorLocationAndRotation(At, FRotator::ZeroRotator);
            TableYaw = 0.0f;
            PlaceThing(TEXT("c2_pot_silas"), At + FVector(-58, 4, 75.5));
            PlaceThing(TEXT("c2_pot_tom"), At + FVector(58, 6, 75.5), 70.0f);
            PlaceThing(TEXT("c2_tin_a"), At + FVector(-14, -20, 75.5));
            PlaceThing(TEXT("c2_tin_b"), At + FVector(16, -20, 75.5), 40.0f);
            PlaceThing(TEXT("c2_pot_nell"), Over + FVector(0, 0, 52));
            PlaceThing(TEXT("c2_wash"), Wash);
            ShowPerson(TEXT("bea"), At + FVector(0, 95, 0), -90.0f);
            ShowPerson(TEXT("silas"), At + FVector(-100, 85, 0), -80.0f);
            ShowPerson(TEXT("tom"), At + FVector(100, 90, 0), -100.0f);
            ShowPerson(TEXT("rosa"), At + FVector(-330, 240, 0), -50.0f);
            ShowPerson(TEXT("nell"), Over + FVector(150, -20, 0), 180.0f);
            for (const TCHAR* Who : { TEXT("bea"), TEXT("silas"), TEXT("tom"), TEXT("rosa"), TEXT("nell") }) { Person(Who)->LookAt(Player()); }
            PlacePlayer(FVector(190, 60, 0), 60.0f);
        };
        if (CoverApi->IsCovered()) { Contest(); }
        else
        {
            FTNWKCoverCard Card;
            Card.Kind = ETNWKCoverCardKind::Dated;
            Card.Title = LOCTEXT("ContestTitle", "The Cooking Contest");
            Card.Line = LOCTEXT("ContestLine", "Mercy, the same evening. Three cooks, one judge");
            Add(Cover(Card, Contest));
        }
        // How badly it is going, 0 to 1, and where it is smoking.
        const TSharedRef<float> Trouble = MakeShared<float>(0.0f);
        const TSharedRef<float> Wanted = MakeShared<float>(0.0f);
        Add(Do([this, Trouble, Wanted]()
        {
            ShowThing(TEXT("c2_smoke"), true);
            Escort = [this, Trouble, Wanted, Age = MakeShared<float>(0.0f)](float DeltaSeconds)
            {
                *Age += DeltaSeconds;
                *Trouble = FMath::FInterpConstantTo(*Trouble, *Wanted, DeltaSeconds, 0.35f);
                ATNWKGreyboxSet* Smoke = Thing(TEXT("c2_smoke"));
                Smoke->SetActorLocation(Thing(TEXT("c2_pot_nell"))->GetActorLocation() + FVector(0, 0, 34));
                if (const APlayerController* PC = Controller(); PC && PC->PlayerCameraManager) { C2Drift(*Smoke, PC->PlayerCameraManager->GetCameraLocation(), *Age, *Trouble); }
            };
        }));
        Add(Say({ TEXT("c2_03_nell_0080"), TEXT("c2_03_amos_0050"), TEXT("c2_03_nell_0090") }));
        Add(Use(LOCTEXT("StirIt", "Stir Nell's sauce"), Over + FVector(0, -20, 90), LOCTEXT("Stir", "Stir"), 2.2f, 200.0f));
        Add(Do([Wanted]() { *Wanted = 0.16f; }));
        Add(TurnToPerson(TEXT("silas")));
        Add(Say({ TEXT("c2_03_silas_0010"), TEXT("c2_03_tom_0010"), TEXT("c2_03_nell_0100") }));
        FTNWKOpeningTarget Left;
        Left.Location = At + FVector(-34, -30, 92);
        Left.Verb = LOCTEXT("TinA", "Take the dented tin");
        Left.Range = 190.0f;
        FTNWKOpeningTarget Right = Left;
        Right.Location = At + FVector(36, -30, 92);
        Right.Verb = LOCTEXT("TinB", "Take the tin with no lid");
        Add(UseOneOf(LOCTEXT("Salt", "Fetch the salt from the table. Neither tin has a label"), { Left, Right }, [this, Over, Wash, Trouble, Wanted](int32 Option)
        {
            const TCHAR* const Tin = Option == 0 ? TEXT("c2_tin_a") : TEXT("c2_tin_b");
            Add(TakeUp(Thing(Tin), FVector(34, 14, 24)));
            Add(Use(LOCTEXT("SaltIt", "Salt the sauce"), Over + FVector(0, -20, 90), LOCTEXT("Shake", "Shake some in"), 1.0f, 200.0f));
            Add(Do([this, Tin, Wanted]()
            {
                bCarrying = false;
                Thing(Tin)->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
                ShowThing(Tin, false);
                *Wanted = 0.5f;
            }));
            Add(TurnToPerson(TEXT("tom")));
            Add(Say({ TEXT("c2_03_tom_0020"), TEXT("c2_03_amos_0060"), TEXT("c2_03_tom_0030") }));
            Add(Do([Wanted]() { *Wanted = 1.0f; }));
            Add(Say({ TEXT("c2_03_silas_0020"), TEXT("c2_03_nell_0110"), TEXT("c2_03_amos_0070") }));
            Add(Use(LOCTEXT("SavePot", "Get the pot off the fire and into the washtub"), Over + FVector(0, -20, 90), LOCTEXT("GrabPot", "Take the pot"), 0.0f, 200.0f));
            Add(TakeUp(Thing(TEXT("c2_pot_nell")), FVector(50, 0, -8)));
            Add(Use(FText(), Wash + FVector(0, 0, 50), LOCTEXT("Dunk", "Put it in the water"), 0.0f, 170.0f));
            Add(PutDown(Thing(TEXT("c2_pot_nell")), nullptr, Wash + FVector(0, 0, 9)));
            Add(Do([this, Wash, Wanted]()
            {
                Sound->PlayAt(ETNWKSynthSound::Pour, Wash, 0.8f, 0.7f);
                Caption(LOCTEXT("Hiss", "[It hisses for some time.]"), 4.0f);
                *Wanted = 0.25f;
                ATNWKGreyboxPerson* Cook = Person(TEXT("nell"));
                Cook->LookAt(nullptr);
                Cook->WalkTo(Wash + FVector(130, 90, 0), 170.0f);
            }));
            Add(Wait(3.0f));
            Add(Do([this]() { Person(TEXT("nell"))->LookAt(Player()); }));
            Add(Say({ TEXT("c2_03_nell_0120") }));
            Add(Use(LOCTEXT("TasteIt", "Taste what is left. She is watching"), Wash + FVector(0, 0, 50), LOCTEXT("Taste", "Taste it"), 1.0f, 190.0f));
            Add(Say({ TEXT("c2_03_amos_0080") }));
            Add(Do([Wanted]() { *Wanted = 0.10f; }));
            Add(Do([this, Wash]()
            {
                // To the end of the table, where everybody can see her lose.
                Person(TEXT("nell"))->LookAt(nullptr);
                Person(TEXT("nell"))->WalkTo(FTNWKOpeningPlaces::YardTable + FVector(190, 10, 0), 170.0f);
            }));
            Add(GoTo(LOCTEXT("Verdict", "Hear Bea's verdict"), FTNWKOpeningPlaces::YardTable + FVector(10, -170, 0), 120.0f));
            Add(TurnToPerson(TEXT("bea")));
            Add(Say({ TEXT("c2_03_bea_0010"), TEXT("c2_03_tom_0040"), TEXT("c2_03_nell_0130"), TEXT("c2_03_bea_0020") }));
            Add(Wait(1.6f));
        }));
    }
    else if (Stage == TEXT("supper"))
    {
        const auto Supper = [this]()
        {
            StageMercy(true, true);
            SetTime(20, 30);
            SeatSupper(false);
            // Nathan tells the story from across the table, where he can be seen telling it.
            Person(TEXT("nathan"))->Sit(FVector(-295, 1255, 0), 0.0f);
            Person(TEXT("silas"))->Sit(FVector(-210, 1315, 0), -90.0f);
            PlaceThing(TEXT("c2_pan"), FTNWKOpeningPlaces::StoveAt + FVector(-12, 4, 93));
            PlacePlayer(FTNWKOpeningPlaces::StoveAt + FVector(-170, 50, 0), 160.0f);
            for (const TCHAR* Who : { TEXT("june"), TEXT("nathan"), TEXT("archie") }) { Person(Who)->LookAt(Player()); }
        };
        if (CoverApi->IsCovered()) { Supper(); }
        else
        {
            FTNWKCoverCard Card;
            Card.Kind = ETNWKCoverCardKind::Dated;
            Card.Title = LOCTEXT("PricesTitle", "Supper");
            Card.Line = LOCTEXT("PricesLine", "The Prices have come over from Riggs");
            Add(Cover(Card, Supper));
        }
        Add(Say(bHonoured ? TArray<FName>({ TEXT("c2_03_nathan_0010"), TEXT("c2_03_june_0010") }) : TArray<FName>({ TEXT("c2_03_june_0020") })));
        Add(Say({ TEXT("c2_03_archie_0010"), TEXT("c2_03_nell_0140") }));
        const FText Serve = LOCTEXT("ServeFish", "Bring the fish round: June, Nathan, then Archie");
        Add(Use(Serve, FTNWKOpeningPlaces::StoveAt + FVector(0, 0, 105), LOCTEXT("TakePan", "Take the pan off the stove")));
        Add(TakeUp(Thing(TEXT("c2_pan")), FVector(44, 0, 6)));
        Add(Use(FText(), FVector(-210, 1065, 110), LOCTEXT("ServeJune", "Fish for June"), 0.0f, 190.0f));
        Add(Do([this]() { Sound->PlayAt(ETNWKSynthSound::Knock, FVector(-210, 1065, 90), 0.2f, 1.6f); }));
        Add(Use(FText(), FVector(-295, 1255, 110), LOCTEXT("ServeNathan", "Fish for Nathan"), 0.0f, 230.0f));
        Add(Do([this]() { Sound->PlayAt(ETNWKSynthSound::Knock, FVector(-210, 1315, 90), 0.2f, 1.6f); }));
        Add(Use(FText(), FVector(-95, 1050, 100), LOCTEXT("ServeArchie", "Fish for Archie"), 0.0f, 170.0f));
        Add(Do([this]() { Person(TEXT("archie"))->LookAt(Player()); }));
        Add(Say({ TEXT("c2_03_archie_0020"), TEXT("c2_03_nell_0150") }));
        Add(Use(LOCTEXT("SitSupper", "Sit down with them"), FTNWKOpeningPlaces::AmosSeat + FVector(0, 0, 60), LOCTEXT("Sit", "Sit")));
        Add(Do([this]()
        {
            bCarrying = false;
            PlaceThing(TEXT("c2_pan"), FVector(-214, 1216, 75.5));
            SeatPlayer(FTNWKOpeningPlaces::AmosSeat, 180.0f);
            FaceCamera();
        }));
        Add(Say({ TEXT("c2_03_nathan_0020"), TEXT("c2_03_june_0030"), TEXT("c2_03_nathan_0030") }));
        Add(Wait(1.6f));
    }
    else if (Stage == TEXT("cards"))
    {
        const auto Evening = [this, bHonoured]()
        {
            StageMercy(true, true);
            SetTime(21, 50);
            ShowThing(TEXT("c2_seats"), true);
            ShowThing(TEXT("c2_seats_more"), true);
            ShowThing(TEXT("c2_cards"), true);
            SeatPlayer(FTNWKOpeningPlaces::AmosSeat, 180.0f);
            bCameraStale = true;
            ShowPerson(TEXT("nell"), C2Across, 0.0f)->Sit(C2Across, 0.0f);
            ShowPerson(TEXT("silas"), FVector(-295, 1255, 0), 0.0f)->Sit(FVector(-295, 1255, 0), 0.0f);
            ShowPerson(TEXT("tom"), FVector(-295, 1125, 0), 0.0f)->Sit(FVector(-295, 1125, 0), 0.0f);
            ShowPerson(TEXT("rosa"), FVector(-125, 1255, 0), 180.0f)->Sit(FVector(-125, 1255, 0), 180.0f);
            if (bHonoured)
            {
                ShowPerson(TEXT("nathan"), FVector(-210, 1315, 0), -90.0f)->Sit(FVector(-210, 1315, 0), -90.0f);
                ShowPerson(TEXT("june"), C2TableEnd, 90.0f)->Sit(C2TableEnd, 90.0f);
            }
            else { ShowPerson(TEXT("bea"), C2TableEnd, 90.0f)->Sit(C2TableEnd, 90.0f); }
        };
        if (CoverApi->IsCovered()) { Evening(); }
        else
        {
            FTNWKCoverCard Card;
            Card.Kind = ETNWKCoverCardKind::Dated;
            Card.Title = LOCTEXT("CardsTitle", "Cards");
            Card.Line = bHonoured ? LOCTEXT("CardsLine", "Archie is asleep on the flour sacks") : LOCTEXT("CardsLineLeft", "June took her family home before the lamps were trimmed");
            Add(Cover(Card, Evening));
        }
        Add(Until(LOCTEXT("PlayCards", "Play cards with Nell. Matchsticks for money"), nullptr));
        Add(Say({ TEXT("c2_03_nell_0160"), TEXT("c2_03_amos_0090"), TEXT("c2_03_nell_0170") }));
        Add(Choose({ LOCTEXT("KeepTens", "Keep the two tens, and take three"), LOCTEXT("ThrowAll", "Throw them all back, and take five") }, [this](int32 Option)
        {
            Sound->PlayFlat(ETNWKSynthSound::Paper, 0.4f);
            Caption(Option == 0 ? LOCTEXT("TwoTens", "[Nothing joins them. Two tens, all alone.]") : LOCTEXT("FiveNew", "[Five new cards. They have nothing to say to each other.]"), 4.0f);
            Add(Wait(3.4f));
            Add(Say({ TEXT("c2_03_nell_0180"), TEXT("c2_03_silas_0030"), TEXT("c2_03_amos_0100") }));
            Add(Choose({ LOCTEXT("RaiseIt", "Raise. All the matches you have"), LOCTEXT("RaiseStraight", "Raise, and keep your ears still") }, [this](int32)
            {
                Sound->PlayFlat(ETNWKSynthSound::Paper, 0.4f);
                Add(Say({ TEXT("c2_03_nell_0190") }));
                Add(Do([this]()
                {
                    // Off his back and on to the table.
                    PlaceThing(TEXT("c2_coat"), FVector(-186, 1160, 75.8), 84.0f);
                    Sound->PlayAt(ETNWKSynthSound::Paper, FVector(-186, 1160, 80), 0.4f, 0.5f);
                }));
                Add(Say({ TEXT("c2_03_nell_0200"), TEXT("c2_03_amos_0110"), TEXT("c2_03_nell_0210"), TEXT("c2_03_amos_0120"), TEXT("c2_03_nell_0220") }));
                Add(Use(LOCTEXT("PayUp", "Pay up"), FVector(-186, 1160, 90), LOCTEXT("GiveCoat", "Hand over the coat"), 0.0f, 240.0f));
                Add(Do([this]()
                {
                    PlaceThing(TEXT("c2_coat"), FVector(-243, 1184, 75.8), 96.0f);
                    Caption(LOCTEXT("Pocket", "[She tries the pockets, and turns one inside out.]"), 4.0f);
                }));
                Add(Wait(2.6f));
                Add(Say({ TEXT("c2_03_nell_0230"), TEXT("c2_03_amos_0130"), TEXT("c2_03_nell_0240"), TEXT("c2_03_amos_0140") }));
                Add(Wait(1.8f));
                Add(Cover(FTNWKCoverCard(), [this]()
                {
                    StageMercy(true, true);
                    SetTime(22, 40);
                    Hud->ClearObjective();
                    ShowThing(TEXT("c2_step"), true);
                    SeatPlayer(FVector(-37, 846, 0), -90.0f, 30.0f);
                    bCameraStale = true;
                    ShowPerson(TEXT("rosa"), FVector(37, 846, 0), -90.0f)->Sit(FVector(37, 846, 0), -90.0f, 30.0f);
                    for (const TPair<const TCHAR*, FVector>& Each : { TPair<const TCHAR*, FVector>(TEXT("tom"), FTNWKOpeningPlaces::Fire + FVector(-150, 85, 0)), TPair<const TCHAR*, FVector>(TEXT("silas"), FTNWKOpeningPlaces::Fire + FVector(120, 125, 0)) })
                    {
                        ShowPerson(Each.Key, Each.Value, 0.0f)->Sit(Each.Value, static_cast<float>((FTNWKOpeningPlaces::Fire - Each.Value).Rotation().Yaw), 42.0f);
                    }
                }));
                Add(Do([this]() { Caption(LOCTEXT("PorchStep", "[The porch step. Behind them Nell is counting her matches. Somebody has started a song.]"), 5.0f); }));
                Add(Wait(3.4f));
                Add(Say({ TEXT("c2_03_rosa_0010"), TEXT("c2_03_amos_0150"), TEXT("c2_03_rosa_0020"), TEXT("c2_03_amos_0160"), TEXT("c2_03_rosa_0030"), TEXT("c2_03_amos_0170") }));
                Add(Wait(1.6f));
                Add(Say({ TEXT("c2_03_rosa_0040"), TEXT("c2_03_amos_0180"), TEXT("c2_03_rosa_0050"), TEXT("c2_03_amos_0190"), TEXT("c2_03_rosa_0060") }));
                Add(Wait(1.8f));
                Add(Do([this]()
                {
                    ShowThing(TEXT("c2_step"), false);
                    StandPlayer(FVector(-60, 740, 0), -60.0f);
                    ATNWKGreyboxPerson* Rosa = Person(TEXT("rosa"));
                    Rosa->Place(FVector(70, 760, 0), -60.0f);
                    Rosa->LookAt(Player());
                }));
                FTNWKOpeningTarget Sleep;
                Sleep.Location = FTNWKOpeningPlaces::Bedroll + FVector(0, 0, 20);
                Sleep.Verb = LOCTEXT("LieDown", "Turn in");
                FTNWKOpeningTarget Join;
                Join.Location = FTNWKOpeningPlaces::FireSeat + FVector(0, 0, 60);
                Join.Verb = LOCTEXT("JoinSong", "Sit down with Tom and Silas");
                Join.Range = 240.0f;
                Add(UseOneOf(LOCTEXT("StayOn", "Stay up as long as you like. Turn in when you are done"), { Sleep, Join }, [this, Sleep](int32 After)
                {
                    if (After == 0) { return; }
                    Add(Do([this]()
                    {
                        SeatPlayer(FTNWKOpeningPlaces::FireSeat, 89.0f, 42.0f);
                        FaceCamera();
                    }));
                    Add(Say({ TEXT("c2_03_tom_0050"), TEXT("c2_03_silas_0040"), TEXT("c2_03_tom_0060") }));
                    Add(Wait(2.0f));
                    Add(Do([this]() { StandPlayer(FTNWKOpeningPlaces::FireSeat + FVector(-75, -45, 0), 72.0f); }));
                    Add(Use(LOCTEXT("TurnInNow", "Turn in when you are done"), Sleep.Location, Sleep.Verb));
                }));
            }));
        }));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// C2_04 The Clerk's Copy

void ATNWKOpeningDirector::BuildC2_04(FName Stage)
{
    const FVector Town = C2Strawberry;
    const FVector Room = C2Clerk;
    ATNWKGreyboxPerson* Nell = Person(TEXT("nell"));
    ATNWKGreyboxPerson* Moody = Person(TEXT("moody"));
    const FName Way = Missions->GetChosenApproach();
    ATNWKGreyboxWagon* Records = OtherWagon(TEXT("c2_records"));
    const FVector StopAt = Town + FVector(0, -1500, 0);

    /** The room's lamps, up or turned down. */
    const auto Lamps = [this](bool bUp)
    {
        TInlineComponentArray<UPointLightComponent*> Lights(Thing(TEXT("c2_clerk_room")));
        for (UPointLightComponent* Each : Lights) { Each->SetIntensity((Each->IntensityUnits == ELightUnits::Candelas ? 420.0f : 5.0f) * (bUp ? 1.0f : 0.13f)); }
    };
    const auto Street = [this, Town, Records]()
    {
        StageMercy(true, true);
        SetTime(20, 25);
        Records->StopNow();
        Records->SetActorLocationAndRotation(Town + FVector(-170, 5150, 0), FRotator(0, -90, 0));
        PlaceHorse(Town + FVector(200, 2560, 0), 90.0f);
        ShowPerson(TEXT("nell"), Town + FVector(-120, 2800, 0), 90.0f)->LookAt(Player());
        ShowPerson(TEXT("storekeeper"), Town + FVector(-480, 3340, 22), 0.0f)->LookAt(Player());
    };
    const auto SeatMoody = [this, Room]()
    {
        ShowPerson(TEXT("moody"), Room, 0.0f)->Sit(Room + FVector(20, 138, 0), -90.0f);
    };
    const auto OnTheRoad = [this, StopAt, Records]()
    {
        // The records wagon standing in the Strawberry road, and everybody down from it.
        StageMercy(true, true);
        SetTime(20, 40);
        Records->StopNow();
        Records->SetActorLocationAndRotation(StopAt + FVector(0, 820, 0), FRotator(0, -90, 0));
        ShowPerson(TEXT("driver"), StopAt, 0.0f);
        Records->Seat(Person(TEXT("driver")), 0);
        PlaceHorse(StopAt + FVector(520, -260, 0), 90.0f);
        ShowPerson(TEXT("moody"), StopAt + FVector(210, 900, 0), 180.0f);
        ShowPerson(TEXT("nell"), StopAt + FVector(-190, 940, 0), 0.0f);
    };

    if (Stage == TEXT("find_clerk"))
    {
        Street();
        PlacePlayer(Town + FVector(40, 2660, 0), 100.0f);
        Add(Say({ TEXT("c2_04_nell_0010") }));
        Add(Do([Nell, Town]() { Nell->WalkTo(Town + FVector(-120, 3060, 0), 160.0f); }));
        Add(Use(LOCTEXT("FindMoody", "Find out where Ezra Moody lives. Try the freight notice"), Town + FVector(-300, 3120, 140), LOCTEXT("ReadFreight", "Read the notice"), 0.8f, 200.0f));
        Add(Do([this]() { Caption(LOCTEXT("FreightNotice", "[Freight tonight. Records, one load, E. Moody to Meridian.]"), 5.0f); }));
        Add(Say({ TEXT("c2_04_amos_0010"), TEXT("c2_04_nell_0020") }));
        Add(Use(LOCTEXT("AskStore", "Ask the storekeeper which door is Moody's"), Town + FVector(-480, 3340, 130), LOCTEXT("AskMoody", "Ask after Ezra Moody"), 0.0f, 240.0f));
        Add(Do([Nell, Town]() { Nell->WalkTo(Town + FVector(-240, 3470, 0), 160.0f); }));
        Add(Say({ TEXT("c2_04_storekeeper_0010") }));
        Add(TurnToPerson(TEXT("nell")));
        Add(Say({ TEXT("c2_04_nell_0030") }));
        Add(Choose({ LOCTEXT("Knock", "Knock, and ask him"), LOCTEXT("Window", "Go in by the window while he is at supper"), LOCTEXT("StopWagon", "Let them load it, and stop the wagon") }, [this](int32 Option)
        {
#if !UE_BUILD_SHIPPING
            if (AutoOption != INDEX_NONE && FParse::Param(FCommandLine::Get(), TEXT("C2Wagon"))) { Option = 2; } // Automated runs only ever give the first two answers.
#endif
            Missions->ChooseApproach(Option == 0 ? TEXT("social") : Option == 1 ? TEXT("burglary") : TEXT("interception"));
        }));
    }
    else if (Stage == TEXT("obtain") && Way == TEXT("interception"))
    {
        FTNWKCoverCard Card;
        Card.Kind = ETNWKCoverCardKind::Dated;
        Card.Title = LOCTEXT("WagonTitle", "The Strawberry road");
        Card.Line = LOCTEXT("WagonLine", "An hour later. The wagon has been loaded");
        const auto Waiting = [this, StopAt, Records]()
        {
            StageMercy(true, true);
            SetTime(20, 40);
            Records->StopNow();
            Records->SetActorLocationAndRotation(StopAt + FVector(0, 3400, 0), FRotator(0, -90, 0));
            for (const TPair<const TCHAR*, int32>& Each : { TPair<const TCHAR*, int32>(TEXT("driver"), 0), TPair<const TCHAR*, int32>(TEXT("moody"), 1) })
            {
                Person(Each.Key)->SetActorHiddenInGame(false);
                Records->Seat(Person(Each.Key), Each.Value);
            }
            PlaceHorse(StopAt + FVector(520, -260, 0), 90.0f);
            PlacePlayer(StopAt + FVector(330, -300, 0), 110.0f);
            ShowPerson(TEXT("nell"), StopAt + FVector(-260, -60, 0), 90.0f);
        };
        if (CoverApi->IsCovered()) { Waiting(); }
        else { Add(Cover(Card, Waiting)); }
        Add(GoTo(LOCTEXT("StandRoad", "Stand in the road, where the driver can see your hands"), StopAt, 90.0f));
        Add(TurnTo(StopAt + FVector(0, 3000, 100)));
        Add(Until(LOCTEXT("WaitWagon", "Stand still and let the wagon come"), [this, Records](float)
        {
            const double Gap = Records->GetLeadLocation().Y - PlayerLocation().Y;
            const bool bInRoad = FMath::Abs(PlayerLocation().X - Records->GetActorLocation().X) < 260.0;
            // The driver sees a man in his road and pulls up, wherever that man is standing.
            const bool bStops = bInRoad && Gap < FMath::Square(Records->GetSpeed()) / 440.0 + 190.0;
            Records->SetTargetSpeed(bStops || Gap < 60.0 ? 0.0f : bInRoad ? 380.0f : 150.0f);
            return Records->GetSpeed() <= 1.0f && Gap < 700.0;
        }));
        Add(Do([this, Records, Nell]()
        {
            Records->StopNow();
            Nell->WalkTo(Records->GetActorTransform().TransformPosition(FVector(330, 190, 0)), 170.0f);
            for (const TCHAR* Who : { TEXT("driver"), TEXT("moody") }) { Person(Who)->LookAt(Player()); }
        }));
        Add(UseOn(LOCTEXT("TakeBridle", "Take the bridle, and leave your gun where it is"), Records, FVector(400, 60, 140), LOCTEXT("Bridle", "Take the bridle"), 230.0f, 60.0));
        Add(Say({ TEXT("c2_04_driver_0010"), TEXT("c2_04_nell_0080"), TEXT("c2_04_moody_0080"), TEXT("c2_04_driver_0020") }));
        Add(Do([this, Records, Nell, Moody]()
        {
            const FTransform At = Records->GetActorTransform();
            Moody->Place(At.TransformPosition(FVector(70, 170, 0)), 0.0f);
            Moody->WalkTo(At.TransformPosition(FVector(-150, 190, 0)), 120.0f);
            Nell->WalkTo(At.TransformPosition(FVector(-240, -130, 0)), 190.0f);
        }));
        const FVector Boxes[] = { FVector(-130, -50, 118), FVector(-130, 0, 118), FVector(-130, 50, 118) };
        const FText Names[] = { LOCTEXT("BoxTimber", "Open the box marked Timber"), LOCTEXT("BoxCreek", "Open the box marked B.C."), LOCTEXT("BoxStock", "Open the box marked Stock") };
        TArray<FTNWKOpeningTarget> Marked;
        for (int32 Each = 0; Each < 3; ++Each)
        {
            FTNWKOpeningTarget& Box = Marked.AddDefaulted_GetRef();
            Box.On = Records;
            Box.Location = Boxes[Each];
            Box.Verb = Names[Each];
            Box.Range = 210.0f;
            Box.ArrowAbove = 40.0;
        }
        const FTNWKOpeningTarget Right = Marked[1];
        Add(UseOneOf(LOCTEXT("FindBox", "Find the Black Creek box on the tail of the wagon"), Marked, [this, Right](int32 Option)
        {
            if (Option != 1)
            {
                Add(Say({ TEXT("c2_04_moody_0040") }));
                Add(UseOneOf(LOCTEXT("OtherBox", "Not that one. Try the box marked B.C."), { Right }, nullptr));
            }
            Add(Do([this]()
            {
                Thing(TEXT("c2_copies"))->SetActorHiddenInGame(false);
                PlaceThing(TEXT("c2_copies"), OtherWagon(TEXT("c2_records"))->GetActorTransform().TransformPosition(FVector(-118, 0, 116)), 10.0f);
                Caption(LOCTEXT("BlueWrapper", "[A blue wrapper. Three copies, every page signed and witnessed already.]"), 5.0f);
            }));
            Add(Say({ TEXT("c2_04_moody_0010") }));
        }));
    }
    else if (Stage == TEXT("obtain") && Way == TEXT("burglary"))
    {
        const FVector Sash = Town + FVector(-1235, 3560, 110);
        if (CoverApi->IsCovered())
        {
            Street();
            PlacePlayer(Town + FVector(-420, 3130, 0), 180.0f);
        }
        Add(Do([Nell, Town]() { Nell->LookAt(nullptr); Nell->WalkTo(Town + FVector(-1330, 3440, 0), 185.0f); }));
        Add(Use(LOCTEXT("GoRound", "Go round the back of the store, between the buildings"), Sash, LOCTEXT("LiftSash", "Ease the window up"), 2.2f, 190.0f));
        FTNWKCoverCard Card;
        Card.Kind = ETNWKCoverCardKind::Dated;
        Card.Title = LOCTEXT("DarkTitle", "Ezra Moody's room");
        Card.Line = LOCTEXT("DarkLine", "Over the store. Nobody home");
        Add(Cover(Card, [this, Room, Lamps]()
        {
            StageMercy(true, true);
            SetTime(20, 50);
            Lamps(false);
            PlacePlayer(Room + FVector(120, -110, 0), 130.0f);
            ShowPerson(TEXT("nell"), Room + FVector(-40, -60, 0), 0.0f)->LookAt(Player());
        }));
        Add(Say({ TEXT("c2_04_nell_0060"), TEXT("c2_04_amos_0020") }));
        FTNWKOpeningTarget Books[2];
        Books[0].Location = Room + FVector(-190, -95, 120);
        Books[0].Verb = LOCTEXT("SpineTimber", "Feel along the shelf by the door");
        Books[0].Range = 125.0f;
        Books[0].HoldSeconds = 1.0f;
        Books[1] = Books[0];
        Books[1].Location = Room + FVector(-190, 130, 120);
        Books[1].Verb = LOCTEXT("SpineCreek", "Feel along the shelf in the corner");
        Add(UseOneOf(LOCTEXT("InTheDark", "Find the Black Creek letter-book without the lamp"), { Books[0], Books[1] }, [this, Room, Lamps, Moody, Nell, Corner = Books[1]](int32 Option)
        {
            if (Option == 0)
            {
                Add(Do([this]() { Caption(LOCTEXT("Mules", "[\"Mules, 1889 to 1893.\" Eleven volumes.]"), 4.0f); }));
                Add(Use(LOCTEXT("TryCorner", "Mules. Try the other shelf"), Corner.Location, Corner.Verb, Corner.HoldSeconds, Corner.Range));
            }
            Add(Do([this, Room, Nell]()
            {
                Sound->PlayAt(ETNWKSynthSound::StepWood, Room + FVector(0, -330, 0), 0.9f, 0.8f);
                Caption(LOCTEXT("OnStairs", "[A step on the stairs. Somebody has come home early.]"), 4.5f);
                Nell->LookAt(nullptr);
                Nell->WalkTo(Room + FVector(-150, -20, 0), 170.0f);
            }));
            Add(GoTo(LOCTEXT("KeepStill", "Get back against the shelves, and keep still"), Room + FVector(-135, 70, 0), 75.0f));
            Add(TurnTo(Room + FVector(0, -200, 100)));
            Add(Do([this, Room, Moody]()
            {
                for (int32 Step = 0; Step < 2; ++Step) { Sound->PlayAt(ETNWKSynthSound::StepWood, Room + FVector(0, -260 + 90 * Step, 0), 0.8f, 0.9f); }
                ShowPerson(TEXT("moody"), Room + FVector(0, -175, 0), 90.0f)->WalkTo(Room + FVector(60, -40, 0), 70.0f);
            }));
            Add(Wait(2.6f));
            Add(Say({ TEXT("c2_04_moody_0060") }));
            Add(Do([this, Lamps, Nell]()
            {
                Lamps(true);
                Nell->LookAt(Person(TEXT("moody")));
                Person(TEXT("moody"))->LookAt(Nell);
            }));
            Add(Wait(1.0f));
            Add(Say({ TEXT("c2_04_nell_0070"), TEXT("c2_04_moody_0070") }));
            Add(Use(LOCTEXT("TakeCopies", "Take the blue wrapper off the desk"), Room + FVector(-10, 60, 85), LOCTEXT("TakeThem", "Take the copies"), 0.0f, 190.0f));
            Add(Say({ TEXT("c2_04_moody_0010") }));
        }));
    }
    else if (Stage == TEXT("obtain"))
    {
        if (CoverApi->IsCovered())
        {
            Street();
            PlacePlayer(Town + FVector(-330, 3450, 0), 150.0f);
        }
        Add(Use(LOCTEXT("UpStairs", "Knock at Moody's door, by the store"), Town + FVector(-560, 3560, 130), LOCTEXT("KnockVerb", "Knock"), 0.0f, 240.0f));
        FTNWKCoverCard Card;
        Card.Kind = ETNWKCoverCardKind::Dated;
        Card.Title = LOCTEXT("MoodyTitle", "Ezra Moody");
        Card.Line = LOCTEXT("MoodyLine", "Clerk, retired. Over the store");
        Add(Cover(Card, [this, Room, Lamps, SeatMoody]()
        {
            StageMercy(true, true);
            SetTime(20, 40);
            Lamps(true);
            SeatMoody();
            PlacePlayer(Room + FVector(-40, -120, 0), 80.0f);
            ShowPerson(TEXT("nell"), Room + FVector(110, -30, 0), 120.0f)->LookAt(Person(TEXT("moody")));
        }));
        Add(Say({ TEXT("c2_04_nell_0040"), TEXT("c2_04_moody_0010"), TEXT("c2_04_nell_0050"), TEXT("c2_04_moody_0020"), TEXT("c2_04_moody_0030") }));
        FTNWKOpeningTarget Books[2];
        Books[0].Location = Room + FVector(-190, -95, 120);
        Books[0].Verb = LOCTEXT("ShelfDoor", "Look along the shelf by the door");
        Books[0].Range = 125.0f;
        Books[1] = Books[0];
        Books[1].Location = Room + FVector(-190, 130, 120);
        Books[1].Verb = LOCTEXT("ShelfCorner", "Look along the shelf in the corner");
        Add(UseOneOf(LOCTEXT("FindBook", "Find the Black Creek letter-book for him"), { Books[0], Books[1] }, [this, Room, Corner = Books[1]](int32 Option)
        {
            if (Option == 0)
            {
                Add(TurnToPerson(TEXT("moody")));
                Add(Say({ TEXT("c2_04_moody_0040") }));
                Add(Use(LOCTEXT("TryOther", "Try the other shelf"), Corner.Location, Corner.Verb, 0.0f, Corner.Range));
            }
            Add(TakeUp(Thing(TEXT("c2_copies")), FVector(36, 0, 14)));
            Add(TurnToPerson(TEXT("moody")));
            Add(Say({ TEXT("c2_04_moody_0050") }));
            Add(Use(LOCTEXT("PressCopy", "Make the copy in his copying press"), Room + FVector(-24, 40, 100), LOCTEXT("TurnWheel", "Turn the wheel down, slowly"), 2.8f, 190.0f));
            Add(PutDown(Thing(TEXT("c2_copies")), nullptr, Room + FVector(56, 58, 76), 12.0f));
            Add(Do([this, Room]()
            {
                Sound->PlayAt(ETNWKSynthSound::Paper, Room + FVector(-24, 60, 90), 0.6f, 0.8f);
                Caption(LOCTEXT("Witnessed", "[Three copies. He signs each one, dates it, and blots it.]"), 5.0f);
            }));
            Add(Wait(4.0f));
        }));
    }
    else if (Stage == TEXT("roster"))
    {
        const bool bRoad = Way == TEXT("interception");
        const FVector Page = Room + FVector(10, 62, 76.2);
        if (CoverApi->IsCovered())
        {
            if (bRoad) { OnTheRoad(); PlacePlayer(StopAt + FVector(0, 1080, 0), -90.0f); }
            else
            {
                StageMercy(true, true);
                SetTime(20, 50);
                Lamps(true);
                PlacePlayer(Room + FVector(-60, -90, 0), 60.0f);
                ShowPerson(TEXT("nell"), Room + FVector(-30, -10, 0), 90.0f);
            }
            PlaceThing(TEXT("c2_copies"), bRoad ? Records->GetActorTransform().TransformPosition(FVector(-118, 0, 116)) : Room + FVector(56, 58, 76), 12.0f);
        }
        if (bRoad)
        {
            Add(UseOn(LOCTEXT("WatchRoad", "Watch the road while Nell reads"), Records, FVector(-260, 210, 120), LOCTEXT("KeepWatch", "Keep watch"), 190.0f, 60.0));
            Add(Do([this, Records, Nell, Moody]()
            {
                const FTransform At = Records->GetActorTransform();
                Nell->WalkTo(At.TransformPosition(FVector(-205, -30, 0)), 150.0f);
                Moody->WalkTo(At.TransformPosition(FVector(-150, 115, 0)), 120.0f);
                PlaceThing(TEXT("c2_roster"), At.TransformPosition(FVector(-128, -34, 117)), 180.0f);
            }));
        }
        else
        {
            Add(Do([this, Room, Nell, Moody, Page]()
            {
                if (!Moody->IsSeated())
                {
                    Moody->LookAt(nullptr);
                    Moody->WalkTo(Room + FVector(110, 60, 0), 110.0f);
                }
                Nell->WalkTo(Room + FVector(-20, 8, 0), 110.0f);
                PlaceThing(TEXT("c2_roster"), Page, 180.0f);
            }));
            Add(Use(LOCTEXT("WatchWindow", "Keep watch at the window while Nell reads"), Room + FVector(195, -20, 120), LOCTEXT("KeepWatch", "Keep watch"), 0.0f, 130.0f));
        }
        Add(Wait(1.6f));
        Add(Say({ TEXT("c2_04_moody_0090") }));
        Add(Do([Nell]() { Nell->LookAt(nullptr); }));
        Add(TurnToPerson(TEXT("nell")));
        Add(Do([this]() { Caption(LOCTEXT("StopsReading", "[Nell has stopped turning pages.]"), 4.0f); }));
        Add(Wait(2.4f));
        const FVector Sheet_ = bRoad ? Records->GetActorTransform().TransformPosition(FVector(-128, -34, 125)) : Page;
        Add(Use(LOCTEXT("SeeRoster", "See what she is looking at"), Sheet_ + FVector(0, 0, 14), LOCTEXT("LookRoster", "Look at the page"), 1.0f, 180.0f));
        Add(Do([this]() { Caption(LOCTEXT("Signature", "[A column of signatures. East door: A. Rook. The R is made like a four.]"), 7.0f); }));
        Add(Wait(5.2f));
        Add(Say({ TEXT("c2_04_nell_0090") }));
        Add(Do([this]() { ShowThing(TEXT("c2_roster"), false); }));
        Add(Wait(2.2f));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// C2_05 The Name He Signed

void ATNWKOpeningDirector::BuildC2_05(FName Stage)
{
    ATNWKGreyboxPerson* Nell = Person(TEXT("nell"));
    ATNWKGreyboxPerson* Bertha = Person(TEXT("bertha"));
    const auto AtTable = [this](bool bSeated)
    {
        StageMercy(true, true);
        SetTime(20, 20);
        ShowThing(TEXT("c2_seats"), true);
        PlaceThing(TEXT("c2_roster"), FVector(-222, 1186, 75.8), 90.0f);
        ShowPerson(TEXT("nell"), C2Across, 0.0f)->Sit(C2Across, 0.0f);
        ShowPerson(TEXT("bertha"), C2TableEnd, 90.0f)->Sit(C2TableEnd, 90.0f);
        if (bSeated)
        {
            SeatPlayer(FTNWKOpeningPlaces::AmosSeat, 180.0f);
            bCameraStale = true;
        }
    };
    /** The player's view goes with somebody, gently, unless the player is looking for themself. */
    const auto Watch = [this](const AActor* Whom, float DeltaSeconds)
    {
        const APlayerController* PC = Controller();
        if (!Whom || !PC || !PC->PlayerCameraManager || !Player() || Input().HasLookInput()) { return; }
        const float Want = static_cast<float>((Whom->GetActorLocation() - PC->PlayerCameraManager->GetCameraLocation()).Rotation().Yaw);
        const float Off = FMath::FindDeltaAngleDegrees(static_cast<float>(PC->PlayerCameraManager->GetCameraRotation().Yaw), Want);
        FTNWKPlayerInputFrame Turn;
        Turn.bInvertAlreadyApplied = true;
        Turn.LookMouseDegrees.X = FMath::Clamp(Off * 1.4f, -55.0f, 55.0f) * DeltaSeconds;
        Player()->GetGameplayCamera()->AddLookInput(Turn);
    };

    if (Stage == TEXT("table"))
    {
        AtTable(false);
        ShowPerson(TEXT("tom"), FVector(170, 690, 0), -120.0f)->LookAt(Player());
        PlacePlayer(FVector(-40, 420, 0), 82.0f);
        Add(Say({ TEXT("c2_05_tom_0010") }));
        Add(Use(LOCTEXT("SitWithNell", "Go in and sit down across from Nell"), FTNWKOpeningPlaces::AmosSeat + FVector(0, 0, 60), LOCTEXT("SitDown", "Sit down")));
        Add(Do([this]()
        {
            SeatPlayer(FTNWKOpeningPlaces::AmosSeat, 180.0f);
            FaceCamera();
            Hud->ClearObjective();
            Person(TEXT("tom"))->SetActorHiddenInGame(true);
        }));
        Add(Wait(2.8f));
        Add(Say({ TEXT("c2_05_nell_0010"), TEXT("c2_05_amos_0010"), TEXT("c2_05_nell_0020"), TEXT("c2_05_amos_0020"), TEXT("c2_05_bertha_0010") }));
        Add(Wait(1.2f));
    }
    else if (Stage == TEXT("answer"))
    {
        if (CoverApi->IsCovered()) { AtTable(true); }
        Add(Say({ TEXT("c2_05_nell_0030") }));
        Add(Choose({ LOCTEXT("Plainly", "Plainly"), LOCTEXT("Rescue", "Start with the rescue") }, [this](int32 Option)
        {
            Commit(TEXT("c2_05.manner"), FTNWKChoiceValue::MakeString(Option == 0 ? TEXT("plain") : TEXT("hedging")));
            if (Option == 0) { Add(Say({ TEXT("c2_05_amos_0030") })); }
            else
            {
                Add(Say({ TEXT("c2_05_amos_0040"), TEXT("c2_05_bertha_0020") }));
                Add(Wait(1.4f));
                Add(Say({ TEXT("c2_05_amos_0050") }));
            }
            Add(Wait(1.2f));
            Add(Say({ TEXT("c2_05_nell_0040"), TEXT("c2_05_amos_0060"), TEXT("c2_05_nell_0050"), TEXT("c2_05_amos_0070"), TEXT("c2_05_bertha_0030") }));
            Add(Wait(1.0f));
            Add(Say({ TEXT("c2_05_nell_0060"), TEXT("c2_05_amos_0080"), TEXT("c2_05_nell_0070"), TEXT("c2_05_amos_0090") }));
            Add(Wait(2.2f));
            Add(Say({ TEXT("c2_05_nell_0080") }));
            Add(Wait(1.8f));
            Add(Say({ TEXT("c2_05_amos_0100") }));
            Add(Do([this]() { Person(TEXT("nell"))->LookAt(nullptr); }));
            Add(Wait(6.0f)); // On her, and nothing else.
        }));
    }
    else if (Stage == TEXT("after"))
    {
        if (CoverApi->IsCovered()) { AtTable(true); }
        Add(Do([this, Nell, Watch]()
        {
            Nell->Place(C2Across + FVector(-34, 26, 0), 0.0f);
            Escort = [Nell, Watch](float DeltaSeconds) { Watch(Nell, DeltaSeconds); };
        }));
        Add(Wait(1.4f));
        Add(Do([this]()
        {
            PlaceThing(TEXT("c2_coat"), FVector(-238, 1214, 75.8), 94.0f);
            Sound->PlayAt(ETNWKSynthSound::Paper, FVector(-238, 1214, 80), 0.3f, 0.5f);
        }));
        Add(Wait(2.4f));
        Add(Say({ TEXT("c2_05_nell_0090"), TEXT("c2_05_amos_0110"), TEXT("c2_05_nell_0100") }));
        Add(Wait(1.0f));
        Add(Do([Nell]() { Nell->LookAt(nullptr); }));
        Add(WaitFor(TEXT("nell"), FVector(-322, 1318, 0), 90.0f, 6.0f));
        Add(Do([this, Nell]()
        {
            ATNWKGreyboxSet* Bedding = Thing(TEXT("c2_bedding"));
            Bedding->AttachToActor(Nell, FAttachmentTransformRules::KeepWorldTransform);
            Bedding->SetActorRelativeLocation(FVector(36, 0, 92));
            Bedding->SetActorRelativeRotation(FRotator(0, 0, 0));
            Bedding->SetActorRelativeScale3D(FVector(0.55, 0.42, 1.5));
            Nell->GetFigure()->SetPose(ETNWKGreyPose::Carry);
        }));
        Add(Wait(0.8f));
        Add(WaitFor(TEXT("nell"), FVector(0, 1030, 0), 95.0f, 9.0f));
        Add(WaitFor(TEXT("nell"), FVector(0, 730, 0), 95.0f, 6.0f));
        Add(Do([this, Nell]()
        {
            Escort = nullptr;
            StandPlayer(FVector(-62, 1150, 0), -60.0f);
            // Her own way across the yard, with the reading room's light behind her.
            Nell->WalkTo(FVector(420, 560, 0), 62.0f);
        }));
        Add(GoTo(LOCTEXT("LetHerGo", "Let her go"), FVector(0, 800, 0), 95.0f));
        Add(Do([this, Nell, Watch]()
        {
            Nell->WalkTo(FVector(1045, 815, 0), 100.0f);
            Escort = [Nell, Watch](float DeltaSeconds) { Watch(Nell, DeltaSeconds); };
        }));
        Add(Until(FText(), [Nell, Waited = MakeShared<float>(0.0f)](float DeltaSeconds) { return !Nell->IsWalking() || (*Waited += DeltaSeconds) > 16.0f; }));
        Add(Do([this, Nell]()
        {
            Sound->PlayAt(ETNWKSynthSound::Knock, FVector(1100, 815, 100), 0.5f, 0.7f);
            Thing(TEXT("c2_bedding"))->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
            Thing(TEXT("c2_bedding"))->SetActorScale3D(FVector::OneVector);
            ShowThing(TEXT("c2_bedding"), false);
            Nell->SetActorHiddenInGame(true);
            Hud->ClearObjective();
        }));
        Add(Wait(3.2f));
        (void)Bertha;
    }
}

#undef LOCTEXT_NAMESPACE
