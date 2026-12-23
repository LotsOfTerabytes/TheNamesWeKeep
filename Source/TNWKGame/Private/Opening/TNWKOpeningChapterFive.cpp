// Chapter Five: C5_01 to C5_05, one function per mission. How to write one: docs/MISSION_SCRIPTING.md. Lines come from
// docs/DIALOGUE_DRAFT.md by ID; stages, choices and dates come from the records (world-state/data). TEMP staging; captions,
// objectives and answers written here are new text for the writers.

#include "Opening/TNWKOpeningDirector.h"

#include "Atmosphere/TNWKAtmosphereTypes.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Cover/TNWKCoverSubsystem.h"
#include "EngineUtils.h"
#include "FrontEnd/TNWKFrontEndSubsystem.h"
#include "Opening/TNWKArt.h"
#include "Opening/TNWKGreybox.h"
#include "Opening/TNWKOpeningArchiveFire.h"
#include "Opening/TNWKOpeningFight.h"
#include "Opening/TNWKOpeningPlaces.h"
#include "Opening/TNWKOpeningSound.h"
#include "Opening/TNWKOpeningValley.h"
#include "Opening/TNWKSolid.h"
#include "Play/TNWKPlayHudSubsystem.h"
#include "Player/TNWKPlayerCharacter.h"
#include "Script/TNWKMissionDirector.h"
#include "Wiring/TNWKPlayerOptions.h"
#include "WorldState/StoryJournalState.h"
#include "WorldState/TNWKStorySubsystem.h"

#define LOCTEXT_NAMESPACE "TNWKOpeningC5"

using TNWKGreybox::EShape;

namespace
{
    // ---- Places ----
    /** Rosa's road, from below the line shack to the top of Hollow Pass: a straight piece of the valley's north road. */
    const FVector2D C5PassFrom(60000, -16000);
    const FVector2D C5PassTo(73500, -26460);
    constexpr double C5WaterAt = 8200.0;
    constexpr double C5TopAt = 15600.0;
    FVector C5OnPass(double Along, double Right = 0.0, double Above = 0.0)
    {
        const FVector2D Way = (C5PassTo - C5PassFrom).GetSafeNormal();
        const FVector2D At = C5PassFrom + Way * Along + FVector2D(-Way.Y, Way.X) * Right;
        return FTNWKValleyShape::Get().On(At.X, At.Y, Above);
    }
    const float C5PassYaw = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2((C5PassTo - C5PassFrom).Y, (C5PassTo - C5PassFrom).X)));

    /** How the escape wagon stands, packed, where Rosa left it in the summer (Chapter Three's EscapeWagon). */
    constexpr float C5EscapeYaw = 12.0f;

    /** Black Creek: the archive as it stands in the valley, on level ground of its own with its yard and its road. */
    const FVector C5Creek(300000, -520000, 0);
    const FVector C5Archive = C5Creek + FVector(-1700, 9000, 0);
    const FVector C5Door = C5Archive + ATNWKOpeningArchiveFire::DoorAt;
    /** Where Amos stood in 1891, by another door: as far back, and as far to the side. */
    const FVector C5Post = C5Door + FVector(-60, -900, 0);
    const FVector C5Gate = C5Creek + FVector(-450, 7650, 0);
    const FVector C5Safe = C5Creek + FVector(-2250, 7650, 0);
    const FVector C5DaneTable = C5Creek + FVector(-60, 4100, 0);
    /** The records hall, a place of its own. Its door is in the -y wall, as the archive's is. */
    const FVector C5Hall = C5Creek + FVector(0, -12000, 0);
    const FVector C5HallSize(1000, 700, 330);
    const FVector C5HallDoor = C5Hall + FVector(270, -350, 0);

    /** Riggs Station's freight shed, outside and in. */
    const FVector C5Shed = FTNWKOpeningPlaces::Road + FVector(-1450, FTNWKOpeningPlaces::StationY + 350, 0);
    const FVector C5ShedRoom(300000, -76000, 0);

    /** The last of the west road, and Lark Siding at the end of it, as Chapter Three made them (C3LarkAt). */
    const FVector C5LarkAt(300000, -269000, 0);
    constexpr double C5LarkY = 11200.0;
    constexpr double C5DriftY = 5200.0;
    const FVector C5Lark = C5LarkAt - FVector(0, C5LarkY + 200.0, 0);
    /** Before the hall there: so far out from its front wall, and so far along it. */
    FVector C5AtHall(double Out, double Along, double Up = 0.0) { return C5LarkAt + FVector(1200.0 - Out, 560.0 + Along, Up); }

    // ---- Mercy in the snow ----
    const FVector C5WagonSpots[] = { FVector(-720, -800, 0), FVector(-220, -800, 0), FVector(280, -800, 0) };
    const TCHAR* const C5WagonIds[] = { TEXT("c5_wagon_1"), TEXT("c5_wagon_2"), TEXT("c5_wagon_3") };
    /** What there is to take, in the record's order. */
    struct FC5Cargo
    {
        const TCHAR* Option;
        const TCHAR* Thing;
        const TCHAR* Mesh;
        const TCHAR* Else;
        FVector Pile;
        /** Left behind, by the empty houses. */
        FVector Left;
        FVector AtLark;
    };
    const FC5Cargo C5Cargo[] = {
        { TEXT("tools"), TEXT("c5_cargo_tools"), TEXT("SM_CargoTools"), TEXT("SM_Crate"), FVector(-600, -330, 0), FVector(1040, -130, 0), FVector(1060, 1160, 0) },
        { TEXT("household_goods"), TEXT("c5_cargo_goods"), TEXT("SM_CargoGoods"), TEXT("SM_Trunk"), FVector(-220, -290, 0), FVector(1035, 560, 0), FVector(1050, 1290, 0) },
        { TEXT("provisions"), TEXT("c5_cargo_food"), TEXT("SM_CargoFood"), TEXT("SM_FlourSack"), FVector(140, -330, 0), FVector(1035, 1190, 0), FVector(1070, 1420, 0) } };

    TWeakObjectPtr<ATNWKOpeningArchiveFire> C5FireOut;
    TWeakObjectPtr<ATNWKOpeningArchiveFire> C5FireIn;
    TWeakObjectPtr<ATNWKOpeningSnowfall> C5Snow;

    const TCHAR* C5Pick(const TCHAR* Want, const TCHAR* Else) { return TNWKArt::Mesh(Want) ? Want : Else; }

    void C5ShowActor(AActor* One, bool bShow)
    {
        if (!One) { return; }
        One->SetActorHiddenInGame(!bShow);
        One->SetActorEnableCollision(bShow);
    }

    /** On a plank down one side of a wagon's bed, facing in. */
    void C5SeatInBed(ATNWKGreyboxWagon* On, ATNWKGreyboxPerson* Who, double Along, double Side)
    {
        if (!On || !Who) { return; }
        Who->SetActorHiddenInGame(false);
        Who->Sit(FVector::ZeroVector, 0.0f, 40.0f);
        Who->AttachToActor(On, FAttachmentTransformRules::KeepRelativeTransform);
        Who->SetActorRelativeLocation(FVector(Along, Side * 40.0, 44));
        Who->SetActorRelativeRotation(FRotator(0, Side > 0 ? -90 : 90, 0));
    }

    // ---- Steps made of steps ----
    /** Something to look at or do, and what follows from it. */
    struct FC5Thing
    {
        FTNWKOpeningTarget Target;
        /** What happens next; it is told how many came before it. */
        TFunction<TArray<FTNWKOpeningStep>(int32 Before)> Then;
        /** The one that was wanted: the rest needn't be tried. */
        bool bEnds = false;
    };
    using FC5Use = TFunction<FTNWKOpeningStep(TArray<FTNWKOpeningTarget>, TFunction<void(int32)>)>;

    /** Several things, in whatever order the player comes to them, up to Most. One step, so what follows it can be added after it. */
    FTNWKOpeningStep C5EachOf(const FText& Objective, TArray<FC5Thing> Things, int32 Most, FC5Use Use, TFunction<void(const FText&)> SetLine)
    {
        struct FState
        {
            TArray<FC5Thing> Left;
            TArray<FTNWKOpeningStep> Now;
            int32 At = 0;
            int32 Before = 0;
            bool bBegun = false;
            bool bChoosing = true;
            bool bLast = false;
        };
        const TSharedRef<FState> State = MakeShared<FState>();
        const TSharedRef<int32> Used = MakeShared<int32>(INDEX_NONE);
        State->Left = MoveTemp(Things);
        FTNWKOpeningStep Step;
        Step.Objective = Objective;
        Step.Tick = [State, Used, Objective, Most, Use, SetLine](float DeltaSeconds)
        {
            for (int32 Guard = 0; Guard < 24; ++Guard)
            {
                if (State->At >= State->Now.Num())
                {
                    State->At = 0;
                    State->bBegun = false;
                    if (State->bChoosing && State->Left.IsValidIndex(*Used))
                    {
                        const FC5Thing Taken = State->Left[*Used];
                        State->Left.RemoveAt(*Used);
                        State->bLast = Taken.bEnds;
                        State->bChoosing = false;
                        State->Now = Taken.Then ? Taken.Then(State->Before) : TArray<FTNWKOpeningStep>();
                        ++State->Before;
                        *Used = INDEX_NONE;
                        continue;
                    }
                    if (State->Left.IsEmpty() || State->Before >= Most || State->bLast) { return true; }
                    TArray<FTNWKOpeningTarget> Targets;
                    for (const FC5Thing& Each : State->Left) { Targets.Add(Each.Target); }
                    State->bChoosing = true;
                    State->Now.Reset();
                    State->Now.Add(Use(MoveTemp(Targets), [Used](int32 Index) { *Used = Index; }));
                    SetLine(Objective);
                }
                const FTNWKOpeningStep Now = State->Now[State->At];
                if (!State->bBegun)
                {
                    State->bBegun = true;
                    if (!Now.Objective.IsEmpty()) { SetLine(Now.Objective); }
                    if (Now.Begin) { Now.Begin(); }
                }
                if (Now.Tick && !Now.Tick(DeltaSeconds)) { return false; }
                ++State->At;
                State->bBegun = false;
                DeltaSeconds = 0.0f;
            }
            return false;
        };
        return Step;
    }
}

void ATNWKOpeningDirector::ChapterFiveMissions(TArray<FStoryMission>& Out)
{
    FStoryMission& Road = Out.AddDefaulted_GetRef();
    Road.Id = TEXT("C5_01");
    Road.Build = &ATNWKOpeningDirector::BuildC5_01;
    Road.Number = LOCTEXT("C5Number", "Chapter Five");
    Road.Chapter = LOCTEXT("C5Name", "Open the Door");
    Road.Title = LOCTEXT("C5_01Title", "The Road Rosa Kept");
    Road.When = LOCTEXT("C5_01When", "Mercy, October 1903");
    Road.Giver = TEXT("rosa");
    Road.Ready = LOCTEXT("C5_01Ready", "All right. Show me the wagon.");
    Road.DayLine = LOCTEXT("C5_01Day", "Rosa wants to show you what is in that wagon of hers. Talk to her when you have the morning free");
    Road.Choices = { { TEXT("c5_01.told_rosa"), TEXT("return") } };

    FStoryMission& Leave = Out.AddDefaulted_GetRef();
    Leave.Id = TEXT("C5_02");
    Leave.Build = &ATNWKOpeningDirector::BuildC5_02;
    Leave.Title = LOCTEXT("C5_02Title", "People Before Furniture");
    Leave.When = LOCTEXT("C5_02When", "Mercy, first snow. Meridian means to clear the town. The old and the young go first");
    Leave.Giver = TEXT("rosa");
    Leave.Ready = LOCTEXT("C5_02Ready", "Bring the wagons round. We'll load them.");
    Leave.DayLine = LOCTEXT("C5_02Day", "Snow is coming, and so is Meridian. Tell Rosa when you are ready to move people to Lark Siding");
    Leave.Choices = { { TEXT("c5_02.cargo"), TEXT("cargo") } };

    FStoryMission& Papers = Out.AddDefaulted_GetRef();
    Papers.Id = TEXT("C5_03");
    Papers.Build = &ATNWKOpeningDirector::BuildC5_03;
    Papers.Title = LOCTEXT("C5_03Title", "In Someone Else's Custody");
    Papers.When = LOCTEXT("C5_03When", "Riggs Station, November 1903, evening. Sheriff Dane will meet you, and take the evidence");
    Papers.Giver = TEXT("nell");
    Papers.Ready = LOCTEXT("C5_03Ready", "I'll carry the box.");
    Papers.DayLine = LOCTEXT("C5_03Day", "Sheriff Dane will take the evidence tonight, at Riggs Station. Talk to Nell when you are ready to go");

    FStoryMission& Doors = Out.AddDefaulted_GetRef();
    Doors.Id = TEXT("C5_04");
    Doors.Build = &ATNWKOpeningDirector::BuildC5_04;
    Doors.Title = LOCTEXT("C5_04Title", "The Doors at Black Creek");
    Doors.When = LOCTEXT("C5_04When", "The twentieth of November, 1903. The records and the witnesses move tonight");
    Doors.Giver = TEXT("rosa");
    Doors.Ready = LOCTEXT("C5_04Ready", "It's the twentieth. Let's go and get them.");
    Doors.DayLine = LOCTEXT("C5_04Day", "Tonight Bertha and five clerks bring the last records out of the Black Creek archive. Tell Rosa when you are ready");
    Doors.Notice = LOCTEXT("C5_04Notice", "This mission contains a building on fire with people shut inside it, and it cannot be left once it begins: it runs straight on to the end of the chapter, and Amos's free days are over after it. The fire is shown at night, without flashing light. Nobody inside dies.");

    FStoryMission& Dawn = Out.AddDefaulted_GetRef();
    Dawn.Id = TEXT("C5_05");
    Dawn.Build = &ATNWKOpeningDirector::BuildC5_05;
    Dawn.Title = LOCTEXT("C5_05Title", "A Horse That Is Ready");
    Dawn.When = LOCTEXT("C5_05When", "Black Creek, before sunrise");
}

// ---------------------------------------------------------------------------------------------------------------
// Sets

void ATNWKOpeningDirector::BuildSetsC5()
{
    using namespace TNWKGreybox;
    const auto Solid = [](ATNWKGreyboxSet& Set, const TCHAR* Mesh, const FVector& At, float Yaw, const FVector& Size, const FLinearColor& Colour)
    {
        const int32 From = Set.Mark();
        Set.Add(EShape::Cube, At + FVector(0, 0, Size.Z * 0.5), Size, Colour, FRotator(0, Yaw, 0), true);
        Set.Cover(From, Mesh, At, FRotator(0, Yaw, 0));
    };
    const auto Shine = [](AActor& On, const FVector& At, float Lumens, float Radius, const FLinearColor& Colour)
    {
        UPointLightComponent* Light = NewObject<UPointLightComponent>(&On);
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetupAttachment(On.GetRootComponent());
        Light->SetRelativeLocation(At);
        Light->SetIntensityUnits(ELightUnits::Lumens);
        Light->SetIntensity(Lumens);
        Light->SetLightColor(Colour);
        Light->SetAttenuationRadius(Radius);
        Light->SetSourceRadius(12.0f);
        Light->SetCastShadows(false);
        Light->RegisterComponent();
    };
    const FLinearColor Lamplight(1.0f, 0.87f, 0.70f);
    const FLinearColor Moonlight(0.62f, 0.75f, 1.0f);
    /** A lantern on a hook or a crate: glass that shows, and a little light round it. */
    const auto Lantern = [&Shine, Lamplight](ATNWKGreyboxSet& Set, const FVector& At, float Lumens, float Radius)
    {
        const int32 From = Set.Mark();
        UStaticMeshComponent* Glass = Set.Add(EShape::Cylinder, At, FVector(13, 13, 19), Paper);
        Glass->SetMaterial(0, GlowMaterial(FLinearColor(1.0f, 0.86f, 0.62f), 1.0f));
        Glass->SetCastShadow(false);
        if (UStaticMeshComponent* Lit = TNWKArt::Place(Set, Set.GetRootComponent(), TEXT("SM_Lantern"), At) ? Set.Cover(From, TEXT("SM_LanternGlass"), At) : nullptr)
        {
            Lit->SetMaterial(0, GlowMaterial(FLinearColor(1.0f, 0.86f, 0.62f), 1.0f));
            Lit->SetCastShadow(false);
        }
        Shine(Set, At + FVector(0, 0, -14), Lumens, Radius, Lamplight);
    };

    // ---- People. Those other chapters know too are only made if nobody has yet. ----
    const auto Somebody = [this](const TCHAR* Id, const FText& Name, const FLinearColor& Coat, bool bHat, bool bSkirt, float Height, const TCHAR* Art)
    {
        if (!People.Contains(FName(Id))) { AddPerson(FName(Id), Name, Coat, bHat, bSkirt, Height, Art); }
    };
    const auto Figure = [](const TCHAR* Want, const TCHAR* Else) { return TNWKArt::Figure(Want) ? Want : Else; };
    Somebody(TEXT("bertha"), LOCTEXT("Bertha", "Bertha Kells"), FLinearColor(0.10f, 0.09f, 0.10f), false, true, 0.97f, TEXT("Bertha"));
    Somebody(TEXT("walt"), LOCTEXT("Walt", "Walt Haddon"), FLinearColor(0.24f, 0.19f, 0.14f), true, false, 1.02f, TEXT("Walt"));
    Somebody(TEXT("ida"), LOCTEXT("Ida", "Ida Haddon"), FLinearColor(0.28f, 0.20f, 0.22f), false, true, 0.96f, TEXT("Ida"));
    Somebody(TEXT("resident"), LOCTEXT("Resident", "Neighbour"), FLinearColor(0.22f, 0.24f, 0.22f), false, true, 0.97f, TEXT("WorkerWoman"));
    Somebody(TEXT("old_woman"), LOCTEXT("OldWoman", "Old woman"), FLinearColor(0.25f, 0.22f, 0.19f), false, true, 0.91f, Figure(TEXT("OldWoman"), TEXT("Greta")));
    Somebody(TEXT("old_man"), LOCTEXT("OldMan", "Old man"), FLinearColor(0.34f, 0.32f, 0.29f), true, false, 0.96f, Figure(TEXT("OldMan"), TEXT("Anders")));
    Somebody(TEXT("girl"), LOCTEXT("Girl", "Girl"), FLinearColor(0.30f, 0.31f, 0.27f), false, true, 0.70f, Figure(TEXT("Lucy"), TEXT("Girl")));
    Somebody(TEXT("c5_man"), LOCTEXT("Neighbour", "Neighbour"), FLinearColor(0.32f, 0.24f, 0.17f), true, false, 1.0f, TEXT("Worker"));
    Somebody(TEXT("c5_man_b"), LOCTEXT("Neighbour", "Neighbour"), FLinearColor(0.28f, 0.23f, 0.17f), true, false, 0.98f, TEXT("WorkerB"));
    Somebody(TEXT("c5_driver"), LOCTEXT("Neighbour", "Neighbour"), FLinearColor(0.26f, 0.25f, 0.20f), true, false, 1.03f, TEXT("Driver"));
    Somebody(TEXT("c5_woman"), LOCTEXT("Neighbour", "Neighbour"), FLinearColor(0.30f, 0.27f, 0.30f), false, true, 0.94f, TEXT("WorkerWoman"));
    Somebody(TEXT("c5_woman_b"), LOCTEXT("Neighbour", "Neighbour"), FLinearColor(0.24f, 0.28f, 0.32f), false, true, 0.99f, TEXT("WorkerWoman"));
    Somebody(TEXT("archive_clerk"), LOCTEXT("ArchiveClerk", "Clerk"), FLinearColor(0.36f, 0.36f, 0.35f), false, false, 0.97f, TEXT("Clerk"));
    Somebody(TEXT("c5_clerk_2"), LOCTEXT("ArchiveClerk", "Clerk"), FLinearColor(0.26f, 0.27f, 0.30f), false, true, 0.94f, TEXT("WorkerWoman"));
    Somebody(TEXT("c5_clerk_3"), LOCTEXT("ArchiveClerk", "Clerk"), FLinearColor(0.31f, 0.30f, 0.27f), false, false, 1.01f, TEXT("WorkerB"));
    Somebody(TEXT("c5_clerk_4"), LOCTEXT("ArchiveClerk", "Clerk"), FLinearColor(0.33f, 0.32f, 0.33f), false, true, 0.96f, TEXT("WorkerWoman"));
    Somebody(TEXT("c5_clerk_5"), LOCTEXT("ArchiveClerk", "Clerk"), FLinearColor(0.38f, 0.38f, 0.36f), false, false, 0.99f, TEXT("Clerk"));
    for (const TCHAR* Each : { TEXT("c5_guard_1"), TEXT("c5_guard_2"), TEXT("c5_guard_3") }) { Somebody(Each, LOCTEXT("HarkerMan", "Harker's man"), FLinearColor(0.10f, 0.12f, 0.15f), true, false, 1.0f, Figure(TEXT("Hired"), TEXT("Suit"))); }
    for (const TCHAR* Each : { TEXT("c5_deputy"), TEXT("c5_deputy_2") }) { Somebody(Each, LOCTEXT("Deputy", "Deputy"), FLinearColor(0.22f, 0.19f, 0.15f), true, false, 1.01f, TEXT("Driver")); }

    ATNWKOpeningSnowfall* Snowfall = GetWorld()->SpawnActor<ATNWKOpeningSnowfall>();
    Snowfall->Build();
    C5Snow = Snowfall;

    // ---- C5_01: what Rosa has ready ----
    {
        ATNWKGreyboxWagon* Escape = MakeWagon(TEXT("c5_escape_wagon"), FVector(0, -95000, 0), 0.0f); // The same wagon with its team, for the morning at Black Creek.
        if (!TNWKArt::Place(*Escape, Escape->GetRootComponent(), TEXT("SM_WagonCanvas")))
        {
            // Canvas over hoops, lashed at both ends.
            TNWKGreybox::Add(*Escape, Escape->GetRootComponent(), EShape::Cylinder, FVector(-32, 0, 131), FVector(118, 128, 206), Cloth, FRotator(90, 0, 0));
            for (const double Hoop : { -136.0, -32.0, 72.0 }) { TNWKGreybox::Add(*Escape, Escape->GetRootComponent(), EShape::Cylinder, FVector(Hoop, 0, 131), FVector(121, 131, 4), DarkWood, FRotator(90, 0, 0)); }
        }
        MakeThing(TEXT("c5_tin"), FVector::ZeroVector, 0.0f, EShape::Cube, FVector(28, 18, 12), Iron * 2.0f, TEXT("SM_CashBox"));
        ATNWKGreyboxSet* Water = MakeThing(TEXT("c5_water"), C5OnPass(C5WaterAt, 560.0, -52.0), 20.0f, EShape::Cylinder, FVector(62, 62, 80), DarkWood, TEXT("SM_Barrel"));
        Water->Add(EShape::Cylinder, FVector(0, 0, 76), FVector(50, 50, 3), FLinearColor(0.05f, 0.09f, 0.11f));
        MakeThing(TEXT("c5_water_lid"), C5OnPass(C5WaterAt, 560.0, 30.0), 12.0f, EShape::Cylinder, FVector(84, 78, 10), Rock * 1.2f, nullptr);
        ATNWKGreyboxSet* Mark = NewSet(C5OnPass(C5WaterAt - 30.0, 440.0), 0.0f);
        Mark->Add(EShape::Sphere, FVector(0, 0, 14), FVector(60, 52, 36), Rock * 1.15f);
        Mark->Add(EShape::Sphere, FVector(3, -2, 40), FVector(42, 38, 26), Rock * 1.3f);
        Mark->Add(EShape::Sphere, FVector(-1, 2, 60), FVector(27, 25, 19), Rock * 1.2f);
    }

    // ---- C5_02: three wagons with planks down their sides, three piles, and the road to Lark Siding ----
    for (int32 Index = 0; Index < 3; ++Index)
    {
        ATNWKGreyboxWagon* One = MakeWagon(C5WagonIds[Index], C5WagonSpots[Index], -90.0f);
        for (const double Side : { -40.0, 40.0 }) { TNWKGreybox::Add(*One, One->GetRootComponent(), EShape::Cube, FVector(0, Side, 121), FVector(128, 26, 5), PaleWood); }
    }
    for (const FC5Cargo& Each : C5Cargo) { MakeThing(Each.Thing, Each.Pile, 0.0f, EShape::Cube, FVector(110, 80, 70), Each.Option == FString(TEXT("provisions")) ? Cloth : Wood, C5Pick(Each.Mesh, Each.Else)); }
    MakeThing(TEXT("c5_old_chair"), FVector(-250, 742, 0), 90.0f, EShape::Cube, FVector(45, 45, 46), Wood, TEXT("SM_ChairPlain"));
    MakeThing(TEXT("c5_plank"), FVector::ZeroVector, 0.0f, EShape::Cube, FVector(190, 26, 5), PaleWood, nullptr);
    MakeThing(TEXT("c5_press"), FVector::ZeroVector, 0.0f, EShape::Cube, FVector(78, 70, 104), Cloth * 0.8f, nullptr); // Under a sheet.
    {
        ATNWKGreyboxSet* Drift = MakeThing(TEXT("c5_drift"), C5Lark + FVector(-120, C5DriftY, 0), 0.0f, EShape::Sphere, FVector(10, 10, 2), Paper, nullptr);
        const FLinearColor White(0.62f, 0.66f, 0.72f);
        Drift->Add(EShape::Sphere, FVector(110, -80, 2), FVector(260, 420, 62), White);
        Drift->Add(EShape::Sphere, FVector(-150, 60, 0), FVector(300, 520, 50), White);
        Drift->Add(EShape::Sphere, FVector(330, 90, 0), FVector(340, 460, 70), White);
    }

    MakeThing(TEXT("c5_lark_bench"), C5AtHall(48, 290), -90.0f, EShape::Cube, FVector(180, 40, 46), DarkWood, TEXT("SM_Bench"));

    // ---- C5_03: the freight shed at Riggs ----
    {
        ATNWKGreyboxSet* Shed = NewSet(C5Shed);
        Shed->SetFixed();
        Solid(*Shed, C5Pick(TEXT("SM_TrackShed"), TEXT("SM_LineShack")), FVector::ZeroVector, 90.0f, FVector(500, 400, 320), Wood);
        Lantern(*Shed, FVector(228, -120, 205), 26.0f, 1500.0f);
        for (const FVector& At : { FVector(300, -330, 0), FVector(330, 300, 0) }) { TNWKSolid::Fit(TNWKArt::Place(*Shed, Shed->GetRootComponent(), TEXT("SM_Crate"), At, FRotator(0, At.Y, 0))); }

        MakeRoom(TEXT("c5_shed_room"), C5ShedRoom, FVector(760, 620, 310), nullptr, true);
        ATNWKGreyboxSet* In = NewSet(C5ShedRoom);
        In->SetFixed();
        int32 From = In->Mark();
        In->Add(EShape::Cube, FVector(0, 90, 38), FVector(160, 78, 76), DarkWood, FRotator::ZeroRotator, true);
        In->Cover(From, C5Pick(TEXT("SM_OfficeTable"), TEXT("SM_LawDesk")), FVector(0, 90, 0));
        From = In->Mark();
        In->Add(EShape::Cube, FVector(130, 175, 23), FVector(42, 42, 46), Wood);
        In->Cover(From, TEXT("SM_ChairPlain"), FVector(130, 175, 0), FRotator(0, 200, 0));
        for (const FVector& At : { FVector(-290, 40, 0), FVector(-290, 130, 0) })
        {
            From = In->Mark();
            In->Add(EShape::Cube, At + FVector(0, 0, 38), FVector(90, 88, 76), PaleWood, FRotator::ZeroRotator, true);
            In->Cover(From, TEXT("SM_Crate"), At, FRotator::ZeroRotator);
        }
        In->Add(EShape::Cube, FVector(-290, 85, 79), FVector(96, 180, 4), PaleWood); // Boards across them, for the map.
        In->Add(EShape::Cube, FVector(-288, 85, 81.6), FVector(66, 128, 0.6), Paper);
        for (const TPair<FVector2D, float>& Line : { TPair<FVector2D, float>(FVector2D(-10, 10), 62.0f), TPair<FVector2D, float>(FVector2D(8, -22), 100.0f), TPair<FVector2D, float>(FVector2D(14, 30), 28.0f) })
        {
            In->Add(EShape::Cube, FVector(-288 + Line.Key.X, 85 + Line.Key.Y, 82.1), FVector(62, 1.4, 0.4), DarkWood, FRotator(0, Line.Value, 0)); // The road, the creek, the spur.
        }
        for (const FVector& At : { FVector(300, 240, 0), FVector(320, -60, 0), FVector(-320, 260, 0), FVector(-330, -230, 0) }) { TNWKSolid::Fit(TNWKArt::Place(*In, In->GetRootComponent(), At.X > 0 ? TEXT("SM_Barrel") : TEXT("SM_Crate"), At, FRotator(0, At.Y, 0))); }
        Lantern(*In, FVector(60, 105, 87), 20.0f, 700.0f);
        Lantern(*In, FVector(-262, 150, 93), 16.0f, 600.0f);
        MakeThing(TEXT("c5_box"), FVector::ZeroVector, 0.0f, EShape::Cube, FVector(45, 35, 30), Wood, C5Pick(TEXT("SM_RecordBox"), nullptr));
        for (int32 Index = 0; Index < 3; ++Index)
        {
            MakeThing(FName(TEXT("c5_paper"), Index + 1), FVector::ZeroVector, 0.0f, EShape::Cube, Index == 0 ? FVector(26, 34, 5) : FVector(24, 33, 1.6), Index == 0 ? DarkWood * 1.4f : Paper, nullptr);
            MakeThing(FName(TEXT("c5_pin"), Index + 1), FVector::ZeroVector, 0.0f, EShape::Cylinder, FVector(4, 4, 7), Iron, nullptr);
        }
        MakeThing(TEXT("c5_receipt"), FVector::ZeroVector, 0.0f, EShape::Cube, FVector(20, 28, 0.6), Paper * 1.1f, nullptr);
    }

    // ---- C5_04 and C5_05: Black Creek ----
    MakeGround(TEXT("c5_creek_ground"), C5Creek, 7400.0, 57);
    {
        ATNWKGreyboxSet* Yard = NewSet(C5Creek);
        Yard->SetFixed();
        // Fences either side of the gate, along the road.
        const auto Run = [Yard](const FVector& Start, int32 Bays)
        {
            for (int32 Bay = 0; Bay < Bays; ++Bay)
            {
                const int32 From = Yard->Mark();
                const FVector At = Start + FVector(0, 300 * Bay, 0);
                Yard->Add(EShape::Cube, At + FVector(0, 150, 60), FVector(9, 300, 12), PaleWood);
                Yard->Add(EShape::Cube, At + FVector(0, 150, 112), FVector(9, 300, 12), PaleWood);
                Yard->Add(EShape::Cube, At + FVector(0, 0, 65), FVector(16, 16, 140), DarkWood);
                Yard->Cover(From, TEXT("SM_FenceRail"), At, FRotator(0, 90, 0));
            }
            TNWKSolid::Box(Yard->GetRootComponent(), Start + FVector(0, 150.0 * Bays, 60), FVector(16, 300.0 * Bays, 120));
        };
        Run(FVector(-450, 5900, 0), 5);
        Run(FVector(-450, 8000, 0), 7);
        // Freight left standing about: what there is to get behind.
        const TPair<const TCHAR*, FVector> Freight[] = { { TEXT("SM_WoodStack"), FVector(-820, 8330, 0) }, { TEXT("SM_LogPile"), FVector(-2280, 8180, 0) }, { TEXT("SM_Crate"), FVector(-1000, 7180, 0) }, { TEXT("SM_Crate"), FVector(-1085, 7150, 0) },
            { TEXT("SM_Crate"), FVector(-640, 7330, 0) }, { TEXT("SM_Barrel"), FVector(-700, 7270, 0) }, { TEXT("SM_WoodStack"), FVector(-1980, 7060, 0) } };
        for (const TPair<const TCHAR*, FVector>& Each : Freight)
        {
            if (UStaticMeshComponent* Thing = TNWKArt::Place(*Yard, Yard->GetRootComponent(), Each.Key, Each.Value, FRotator(0, Each.Value.X * 0.13, 0))) { TNWKSolid::Fit(Thing); }
            else { Yard->Add(EShape::Cube, Each.Value + FVector(0, 0, 50), FVector(130, 80, 100), Wood, FRotator::ZeroRotator, true); }
        }
        // A high, cold, unshadowed fill, as 1891 has, so the yard reads before the fire takes hold.
        Shine(*Yard, FVector(-1500, 7600, 900), 420.0f, 4200.0f, Moonlight);

        const FLinearColor Brick(0.24f, 0.135f, 0.105f);
        ATNWKGreyboxSet* Stands = MakeThing(TEXT("c5_archive"), C5Archive, 0.0f, EShape::Cube, FVector(1500, 900, 460), Brick, nullptr, true);
        for (const double Side : { -1.0, 1.0 }) { Stands->Add(EShape::Cube, FVector(0, Side * 243, 582), FVector(1590, 612, 12), DarkWood, FRotator(0, 0, Side * 33.0)); }
        Stands->Add(EShape::Cube, ATNWKOpeningArchiveFire::DoorAt + FVector(0, -2, 102), FVector(92, 8, 204), DarkWood);
        for (const double Stirrup : { -72.0, 72.0 }) { Stands->Add(EShape::Cube, ATNWKOpeningArchiveFire::DoorAt + FVector(Stirrup, -10, 118), FVector(10, 22, 10), Iron); }
        Stands->Cover(0, TEXT("SM_Archive"));

        // Burnt out: the walls, broken at the top, and the doorway he held open.
        ATNWKGreyboxSet* Burnt = NewSet(C5Archive);
        Burnt->SetFixed();
        Things.Add(TEXT("c5_archive_burnt"), Burnt);
        const FLinearColor Scorched = Brick * 0.42f;
        FRandomStream Chance(22);
        const auto Wall = [Burnt, &Chance, Scorched](double From, double To, double Low, double High)
        {
            for (double X = From; X < To - 1.0; X += 75.0)
            {
                const double Wide = FMath::Min(75.0, To - X);
                const double Top = High + Chance.FRandRange(-70.0f, 45.0f);
                Burnt->Add(EShape::Cube, FVector(X + Wide * 0.5, -438, (Low + Top) * 0.5), FVector(Wide + 1.0, 24, Top - Low), Scorched, FRotator::ZeroRotator, true);
            }
        };
        const double Holes[][4] = { { -612, -502, 185, 335 }, { -385, -275, 185, 335 }, { -60, 50, 185, 335 }, { 224, 316, 0, 205 }, { 490, 600, 185, 335 } };
        double At = -750.0;
        for (const double* Hole : Holes)
        {
            Wall(At, Hole[0], -40, 420);
            if (Hole[2] > 0.0) { Wall(Hole[0], Hole[1], -40, Hole[2] + 10.0); }
            Wall(Hole[0], Hole[1], Hole[3] + 45.0, 420);
            At = Hole[1];
        }
        Wall(At, 750.0, -40, 420);
        for (int32 Piece = 0; Piece < 12; ++Piece)
        {
            const double Y = -412.0 + 75.0 * Piece;
            for (const double Side : { -1.0, 1.0 })
            {
                const double High = 430.0 + 210.0 * (1.0 - FMath::Abs(Y) / 450.0) * (Side < 0 ? 0.3 : 1.0) + Chance.FRandRange(-60.0f, 40.0f);
                Burnt->Add(EShape::Cube, FVector(Side * 738, Y, High * 0.5 - 20), FVector(24, 76, High + 40), Scorched, FRotator::ZeroRotator, true);
            }
            Burnt->Add(EShape::Cube, FVector(-690 + 125.0 * Piece, 438, 170), FVector(126, 24, 380 + Chance.FRandRange(-90.0f, 60.0f)), Scorched, FRotator::ZeroRotator, true);
        }
        for (int32 Beam = 0; Beam < 7; ++Beam)
        {
            const FVector Lies(-560.0 + 180.0 * Beam, Chance.FRandRange(-240.0f, 180.0f), 70.0 + 26.0 * (Beam % 3));
            const FRotator Turn(Chance.FRandRange(-30.0f, 34.0f), Chance.FRandRange(40.0f, 130.0f), 0);
            const int32 From = Burnt->Mark();
            Burnt->Add(EShape::Cube, Lies, FVector(520, 24, 22), DarkWood * 0.4f, Turn);
            Burnt->Cover(From, TEXT("SM_CharredBeam"), Lies, Turn);
        }
        Burnt->Add(EShape::Cube, FVector(0, 0, 8), FVector(1450, 850, 30), DarkWood * 0.35f);

        MakeThing(TEXT("c5_bar"), C5Door, 0.0f, EShape::Cube, FVector(236, 12, 14), PaleWood, TEXT("SM_DoorBar"));
        ATNWKGreyboxSet* Lintel = MakeThing(TEXT("c5_lintel"), C5Door, 0.0f, EShape::Cube, FVector(150, 26, 22), DarkWood * 0.6f, nullptr);
        Lintel->Add(EShape::Cube, FVector(10, -4, -9), FVector(96, 18, 12), DarkWood * 0.5f, FRotator(4, 0, 0));
        ATNWKGreyboxSet* Fallen = MakeThing(TEXT("c5_fallen"), C5Door, 0.0f, EShape::Cube, FVector(40, 40, 24), DarkWood * 0.4f, nullptr);
        Fallen->Add(EShape::Cube, FVector(-10, -26, 96), FVector(236, 20, 20), DarkWood * 0.4f, FRotator(52, 8, 0));
        Fallen->Add(EShape::Cube, FVector(22, -40, 70), FVector(210, 18, 18), DarkWood * 0.4f, FRotator(-38, -6, 0));
        for (int32 Lump = 0; Lump < 9; ++Lump) { Fallen->Add(EShape::Cube, FVector(-90 + 23 * Lump, -46 - 17 * (Lump % 3), 12 + 9 * (Lump % 2)), FVector(34, 24, 20), Brick * 0.5f, FRotator(12 * Lump, 41 * Lump, 0)); }

        ATNWKGreyboxSet* Gun = MakeThing(TEXT("c5_gun"), C5Post, 0.0f, EShape::Cube, FVector(15, 2.4, 2.8), Iron, nullptr); // Its barrel along +x, lying on its side.
        Gun->Add(EShape::Cylinder, FVector(-9.5, 0, 2.2), FVector(4.4, 4.4, 5), Iron, FRotator(90, 0, 0));
        Gun->Add(EShape::Cube, FVector(-16.5, 4.6, 1.8), FVector(4.6, 12, 2.8), DarkWood * 1.6f, FRotator(0, -24, 0));

        for (int32 Index = 0; Index < 5; ++Index) { MakeThing(FName(TEXT("c5_blanket"), Index + 1), C5Safe, 0.0f, EShape::Cube, FVector(84, 180, 6), Cloth * (0.7f + 0.06f * Index), TEXT("SM_Bedroll")); }
        for (int32 Index = 0; Index < 6; ++Index) { MakeThing(FName(TEXT("c5_saved"), Index + 1), C5Safe + FVector(-190 + 52 * (Index % 3), 330 + 6 * Index, Index < 3 ? 0 : 31), 7.0f * Index, EShape::Cube, FVector(45, 35, 30), Wood, C5Pick(TEXT("SM_RecordBox"), nullptr)); }

        ATNWKGreyboxSet* Desk = MakeThing(TEXT("c5_dane_table"), C5DaneTable, 0.0f, EShape::Cube, FVector(120, 65, 5), PaleWood, nullptr);
        Desk->Add(EShape::Cube, FVector(0, 0, 73), FVector(120, 65, 5), PaleWood);
        for (const FVector2D& Leg : { FVector2D(-52, -26), FVector2D(52, -26), FVector2D(-52, 26), FVector2D(52, 26) }) { Desk->Add(EShape::Cube, FVector(Leg.X, Leg.Y, 35), FVector(7, 7, 70), Wood); }
        Desk->Cover(0, C5Pick(TEXT("SM_OfficeTable"), TEXT("SM_LawDesk")));
        TNWKSolid::Box(Desk->GetRootComponent(), FVector(0, 0, 40), FVector(112, 58, 80));
        Lantern(*Desk, FVector(44, 8, 86), 18.0f, 900.0f);
    }

    // The records hall: brick, a boarded floor, shelves to the ceiling, and one door.
    {
        ATNWKGreyboxSet* In = MakeThing(TEXT("c5_hall"), C5Hall, 0.0f, EShape::Cube, FVector(4, 4, 1), Wood, nullptr);
        const FLinearColor Inside(0.17f, 0.095f, 0.075f);
        const FVector Half = C5HallSize * 0.5;
        In->Add(EShape::Cube, FVector(0, 0, -10), FVector(C5HallSize.X + 60, C5HallSize.Y + 60, 20), Wood * 0.7f, FRotator::ZeroRotator, true);
        In->Add(EShape::Cube, FVector(0, 0, C5HallSize.Z + 6), FVector(C5HallSize.X + 40, C5HallSize.Y + 40, 12), DarkWood, FRotator::ZeroRotator, true);
        In->Add(EShape::Cube, FVector(0, Half.Y + 8, Half.Z), FVector(C5HallSize.X + 30, 16, C5HallSize.Z), Inside, FRotator::ZeroRotator, true);
        for (const double Side : { -1.0, 1.0 }) { In->Add(EShape::Cube, FVector(Side * (Half.X + 8), 0, Half.Z), FVector(16, C5HallSize.Y, C5HallSize.Z), Inside, FRotator::ZeroRotator, true); }
        In->Add(EShape::Cube, FVector((-Half.X + 222) * 0.5, -Half.Y - 8, Half.Z), FVector(222 + Half.X, 16, C5HallSize.Z), Inside, FRotator::ZeroRotator, true);
        In->Add(EShape::Cube, FVector((318 + Half.X) * 0.5, -Half.Y - 8, Half.Z), FVector(Half.X - 318, 16, C5HallSize.Z), Inside, FRotator::ZeroRotator, true);
        In->Add(EShape::Cube, FVector(270, -Half.Y - 8, (206 + C5HallSize.Z) * 0.5), FVector(96, 16, C5HallSize.Z - 206), Inside, FRotator::ZeroRotator, true);
        In->Add(EShape::Cube, FVector(270, -Half.Y - 30, 103), FVector(130, 6, 220), Inside, FRotator::ZeroRotator, true)->SetMaterial(0, GlowMaterial(FLinearColor(0.32f, 0.44f, 0.66f), 0.05f)); // Night and snow, out there.
        Shine(*In, FVector(270, -Half.Y + 70, 150), 26.0f, 620.0f, Moonlight);
        Shine(*In, FVector(120, 40, 270), 22.0f, 1100.0f, FLinearColor(0.85f, 0.88f, 1.0f));
        for (int32 Beam = -2; Beam <= 2; ++Beam) { In->Add(EShape::Cube, FVector(Beam * 200, 0, C5HallSize.Z - 12), FVector(18, C5HallSize.Y, 24), DarkWood * 0.7f); }
        // Shelves, both sides boxed, with a way round each end; and one run along the back wall.
        FRandomStream Chance(77);
        const auto Rack = [In, &Chance](const FVector& At, float Yaw, double Length)
        {
            const FRotator Way(0, Yaw, 0);
            const auto Put = [In, &At, &Way](const FVector& Where, const FVector& Size, const FLinearColor& Colour) { In->Add(EShape::Cube, At + Way.RotateVector(Where), Size, Colour, Way); };
            for (const double End : { -0.5, 0.5 }) { Put(FVector(End * Length, 0, 112), FVector(8, 54, 224), DarkWood); }
            for (const double Shelf : { 14.0, 82.0, 150.0, 218.0 }) { Put(FVector(0, 0, Shelf), FVector(Length, 54, 5), DarkWood); }
            for (const double Shelf : { 17.0, 85.0, 153.0 })
            {
                for (double Along = -Length * 0.5 + 30.0; Along < Length * 0.5 - 20.0; Along += 47.0)
                {
                    if (Chance.FRand() < 0.16f) { continue; }
                    const FVector Where = At + Way.RotateVector(FVector(Along, Chance.FRandRange(-6.0f, 6.0f), Shelf));
                    const FRotator Turn(0, Yaw + 90.0f + Chance.FRandRange(-9.0f, 9.0f), 0);
                    const int32 From = In->Mark();
                    In->Add(EShape::Cube, Where + FVector(0, 0, 15), FVector(45, 35, 30), Chance.FRand() < 0.5f ? Wood : Cloth * 0.7f, Turn);
                    In->Cover(From, TEXT("SM_RecordBox"), Where, Turn);
                }
            }
            TNWKSolid::Box(In->GetRootComponent(), At + FVector(0, 0, 112), FRotator(0, Yaw, 0).RotateVector(FVector(Length, 56, 224)).GetAbs());
        };
        Rack(FVector(-40, -20, 0), 90.0f, 250.0);
        Rack(FVector(-240, -20, 0), 90.0f, 250.0);
        Rack(FVector(180, Half.Y - 30.0, 0), 0.0f, 420.0);
        // A shelf come down in the back aisle, and a roof beam in the front one. They come later.
        MakeThing(TEXT("c5_shelf"), C5Hall, 0.0f, EShape::Cube, FVector(196, 44, 8), DarkWood * 1.4f, nullptr);
        ATNWKGreyboxSet* Beam = MakeThing(TEXT("c5_hall_beam"), C5Hall + FVector(-40, -Half.Y + 118, 0), 0.0f, EShape::Cube, FVector(30, 30, 16), DarkWood * 0.4f, nullptr);
        Beam->Add(EShape::Cube, FVector(0, 0, 72), FVector(26, 330, 24), DarkWood * 0.45f, FRotator(0, 14, 24));
        Beam->Add(EShape::Cube, FVector(-26, 10, 30), FVector(20, 280, 20), DarkWood * 0.45f, FRotator(0, -22, -8));
        TNWKSolid::Box(Beam->GetRootComponent(), FVector(-20, 0, 90), FVector(120, 240, 180));
        TNWKSolid::Box(In->GetRootComponent(), FVector(-Half.X + 60, 0, 90), FVector(120, C5HallSize.Y, 180)); // The fire's own ground.
        MakeThing(TEXT("c5_ledgers"), C5Hall + FVector(330, 60, 0), 24.0f, EShape::Cube, FVector(60, 44, 26), Wood, C5Pick(TEXT("SM_RecordBox"), nullptr));
    }
    ATNWKOpeningArchiveFire* Outside = GetWorld()->SpawnActor<ATNWKOpeningArchiveFire>(C5Archive, FRotator::ZeroRotator);
    Outside->BuildOutside();
    C5FireOut = Outside;
    ATNWKOpeningArchiveFire* Within = GetWorld()->SpawnActor<ATNWKOpeningArchiveFire>(C5Hall, FRotator::ZeroRotator);
    Within->BuildInside(C5HallSize);
    C5FireIn = Within;
    DressC5();
}

/** Everything of this chapter's as the story has left it: nothing burning, nothing falling, and nobody's things lying about. */
void ATNWKOpeningDirector::DressC5()
{
    if (!Things.Contains(TEXT("c5_archive"))) { return; }
    for (ATNWKOpeningArchiveFire* Each : { C5FireOut.Get(), C5FireIn.Get() })
    {
        if (!Each) { continue; }
        Each->SetDoorOpen(false);
        Each->SetSmoulder(false);
        Each->SetLevel(0.0f, true);
    }
    if (C5Snow.IsValid()) { C5Snow->SetFall(0.0f); }
    for (const TCHAR* Each : { TEXT("c5_tin"), TEXT("c5_plank"), TEXT("c5_press"), TEXT("c5_box"), TEXT("c5_receipt"), TEXT("c5_lintel"), TEXT("c5_fallen"), TEXT("c5_gun"), TEXT("c5_shelf"), TEXT("c5_hall_beam"), TEXT("c5_dane_table"), TEXT("c5_old_chair") })
    {
        ATNWKGreyboxSet* One = Thing(Each);
        One->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
        ShowThing(Each, false);
    }
    for (int32 Index = 1; Index <= 6; ++Index)
    {
        ShowThing(FName(TEXT("c5_saved"), Index), false);
        if (Index <= 5) { ShowThing(FName(TEXT("c5_blanket"), Index), false); }
        if (Index > 3) { continue; }
        ShowThing(FName(TEXT("c5_paper"), Index), false);
        ShowThing(FName(TEXT("c5_pin"), Index), false);
    }
    for (const TCHAR* Each : C5WagonIds)
    {
        ATNWKGreyboxWagon* One = OtherWagon(Each);
        One->StopNow();
        One->SetActorLocationAndRotation(FVector(0, -95000, 0), FRotator::ZeroRotator);
        C5ShowActor(One, false);
    }
    ATNWKGreyboxWagon* Escape = OtherWagon(TEXT("c5_escape_wagon"));
    Escape->StopNow();
    Escape->SetActorLocationAndRotation(FVector(0, -95000, 0), FRotator::ZeroRotator);
    C5ShowActor(Escape, false);

    const bool bGone = IsDone(TEXT("C5_02"));
    const FString Took = FlagOf(TEXT("c5_02.cargo"));
    for (const FC5Cargo& Each : C5Cargo)
    {
        // What went is at Lark Siding; what didn't is by the empty houses until the town changes again.
        const bool bTook = bGone && Took.Contains(Each.Option);
        PlaceThing(Each.Thing, bTook ? C5LarkAt + Each.AtLark : Each.Left, 90.0f);
        ShowThing(Each.Thing, bGone && !(IsEpilogue() && !bTook));
    }
    PlaceThing(TEXT("c5_bar"), C5Door + FVector(0, -14, 123));
    const bool bBurnt = IsDone(TEXT("C5_04"));
    ShowThing(TEXT("c5_archive"), !bBurnt);
    ShowThing(TEXT("c5_bar"), !bBurnt);
    ShowThing(TEXT("c5_archive_burnt"), bBurnt);
}

// ---------------------------------------------------------------------------------------------------------------
// C5_01 The Road Rosa Kept

void ATNWKOpeningDirector::BuildC5_01(FName Stage)
{
    ATNWKGreyboxPerson* Rosa = Person(TEXT("rosa"));
    const auto Things2 = [this](const FText& Line, TArray<FC5Thing> All, int32 Most)
    {
        return C5EachOf(Line, MoveTemp(All), Most, [this](TArray<FTNWKOpeningTarget> Targets, TFunction<void(int32)> Used) { return UseOneOf(FText(), MoveTemp(Targets), MoveTemp(Used)); }, [this](const FText& Text) { Hud->SetObjective(Text); });
    };
    /** Rosa keeps beside him on the pass road, a little ahead, and on the ground: that road is not level. */
    const auto RosaRides = [this, Rosa](double Stop, bool bHome)
    {
        Escort = [this, Rosa, Stop, bHome](float)
        {
            const FVector2D Way = (C5PassTo - C5PassFrom).GetSafeNormal();
            const double Mine = FVector2D::DotProduct(FVector2D(PlayerLocation()) - C5PassFrom, Way);
            const FVector Here = Rosa->GetActorLocation();
            const double Hers = FVector2D::DotProduct(FVector2D(Here) - C5PassFrom, Way);
            const double Want = bHome ? FMath::Max(Mine - 150.0, Stop) : FMath::Min(Mine + 150.0, Stop);
            const double Behind = bHome ? Hers - Want : Want - Hers;
            if (Behind > 90.0) { Rosa->WalkTo(C5OnPass(Want, bHome ? 250.0 : -250.0), static_cast<float>(FMath::Clamp(Behind * 0.9, 190.0, 1150.0))); }
            Rosa->SetActorLocation(FVector(Here.X, Here.Y, FTNWKValleyShape::Get().HeightAt(Here.X, Here.Y)));
        };
    };

    /** Out of the saddle on open ground he is put down at the height of his feet: stand him up out of the hillside. */
    const auto OnHisFeet = [this]()
    {
        return Do([this]()
        {
            const FVector At = Player()->GetActorLocation();
            const double Stands = FTNWKValleyShape::Get().HeightAt(At.X, At.Y) + 92.0;
            if (!Player()->IsMounted() && At.Z < Stands - 4.0) { Player()->SetActorLocation(FVector(At.X, At.Y, Stands), false, nullptr, ETeleportType::TeleportPhysics); }
        });
    };

    if (Stage == TEXT("wagon"))
    {
        StageMercy(true, true);
        SetSky(8, 40, ETNWKAtmosphereWeather::Clear);
        ATNWKGreyboxSet* Escape = Thing(TEXT("EscapeWagon"));
        ShowThing(TEXT("EscapeWagon"), true);
        const FTransform At = Escape->GetActorTransform();
        PlacePlayer(At.TransformPosition(FVector(-330, 420, 0)), C5EscapeYaw - 58.0f);
        ShowPerson(TEXT("rosa"), At.TransformPosition(FVector(-20, 190, 0)), C5EscapeYaw + 90.0f)->LookAt(Player());
        PlaceHorse(At.TransformPosition(FVector(330, 460, 0)), C5EscapeYaw);
        Add(Say({ TEXT("c5_01_rosa_0010"), TEXT("c5_01_amos_0010"), TEXT("c5_01_rosa_0020") }));
        FC5Thing Seat, Map, Clothes;
        Seat.Target.On = Map.Target.On = Clothes.Target.On = Escape;
        Seat.Target.Location = FVector(104, 62, 130);
        Seat.Target.Verb = LOCTEXT("LiftSeat", "Look under the seat");
        Seat.Target.HoldSeconds = 0.8f;
        Seat.Target.Range = 200.0f;
        Seat.Then = [this, Escape](int32)
        {
            return TArray<FTNWKOpeningStep>({ Do([this, Escape]()
            {
                PlaceThing(TEXT("c5_tin"), Escape->GetActorTransform().TransformPosition(FVector(102, 22, 142)), C5EscapeYaw + 80.0f);
                Caption(LOCTEXT("TinCaption", "[A cash tin, packed tight so that it doesn't rattle.]"), 4.0f);
            }), Say({ TEXT("c5_01_rosa_0030") }) });
        };
        Map.Target.Location = FVector(30, 72, 112);
        Map.Target.Verb = LOCTEXT("OpenMap", "Unfold the map");
        Map.Target.Range = 190.0f;
        Map.Then = [this](int32)
        {
            return TArray<FTNWKOpeningStep>({ Do([this]() { Caption(LOCTEXT("MapCaption", "[The road north over Hollow Pass, inked twice. Small crosses along it.]"), 4.0f); }), Say({ TEXT("c5_01_rosa_0040"), TEXT("c5_01_amos_0020"), TEXT("c5_01_rosa_0050") }) });
        };
        Clothes.Target.Location = FVector(-150, 20, 112);
        Clothes.Target.Verb = LOCTEXT("LiftCover", "Lift the cover");
        Clothes.Target.Range = 200.0f;
        Clothes.Then = [this](int32) { return TArray<FTNWKOpeningStep>({ Say({ TEXT("c5_01_rosa_0060") }) }); };
        Add(Things2(LOCTEXT("SeeWagon", "Look over what Rosa has packed: under the seat, the map, the load"), { Seat, Map, Clothes }, 3));
        Add(Say({ TEXT("c5_01_amos_0030"), TEXT("c5_01_rosa_0070") }));
        Add(MountUp(LOCTEXT("MountPass", "Mount up and ride the first of it with Rosa")));
    }
    else if (Stage == TEXT("ride_route"))
    {
        FTNWKCoverCard Card;
        Card.Kind = ETNWKCoverCardKind::Dated;
        Card.Title = LOCTEXT("PassTitle", "The Way Out");
        Card.Line = LOCTEXT("PassLine", "North of Mercy, under Hollow Pass. Nobody would miss you till supper");
        Add(Cover(Card, [this, Rosa]()
        {
            StageMercy(true, true);
            SetSky(10, 20, ETNWKAtmosphereWeather::Clear);
            ShowPerson(TEXT("rosa"), C5OnPass(1900.0, -250.0), C5PassYaw)->SetOnHorse(true);
            PlaceHorse(C5OnPass(1650.0, 60.0), C5PassYaw);
            PlacePlayer(C5OnPass(1500.0, -120.0), C5PassYaw);
        }));
        Add(MountUp(LOCTEXT("MountPass2", "Mount up")));
        Add(Do([RosaRides]() { RosaRides(C5WaterAt + 60.0, false); }));
        Add(RideTo(LOCTEXT("RidePass", "Ride up towards the pass with Rosa"), C5OnPass(C5WaterAt, 120.0), 330.0f, { TEXT("c5_01_rosa_0080") }));
        Add(GetDown(LOCTEXT("DownWater", "Get down. There are three stones by the road, one on another")));
        Add(OnHisFeet());
        Add(Use(LOCTEXT("FindWater", "See if there is water where her map says"), C5OnPass(C5WaterAt, 560.0, 34.0), LOCTEXT("MoveStone", "Move the flat stone"), 1.2f, 190.0f));
        Add(Slide(Thing(TEXT("c5_water_lid")), FTransform(FRotator(0, 40, 9), C5OnPass(C5WaterAt + 88.0, 600.0, 6.0)), 0.8f));
        Add(Use(FText(), C5OnPass(C5WaterAt, 560.0, 30.0), LOCTEXT("Drink", "Drink"), 0.0f, 200.0f));
        Add(Do([this]() { Sound->PlayAt(ETNWKSynthSound::Pour, C5OnPass(C5WaterAt, 560.0, 30.0), 0.5f); }));
        Add(Say({ TEXT("c5_01_amos_0040"), TEXT("c5_01_rosa_0090"), TEXT("c5_01_amos_0050"), TEXT("c5_01_rosa_0100"), TEXT("c5_01_amos_0060") }));
        Add(MountUp(LOCTEXT("MountTop", "Mount up and ride on to the top")));
        Add(Do([RosaRides]() { RosaRides(C5TopAt + 120.0, false); }));
        Add(RideTo(LOCTEXT("RideTop", "Ride to the top of the pass"), C5OnPass(C5TopAt, 60.0), 330.0f, {}));
        Add(GetDown(LOCTEXT("DownTop", "Get down and look")));
        Add(OnHisFeet());
        Add(Do([Rosa]() { Rosa->SetOnHorse(false); }));
    }
    else if (Stage == TEXT("return"))
    {
        if (CoverApi->IsCovered())
        {
            SetSky(11, 0, ETNWKAtmosphereWeather::Clear);
            ShowPerson(TEXT("rosa"), C5OnPass(C5TopAt + 120.0, -250.0), C5PassYaw);
            PlaceHorse(C5OnPass(C5TopAt - 140.0, 200.0), C5PassYaw);
            PlacePlayer(C5OnPass(C5TopAt, 60.0), C5PassYaw);
        }
        const FVector Edge = C5OnPass(C5TopAt + 620.0, -40.0);
        Add(Do([this, Rosa, Edge]()
        {
            Escort = [Rosa](float) { const FVector Here = Rosa->GetActorLocation(); Rosa->SetActorLocation(FVector(Here.X, Here.Y, FTNWKValleyShape::Get().HeightAt(Here.X, Here.Y))); };
            Rosa->WalkTo(C5OnPass(C5TopAt + 700.0, -210.0), 190.0f);
        }));
        Add(GoTo(LOCTEXT("LookOver", "Walk up and look down the other side"), Edge, 120.0f));
        Add(TurnTo(C5OnPass(C5TopAt + 4000.0, 0.0, 100.0)));
        Add(Do([this]() { Caption(LOCTEXT("Empty", "[The road goes on. There is nobody on it, all the way down.]"), 4.5f); }));
        Add(Wait(3.5f));
        Add(Do([this, Rosa]() { Rosa->LookAt(Player()); }));
        Add(TurnToPerson(TEXT("rosa")));
        Add(Say({ TEXT("c5_01_amos_0070"), TEXT("c5_01_rosa_0110") }));
        Add(Choose({ LOCTEXT("TellRosa", "Tell her you aren't going"), LOCTEXT("PutOff", "Tell her you'll think on it") }, [this, Rosa, RosaRides](int32 Option)
        {
            Commit(TEXT("c5_01.told_rosa"), FTNWKChoiceValue::MakeString(Option == 0 ? TEXT("honest") : TEXT("delayed")));
            Add(Option == 0 ? Say({ TEXT("c5_01_amos_0080"), TEXT("c5_01_rosa_0120") }) : Say({ TEXT("c5_01_amos_0090"), TEXT("c5_01_rosa_0130") }));
            Add(Say({ TEXT("c5_01_rosa_0140"), TEXT("c5_01_amos_0100"), TEXT("c5_01_rosa_0150") }));
            Add(MountUp(LOCTEXT("MountHome", "Mount up and turn for home")));
            Add(Do([Rosa, RosaRides]() { Rosa->SetOnHorse(true); RosaRides(C5WaterAt + 1200.0, true); }));
            Add(RideTo(LOCTEXT("RideHome", "Ride back down to Mercy"), C5OnPass(C5WaterAt + 1400.0, 0.0), 420.0f, { TEXT("c5_01_rosa_0160"), TEXT("c5_01_amos_0110"), TEXT("c5_01_rosa_0170") }));
            FTNWKCoverCard Card;
            Card.Kind = ETNWKCoverCardKind::Dated;
            Card.Title = LOCTEXT("HomeTitle", "Mercy");
            Card.Line = LOCTEXT("HomeLine", "The same evening");
            Add(Cover(Card, [this]()
            {
                Escort = nullptr;
                if (Player()->IsMounted()) { GetOffAtOnce(); }
                StageMercy(true, true);
                SetSky(17, 40, ETNWKAtmosphereWeather::Clear);
                ATNWKGreyboxSet* Escape = Thing(TEXT("EscapeWagon"));
                ShowThing(TEXT("EscapeWagon"), true);
                const FTransform At = Escape->GetActorTransform();
                PlacePlayer(At.TransformPosition(FVector(-420, 300, 0)), C5EscapeYaw - 38.0f);
                PlaceHorse(At.TransformPosition(FVector(120, 520, 0)), C5EscapeYaw);
                ShowPerson(TEXT("rosa"), At.TransformPosition(FVector(150, 230, 0)), C5EscapeYaw + 90.0f)->LookAt(Player());
            }));
            FTNWKOpeningTarget Tie;
            Tie.On = Thing(TEXT("EscapeWagon"));
            Tie.Location = FVector(-150, 20, 112);
            Tie.Verb = LOCTEXT("TieCover", "Tie the cover down");
            Tie.HoldSeconds = 1.6f;
            Tie.Range = 200.0f;
            Add(UseOneOf(LOCTEXT("TieLine", "Tie the wagon's cover down again"), { Tie }, nullptr));
            Add(Do([this]() { Caption(LOCTEXT("StaysPacked", "[It stays where it is, packed, at the edge of the road. He will pass it every day.]"), 5.0f); }));
            Add(Wait(4.5f));
        }));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// C5_02 People Before Furniture

void ATNWKOpeningDirector::BuildC5_02(FName Stage)
{
    ATNWKGreyboxWagon* const First = OtherWagon(C5WagonIds[0]);
    ATNWKGreyboxWagon* const Second = OtherWagon(C5WagonIds[1]);
    ATNWKGreyboxWagon* const Third = OtherWagon(C5WagonIds[2]);
    ATNWKGreyboxPerson* const OldWoman = Person(TEXT("old_woman"));
    ATNWKGreyboxPerson* const OldMan = Person(TEXT("old_man"));
    ATNWKGreyboxPerson* const Child = Person(TEXT("girl"));
    ATNWKGreyboxPerson* const Resident = Person(TEXT("resident"));
    ATNWKGreyboxPerson* const Nell = Person(TEXT("nell"));
    const FVector OnTail(-104, 0, 86);
    const int32 Slots = FMath::Clamp(FCString::Atoi(*FlagOf(TEXT("c5_02.cargo_slots"))), 1, 3);
    const bool bWeak = Slots == 1;
    const auto EachOf = [this](const FText& Line, TArray<FC5Thing> All, int32 Most)
    {
        return C5EachOf(Line, MoveTemp(All), Most, [this](TArray<FTNWKOpeningTarget> Targets, TFunction<void(int32)> Used) { return UseOneOf(FText(), MoveTemp(Targets), MoveTemp(Used)); }, [this](const FText& Text) { Hud->SetObjective(Text); });
    };
    const auto Snowing = [](float Amount)
    {
        if (!C5Snow.IsValid()) { return; }
        C5Snow->SetRoof(FBox(FVector(-430, 880, -10), FVector(430, 1530, 700)));
        C5Snow->SetFall(Amount);
    };
    /** Whoever needs no help is up already; the last three are found their seats by hand. */
    const auto Seated = [this, First, Second, Third, OldWoman, OldMan, Child, Resident](bool bEverybody)
    {
        for (ATNWKGreyboxWagon* Each : { First, Second, Third }) { C5ShowActor(Each, true); }
        for (const TCHAR* Each : { TEXT("rosa"), TEXT("tom"), TEXT("c5_driver"), TEXT("c5_man_b") }) { Person(Each)->SetActorHiddenInGame(false); }
        First->Seat(Person(TEXT("rosa")), 0);
        Second->Seat(Person(TEXT("c5_man_b")), 1);
        Third->Seat(Person(TEXT("c5_driver")), 0);
        C5SeatInBed(Second, Person(TEXT("c5_man")), 28.0, 1.0);
        C5SeatInBed(Second, Person(TEXT("c5_woman")), -22.0, -1.0);
        C5SeatInBed(Third, Person(TEXT("c5_woman_b")), 28.0, -1.0);
        if (!bEverybody) { return; }
        for (ATNWKGreyboxPerson* Each : { OldWoman, OldMan }) { Each->SetActorHiddenInGame(false); }
        Second->Seat(Person(TEXT("tom")), 0);
        First->Seat(OldWoman, 1);
        Third->Seat(OldMan, 1);
        C5SeatInBed(First, Resident, 28.0, 1.0);
        C5SeatInBed(First, Child, -22.0, -1.0);
    };
    const auto Yard = [this, First, Second, Third, Snowing, Nell]()
    {
        StageMercy(true, true);
        SetSky(10, 10, ETNWKAtmosphereWeather::LightSnow, 0.0f, 0.75f);
        Snowing(0.8f);
        Wagon->SetActorLocation(FVector(0, -90000, 0)); // Rosa's is the first of the three today.
        ATNWKGreyboxWagon* All[] = { First, Second, Third };
        for (int32 Index = 0; Index < 3; ++Index) { All[Index]->SetActorLocationAndRotation(C5WagonSpots[Index], FRotator(0, -90, 0)); }
        PlaceHorse(FVector(900, -560, 0), -90.0f);
        ShowPerson(TEXT("nell"), FVector(-400, -470, 0), 100.0f)->LookAt(Player());
        for (const FC5Cargo& Each : C5Cargo) { ShowThing(Each.Thing, false); }
    };
    const auto Piles = [this]() { for (const FC5Cargo& Each : C5Cargo) { PlaceThing(Each.Thing, Each.Pile, 90.0f); } };
    const auto Load = [this, First, Second, Third, OnTail](const TCHAR* What, int32 Which)
    {
        ATNWKGreyboxWagon* const All[] = { First, Second, Third };
        ATNWKGreyboxSet* One = Thing(What);
        ShowThing(What, true);
        One->SetActorEnableCollision(false);
        One->AttachToActor(All[Which], FAttachmentTransformRules::KeepWorldTransform);
        One->SetActorRelativeLocation(OnTail);
        One->SetActorRelativeRotation(FRotator(0, 90, 0));
    };

    if (Stage == TEXT("seat_everyone"))
    {
        Yard();
        Seated(false);
        PlaceThing(TEXT("c5_old_chair"), FVector(-255, 742, 0), 90.0f);
        ShowThing(TEXT("c5_old_chair"), true);
        OldWoman->SetActorHiddenInGame(false);
        OldWoman->Sit(FVector(-255, 742, 0), -90.0f);
        ShowPerson(TEXT("resident"), FVector(-345, 690, 0), -60.0f)->LookAt(Player());
        OldMan->SetActorHiddenInGame(false);
        OldMan->Sit(FTNWKOpeningPlaces::FireSeat, 85.0f, 42.0f);
        ShowPerson(TEXT("tom"), FVector(-20, -480, 0), 90.0f)->LookAt(Player());
        PlacePlayer(FVector(-60, 40, 0), -100.0f);
        const FText Everyone = LOCTEXT("SeatAll", "Find every person a seat before anything else goes on");

        Add(Say({ TEXT("c5_02_nell_0010"), TEXT("c5_02_amos_0010") }));
        // Whoever he comes to first: the old woman who can't manage the step, or the old man who means to stay.
        FC5Thing Carry, Walk;
        Carry.Target.Location = FVector(-255, 742, 70);
        Carry.Target.Verb = LOCTEXT("SeeOldWoman", "See to the old woman");
        Carry.Target.Range = 200.0f;
        Carry.Then = [this, First, OldWoman, Resident](int32)
        {
            return TArray<FTNWKOpeningStep>({
                Say({ TEXT("c5_02_resident_0010") }),
                Use(LOCTEXT("CarryHer", "Carry her to Rosa's wagon"), FVector(-255, 742, 70), LOCTEXT("PickHerUp", "Pick her up"), 0.9f, 200.0f),
                LiftPerson(TEXT("old_woman")),
                Do([this, Resident]() { Resident->WalkTo(FVector(-860, -540, 0), 165.0f); }),
                Say({ TEXT("c5_02_old_woman_0010"), TEXT("c5_02_amos_0020"), TEXT("c5_02_old_woman_0020") }),
                UseOn(LOCTEXT("CarryHer", "Carry her to Rosa's wagon"), First, FVector(-60, 40, 100), LOCTEXT("SitHer", "Sit her up beside Rosa"), 300.0f, 95.0),
                Do([this, First, OldWoman, Resident]()
                {
                    bCarrying = false;
                    First->Seat(OldWoman, 1);
                    Resident->LookAt(Player());
                }),
                Say({ TEXT("c5_02_resident_0020"), TEXT("c5_02_amos_0030") }),
                Do([First, Resident]() { C5SeatInBed(First, Resident, 28.0, 1.0); }) });
        };
        Walk.Target.Location = FTNWKOpeningPlaces::FireSeat + FVector(0, 0, 60);
        Walk.Target.Verb = LOCTEXT("SeeOldMan", "See to the old man by the fire");
        Walk.Target.Range = 210.0f;
        Walk.Then = [this, Third, OldMan](int32)
        {
            return TArray<FTNWKOpeningStep>({
                Say({ TEXT("c5_02_old_man_0010"), TEXT("c5_02_amos_0040") }),
                Do([this, OldMan]()
                {
                    OldMan->Place(FTNWKOpeningPlaces::FireSeat + FVector(-20, -70, 0), -60.0f);
                    Escort = [this, OldMan](float)
                    {
                        const FVector Off = PlayerLocation() - OldMan->GetActorLocation();
                        if (Off.Size2D() > 190.0) { OldMan->WalkTo(PlayerLocation() - Off.GetSafeNormal2D() * 120.0 - FVector(0, 0, PlayerLocation().Z), 190.0f); }
                    };
                }),
                Say({ TEXT("c5_02_old_man_0020"), TEXT("c5_02_amos_0050"), TEXT("c5_02_old_man_0030") }),
                UseOn(LOCTEXT("WalkHim", "Walk him to the last wagon"), Third, FVector(60, 80, 100), LOCTEXT("HandUp", "Give him a hand up"), 280.0f, 95.0),
                Do([this, Third, OldMan]()
                {
                    Escort = nullptr;
                    Third->Seat(OldMan, 1);
                }) });
        };
        Add(EachOf(Everyone, { Carry, Walk }, 2));

        // The smallest of them is not where she was.
        const FVector Hides(-318, 1262, 0);
        Add(Do([this, Child, Hides, Nell]()
        {
            Child->SetActorHiddenInGame(false);
            Child->Sit(Hides, -40.0f, 14.0f);
            Nell->LookAt(Player());
        }));
        Add(Say({ TEXT("c5_02_nell_0020"), TEXT("c5_02_resident_0030") }));
        FC5Thing Pile, Barrels, Room;
        Pile.Target.Location = FVector(610, 380, 60);
        Pile.Target.Verb = LOCTEXT("LookPile", "Look behind the log pile");
        Pile.Then = [this](int32) { return TArray<FTNWKOpeningStep>({ Do([this]() { Caption(LOCTEXT("PileCaption", "[Snow on the logs. Small footprints, going to the reading room.]"), 4.0f); }) }); };
        Barrels.Target.Location = FVector(1010, 1010, 60);
        Barrels.Target.Verb = LOCTEXT("LookBarrels", "Look behind the barrel");
        Barrels.Then = [this](int32) { return TArray<FTNWKOpeningStep>({ Do([this]() { Caption(LOCTEXT("BarrelCaption", "[Nobody. The house behind it is empty, and its door is open.]"), 4.0f); }) }); };
        Room.Target.Location = Hides + FVector(60, -10, 60);
        Room.Target.Verb = LOCTEXT("LookTable", "Look behind the table");
        Room.Target.Range = 210.0f;
        Room.bEnds = true;
        Room.Then = [this](int32) { return TArray<FTNWKOpeningStep>({ Say({ TEXT("c5_02_girl_0010"), TEXT("c5_02_amos_0060"), TEXT("c5_02_girl_0020"), TEXT("c5_02_amos_0070") }) }); };
        Add(EachOf(LOCTEXT("FindGirl", "Find the little girl"), { Room, Pile, Barrels }, 3));
        Add(Do([this, Child]()
        {
            Child->Place(FVector(-150, 1310, 0), -60.0f);
            Escort = [this, Child](float)
            {
                const FVector Off = PlayerLocation() - Child->GetActorLocation();
                if (Off.Size2D() > 170.0) { Child->WalkTo(PlayerLocation() - Off.GetSafeNormal2D() * 95.0 - FVector(0, 0, PlayerLocation().Z), Off.Size2D() > 420.0 ? 330.0f : 210.0f); }
            };
        }));
        Add(UseOn(LOCTEXT("TakeGirl", "Take her out to Rosa's wagon"), First, FVector(-95, 30, 100), LOCTEXT("LiftGirl", "Lift her up beside her mother"), 280.0f, 95.0));
        Add(Do([this, First, Child]() { Escort = nullptr; C5SeatInBed(First, Child, -22.0, -1.0); }));
        Add(Say({ TEXT("c5_02_nell_0030"), TEXT("c5_02_amos_0080"), TEXT("c5_02_nell_0040") }));
    }
    else if (Stage == TEXT("cargo"))
    {
        if (CoverApi->IsCovered())
        {
            Yard();
            Seated(true);
            PlacePlayer(FVector(-60, 40, 0), -90.0f);
        }
        Add(Do([this, Piles, Nell]()
        {
            Piles();
            ATNWKGreyboxPerson* Tom = Person(TEXT("tom"));
            Tom->Place(FVector(-30, -420, 0), 100.0f);
            Tom->LookAt(Player());
            Nell->LookAt(Player());
        }));
        Add(TurnToPerson(TEXT("tom")));
        Add(Say({ TEXT("c5_02_tom_0010") }));
        const FText Room = Slots == 1 ? LOCTEXT("RoomOne", "Everyone is sitting. There is room for one load: tools, household goods or provisions")
            : Slots == 2 ? LOCTEXT("RoomTwo", "Everyone is sitting. There is room for two loads: tools, household goods or provisions")
            : LOCTEXT("RoomThree", "Everyone is sitting, and there is room for all three loads");
        const TSharedRef<TArray<FString>> Took = MakeShared<TArray<FString>>();
        TArray<FC5Thing> Loads;
        const FText Verbs[] = { LOCTEXT("TakeTools", "Take the tools"), LOCTEXT("TakeGoods", "Take the household goods"), LOCTEXT("TakeFood", "Take the provisions") };
        const FName Answers[] = { TEXT("c5_02_amos_0110"), TEXT("c5_02_amos_0100"), TEXT("c5_02_amos_0090") };
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(C5Cargo); ++Index)
        {
            FC5Thing& One = Loads.AddDefaulted_GetRef();
            One.Target.Location = C5Cargo[Index].Pile + FVector(0, 0, 60);
            One.Target.Verb = Verbs[Index];
            One.Target.Range = 185.0f;
            One.Then = [this, Index, Took, Load, Answer = Answers[Index], First, Second, Third](int32 Before)
            {
                const FC5Cargo& What = C5Cargo[Index];
                ATNWKGreyboxWagon* const All[] = { First, Second, Third };
                Took->Add(What.Option);
                TArray<FTNWKOpeningStep> Out;
                Out.Add(TakeUp(Thing(What.Thing), FVector(62, 0, -34)));
                if (Before == 0) { Out.Add(Say({ Answer })); }
                Out.Add(UseOn(LOCTEXT("LoadCargo", "Load it on the back of a wagon"), All[Before], FVector(-125, 0, 100), LOCTEXT("LoadIt", "Load it"), 250.0f, 90.0));
                Out.Add(Do([this, Load, Before, Which = What.Thing]()
                {
                    bCarrying = false;
                    Load(Which, Before);
                    Sound->PlayAt(ETNWKSynthSound::Knock, PlayerLocation(), 0.5f, 0.8f);
                }));
                return Out;
            };
        }
        Add(EachOf(Room, Loads, Slots));
        Add(Do([this, Took]() { Commit(TEXT("c5_02.cargo"), FTNWKChoiceValue::MakeList(*Took)); }));
        if (Slots < 3) { Add(Say({ TEXT("c5_02_tom_0020"), TEXT("c5_02_amos_0120") })); }
        Add(Say(bWeak ? TArray<FName>({ TEXT("c5_02_rosa_0020"), TEXT("c5_02_nell_0060") }) : TArray<FName>({ TEXT("c5_02_rosa_0010"), TEXT("c5_02_nell_0050") })));
        Add(MountUp(LOCTEXT("MountConvoy", "Mount up and see them to Lark Siding")));
    }
    else if (Stage == TEXT("convoy"))
    {
        const FVector Lane = C5Lark + FVector(-120, 0, 0);
        const double Gap = 830.0;
        /** Rosa keeps a little ahead of Amos and the others keep their places behind her, until the first reaches StopY. */
        const auto Roll = [this, First, Second, Third, Nell, Gap, bWeak](double StopY)
        {
            Escort = [this, First, Second, Third, Nell, Gap, StopY, bWeak](float)
            {
                const double Head = First->GetActorLocation().Y;
                const double Left = StopY - Head;
                const double Ahead = Head - PlayerLocation().Y;
                float Speed = Ahead > 1500.0 ? 0.0f : Ahead > 750.0 ? 300.0f : Ahead > -400.0 ? 430.0f : 540.0f;
                if (Left <= FMath::Square(First->GetSpeed()) / 440.0 + 20.0) { Speed = 0.0f; }
                First->SetTargetSpeed(Speed);
                double Before = Head;
                for (ATNWKGreyboxWagon* Each : { Second, Third })
                {
                    const double Off = Before - Gap - Each->GetActorLocation().Y;
                    Each->SetTargetSpeed(Off < 15.0 ? 0.0f : static_cast<float>(FMath::Clamp(First->GetSpeed() + (Off - 20.0) * 1.2, 0.0, 560.0)));
                    Before = Each->GetActorLocation().Y;
                }
                const FVector Want = Third->GetActorLocation() + FVector(-230, 60, 0);
                const double Behind = Want.Y - Nell->GetActorLocation().Y;
                if (Behind > 60.0) { Nell->WalkTo(Want, static_cast<float>(FMath::Clamp(Behind * 1.1, 150.0, 620.0))); }
                Sound->SetBeds(0.0f, FMath::Clamp(First->GetSpeed() / 520.0f, 0.0f, 1.0f), First->GetActorLocation(), TNWKPlayerOptions::WorldVolume(FrontEnd->GetSettings()));
            };
        };
        FTNWKCoverCard Card;
        Card.Kind = ETNWKCoverCardKind::Dated;
        Card.Title = LOCTEXT("LarkTitle", "The Road to Lark Siding");
        Card.Line = LOCTEXT("LarkLine", "Three wagons, nine people, and a mill town with room in it");
        Add(Cover(Card, [this, First, Second, Third, Lane, Gap, Seated, Load, Snowing, Nell, bWeak]()
        {
            StageMercy(true, true);
            SetSky(14, 30, ETNWKAtmosphereWeather::LightSnow, 0.0f, 0.9f);
            Snowing(1.0f);
            Wagon->SetActorLocation(FVector(0, -90000, 0));
            ATNWKGreyboxWagon* All[] = { First, Second, Third };
            for (int32 Index = 0; Index < 3; ++Index) { All[Index]->SetActorLocationAndRotation(Lane + FVector(0, 1900.0 - Gap * Index, 0), FRotator(0, 90, 0)); }
            Seated(true);
            const FString Took = FlagOf(TEXT("c5_02.cargo"));
            int32 Which = 0;
            for (const FC5Cargo& Each : C5Cargo)
            {
                ShowThing(Each.Thing, false);
                if (Took.Contains(Each.Option) && Which < 3) { Load(Each.Thing, Which++); }
            }
            if (bWeak)
            {
                // The press takes the last of the room, and Nell walks.
                ATNWKGreyboxSet* Press = Thing(TEXT("c5_press"));
                ShowThing(TEXT("c5_press"), true);
                Press->SetActorEnableCollision(false);
                Press->AttachToActor(Third, FAttachmentTransformRules::KeepWorldTransform);
                Press->SetActorRelativeLocation(FVector(-92, 0, 86));
                Press->SetActorRelativeRotation(FRotator::ZeroRotator);
            }
            ShowPerson(TEXT("nell"), Third->GetActorLocation() + FVector(-230, 60, 0), 90.0f)->SetOnHorse(!bWeak);
            PlaceHorse(Lane + FVector(330, 1500, 0), 90.0f);
            PlacePlayer(Lane + FVector(430, 1300, 0), 95.0f);
        }));
        Add(MountUp(LOCTEXT("MountRoad", "Mount up")));
        Add(Do([Roll, Gap]() { Roll(C5Lark.Y + C5DriftY + Gap * 2.0 + 60.0); }));
        Add(RideTo(LOCTEXT("RideLark", "Ride beside the wagons to Lark Siding"), Lane + FVector(330, C5DriftY + 900.0, 0), 420.0f,
            { TEXT("c5_02_rosa_0030"), TEXT("c5_02_old_woman_0030"), TEXT("c5_02_rosa_0040"), TEXT("c5_02_old_man_0040"), TEXT("c5_02_nell_0070") }));
        Add(Until(FText(), [Third, Waited = MakeShared<float>(0.0f)](float DeltaSeconds) { return Third->GetActorLocation().Y > C5Lark.Y + C5DriftY - 30.0 || (*Waited += DeltaSeconds) > 14.0f; }));
        Add(Do([this, First, Second, Third]()
        {
            Escort = nullptr;
            for (ATNWKGreyboxWagon* Each : { First, Second, Third }) { Each->StopNow(); }
            Third->SetActorRotation(FRotator(3, 90, -7));
            Third->AddActorWorldOffset(FVector(0, 0, -14));
            Sound->PlayAt(ETNWKSynthSound::Scrape, Third->GetActorLocation(), 0.8f, 0.8f);
        }));
        Add(Say({ TEXT("c5_02_rosa_0050") }));
        Add(GetDown(LOCTEXT("DownDrift", "Get down. The last wagon has a wheel in a drift")));
        Add(UseOn(LOCTEXT("FetchPlank", "Fetch the plank off Rosa's wagon"), First, FVector(-110, 60, 100), LOCTEXT("TakePlank", "Take the plank"), 270.0f, 90.0));
        Add(TakeUp(Thing(TEXT("c5_plank")), FVector(46, 0, 4)));
        Add(Do([this]() { Thing(TEXT("c5_plank"))->SetActorRelativeRotation(FRotator(0, 90, 0)); }));
        FTNWKOpeningTarget Wheel;
        Wheel.On = Third;
        Wheel.Location = FVector(-95, 110, 40);
        Wheel.Verb = LOCTEXT("SetPlank", "Work the plank under the wheel");
        Wheel.HoldSeconds = 1.4f;
        Wheel.Range = 210.0f;
        Add(UseOneOf(LOCTEXT("PlankWheel", "Take the plank back to the wheel that is stuck"), { Wheel }, nullptr));
        Add(Do([this, Third]()
        {
            bCarrying = false;
            const FVector Under = Third->GetActorTransform().TransformPosition(FVector(-70, 78, 0));
            PlaceThing(TEXT("c5_plank"), FVector(Under.X, Under.Y, 7), 90.0f);
            Thing(TEXT("c5_plank"))->SetActorRotation(FRotator(5, 90, 0));
            Thing(TEXT("c5_plank"))->SetActorEnableCollision(false);
        }));
        FTNWKOpeningTarget Tail;
        Tail.On = Third;
        Tail.Location = FVector(-165, 30, 90);
        Tail.Verb = LOCTEXT("Shoulder", "Put your shoulder to it");
        Tail.HoldSeconds = 2.2f;
        Tail.Range = 200.0f;
        Add(UseOneOf(LOCTEXT("PushWagon", "Push from behind"), { Tail }, nullptr));
        Add(Do([this, Third, Lane]()
        {
            Sound->PlayAt(ETNWKSynthSound::Scrape, Third->GetActorLocation(), 0.8f);
            Escort = [Third](float DeltaSeconds)
            {
                // Out of it slowly, and level again.
                const FRotator Now = FMath::RInterpConstantTo(Third->GetActorRotation(), FRotator(0, 90, 0), DeltaSeconds, 6.0f);
                const FVector At = Third->GetActorLocation();
                Third->SetActorLocationAndRotation(FVector(At.X, At.Y + 55.0 * DeltaSeconds, FMath::FInterpConstantTo(At.Z, 0.0, DeltaSeconds, 10.0f)), Now);
            };
        }));
        Add(Say({ TEXT("c5_02_amos_0130") }));
        Add(Wait(0.8f));
        Add(MountUp(LOCTEXT("MountOn", "Mount up and ride on")));
        Add(Do([this, Third, Roll]()
        {
            Third->SetActorLocationAndRotation(Third->GetActorLocation() * FVector(1, 1, 0), FRotator(0, 90, 0));
            Roll(C5Lark.Y + C5LarkY + 260.0);
            ShowPerson(TEXT("walt"), C5AtHall(430, -330), -140.0f)->LookAt(Player());
            ShowPerson(TEXT("ida"), C5AtHall(150, 430), 180.0f)->LookAt(Player());
        }));
        Add(RideTo(LOCTEXT("RideIn", "Ride in to Lark Siding"), Lane + FVector(330, C5LarkY - 100.0, 0), 400.0f, {}));
        Add(GetDown(LOCTEXT("DownLark", "Get down")));
        Add(Until(FText(), [First, Waited = MakeShared<float>(0.0f)](float DeltaSeconds) { return (First->GetSpeed() < 1.0f && *Waited > 0.5f) || (*Waited += DeltaSeconds) > 12.0f; }));
        Add(TurnToPerson(TEXT("walt")));
        Add(Say({ TEXT("c5_02_walt_0010"), TEXT("c5_02_amos_0140"), TEXT("c5_02_walt_0020"), TEXT("c5_02_old_woman_0040") }));
        Add(UseOn(LOCTEXT("CarryIn", "Carry the old woman in"), First, FVector(80, 90, 100), LOCTEXT("LiftDown", "Lift her down"), 260.0f, 95.0));
        Add(LiftPerson(TEXT("old_woman")));
        Add(Do([this, First, Second, Third]()
        {
            // The rest get themselves down, and in.
            const TPair<const TCHAR*, FVector> Goes[] = { { TEXT("resident"), C5AtHall(190, 210) }, { TEXT("girl"), C5AtHall(250, 260) }, { TEXT("c5_man"), C5AtHall(320, 480) }, { TEXT("c5_woman"), C5AtHall(230, 540) }, { TEXT("c5_man_b"), C5AtHall(330, 620) } };
            for (const TPair<const TCHAR*, FVector>& Each : Goes)
            {
                ATNWKGreyboxPerson* Someone = Person(Each.Key);
                const FVector From = Someone->GetActorLocation();
                Someone->Place(FVector(From.X + 220.0, From.Y, 0), 0.0f);
                Someone->WalkTo(Each.Value, 150.0f);
            }
        }));
        const FVector Bench = C5AtHall(48, 290);
        Add(Use(LOCTEXT("CarryIn", "Carry the old woman in"), Bench + FVector(0, 0, 60), LOCTEXT("SetHerDown", "Set her down in the warm"), 0.0f, 200.0f));
        Add(Do([this, OldWoman, Bench, Nell, Third]()
        {
            bCarrying = false;
            OldWoman->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
            OldWoman->Sit(Bench, 180.0f, 46.0f);
            Escort = nullptr;
            Nell->SetOnHorse(false);
            Nell->Place(C5AtHall(620, 60), 20.0f);
            Nell->WalkTo(C5AtHall(300, 60), 150.0f);
            Nell->LookAt(Player());
        }));
        Add(Wait(1.2f));
        Add(TurnToPerson(TEXT("nell")));
        Add(Say({ TEXT("c5_02_nell_0080"), TEXT("c5_02_amos_0150") }));
        Add(Wait(1.6f));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// C5_03 In Someone Else's Custody

void ATNWKOpeningDirector::BuildC5_03(FName Stage)
{
    const FVector In = C5ShedRoom;
    const FVector Station = FTNWKOpeningPlaces::Road + FVector(0, FTNWKOpeningPlaces::StationY, 0);
    const FVector Desk = In + FVector(0, 90, 77);
    const FVector Map = In + FVector(-288, 85, 82);
    const FVector Papers[] = { Desk + FVector(-52, -8, 0), Desk + FVector(-18, -12, 0), Desk + FVector(14, -6, 0) };
    const FVector Pins[] = { Map + FVector(18, 42, 0), Map + FVector(-14, -2, 0), Map + FVector(6, -40, 0) };
    /** The shed, with so many papers handed over and so many marks on the map. */
    const auto Inside = [this, In, Desk, Papers, Pins](int32 Handed, int32 Marked)
    {
        StageMercy(true, true);
        SetSky(18, 40, ETNWKAtmosphereWeather::Clear, 0.0f, 0.5f);
        PlacePlayer(In + FVector(-60, -190, 0), 78.0f);
        ShowPerson(TEXT("dane"), In + FVector(-30, 178, 0), -90.0f)->LookAt(Player());
        Person(TEXT("pike"))->SetActorHiddenInGame(false);
        Person(TEXT("pike"))->Sit(In + FVector(130, 175, 0), -120.0f);
        ShowPerson(TEXT("nell"), In + FVector(155, -60, 0), 150.0f)->LookAt(Person(TEXT("dane")));
        PlaceThing(TEXT("c5_box"), In + FVector(-130, 70, 0), 12.0f);
        for (int32 Index = 0; Index < Handed; ++Index) { PlaceThing(FName(TEXT("c5_paper"), Index + 1), Papers[Index], 4.0f * Index); }
        for (int32 Index = 0; Index < Marked; ++Index) { PlaceThing(FName(TEXT("c5_pin"), Index + 1), Pins[Index]); }
    };

    if (Stage == TEXT("handover"))
    {
        StageMercy(true, true);
        SetSky(17, 50, ETNWKAtmosphereWeather::Clear, 0.0f, 0.5f);
        Wagon->SetActorLocationAndRotation(Station + FVector(-520, -260, 0), FRotator(0, 90, 0));
        ATNWKGreyboxSet* Box = Thing(TEXT("c5_box"));
        ShowThing(TEXT("c5_box"), true);
        Box->SetActorEnableCollision(false);
        Box->AttachToActor(Wagon, FAttachmentTransformRules::KeepWorldTransform);
        Box->SetActorRelativeLocation(FVector(-100, 0, 86));
        Box->SetActorRelativeRotation(FRotator(0, 10, 0));
        ShowPerson(TEXT("nell"), Station + FVector(-690, -420, 0), -30.0f)->LookAt(Player());
        PlacePlayer(Station + FVector(-540, -720, 0), 100.0f);
        PlaceHorse(Station + FVector(-60, -520, 0), 90.0f);
        const FText CarryBox = LOCTEXT("CarryBox", "Carry the evidence to the freight shed");
        Add(UseOn(CarryBox, Wagon, FVector(-130, 0, 105), LOCTEXT("TakeBox", "Take the record box"), 260.0f, 85.0));
        Add(TakeUp(Box, FVector(46, 0, -8)));
        Add(Do([this]() { Person(TEXT("nell"))->WalkTo(C5Shed + FVector(330, 60, 0), 175.0f); }));
        Add(Say({ TEXT("c5_03_nell_0010"), TEXT("c5_03_amos_0010"), TEXT("c5_03_nell_0020") }));
        Add(Use(CarryBox, C5Shed + FVector(250, -20, 110), LOCTEXT("GoInShed", "Go in"), 0.0f, 240.0f));
        FTNWKCoverCard Card;
        Card.Kind = ETNWKCoverCardKind::Dated;
        Card.Title = LOCTEXT("ShedTitle", "The Freight Shed");
        Card.Line = LOCTEXT("ShedLine", "Hollis Dane, county sheriff. Harriet Pike, attorney. No Meridian");
        Add(Cover(Card, [this, Inside]()
        {
            bCarrying = false;
            Inside(0, 0);
        }));
        Add(Say({ TEXT("c5_03_dane_0010"), TEXT("c5_03_pike_0010") }));
        const FText Verbs[] = { LOCTEXT("GiveBook", "Hand over the payment book"), LOCTEXT("GiveDeeds", "Hand over the land transfers"), LOCTEXT("GiveRoster", "Hand over the duty roster") };
        const TArray<FName> Lines[] = { { TEXT("c5_03_dane_0020"), TEXT("c5_03_pike_0020") }, { TEXT("c5_03_dane_0030"), TEXT("c5_03_pike_0030") }, { TEXT("c5_03_dane_0040"), TEXT("c5_03_amos_0020"), TEXT("c5_03_dane_0050"), TEXT("c5_03_pike_0040") } };
        for (int32 Index = 0; Index < 3; ++Index)
        {
            Add(Use(LOCTEXT("CountOut", "Put the papers on the table, one at a time"), Desk + FVector(-34, -20, 10), Verbs[Index], 0.6f, 190.0f));
            Add(Do([this, Index, Papers]()
            {
                PlaceThing(FName(TEXT("c5_paper"), Index + 1), Papers[Index], 4.0f * Index);
                Sound->PlayAt(ETNWKSynthSound::Paper, Papers[Index], 0.7f, Index == 0 ? 0.7f : 1.0f);
            }));
            Add(Say(Lines[Index]));
        }
        Add(Do([this]() { Caption(LOCTEXT("Signed", "[Dane signs for all three. Pike blots it, and copies his signature.]"), 4.5f); }));
        Add(Wait(3.0f));
    }
    else if (Stage == TEXT("witnesses"))
    {
        if (CoverApi->IsCovered()) { Inside(3, 0); }
        Add(Do([this, In]()
        {
            ATNWKGreyboxPerson* Dane = Person(TEXT("dane"));
            Dane->WalkTo(In + FVector(-215, 215, 0), 120.0f);
            Dane->LookAt(Player());
            Person(TEXT("nell"))->WalkTo(In + FVector(-150, -80, 0), 120.0f);
            Person(TEXT("nell"))->LookAt(Dane);
        }));
        Add(Say({ TEXT("c5_03_dane_0060"), TEXT("c5_03_pike_0050") }));
        const FText Mark = LOCTEXT("MarkMap", "Mark it on the survey map, so that everyone has it the same");
        const auto Pin = [this, Mark, Map, Pins](int32 Index, const FText& Verb)
        {
            Add(Use(Mark, Map + FVector(20, Index == 0 ? 30 : Index == 1 ? 0 : -30, 12), Verb, 0.7f, 185.0f));
            Add(Do([this, Index, Pins]()
            {
                PlaceThing(FName(TEXT("c5_pin"), Index + 1), Pins[Index]);
                Sound->PlayAt(ETNWKSynthSound::Click, Pins[Index], 0.6f);
            }));
        };
        Pin(0, LOCTEXT("PinArchive", "Mark the archive"));
        Add(Say({ TEXT("c5_03_dane_0070"), TEXT("c5_03_amos_0030"), TEXT("c5_03_nell_0030") }));
        Pin(1, LOCTEXT("PinRoad", "Mark the road Rosa will take"));
        Pin(2, LOCTEXT("PinHour", "Write in Dane's hour: eight o'clock"));
        Add(Say({ TEXT("c5_03_dane_0080"), TEXT("c5_03_pike_0060"), TEXT("c5_03_nell_0040") }));
        Add(Do([this]() { Caption(LOCTEXT("NobodyAnswers", "[Nobody answers that.]"), 3.5f); }));
        Add(Wait(3.2f));
    }
    else if (Stage == TEXT("terms"))
    {
        if (CoverApi->IsCovered()) { Inside(3, 3); }
        Add(Do([this, In]()
        {
            ATNWKGreyboxPerson* Dane = Person(TEXT("dane"));
            Dane->WalkTo(In + FVector(-20, 178, 0), 130.0f);
            Dane->LookAt(Player());
            Person(TEXT("nell"))->WalkTo(In + FVector(150, -40, 0), 130.0f);
        }));
        Add(GoTo(LOCTEXT("BackToDesk", "Hear what Dane wants for himself"), In + FVector(-10, -30, 0), 110.0f));
        Add(TurnToPerson(TEXT("dane")));
        Add(Say({ TEXT("c5_03_dane_0090"), TEXT("c5_03_amos_0040"), TEXT("c5_03_dane_0100"), TEXT("c5_03_pike_0070"), TEXT("c5_03_nell_0050") }));
        Add(Do([this, Desk]()
        {
            PlaceThing(TEXT("c5_receipt"), Desk + FVector(46, -10, 0), 8.0f);
            Sound->PlayAt(ETNWKSynthSound::Paper, Desk, 0.7f);
            Caption(LOCTEXT("DaneWrites", "[Dane writes it out: once the witnesses are safe, Amos Rook gives himself up. There is no other clause.]"), 5.5f);
        }));
        Add(Use(LOCTEXT("SignLine", "Put your name to it"), Desk + FVector(40, -20, 10), LOCTEXT("SignIt", "Sign"), 1.6f, 190.0f));
        Add(Do([this]() { Caption(LOCTEXT("WholeName", "[He writes the whole of it. Amos Rook.]"), 3.5f); }));
        Add(Wait(2.8f));
        Add(TurnToPerson(TEXT("nell")));
        Add(Say({ TEXT("c5_03_nell_0060"), TEXT("c5_03_amos_0050") }));
        Add(Wait(1.6f));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// C5_04 The Doors at Black Creek

void ATNWKOpeningDirector::BuildC5_04(FName Stage)
{
    ATNWKOpeningArchiveFire* const Burning = C5FireOut.Get();
    ATNWKOpeningArchiveFire* const Within = C5FireIn.Get();
    ATNWKGreyboxPerson* const Harker = Person(TEXT("harker"));
    ATNWKGreyboxPerson* const Bertha = Person(TEXT("bertha"));
    if (!Burning || !Within) { Problem(TEXT("Black Creek has no fire")); return; }
    const FVector HarkerBy = C5Door + FVector(470, -420, 0);
    const FVector HarkerEnds = C5Creek + FVector(-760, 7560, 0);
    const TPair<const TCHAR*, FVector> Clerks[] = { { TEXT("c5_clerk_3"), FVector(-60, 150, 0) }, { TEXT("c5_clerk_4"), FVector(100, 210, 0) }, { TEXT("c5_clerk_5"), FVector(-190, 60, 0) } };
    const EStoryCoreBand Ready = Story->GetJournalState()->World().Band(TEXT("readiness"));

    /** The fire's own noise, and whatever else a stage has going on. */
    const auto Hearth = [this, Burning, Within](TFunction<void(float)> Also = nullptr)
    {
        Escort = [this, Burning, Within, Also](float DeltaSeconds)
        {
            const bool bIn = Within->GetLevel() > 0.0f && FVector::Dist2D(PlayerLocation(), C5Hall) < 1200.0;
            const float Loud = bIn ? Within->GetLevel() : Burning->GetLevel();
            Sound->SetNight(CoverApi->IsCovered() || Loud <= 0.0f ? 0.0f : 0.25f + 0.75f * Loud, bIn ? C5Hall + FVector(-380, 0, 120) : C5Archive + FVector(-100, -300, 400), 0.0f);
            if (Also) { Also(DeltaSeconds); }
        };
    };
    /** Black Creek at night, with the archive burning so far and everybody who is there already. */
    const auto Night = [this, Burning, Harker, HarkerBy](float Level)
    {
        StageMercy(true, true);
        SetSky(19, 10, ETNWKAtmosphereWeather::LightSnow, 0.0f, 0.95f);
        if (C5Snow.IsValid())
        {
            C5Snow->SetRoof(FBox(C5Hall - FVector(700, 500, 20), C5Hall + FVector(700, 500, 600)));
            C5Snow->SetFall(0.8f);
        }
        Burning->SetLevel(Level, true);
        Coach->StopNow();
        Coach->SetActorLocationAndRotation(C5Creek + FVector(-1190, 7880, 0), FRotator(0, -18, 0));
        ShowPerson(TEXT("harker"), HarkerBy, -120.0f);
    };
    /** Rosa and Nell on the wagon, on the road by the gate. */
    const auto OnTheRoad = [this](double Y)
    {
        Wagon->StopNow();
        Wagon->SetActorLocationAndRotation(C5Creek + FVector(-60, Y, 0), FRotator(0, 90, 0));
        for (const TCHAR* Each : { TEXT("rosa"), TEXT("nell") }) { Person(Each)->SetActorHiddenInGame(false); }
        Wagon->Seat(Person(TEXT("rosa")), 0);
        Wagon->Seat(Person(TEXT("nell")), 1);
    };
    /** The door open, the bar standing under its lintel, and whoever could walk already out and on the blankets. */
    const auto Opened = [this, Burning]()
    {
        Burning->SetDoorOpen(true);
        PlaceThing(TEXT("c5_lintel"), C5Door + FVector(4, -14, 196));
        Thing(TEXT("c5_lintel"))->SetActorRotation(FRotator(-5, 0, 0));
    };
    const FTransform Braced(FRotator(60, 90, 0), C5Door + FVector(40, -74, 103));
    const auto Survivors = [this, Bertha, Clerks]()
    {
        for (int32 Index = 0; Index < 5; ++Index) { PlaceThing(FName(TEXT("c5_blanket"), Index + 1), C5Safe + FVector(-190 + 118 * Index, 60 + 55 * (Index % 2), 0), 8.0f * Index - 14.0f); Thing(FName(TEXT("c5_blanket"), Index + 1))->SetActorEnableCollision(false); }
        for (const TPair<const TCHAR*, FVector>& Each : Clerks)
        {
            ATNWKGreyboxPerson* Someone = Person(Each.Key);
            Someone->SetActorHiddenInGame(false);
            Someone->Sit(C5Safe + Each.Value, 40.0f, 18.0f);
        }
        ShowPerson(TEXT("bertha"), C5Safe + FVector(230, 170, 0), 30.0f)->LookAt(Player());
    };

    if (Stage == TEXT("arrive"))
    {
        Night(0.14f);
        OnTheRoad(-2300.0);
        Harker->SetActorHiddenInGame(true);
        PlaceHorse(C5Creek + FVector(190, -2750, 0), 90.0f);
        PlacePlayer(C5Creek + FVector(330, -2920, 0), 95.0f);
        Hearth();
        Add(MountUp(LOCTEXT("MountCreek", "Mount up")));
        Add(Do([this, Hearth, Burning]()
        {
            Burning->SetLevel(0.40f);
            Hearth([this](float)
            {
                const double Head = Wagon->GetActorLocation().Y;
                const double Left = C5Creek.Y + 6450.0 - Head;
                const double Ahead = Head - PlayerLocation().Y;
                float Speed = Ahead > 1500.0 ? 60.0f : Ahead > 700.0 ? 420.0f : Ahead > -300.0 ? 560.0f : 760.0f;
                if (Left <= FMath::Square(Wagon->GetSpeed()) / 440.0 + 20.0) { Speed = 0.0f; }
                Wagon->SetTargetSpeed(Speed);
            });
        }));
        Add(RideTo(LOCTEXT("RideCreek", "Ride with Rosa and Nell to the archive"), C5Creek + FVector(140, 6250, 0), 420.0f,
            { TEXT("c5_04_rosa_0010"), TEXT("c5_04_amos_0010"), TEXT("c5_04_nell_0010"), TEXT("c5_04_amos_0020"), TEXT("c5_04_rosa_0020") }));
        Add(GetDown(LOCTEXT("DownCreek", "The archive is on fire. Get down")));
        Add(Say({ TEXT("c5_04_rosa_0030") }));
    }
    else if (Stage == TEXT("doors"))
    {
        if (CoverApi->IsCovered())
        {
            Night(0.40f);
            OnTheRoad(6450.0);
            PlaceHorse(C5Creek + FVector(230, 6150, 0), 90.0f);
            PlacePlayer(C5Creek + FVector(140, 6900, 0), 110.0f);
        }
        TArray<FTNWKGunman> Men;
        const FVector Stands[] = { FVector(-900, 8420, 0), FVector(-2230, 8290, 0), FVector(-1050, 7290, 0) };
        const FVector Falls[] = { FVector(-760, 8650, 0), FVector(-2420, 8420, 0), FVector(-1500, 7900, 0) };
        const TCHAR* const Names[] = { TEXT("c5_guard_1"), TEXT("c5_guard_2"), TEXT("c5_guard_3") };
        for (int32 Index = 0; Index < 3; ++Index)
        {
            FTNWKGunman& Man = Men.AddDefaulted_GetRef();
            Man.Who = Names[Index];
            Man.At = C5Creek + Stands[Index];
            Man.Cover = { C5Creek + Stands[Index], C5Creek + Falls[Index] };
            Man.After = 1.5f * Index;
            Man.Nerve = 0.35f;
        }
        FTNWKGunfightRules Rules;
        Rules.Enough = 2;
        Rules.Friends = { TEXT("nell") };
        // Nobody has to be beaten: whoever gets to the door has got past them.
        Rules.Over = [this]() { return FVector::Dist2D(PlayerLocation(), C5Door) < 620.0; };
        Add(Do([this, Burning, Harker, HarkerBy, Hearth, Men]()
        {
            Hearth();
            Burning->SetLevel(0.52f);
            ShowPerson(TEXT("harker"), HarkerBy, -120.0f)->LookAt(Player());
            for (const FTNWKGunman& Man : Men) { ShowPerson(Man.Who, Man.At, -60.0f); }
            Caption(LOCTEXT("ShutIn", "[People are beating on the archive's door, from inside. There is a bar across it.]"), 5.0f);
        }));
        Add(Fight->Gunfight(LOCTEXT("PastThem", "Get past Harker's men to the archive door. You don't have to beat them"), Men, Rules));
        Add(Do([this, Burning, DoorAt = C5Door + FVector(0, 0, 115), Hearth]()
        {
            Burning->SetLevel(0.60f);
            // Fists on the other side, and the bar jumping in its irons, as it did in 1891.
            Hearth([this, DoorAt, Next = MakeShared<float>(0.0f), Shake = MakeShared<float>(0.0f)](float DeltaSeconds)
            {
                *Shake = FMath::Max(0.0f, *Shake - DeltaSeconds * 5.0f);
                if ((*Next -= DeltaSeconds) <= 0.0f)
                {
                    *Next = FMath::FRandRange(0.28f, 0.75f);
                    *Shake = 1.0f;
                    Sound->PlayAt(ETNWKSynthSound::Knock, DoorAt, FMath::FRandRange(0.35f, 0.6f), FMath::FRandRange(0.7f, 0.95f));
                }
                Thing(TEXT("c5_bar"))->SetActorLocation(C5Door + FVector(0, -14.0 - 2.5 * *Shake, 123.0 + 2.0 * *Shake));
            });
        }));
        Add(GoTo(LOCTEXT("ToDoor", "Get to the door"), C5Post, 150.0f));
        Add(TurnTo(C5Door + FVector(0, 0, 115)));
        Add(Say({ TEXT("c5_04_harker_0010") }));
    }
    else if (Stage == TEXT("lift_bar"))
    {
        if (CoverApi->IsCovered())
        {
            Night(0.60f);
            OnTheRoad(6450.0);
            PlacePlayer(C5Post, 86.0f);
            Hearth();
        }
        const FVector DoorAt = C5Door + FVector(0, -14, 115);
        Add(Use(LOCTEXT("DropIt", "You did once. Not this time. Drop the gun"), C5Post + FVector(10, 60, 90), LOCTEXT("DropGun", "Drop the gun"), 0.7f, 260.0f));
        Add(Do([this, Harker, HarkerEnds]()
        {
            const FVector At = PlayerLocation() + Player()->GetActorForwardVector() * 58.0 + Player()->GetActorRightVector() * 34.0;
            PlaceThing(TEXT("c5_gun"), FVector(At.X, At.Y, 0.5), 35.0f);
            Thing(TEXT("c5_gun"))->SetActorEnableCollision(false);
            Sound->PlayAt(ETNWKSynthSound::Knock, At, 0.3f, 0.7f);
            Harker->LookAt(nullptr);
            Harker->WalkTo(HarkerEnds, 170.0f);
        }));
        Add(Say({ TEXT("c5_04_rosa_0040") }));
        Add(GoTo(LOCTEXT("GoToBar", "Get it open"), C5Door + FVector(0, -150, 0), 110.0f));
        Add(Say({ TEXT("c5_04_bertha_0010"), TEXT("c5_04_amos_0030"), TEXT("c5_04_bertha_0020") }));
        Add(Use(LOCTEXT("LiftBarLine", "Lift the bar"), DoorAt, LOCTEXT("LiftBar", "Lift the bar"), 2.0f, 240.0f));
        Add(Do([this, Hearth]()
        {
            Hearth();
            Caption(LOCTEXT("SameArm", "[The iron opens the old burn, on the same arm. He does not let go.]"), 4.0f);
        }));
        Add(Slide(Thing(TEXT("c5_bar")), FTransform(FRotator::ZeroRotator, C5Door + FVector(0, -32, 186)), 0.6f));
        Add(Slide(Thing(TEXT("c5_bar")), FTransform(FRotator(0, 20, 0), C5Door + FVector(-240, -150, 8)), 0.6f));
        Add(Do([this, DoorAt, Opened]()
        {
            Opened();
            PlaceThing(TEXT("c5_lintel"), C5Door + FVector(0, -14, 212));
            Sound->PlayAt(ETNWKSynthSound::Scrape, DoorAt, 0.7f);
        }));
        Add(Wait(0.7f));
    }
    else if (Stage == TEXT("brace"))
    {
        if (CoverApi->IsCovered())
        {
            Night(0.66f);
            OnTheRoad(6450.0);
            Harker->Place(HarkerEnds, 0.0f);
            Opened();
            PlaceThing(TEXT("c5_bar"), C5Door + FVector(-240, -150, 8), 20.0f);
            PlaceThing(TEXT("c5_gun"), C5Post + FVector(34, 58, 0.5), 35.0f);
            PlacePlayer(C5Door + FVector(-30, -300, 0), 86.0f);
            Hearth();
        }
        ATNWKGreyboxSet* const Beam = Thing(TEXT("c5_bar"));
        Add(Do([this, Burning]() { Burning->SetLevel(0.70f); Sound->PlayAt(ETNWKSynthSound::Scrape, C5Door + FVector(0, 0, 200), 0.9f, 0.6f); }));
        Add(Slide(Thing(TEXT("c5_lintel")), FTransform(FRotator(-5, 0, 0), C5Door + FVector(4, -14, 196)), 0.35f));
        Add(Say({ TEXT("c5_04_bertha_0030") }));
        const FText Brace = LOCTEXT("BraceLine", "The beam over the door is coming down. Hold it up with the bar");
        Add(Use(Brace, C5Door + FVector(-240, -150, 30), LOCTEXT("TakeBar", "Pick up the bar"), 0.0f, 190.0f));
        Add(TakeUp(Beam, FVector(44, 0, 6)));
        Add(Do([Beam]() { Beam->SetActorRelativeRotation(FRotator(0, 90, 0)); }));
        Add(Use(Brace, C5Door + FVector(20, -40, 130), LOCTEXT("Wedge", "Wedge it under the beam"), 1.8f, 210.0f));
        Add(PutDown(Beam, nullptr, C5Door + FVector(40, -110, 92), 90.0f));
        Add(Slide(Beam, Braced, 0.45f));
        Add(Do([this]() { Sound->PlayAt(ETNWKSynthSound::Knock, C5Door + FVector(0, 0, 200), 0.9f, 0.6f); }));
        Add(Say({ TEXT("c5_04_amos_0040"), TEXT("c5_04_amos_0050") }));
        // Out they come, one hand on the wall: three clerks, and Bertha last.
        Add(Do([this, Survivors, Clerks, Bertha]()
        {
            Survivors();
            int32 Index = 0;
            TArray<TPair<ATNWKGreyboxPerson*, FVector>> Out;
            for (const TPair<const TCHAR*, FVector>& Each : Clerks) { Out.Emplace(Person(Each.Key), C5Safe + Each.Value); }
            Out.Emplace(Bertha, C5Door + FVector(-250, -330, 0));
            for (TPair<ATNWKGreyboxPerson*, FVector>& Each : Out)
            {
                Each.Key->LookAt(nullptr);
                Each.Key->Place(C5Door + FVector(-14, -30, 0), -90.0f);
                Each.Key->SetActorHiddenInGame(true);
            }
            Caption(LOCTEXT("OutTheyCome", "[They come out along the wall, bent double, one behind another.]"), 5.0f);
        }));
        Add(Until(LOCTEXT("LetThemOut", "Stand clear and let them out"), [this, Clerks, Bertha, Next = MakeShared<int32>(0), In = MakeShared<float>(0.3f), After = MakeShared<float>(0.0f)](float DeltaSeconds)
        {
            *In -= DeltaSeconds;
            if (*Next < 4)
            {
                if (*In <= 0.0f)
                {
                    ATNWKGreyboxPerson* Someone = *Next < 3 ? Person(Clerks[*Next].Key) : Bertha;
                    Someone->SetActorHiddenInGame(false);
                    Someone->WalkTo(*Next < 3 ? C5Safe + Clerks[*Next].Value : C5Door + FVector(-250, -330, 0), 215.0f);
                    ++*Next;
                    *In = 1.3f;
                }
                return false;
            }
            return !Bertha->IsWalking() || (*After += DeltaSeconds) > 6.0f;
        }));
        Add(Do([this, Bertha]() { Bertha->LookAt(Player()); }));
        Add(TurnToPerson(TEXT("bertha")));
        Add(Say({ TEXT("c5_04_bertha_0040") }));
    }
    else if (Stage == TEXT("carry"))
    {
        bHoldSaves = true;
        if (CoverApi->IsCovered())
        {
            Night(0.74f);
            OnTheRoad(6450.0);
            Harker->Place(HarkerEnds, 0.0f);
            Opened();
            Thing(TEXT("c5_bar"))->SetActorTransform(Braced);
            PlaceThing(TEXT("c5_gun"), C5Post + FVector(34, 58, 0.5), 35.0f);
            PlacePlayer(C5Door + FVector(-60, -420, 0), 86.0f);
        }
        const FVector FirstLies = C5Hall + FVector(66, -226, 0);
        const FVector SecondLies = C5Hall + FVector(-150, 205, 0);
        const FVector FirstBed = C5Safe + FVector(280, 90, 0);
        const FVector SecondBed = C5Safe + FVector(330, 240, 0);
        /** What everyone outside has done meanwhile. */
        const auto OutThere = [this, Survivors, HarkerEnds, Harker, Bertha, Ready](bool bAll)
        {
            for (const TCHAR* Each : { TEXT("c5_guard_1"), TEXT("c5_guard_2"), TEXT("c5_guard_3") }) { Person(Each)->SetActorHiddenInGame(true); }
            Survivors();
            // Rosa has put her wagon where Harker's coach has to look at it.
            Wagon->SetActorLocationAndRotation(C5Creek + FVector(-330, bAll ? 7560 : 7180, 0), FRotator(0, 90, 0));
            Wagon->SetTargetSpeed(0.0f);
            Harker->SetActorHiddenInGame(false);
            Harker->Place(HarkerEnds, 10.0f);
            Harker->LookAt(Wagon);
            // How much of the paper the clerks got out ahead of them depends on how ready Mercy was; who lives does not.
            const int32 Boxes = Ready == EStoryCoreBand::High ? 6 : Ready == EStoryCoreBand::Mid ? 3 : 1;
            for (int32 Index = 1; Index <= Boxes; ++Index) { ShowThing(FName(TEXT("c5_saved"), Index), true); }
        };
        const auto GoInside = [this, Within, Hearth](float Level)
        {
            Within->SetLevel(Level, true);
            PlacePlayer(C5HallDoor + FVector(0, 95, 0), 128.0f);
            Hearth();
        };
        const FVector Threshold = C5HallDoor + FVector(0, 62, 0);

        Add(Do([Hearth, Burning]() { Hearth(); Burning->SetLevel(0.78f); }));
        Add(GoTo(LOCTEXT("GoIn", "Two people can't walk out. Go in"), C5Door + FVector(-8, -70, 0), 80.0f));
        Add(Cover(FTNWKCoverCard(), [this, GoInside, FirstLies, SecondLies]()
        {
            GoInside(0.42f);
            Person(TEXT("archive_clerk"))->SetActorHiddenInGame(false);
            Person(TEXT("archive_clerk"))->Sit(FirstLies, 40.0f, 16.0f);
            Person(TEXT("c5_clerk_2"))->SetActorHiddenInGame(false);
            Person(TEXT("c5_clerk_2"))->Sit(SecondLies, -20.0f, 16.0f);
            PlaceThing(TEXT("c5_shelf"), SecondLies + FVector(46, -6, 44), 14.0f);
            Thing(TEXT("c5_shelf"))->SetActorRotation(FRotator(0, 100, 16));
            Caption(LOCTEXT("InSmoke", "[Smoke down to the shoulder. Somebody is coughing, quite near.]"), 4.5f);
        }));
        Add(Use(LOCTEXT("FindFirst", "Find who is coughing"), FirstLies + FVector(0, 0, 50), LOCTEXT("LiftHim", "Lift him"), 1.2f, 175.0f));
        Add(LiftPerson(TEXT("archive_clerk")));
        Add(Say({ TEXT("c5_04_archive_clerk_0010"), TEXT("c5_04_amos_0060") }));
        Add(GoTo(LOCTEXT("ToThreshold", "Carry him to the door"), Threshold, 75.0f));
        Add(Cover(FTNWKCoverCard(), [this, Within, Burning, OutThere, Hearth]()
        {
            Within->SetLevel(0.0f, true);
            Burning->SetLevel(0.84f, true);
            OutThere(false);
            PlacePlayer(C5Door + FVector(-20, -190, 0), -112.0f);
            Hearth();
            Wagon->SetTargetSpeed(150.0f); // Across the gate as he comes out.
            Hearth([this](float) { if (Wagon->GetActorLocation().Y > C5Creek.Y + 7490.0) { Wagon->SetTargetSpeed(0.0f); } });
        }));
        Add(Use(LOCTEXT("SetHimDown", "Carry him to the others"), FirstBed + FVector(0, 0, 40), LOCTEXT("PutHimDown", "Set him down"), 0.0f, 180.0f));
        Add(SetPersonDown(TEXT("archive_clerk"), FirstBed, 60.0f));
        Add(Say({ TEXT("c5_04_bertha_0050"), TEXT("c5_04_bertha_0060") }));

        Add(GoTo(LOCTEXT("GoBack", "Go back in for the last one"), C5Door + FVector(-8, -70, 0), 80.0f));
        Add(Cover(FTNWKCoverCard(), [this, GoInside]()
        {
            GoInside(0.86f);
            PlaceThing(TEXT("c5_hall_beam"), C5Hall + FVector(-40, -232, 0));
            Caption(LOCTEXT("BeamDown", "[The roof has come down across the front. There is still a way round by the back wall.]"), 5.0f);
        }));
        Add(GoTo(LOCTEXT("FindLast", "Find the last one: the back wall, behind the shelves"), C5Hall + FVector(20, 215, 0), 110.0f));
        Add(Do([this]() { Caption(LOCTEXT("Knocking", "[A hand, knocking on wood, low down.]"), 3.5f); }));
        Add(Use(FText(), SecondLies + FVector(40, 0, 60), LOCTEXT("HeaveShelf", "Heave the shelf off her"), 2.0f, 190.0f));
        Add(Slide(Thing(TEXT("c5_shelf")), FTransform(FRotator(72, 100, 0), SecondLies + FVector(-95, 88, 98)), 0.6f));
        Add(Do([this]() { Sound->PlayAt(ETNWKSynthSound::Scrape, C5Hall + FVector(-200, 250, 60), 0.9f, 0.7f); }));
        Add(Use(FText(), SecondLies + FVector(0, 0, 50), LOCTEXT("LiftHer", "Lift her"), 1.2f, 180.0f));
        Add(LiftPerson(TEXT("c5_clerk_2")));
        Add(GoTo(LOCTEXT("OutNow", "Get her out"), Threshold, 75.0f));
        Add(Cover(FTNWKCoverCard(), [this, Within, Burning, OutThere, Hearth, FirstBed]()
        {
            Within->SetLevel(0.0f, true);
            Burning->SetLevel(1.0f, true);
            OutThere(true);
            Person(TEXT("archive_clerk"))->Sit(FirstBed, 60.0f, 18.0f);
            PlacePlayer(C5Door + FVector(-40, -270, 0), -112.0f);
            Hearth();
        }));
        Add(Wait(0.7f));
        Add(Do([this, Burning]()
        {
            // It held as long as it had to.
            Burning->SetDoorOpen(false);
            ShowThing(TEXT("c5_lintel"), false);
            Thing(TEXT("c5_bar"))->SetActorLocationAndRotation(C5Door + FVector(70, -90, 14), FRotator(4, 62, 0));
            ShowThing(TEXT("c5_fallen"), true);
            Thing(TEXT("c5_fallen"))->SetActorLocation(C5Door + FVector(0, -6, 0));
            Sound->PlayAt(ETNWKSynthSound::Scrape, C5Door, 1.0f, 0.5f);
            Sound->PlayAt(ETNWKSynthSound::Knock, C5Door, 1.0f, 0.5f);
            Caption(LOCTEXT("DoorGoes", "[Behind him the bar gives, and the doorway comes down.]"), 4.5f);
        }));
        Add(Use(LOCTEXT("SetHerDown2", "Carry her to the others"), SecondBed + FVector(0, 0, 40), LOCTEXT("PutHerDown", "Set her down"), 0.0f, 180.0f));
        Add(SetPersonDown(TEXT("c5_clerk_2"), SecondBed, 60.0f));
        Add(Say({ TEXT("c5_04_bertha_0070"), TEXT("c5_04_amos_0070"), TEXT("c5_04_bertha_0080") }));
        // The other thing that has been going on all this while.
        Add(TurnToPerson(TEXT("harker")));
        Add(Say({ TEXT("c5_04_rosa_0050"), TEXT("c5_04_nell_0020") }));
        Add(Do([this, Harker, HarkerEnds]()
        {
            Harker->Sit(HarkerEnds, 10.0f, 16.0f);
            Caption(LOCTEXT("HarkerSits", "[Harker looks at the wagon, and at the rifle. He sits down in the snow in his good coat.]"), 5.0f);
        }));
        Add(Wait(5.0f));
        Add(Do([this]() { Caption(LOCTEXT("DaneComes", "[Lanterns on the road. Dane said eight, and it is eight.]"), 4.5f); }));
        Add(Wait(4.5f));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// C5_05 A Horse That Is Ready

void ATNWKOpeningDirector::BuildC5_05(FName Stage)
{
    const FVector GunAt = C5Post + FVector(34, 58, 0.5);
    const FVector NellAt = C5Gate + FVector(-330, -210, 0);
    const FVector Desk = C5DaneTable;
    ATNWKGreyboxPerson* const Dane = Person(TEXT("dane"));
    /** The yard before sunrise. Everybody Harker shut in is sitting in it. */
    const auto Morning = [this, NellAt, Desk](bool bGunLies)
    {
        StageMercy(true, true);
        SetSky(6, 10, ETNWKAtmosphereWeather::Clear, 0.0f, 0.95f);
        if (C5Snow.IsValid())
        {
            C5Snow->SetRoof(FBox(ForceInit));
            C5Snow->SetFall(0.55f, true);
        }
        ShowThing(TEXT("c5_archive"), false);
        ShowThing(TEXT("c5_bar"), false);
        ShowThing(TEXT("c5_archive_burnt"), true);
        if (C5FireOut.IsValid()) { C5FireOut->SetSmoulder(true); }
        const TPair<const TCHAR*, FVector> Sitting[] = { { TEXT("c5_clerk_3"), FVector(-60, 150, 0) }, { TEXT("c5_clerk_4"), FVector(100, 210, 0) }, { TEXT("c5_clerk_5"), FVector(-190, 60, 0) }, { TEXT("archive_clerk"), FVector(280, 90, 0) }, { TEXT("c5_clerk_2"), FVector(330, 240, 0) }, { TEXT("bertha"), FVector(200, -40, 0) } };
        for (const TPair<const TCHAR*, FVector>& Each : Sitting)
        {
            ATNWKGreyboxPerson* Someone = Person(Each.Key);
            Someone->SetActorHiddenInGame(false);
            Someone->Sit(C5Safe + Each.Value, Each.Key == FString(TEXT("bertha")) ? 0.0f : 30.0f, 20.0f);
        }
        for (int32 Index = 0; Index < 5; ++Index) { PlaceThing(FName(TEXT("c5_blanket"), Index + 1), C5Safe + FVector(-190 + 118 * Index, 60 + 55 * (Index % 2), 0), 8.0f * Index - 14.0f); Thing(FName(TEXT("c5_blanket"), Index + 1))->SetActorEnableCollision(false); }
        const FString Belongings = FlagOf(TEXT("c5_04.belongings"));
        for (int32 Index = 1; Index <= (Belongings == TEXT("most") ? 6 : Belongings == TEXT("some") ? 3 : 1); ++Index) { ShowThing(FName(TEXT("c5_saved"), Index), true); }
        ShowPerson(TEXT("nell"), NellAt, 170.0f)->LookAt(Player());
        // The wagon she kept, on the road, facing away from all this. The team is hitched.
        ATNWKGreyboxWagon* Escape = OtherWagon(TEXT("c5_escape_wagon"));
        Escape->SetActorLocationAndRotation(C5Creek + FVector(210, 6350, 0), FRotator(0, 90, 0));
        C5ShowActor(Escape, true);
        ShowPerson(TEXT("rosa"), C5Creek + FVector(70, 6420, 0), 180.0f)->LookAt(Player());
        // The county's own business, farther down.
        PlaceThing(TEXT("c5_dane_table"), Desk);
        ShowPerson(TEXT("dane"), Desk + FVector(0, -95, 0), 90.0f)->LookAt(Player());
        ShowPerson(TEXT("c5_deputy"), Desk + FVector(300, -260, 0), 100.0f);
        ShowPerson(TEXT("c5_deputy_2"), Desk + FVector(-420, -420, 0), 60.0f);
        Wagon->SetActorLocationAndRotation(Desk + FVector(-560, -560, 0), FRotator(0, -90, 0));
        ATNWKGreyboxPerson* Harker = Person(TEXT("harker"));
        C5SeatInBed(Wagon, Harker, -40.0, 1.0);
        PlaceHorse(Desk + FVector(520, -700, 0), 90.0f);
        if (bGunLies)
        {
            PlaceThing(TEXT("c5_gun"), C5Post + FVector(34, 58, 0.5), 35.0f);
            Thing(TEXT("c5_gun"))->SetActorEnableCollision(false);
        }
    };

    if (Stage == TEXT("dawn"))
    {
        Morning(true);
        PlacePlayer(C5Post + FVector(-420, -330, 0), 28.0f);
        Add(Wait(1.0f));
        Add(Do([this]() { Caption(LOCTEXT("DawnCaption", "[Six people, alive. Harker is in the sheriff's wagon. The papers are where he can't reach them.]"), 5.5f); }));
        Add(Wait(4.0f));
        Add(Use(LOCTEXT("GunInSnow", "Your gun is still lying where you dropped it"), GunAt + FVector(0, 0, 40), LOCTEXT("PickGun", "Pick it up"), 0.0f, 170.0f));
        Add(Do([this]() { ShowThing(TEXT("c5_gun"), false); }));
        Add(GoTo(LOCTEXT("ToBertha", "Go to Bertha"), C5Safe + FVector(370, -60, 0), 130.0f));
        Add(TurnToPerson(TEXT("bertha")));
        Add(Say({ TEXT("c5_05_bertha_0010"), TEXT("c5_05_amos_0010"), TEXT("c5_05_bertha_0020") }));
        Add(Wait(1.5f));
        Add(TurnTo(C5Creek + FVector(210, 6400, 130)));
        Add(Do([this]() { Caption(LOCTEXT("WagonWaits", "[Rosa's wagon is on the road, packed, the team in harness. She isn't going to say anything about it.]"), 5.5f); }));
        Add(Wait(4.5f));
    }
    else if (Stage == TEXT("belongings"))
    {
        if (CoverApi->IsCovered())
        {
            Morning(false);
            PlacePlayer(C5Safe + FVector(370, -60, 0), -20.0f);
        }
        Add(GoTo(LOCTEXT("ToNell", "Tell Nell where the rest of it is"), NellAt + FVector(-150, 30, 0), 120.0f));
        Add(TurnToPerson(TEXT("nell")));
        Add(Say({ TEXT("c5_05_amos_0020"), TEXT("c5_05_nell_0010") }));
        Add(Wait(1.2f));
    }
    else if (Stage == TEXT("walk"))
    {
        if (CoverApi->IsCovered())
        {
            Morning(false);
            PlacePlayer(NellAt + FVector(-150, 30, 0), -50.0f);
        }
        // His own feet, and nothing hurrying them. Standing still only waits.
        Add(GoTo(LOCTEXT("WalkDane", "Walk to Dane"), Desk + FVector(0, 260, 0), 170.0f));
    }
    else if (Stage == TEXT("table"))
    {
        if (CoverApi->IsCovered())
        {
            Morning(false);
            PlacePlayer(Desk + FVector(0, 300, 0), -90.0f);
        }
        Add(Use(LOCTEXT("GunTable", "Put the gun on the table"), Desk + FVector(-10, 20, 84), LOCTEXT("LayGun", "Lay it down"), 1.2f, 190.0f));
        Add(Do([this, Desk, Dane]()
        {
            PlaceThing(TEXT("c5_gun"), Desk + FVector(-14, 6, 77), 160.0f);
            Thing(TEXT("c5_gun"))->SetActorEnableCollision(false);
            Sound->PlayAt(ETNWKSynthSound::Knock, Desk + FVector(0, 0, 80), 0.5f, 0.8f);
            Dane->LookAt(Player());
        }));
        Add(Wait(1.6f));
        Add(Say({ TEXT("c5_05_dane_0010"), TEXT("c5_05_amos_0030") }));
        Add(Wait(1.0f));
        Add(TurnTo(NellAt + FVector(0, 0, 130)));
        Add(Do([this]() { Caption(LOCTEXT("NellWatches", "[Nell is watching from the gate. She does not nod.]"), 5.5f); }));
        Add(Wait(6.0f));
    }
}

#undef LOCTEXT_NAMESPACE
