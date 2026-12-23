// Chapter Three: C3_01 to C3_05, one function per mission. How to write one: docs/MISSION_SCRIPTING.md. Lines come from
// docs/DIALOGUE_DRAFT.md by ID; stages, choices and dates come from the records (world-state/data). TEMP staging; captions,
// objectives and answers written here are new text for the writers.
//
// Places other chapters use too: Lark Siding stands at the end of the west road, C3LarkAt (things C3WestRoad, C3Lark, C3LarkSky);
// Nell's table is the thing OfficeTable, Rosa's packed wagon EscapeWagon, the board by the reading-room door MercySlate.

#include "Opening/TNWKOpeningDirector.h"

#include "Atmosphere/TNWKAtmosphereTypes.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Cover/TNWKCoverSubsystem.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Horse/TNWKHorse.h"
#include "Opening/TNWKArt.h"
#include "Opening/TNWKGreybox.h"
#include "Opening/TNWKOpeningBlaze.h"
#include "Opening/TNWKOpeningFight.h"
#include "Opening/TNWKOpeningPlaces.h"
#include "Opening/TNWKOpeningSound.h"
#include "Opening/TNWKOpeningValley.h"
#include "Opening/TNWKSolid.h"
#include "Play/TNWKPlayHudSubsystem.h"
#include "Player/TNWKPlayerCharacter.h"
#include "Script/TNWKMissionDirector.h"
#include "WorldState/StoryJournalState.h"
#include "WorldState/TNWKStorySubsystem.h"

#define LOCTEXT_NAMESPACE "TNWKOpeningC3"

using TNWKGreybox::EShape;

namespace
{
    // ---- The south road, over the creek bridge, and Tomás Ortega's place beside it ----

    /** A road as a line to ride along: how far along it a place is, and where that far along is. */
    struct FC3Road
    {
        TArray<FVector2D> Line;

        double Along(const FVector2D& At) const
        {
            double Best = TNumericLimits<double>::Max(), Out = 0.0, Run = 0.0;
            for (int32 Index = 1; Index < Line.Num(); ++Index)
            {
                const FVector2D Way = Line[Index] - Line[Index - 1];
                const double T = FMath::Clamp(FVector2D::DotProduct(At - Line[Index - 1], Way) / Way.SizeSquared(), 0.0, 1.0);
                const double Off = FVector2D::Distance(At, Line[Index - 1] + Way * T);
                if (Off < Best) { Best = Off; Out = Run + Way.Size() * T; }
                Run += Way.Size();
            }
            return Out;
        }

        FVector2D Way(double Far) const
        {
            for (int32 Index = 1; Index < Line.Num(); ++Index)
            {
                const double Length = FVector2D::Distance(Line[Index], Line[Index - 1]);
                if (Far <= Length || Index + 1 == Line.Num()) { return (Line[Index] - Line[Index - 1]) / Length; }
                Far -= Length;
            }
            return FVector2D(1, 0);
        }

        /** Side is to the right of the way it runs. */
        FVector2D At(double Far, double Side) const
        {
            for (int32 Index = 1; Index < Line.Num(); ++Index)
            {
                const FVector2D To = Line[Index] - Line[Index - 1];
                const double Length = To.Size();
                if (Far <= Length || Index + 1 == Line.Num()) { return Line[Index - 1] + To / Length * Far + FVector2D(-To.Y, To.X) / Length * Side; }
                Far -= Length;
            }
            return Line[0];
        }
    };

    const FC3Road& C3SouthRoad()
    {
        static const FC3Road Road = { FTNWKValleyShape::Roads().Last() };
        return Road;
    }

    /** The ground, or the bridge's boards. */
    FVector C3On(const FVector2D& At)
    {
        double High = FTNWKValleyShape::Get().HeightAt(At);
        const FVector2D Off = At - FTNWKValleyShape::Bridge();
        const FVector2D Way(FMath::Cos(FMath::DegreesToRadians(222.7)), FMath::Sin(FMath::DegreesToRadians(222.7)));
        if (FMath::Abs(FVector2D::DotProduct(Off, Way)) < 1500.0 && FMath::Abs(FVector2D::CrossProduct(Off, Way)) < 200.0)
        {
            High = FMath::Max(High, FTNWKValleyShape::WaterAt(FTNWKValleyShape::Bridge()) + 100.0);
        }
        return FVector(At.X, At.Y, High);
    }

    /** Where his gateposts stand on the road. */
    const FVector2D C3Gate(-40000.0, -16600.0);
    /** His house: front (its -y) to the road. */
    constexpr float C3HomeYaw = 189.9f;
    const FVector2D C3HomeAt(-39803.0, -17733.0);
    /** A place round it, as it stands: x along the front, -y towards the road. */
    FVector C3Home(double X, double Y)
    {
        const FVector Off = FRotator(0, C3HomeYaw, 0).RotateVector(FVector(X, Y, 0));
        return C3On(C3HomeAt + FVector2D(Off));
    }
    constexpr float C3HomeOut = C3HomeYaw - 90.0f; // Looking out from the porch.

    // ---- The west road, and Lark Siding at the end of it ----
    const FVector C3West(300000.0, -290000.0, 0.0);
    constexpr double C3WestLong = 21000.0;
    const FVector C3LarkAt = C3West + FVector(0, C3WestLong, 0);
    constexpr double C3AmbushY = 11500.0;
    /** The piece of ground the Haddons mean to build on. */
    const FVector C3Lot = C3LarkAt + FVector(-1010, -1150, 0);

    // ---- Rooms ----
    const FVector C3TannerRoom(300000.0, -40000.0, 0.0);
    /** Mr. Pike's desk top, as a place in her room. */
    const FVector C3Desk(0, 78, 77);

    // ---- The reading room ----
    const FVector C3Ring(-205, 1175, 0);
    struct FC3Seat { const TCHAR* Who; FVector At; float Yaw; };
    /** Round the ring; Amos has the first. */
    const FC3Seat C3Seats[] = {
        { TEXT("amos"), FVector(-65, 1175, 0), 180.0f }, { TEXT("bea"), FVector(-350, 1175, 0), 0.0f }, { TEXT("nell"), FVector(-285, 1300, 0), -52.0f },
        { TEXT("rosa"), FVector(-150, 1315, 0), -110.0f }, { TEXT("tom"), FVector(-285, 1050, 0), 52.0f }, { TEXT("silas"), FVector(-150, 1035, 0), 110.0f } };
    /** On the wall behind Bea, where everybody can see them. */
    const FVector C3Pegs(-388, 1185, 166);
    constexpr float C3PegYaw = -90.0f;
    const FVector C3Windows[] = { FVector(406, 1350, 100), FVector(406, 1050, 100) };
    const FVector C3Office(112, 1436, 0);
    const FVector C3Escape(620, -1050, 0);

    /** Words on a thing: chalk, pencil or type. */
    void C3Words(ATNWKGreyboxSet& Set, const FText& Text, const FVector& At, const FRotator& Turn, float Size, const FColor& Colour)
    {
        UTextRenderComponent* Letters = NewObject<UTextRenderComponent>(&Set);
        Letters->SetMobility(EComponentMobility::Movable);
        Letters->SetupAttachment(Set.GetRootComponent());
        Letters->SetText(Text);
        Letters->SetHorizontalAlignment(EHTA_Center);
        Letters->SetVerticalAlignment(EVRTA_TextCenter);
        Letters->SetWorldSize(Size);
        Letters->SetTextRenderColor(Colour);
        Letters->SetRelativeLocationAndRotation(At, Turn);
        Letters->RegisterComponent();
    }
    /** Lying on a table, read from its -y side. */
    const FRotator C3Flat(90, -90, 0);

    /** A chair's own turn, for somebody facing Yaw. */
    float C3ChairYaw(float Yaw) { return Yaw + 90.0f; }

    /** A right hand up, for somebody sitting at At. */
    FVector C3HandUp(const FVector& Feet, float Yaw) { return Feet + FRotator(0, Yaw, 0).RotateVector(FVector(16, 24, 212)); }

    /** Up on the wall outside, until the glass comes. */
    void C3Boards(const UWorld& World, int32 Window, bool bShow)
    {
        static const FName Boards(TEXT("SM_WindowBoards"));
        for (TActorIterator<ATNWKGreyboxSet> It(&World); It; ++It)
        {
            if (FVector::Dist2D(It->GetActorLocation(), FVector(0, 1200, 0)) > 10.0) { continue; }
            TInlineComponentArray<UStaticMeshComponent*> Parts(*It);
            for (UStaticMeshComponent* Part : Parts)
            {
                if (Part->GetStaticMesh() && Part->GetStaticMesh()->GetFName() == Boards && FMath::Abs(Part->GetComponentLocation().Y - C3Windows[Window].Y) < 60.0) { Part->SetVisibility(bShow); }
            }
        }
    }

    const TCHAR* const C3Cargo[] = { TEXT("C3Bedstead"), TEXT("C3Rocker"), TEXT("C3Trunk") };
    const FVector C3OnBedstead(-22, 48, 86), C3OnRocker(12, -20, 86), C3OnTrunk(-45, 6, 86), C3OnCrate(-112, -30, 86), C3OnLucy(-118, 34, 44);
}

void ATNWKOpeningDirector::ChapterThreeMissions(TArray<FStoryMission>& Out)
{
    FStoryMission& MC3_01 = Out.AddDefaulted_GetRef();
    MC3_01.Id = TEXT("C3_01");
    MC3_01.Build = &ATNWKOpeningDirector::BuildC3_01;
    MC3_01.Number = LOCTEXT("C3Number", "Chapter Three");
    MC3_01.Chapter = LOCTEXT("C3Chapter", "A Family Can Leave");
    MC3_01.Title = LOCTEXT("C3_01Title", "Her Own Horse");
    MC3_01.When = LOCTEXT("C3_01When", "Nell rides out without Amos, July 1903");
    MC3_01.Giver = TEXT("rosa");
    MC3_01.Ready = LOCTEXT("C3_01Ready", "She won't want me along. You go with her.");
    MC3_01.DayLine = LOCTEXT("C3_01Day", "Nell is riding out today to see a man who lost his brother at Black Creek. Talk to Rosa, by her wagon");

    FStoryMission& MC3_02 = Out.AddDefaulted_GetRef();
    MC3_02.Id = TEXT("C3_02");
    MC3_02.Build = &ATNWKOpeningDirector::BuildC3_02;
    MC3_02.Title = LOCTEXT("C3_02Title", "The Vote");
    MC3_02.When = LOCTEXT("C3_02When", "The reading room, an afternoon in July 1903");
    MC3_02.Giver = TEXT("bea");
    MC3_02.Ready = LOCTEXT("C3_02Ready", "I'm here. Call them in.");
    MC3_02.DayLine = LOCTEXT("C3_02Day", "Bea is calling a meeting about what becomes of the crew. Tell her when you are ready");
    MC3_02.Choices = { { TEXT("c3_02.amos_stance"), TEXT("debate") } };

    FStoryMission& MC3_03 = Out.AddDefaulted_GetRef();
    MC3_03.Id = TEXT("C3_03");
    MC3_03.Build = &ATNWKOpeningDirector::BuildC3_03;
    MC3_03.Title = LOCTEXT("C3_03Title", "Westbound Freight");
    MC3_03.When = LOCTEXT("C3_03When", "The Haddons are leaving Mercy, July 1903");
    MC3_03.Giver = TEXT("tom");
    MC3_03.Ready = LOCTEXT("C3_03Ready", "I'll see the Haddons down the west road.");
    MC3_03.DayLine = LOCTEXT("C3_03Day", "The Haddons have work at Lark Siding and want company on the road. Talk to Tom");
    MC3_03.Choices = { { TEXT("c3_03.contribution"), TEXT("escort") }, { TEXT("c3_03.priority"), TEXT("ambush") } };

    FStoryMission& MC3_04 = Out.AddDefaulted_GetRef();
    MC3_04.Id = TEXT("C3_04");
    MC3_04.Build = &ATNWKOpeningDirector::BuildC3_04;
    MC3_04.Title = LOCTEXT("C3_04Title", "A Case With Two Names");
    MC3_04.When = LOCTEXT("C3_04When", "Harriet Pike's office, Blackwater, July 1903");
    MC3_04.Giver = TEXT("nell");
    MC3_04.Ready = LOCTEXT("C3_04Ready", "I'll go and see Pike with you.");
    MC3_04.DayLine = LOCTEXT("C3_04Day", "Miss Pike wants to see Amos about the case against Meridian. Talk to Nell");

    FStoryMission& MC3_05 = Out.AddDefaulted_GetRef();
    MC3_05.Id = TEXT("C3_05");
    MC3_05.Build = &ATNWKOpeningDirector::BuildC3_05;
    MC3_05.Title = LOCTEXT("C3_05Title", "A House With Windows");
    MC3_05.When = LOCTEXT("C3_05When", "Mercy, a clean morning in August 1903");
    MC3_05.Giver = TEXT("rosa");
    MC3_05.Ready = LOCTEXT("C3_05Ready", "Let's see this glass.");
    MC3_05.DayLine = LOCTEXT("C3_05Day", "Rosa has brought window glass from Riggs. Talk to her when you are ready to put it in");
}

// ---------------------------------------------------------------------------------------------------------------
// Sets

void ATNWKOpeningDirector::BuildSetsC3()
{
    using namespace TNWKGreybox;
    const auto Someone = [this](const TCHAR* Id, const FText& Name, const FLinearColor& Coat, bool bHat, bool bSkirt, float High, const TCHAR* Art)
    {
        if (!People.Contains(Id)) { AddPerson(Id, Name, Coat, bHat, bSkirt, High, Art); }
    };
    Someone(TEXT("tomas"), LOCTEXT("Tomas", "Tom\u00e1s Ortega"), FLinearColor(0.30f, 0.27f, 0.20f), true, false, 0.98f, TEXT("Tomas"));
    Someone(TEXT("tanner"), LOCTEXT("Tanner", "Lyle Tanner"), FLinearColor(0.13f, 0.13f, 0.15f), false, false, 1.0f, TEXT("Tanner"));
    Someone(TEXT("walt"), LOCTEXT("Walt", "Walt"), FLinearColor(0.26f, 0.22f, 0.16f), true, false, 1.02f, TEXT("Walt"));
    Someone(TEXT("ida"), LOCTEXT("Ida", "Ida"), FLinearColor(0.30f, 0.33f, 0.28f), false, true, 0.95f, TEXT("Ida"));
    Someone(TEXT("lucy"), LOCTEXT("Lucy", "Lucy"), FLinearColor(0.42f, 0.36f, 0.30f), false, true, 0.70f, TEXT("Lucy"));
    Someone(TEXT("c3_thief"), LOCTEXT("Thief", "Thief"), FLinearColor(0.20f, 0.17f, 0.13f), true, false, 1.01f, TEXT("Road_man"));
    Someone(TEXT("c3_thief_2"), LOCTEXT("Thief", "Thief"), FLinearColor(0.16f, 0.16f, 0.14f), true, false, 0.98f, TEXT("Road_man_2"));
    Someone(TEXT("c3_thief_3"), LOCTEXT("Thief", "Thief"), FLinearColor(0.24f, 0.19f, 0.14f), true, false, 1.03f, TEXT("Driver"));

    // ---- Nell's own horse, and one for Rosa to leave standing ----
    const bool bRosaDark = GetTypeHash(FString(TEXT("rosa"))) % 2 == 0; // As ATNWKGreyboxPerson picks a coat.
    UTNWKGreyboxFigure* Hers = NewObject<UTNWKGreyboxFigure>(Horse, TEXT("NellsHorse"));
    Hers->SetupAttachment(Horse->GetBodyPivot());
    Hers->SetRelativeLocation(FVector(0, 0, -95));
    Hers->RegisterComponent();
    Hers->BuildHorse(FLinearColor(0.34f, 0.27f, 0.17f), bRosaDark ? TEXT("HorseDun") : TEXT("HorseDark"));
    ATNWKGreyboxSet* Stands = NewSet(FVector(0, -90000, 0));
    UTNWKGreyboxFigure* Rosas = NewObject<UTNWKGreyboxFigure>(Stands);
    Rosas->SetupAttachment(Stands->GetRootComponent());
    Rosas->RegisterComponent();
    Rosas->BuildHorse(FLinearColor(0.16f, 0.10f, 0.06f), bRosaDark ? TEXT("HorseDark") : TEXT("HorseDun"));
    TNWKSolid::Box(Stands->GetRootComponent(), FVector(0, 0, 95), FVector(215, 56, 150));
    Things.Add(TEXT("C3RosaHorse"), Stands);

    // ---- Tomás Ortega's place ----
    const auto Dressed_ = [](ATNWKGreyboxSet& Set, const TCHAR* Mesh, EShape Shape, const FVector& At, float Yaw, const FVector& Size, const FLinearColor& Colour, bool bSolid, const FVector& Scale = FVector::OneVector)
    {
        const int32 From = Set.Mark();
        Set.Add(Shape, At + FVector(0, 0, Size.Z * 0.5), Size, Colour, FRotator(0, Yaw, 0), bSolid);
        return Set.Cover(From, Mesh, At, FRotator(0, Yaw, 0), Scale);
    };
    {
        const FVector Foot = C3On(C3HomeAt);
        ATNWKGreyboxSet* Home = NewSet(Foot, C3HomeYaw);
        Home->SetFixed();
        const auto Local = [&Foot](double X, double Y, double Above = 0.0) { return FVector(X, Y, C3Home(X, Y).Z - Foot.Z + Above); };
        Dressed_(*Home, TEXT("SM_LineShack"), EShape::Cube, FVector::ZeroVector, 0.0f, FVector(520, 440, 300), Wood, true);
        Dressed_(*Home, TEXT("SM_Boardwalk"), EShape::Cube, Local(0, -335, 0), 0.0f, FVector(560, 200, 22), PaleWood, true, FVector(0.7, 0.9, 1.0));
        Dressed_(*Home, TEXT("SM_LogPile"), EShape::Cube, Local(560, -640), 12.0f, FVector(195, 80, 66), DarkWood, true);
        Dressed_(*Home, TEXT("SM_WoodStack"), EShape::Cube, Local(-215, -262, 22), 0.0f, FVector(110, 40, 60), DarkWood, true, FVector(0.6, 0.9, 0.55));
        Dressed_(*Home, TEXT("SM_Trough"), EShape::Cube, Local(-560, -520), 80.0f, FVector(300, 90, 56), Wood, true);
        Dressed_(*Home, TEXT("SM_Barrel"), EShape::Cylinder, Local(330, -250), 20.0f, FVector(56, 56, 84), DarkWood, true);
        Dressed_(*Home, TEXT("SM_Bucket"), EShape::Cylinder, Local(-440, -430), 0.0f, FVector(32, 32, 34), PaleWood, false);
        Dressed_(*Home, TEXT("SM_HitchingRail"), EShape::Cube, Local(-300, -760), 0.0f, FVector(284, 14, 112), DarkWood, true);
        for (const double Side : { -430.0, 430.0 })
        {
            Dressed_(*Home, TEXT("SM_FencePost"), EShape::Cylinder, Local(Side * 0.52, -935), 0.0f, FVector(18, 18, 190), DarkWood, true, FVector(1.6, 1.6, 1.55));
            for (int32 Bay = 0; Bay < 3; ++Bay) { Dressed_(*Home, TEXT("SM_FenceRail"), EShape::Cube, Local(Side > 0 ? 250.0 + 300.0 * Bay : -550.0 - 300.0 * Bay, -935), 0.0f, FVector(300, 10, 110), PaleWood, false); }
        }
        Things.Add(TEXT("C3Home"), Home);
    }
    for (const TCHAR* Id : { TEXT("C3Wood"), TEXT("C3Wood2") })
    {
        ATNWKGreyboxSet* Load = NewSet(FVector(0, -90000, 0));
        for (int32 Log_ = 0; Log_ < 5; ++Log_) { Load->Add(EShape::Cylinder, FVector((Log_ % 3) * 13.0 - 13.0, 0, 7.0 + 12.0 * (Log_ / 3)), FVector(13, 13, 52), Log_ % 2 ? DarkWood : Wood, FRotator(0, 0, 90)); }
        Things.Add(Id, Load);
    }

    // ---- Nell's notes, and her ledger ----
    MakeThing(TEXT("C3Ledger"), FVector(0, -90000, 0), 0.0f, EShape::Cube, FVector(44, 30, 5), Paper, TEXT("SM_LedgerOpen"));
    for (const TCHAR* Id : { TEXT("C3Note1"), TEXT("C3Note2"), TEXT("C3Note3") })
    {
        ATNWKGreyboxSet* Note = NewSet(FVector(0, -90000, 0));
        Note->Add(EShape::Cube, FVector(0, 0, 0.4), FVector(21, 28, 0.8), Paper);
        for (int32 Row = 0; Row < 5; ++Row) { Note->Add(EShape::Cube, FVector(Row == 4 ? -3.0 : 0.0, 9.0 - 4.4 * Row, 0.9), FVector(Row == 4 ? 9 : 15, 0.7, 0.2), Iron); }
        Things.Add(Id, Note);
    }

    // ---- The ring of chairs, the masks on their pegs ----
    for (int32 Seat = 0; Seat < UE_ARRAY_COUNT(C3Seats); ++Seat)
    {
        MakeThing(FName(*FString::Printf(TEXT("C3Chair%d"), Seat)), FVector(0, -90000, 0), 0.0f, EShape::Cube, FVector(44, 44, 46), Wood, TEXT("SM_ChairPlain"));
    }
    {
        ATNWKGreyboxSet* Masks = NewSet(C3Pegs, C3PegYaw);
        for (int32 Each = 0; Each < 5; ++Each)
        {
            Masks->Add(EShape::Cube, FVector(-44 + 22 * Each, 3, -14 - 2 * (Each % 2)), FVector(17, 4, 30), Cloth * (0.75f + 0.09f * Each), FRotator(0, 0, 3 - 2 * (Each % 3)));
            for (const double Eye : { -3.6, 3.6 }) { Masks->Add(EShape::Cube, FVector(-44 + 22 * Each + Eye, 5.4, -9 - 2 * (Each % 2)), FVector(3.6, 1, 2.2), Iron); }
        }
        Things.Add(TEXT("C3Masks"), Masks);
        ATNWKGreyboxSet* Rail = NewSet(C3Pegs, C3PegYaw);
        Rail->Add(EShape::Cube, FVector(0, 0, 0), FVector(120, 3, 9), DarkWood);
        for (int32 Each = 0; Each < 5; ++Each) { Rail->Add(EShape::Cube, FVector(-44 + 22 * Each, 4, 1), FVector(3, 8, 3), Wood); }
        Things.Add(TEXT("C3PegRail"), Rail);
    }

    // ---- What the Haddons own ----
    {
        ATNWKGreyboxSet* Bed = NewSet(FVector(0, -90000, 0));
        for (const double End : { -82.0, 82.0 })
        {
            Bed->Add(EShape::Cube, FVector(End, 0, 46), FVector(6, 10, 92), Iron);
            Bed->Add(EShape::Cube, FVector(End * 0.9, 0, 88), FVector(12, 6, 5), Iron);
        }
        for (const double High : { 22.0, 52.0, 82.0 }) { Bed->Add(EShape::Cube, FVector(0, 0, High), FVector(160, 5, 6), Iron); }
        Bed->Cover(0, TEXT("SM_Bedstead"));
        Things.Add(TEXT("C3Bedstead"), Bed);
    }
    MakeThing(TEXT("C3Rocker"), FVector(0, -90000, 0), 0.0f, EShape::Cube, FVector(45, 45, 80), Wood, TEXT("SM_ChairPlain"));
    MakeThing(TEXT("C3Trunk"), FVector(0, -90000, 0), 0.0f, EShape::Cube, FVector(80, 45, 50), DarkWood, TEXT("SM_Trunk"));
    MakeThing(TEXT("C3Crate"), FVector(0, -90000, 0), 0.0f, EShape::Cube, FVector(62, 47, 41), PaleWood, TEXT("SM_Crate"));
    {
        ATNWKGreyboxSet* Jar = NewSet(FVector(0, -90000, 0)); // On a barrel's head, at the height of a hand.
        Jar->Add(EShape::Cylinder, FVector(0, 0, 42), FVector(56, 56, 84), DarkWood, FRotator::ZeroRotator, true);
        Jar->Cover(0, TEXT("SM_Barrel"));
        const int32 From = Jar->Mark();
        Jar->Add(EShape::Cylinder, FVector(0, 0, 97), FVector(17, 17, 26), Cloth * 1.2f);
        Jar->Add(EShape::Cylinder, FVector(0, 0, 111), FVector(13, 13, 3), Iron);
        Jar->Cover(From, TEXT("SM_FundJar"), FVector(0, 0, 84));
        Things.Add(TEXT("C3Jar"), Jar);
        ATNWKGreyboxSet* Sling = NewSet(FVector(0, -90000, 0));
        Sling->Add(EShape::Cube, FVector(0, 0, 0), FVector(15, 27, 14), Paper);
        Sling->Add(EShape::Cube, FVector(-5, -7, 17), FVector(4, 4, 30), Paper, FRotator(-22, 0, 18));
        Things.Add(TEXT("C3Sling"), Sling);
    }

    // ---- The west road ----
    MakeGround(TEXT("C3WestRoad"), C3West, C3WestLong, 61);
    {
        // A tumble of rock on the right of the road, big enough to hide a man.
        ATNWKGreyboxSet* Rocks = NewSet(C3West + FVector(0, C3AmbushY, 0));
        Rocks->SetFixed();
        const struct { FVector At; FVector Size; float Yaw; } Stones[] = {
            { FVector(820, 760, 0), FVector(230, 170, 210), 12 }, { FVector(1040, 1500, 0), FVector(260, 180, 230), -24 }, { FVector(760, 2150, 0), FVector(230, 180, 205), 35 },
            { FVector(1500, 1050, 0), FVector(330, 260, 320), 60 }, { FVector(1640, 1900, 0), FVector(360, 280, 380), 5 }, { FVector(-620, 520, 0), FVector(210, 150, 115), 80 } };
        int32 Kind = 0;
        for (const auto& Stone : Stones)
        {
            const TCHAR* const Names[] = { TEXT("SM_RockA"), TEXT("SM_RockB"), TEXT("SM_RockC") };
            const int32 From = Rocks->Mark();
            Rocks->Add(EShape::Cube, Stone.At + FVector(0, 0, Stone.Size.Z * 0.42), Stone.Size * FVector(0.85, 0.85, 0.95), Rock, FRotator(0, Stone.Yaw, 0), true);
            const TCHAR* const Name = Names[Kind++ % 3];
            FVector Scale = FVector::OneVector;
            if (const UStaticMesh* Shape = TNWKArt::Mesh(Name))
            {
                const FVector Made = Shape->GetBoundingBox().GetSize();
                Scale = Stone.Size * FVector(1.12, 1.12, 1.15) / FVector(FMath::Max(1.0, Made.X), FMath::Max(1.0, Made.Y), FMath::Max(1.0, Made.Z));
            }
            Rocks->Cover(From, Name, Stone.At - FVector(0, 0, Stone.Size.Z * 0.06), FRotator(0, Stone.Yaw, 0), Scale);
        }
        Things.Add(TEXT("C3AmbushRocks"), Rocks);
        ATNWKGreyboxFire* Burning = GetWorld()->SpawnActor<ATNWKGreyboxFire>(C3West + FVector(330, C3AmbushY - 260, -20), FRotator::ZeroRotator);
        Burning->Build(); // Its ring of stones is under the road: only the flames show, out of the crate.
        Burning->Tags.Add(TEXT("C3Burning"));
        Burning->SetActorHiddenInGame(true);
        Burning->SetActorEnableCollision(false);
    }

    // ---- Lark Siding: a flag stop, a mill, and flat ground ----
    {
        ATNWKGreyboxSet* Lark = NewSet(C3LarkAt);
        Lark->SetFixed();
        for (int32 Piece = -5; Piece <= 5; ++Piece)
        {
            const int32 From = Lark->Mark();
            for (const double Side : { -75.0, 75.0 }) { Lark->Add(EShape::Cube, FVector(Piece * 1000.0, 2250 + Side, 12), FVector(1000, 9, 14), Iron); }
            Lark->Cover(From, TEXT("SM_Track"), FVector(Piece * 1000.0, 2250, 0));
        }
        Dressed_(*Lark, TEXT("SM_Platform"), EShape::Cube, FVector(760, 1890, 0), 0.0f, FVector(900, 360, 20), PaleWood, true, FVector(0.6, 0.45, 1.0));
        Dressed_(*Lark, TEXT("SM_WaterTank"), EShape::Cylinder, FVector(-720, 1900, 0), 0.0f, FVector(300, 300, 540), DarkWood, true);
        Dressed_(*Lark, TEXT("SM_LarkHall"), EShape::Cube, FVector(1500, 560, 0), -90.0f, FVector(800, 600, 460), PaleWood, true);
        Dressed_(*Lark, TEXT("SM_LarkHouse"), EShape::Cube, FVector(-1150, -140, 0), 90.0f, FVector(560, 460, 360), Cloth * 0.8f, true);
        Dressed_(*Lark, TEXT("SM_LarkHouse"), EShape::Cube, FVector(-1220, 760, 0), 90.0f, FVector(560, 460, 360), Wood, true);
        Dressed_(*Lark, TEXT("SM_LarkHouse"), EShape::Cube, FVector(1330, -560, 0), -90.0f, FVector(560, 460, 360), PaleWood, true);
        // The mill, back from the road, with what it lives on.
        if (!Dressed_(*Lark, TEXT("SM_Sawmill"), EShape::Cube, FVector(-2500, 900, 0), 60.0f, FVector(1000, 560, 380), Wood, true))
        {
            Dressed_(*Lark, TEXT("SM_Bunkhouse"), EShape::Cube, FVector(-2500, 900, 0), 60.0f, FVector(1000, 560, 380), Wood, true);
        }
        for (int32 Heap = 0; Heap < 4; ++Heap) { Dressed_(*Lark, Heap % 2 ? TEXT("SM_WoodStack") : TEXT("SM_LogPile"), EShape::Cube, FVector(-1850 + 60 * (Heap % 2), 240 + 330 * Heap, 0), 80.0f + 9 * Heap, FVector(195, 80, 70), PaleWood, true, FVector(1.4)); }
        Dressed_(*Lark, TEXT("SM_HitchingRail"), EShape::Cube, FVector(1130, 560, 0), 90.0f, FVector(284, 14, 112), DarkWood, true);
        Dressed_(*Lark, TEXT("SM_Trough"), EShape::Cube, FVector(1120, 60, 0), 90.0f, FVector(300, 90, 56), Wood, true);
        Dressed_(*Lark, TEXT("SM_Barrel"), EShape::Cylinder, FVector(1100, 1880, 20), 0.0f, FVector(56, 56, 84), DarkWood, true);
        Dressed_(*Lark, TEXT("SM_Crate"), EShape::Cube, FVector(1010, 1960, 20), 20.0f, FVector(62, 47, 41), Wood, true);
        // The name, where the train can read it and where the road can.
        Dressed_(*Lark, TEXT("SM_SignPost"), EShape::Cylinder, FVector(330, -900, 0), 0.0f, FVector(14, 14, 245), DarkWood, true);
        Lark->Add(EShape::Cube, FVector(330, -900, 214), FVector(230, 5, 32), PaleWood);
        for (const double Face : { -1.0, 1.0 }) { C3Words(*Lark, LOCTEXT("LarkSign", "LARK SIDING"), FVector(330, -900 + Face * 4.0, 214), FRotator(0, Face * 90.0, 0), 25.0f, FColor(30, 22, 16)); }
        // Lamps in the street and in the windows that have somebody home.
        for (const FVector& Post : { FVector(420, -260, 0), FVector(-420, 420, 0), FVector(420, 1180, 0), FVector(-300, 1900, 0) })
        {
            Dressed_(*Lark, TEXT("SM_LampPost"), EShape::Cylinder, Post, Post.X > 0 ? 180.0f : 0.0f, FVector(11, 11, 236), DarkWood, true);
            const FVector Hung = Post + FVector(Post.X > 0 ? -32 : 32, 0, 204);
            const int32 From = Lark->Mark();
            UStaticMeshComponent* Glass = Lark->Add(EShape::Cylinder, Hung, FVector(13, 13, 19), Paper);
            Glass->SetMaterial(0, GlowMaterial(FLinearColor(1.0f, 0.86f, 0.62f), 1.0f));
            Glass->SetCastShadow(false);
            TNWKArt::Place(*Lark, Lark->GetRootComponent(), TEXT("SM_Lantern"), Hung);
            if (UStaticMeshComponent* Lit = Lark->Cover(From, TEXT("SM_LanternGlass"), Hung))
            {
                Lit->SetMaterial(0, GlowMaterial(FLinearColor(1.0f, 0.86f, 0.62f), 1.0f));
                Lit->SetCastShadow(false);
            }
            UPointLightComponent* Shine = NewObject<UPointLightComponent>(Lark);
            Shine->SetMobility(EComponentMobility::Movable);
            Shine->SetupAttachment(Lark->GetRootComponent());
            Shine->SetRelativeLocation(Hung - FVector(0, 0, 16));
            Shine->SetIntensityUnits(ELightUnits::Lumens);
            Shine->SetIntensity(16.0f);
            Shine->SetLightColor(FLinearColor(1.0f, 0.88f, 0.70f));
            Shine->SetAttenuationRadius(1300.0f);
            Shine->SetSourceRadius(10.0f);
            Shine->SetCastShadows(false);
            Shine->RegisterComponent();
        }
        Things.Add(TEXT("C3Lark"), Lark);

        // The Haddons' ground: twine round it, two stakes in, two to drive.
        ATNWKGreyboxSet* Lot = NewSet(C3Lot);
        for (const double Side : { -1.0, 1.0 })
        {
            Lot->Add(EShape::Cube, FVector(0, Side * 230, 22), FVector(560, 1.6, 1.6), Paper);
            Lot->Add(EShape::Cube, FVector(Side * 280, 0, 22), FVector(1.6, 460, 1.6), Paper);
            Lot->Add(EShape::Cube, FVector(-280, Side * 230, 20), FVector(7, 7, 52), PaleWood);
        }
        Things.Add(TEXT("C3Lot"), Lot);
        for (const TCHAR* Id : { TEXT("C3Stake1"), TEXT("C3Stake2") })
        {
            MakeThing(Id, FVector(0, -90000, 0), 0.0f, EShape::Cube, FVector(8, 8, 62), PaleWood, nullptr);
        }
    }

    // ---- Two lawyers, two rooms ----
    MakeRoom(TEXT("C3Tanner"), C3TannerRoom, FVector(628, 520, 290), TEXT("SM_PikeRoom"));
    {
        ATNWKGreyboxSet* Desk = NewSet(C3TannerRoom);
        Desk->SetFixed();
        Dressed_(*Desk, TEXT("SM_SheriffDesk"), EShape::Cube, FVector(0, 95, 0), 0.0f, FVector(160, 78, 76), DarkWood, true);
        Dressed_(*Desk, TEXT("SM_ChairPlain"), EShape::Cube, FVector(0, 178, 0), 0.0f, FVector(42, 42, 46), Wood, false);
        Dressed_(*Desk, TEXT("SM_ChairPlain"), EShape::Cube, FVector(10, -42, 0), 180.0f, FVector(42, 42, 46), Wood, false);
        Dressed_(*Desk, TEXT("SM_RecordBox"), EShape::Cube, FVector(-215, 196, 0), 8.0f, FVector(45, 35, 30), Cloth, false);
        Dressed_(*Desk, TEXT("SM_RecordBox"), EShape::Cube, FVector(-212, 198, 30), -5.0f, FVector(45, 35, 30), Cloth * 0.8f, false);
        Things.Add(TEXT("C3TannerDesk"), Desk);
    }
    const auto Page = [this](FName Id, const FVector& Size)
    {
        ATNWKGreyboxSet* Sheet_ = NewSet(FVector(0, -90000, 0));
        Sheet_->Add(EShape::Cube, FVector(0, 0, Size.Z * 0.5), Size, Paper);
        Things.Add(Id, Sheet_);
        return Sheet_;
    };
    const FColor Ink(26, 22, 20);
    for (const TCHAR* Id : { TEXT("C3PileOrder"), TEXT("C3PileAct") }) { MakeThing(Id, FVector(0, -90000, 0), 0.0f, EShape::Cube, FVector(24, 33, 6), Paper, TEXT("SM_PaperBundle")); }
    {
        ATNWKGreyboxSet* Hers_ = Page(TEXT("C3HerPage"), FVector(30, 40, 0.6));
        C3Words(*Hers_, LOCTEXT("Ada", "ADA DUARTE"), FVector(0, 13, 0.9), C3Flat, 4.6f, Ink);
        ATNWKGreyboxSet* His = Page(TEXT("C3HisPage"), FVector(26, 34, 0.6));
        C3Words(*His, LOCTEXT("Statement", "Statement of A. Rook"), FVector(0, 12, 0.9), C3Flat, 2.3f, Ink);
        for (ATNWKGreyboxSet* Each : { Hers_, His })
        {
            for (int32 Row = 0; Row < 7; ++Row) { Each->Add(EShape::Cube, FVector(Row == 6 ? -4.0 : 0.0, 6.0 - 3.2 * Row, 0.7), FVector(Row == 6 ? 12 : 20, 0.6, 0.2), Rock); }
        }
        ATNWKGreyboxSet* Warning = Page(TEXT("C3Warning"), FVector(24, 32, 0.6));
        C3Words(*Warning, LOCTEXT("Penalty", "The penalty\nmay be death."), FVector(0, 5, 0.9), C3Flat, 3.0f, Ink);
        // The copy Nell pins by her type case.
        ATNWKGreyboxSet* Pinned = NewSet(FVector(72, 1487, 158));
        Pinned->Add(EShape::Cube, FVector::ZeroVector, FVector(30, 0.8, 40), Paper);
        C3Words(*Pinned, LOCTEXT("Ada", "ADA DUARTE"), FVector(0, -0.8, 13), FRotator(0, -90, 0), 4.6f, Ink);
        for (int32 Row = 0; Row < 7; ++Row) { Pinned->Add(EShape::Cube, FVector(Row == 6 ? -4.0 : 0.0, -0.5, 6.0 - 3.2 * Row), FVector(Row == 6 ? 12 : 20, 0.2, 0.6), Rock); }
        Things.Add(TEXT("C3Pinned"), Pinned);
    }

    // ---- Glass, a shelf, a table for an office ----
    for (int32 Window = 0; Window < 2; ++Window)
    {
        ATNWKGreyboxSet* Sash = NewSet(FVector(0, -90000, 0));
        for (const double Side : { -46.0, 46.0 })
        {
            Sash->Add(EShape::Cube, FVector(Side, 0, 50), FVector(8, 5, 100), PaleWood);
            Sash->Add(EShape::Cube, FVector(0, 0, 50 + Side), FVector(100, 5, 8), PaleWood);
        }
        Sash->Add(EShape::Cube, FVector(0, 0, 50), FVector(4, 4, 92), PaleWood);
        Sash->Add(EShape::Cube, FVector(0, 0, 50), FVector(92, 4, 4), PaleWood);
        Sash->Cover(0, TEXT("SM_WindowSash"));
        Things.Add(FName(*FString::Printf(TEXT("C3Sash%d"), Window)), Sash);
        ATNWKGreyboxSet* Old = NewSet(FVector(0, -90000, 0));
        Old->Add(EShape::Cube, FVector(0, 0, 58), FVector(112, 6, 112), Wood);
        Old->Cover(0, TEXT("SM_WindowBoards"), FVector(0, 0, 58));
        Things.Add(FName(*FString::Printf(TEXT("C3OldBoards%d"), Window)), Old);
    }
    {
        ATNWKGreyboxSet* Shelf = NewSet(FVector(383, 1200, 152), -90.0f);
        Shelf->Add(EShape::Cube, FVector(0, -12, -2), FVector(100, 24, 4), Wood);
        for (int32 Book = 0; Book < 7; ++Book) { Shelf->Add(EShape::Cube, FVector(-38 + 9 * Book, -12, 11), FVector(6, 17, 22 - 3 * (Book % 3)), Book % 2 ? DarkWood : Cloth); }
        Shelf->Cover(0, TEXT("SM_Shelf"));
        Things.Add(TEXT("C3Shelf"), Shelf);
        ATNWKGreyboxSet* List = Page(TEXT("C3List"), FVector(24, 32, 0.6));
        C3Words(*List, LOCTEXT("Coop", "MERCY\nCOOPERATIVE?"), FVector(0, 9, 0.9), C3Flat, 3.0f, Ink);
        for (int32 Row = 0; Row < 6; ++Row) { List->Add(EShape::Cube, FVector(0, 1.0 - 2.8 * Row, 0.7), FVector(18, 0.6, 0.2), Rock); }

        ATNWKGreyboxSet* Office = MakeThing(TEXT("OfficeTable"), FVector(0, -90000, 0), 0.0f, EShape::Cube, FVector(120, 65, 6), PaleWood, nullptr);
        Office->GetRootComponent()->GetChildComponent(0)->SetRelativeLocation(FVector(0, 0, 73));
        for (const double X : { -53.0, 53.0 }) { for (const double Y : { -26.0, 26.0 }) { Office->Add(EShape::Cube, FVector(X, Y, 35), FVector(6, 6, 70), Wood); } }
        Office->Cover(0, TEXT("SM_OfficeTable"));
        ATNWKGreyboxSet* Pencil = NewSet(FVector(0, -90000, 0)); // Its own thing: the words come when they are written.
        C3Words(*Pencil, LOCTEXT("MeasureFirst", "Measure the doorway first"), FVector(0, 0, 0), FRotator(-90, -90, 0), 6.2f, FColor(48, 46, 46));
        Things.Add(TEXT("C3Pencil"), Pencil);
        Pencil->AttachToActor(Office, FAttachmentTransformRules::KeepRelativeTransform);
        Pencil->SetActorRelativeLocation(FVector(0, 0, 69));
        Pencil->SetActorRelativeRotation(FRotator::ZeroRotator);
    }

    // ---- Rosa's way out: packed, covered, and left where anybody can see it ----
    {
        ATNWKGreyboxSet* Ready = NewSet(C3Escape, 12.0f);
        int32 From = Ready->Mark();
        Ready->Add(EShape::Cube, FVector(0, 0, 80), FVector(280, 120, 60), DarkWood);
        Ready->Cover(From, TEXT("SM_WagonBody"));
        for (const double X : { -95.0, 95.0 })
        {
            for (const double Y : { -74.0, 74.0 })
            {
                From = Ready->Mark();
                Ready->Add(EShape::Cylinder, FVector(X, Y, 52), FVector(104, 104, 8), DarkWood, FRotator(0, 0, 90));
                Ready->Cover(From, TEXT("SM_Wheel"), FVector(X, Y, 52), FRotator(0, Y > 0 ? 0 : 180, 0));
            }
        }
        From = Ready->Mark();
        Ready->Add(EShape::Cylinder, FVector(-42, 0, 122), FVector(116, 122, 186), Cloth * 1.15f, FRotator(90, 0, 0));
        for (const double Rope : { -105.0, -42.0, 21.0 }) { Ready->Add(EShape::Cylinder, FVector(Rope, 0, 122), FVector(119, 125, 3), DarkWood, FRotator(90, 0, 0)); }
        Ready->Cover(From, TEXT("SM_WagonCanvas"));
        TNWKSolid::Box(Ready->GetRootComponent(), FVector(0, 0, 95), FVector(300, 150, 190));
        Things.Add(TEXT("EscapeWagon"), Ready);
        MakeThing(TEXT("C3CashTin"), FVector(0, -90000, 0), 0.0f, EShape::Cube, FVector(30, 20, 14), Iron, TEXT("SM_CashBox"));
    }

    // ---- Mercy's slate, by the reading-room door from the day there is somewhere else to go ----
    {
        ATNWKGreyboxSet* Slate = NewSet(FVector(178, 884, 148));
        Slate->Add(EShape::Cube, FVector::ZeroVector, FVector(84, 4, 62), DarkWood);
        Slate->Add(EShape::Cube, FVector(0, -1.6, 0), FVector(76, 2, 54), FLinearColor(0.035f, 0.045f, 0.045f));
        C3Words(*Slate, LOCTEXT("Slate", "LARK SIDING\nroom for all\nwest road open"), FVector(0, -3.2, 0), FRotator(0, -90, 0), 10.5f, FColor(205, 205, 196));
        Things.Add(TEXT("MercySlate"), Slate);
    }
    DressC3();
}

void ATNWKOpeningDirector::DressC3()
{
    if (!Things.Contains(TEXT("MercySlate"))) { return; }
    // Her horse is her own: another coat than Amos's.
    if (Horse)
    {
        const bool bHers = Lead == FName(TEXT("nell"));
        TInlineComponentArray<UTNWKGreyboxFigure*> Coats(Horse);
        for (UTNWKGreyboxFigure* Coat : Coats)
        {
            if (Coat->GetAttachParent() == Horse->GetBodyPivot()) { Coat->SetVisibility((Coat->GetFName() == FName(TEXT("NellsHorse"))) == bHers, true); }
        }
    }
    static const TCHAR* const Loose[] = { TEXT("C3RosaHorse"), TEXT("C3Wood"), TEXT("C3Wood2"), TEXT("C3Ledger"), TEXT("C3Note1"), TEXT("C3Note2"), TEXT("C3Note3"),
        TEXT("C3Chair0"), TEXT("C3Chair1"), TEXT("C3Chair2"), TEXT("C3Chair3"), TEXT("C3Chair4"), TEXT("C3Chair5"), TEXT("C3Bedstead"), TEXT("C3Rocker"), TEXT("C3Trunk"), TEXT("C3Crate"),
        TEXT("C3Jar"), TEXT("C3Sling"), TEXT("C3Stake1"), TEXT("C3Stake2"), TEXT("C3PileOrder"), TEXT("C3PileAct"), TEXT("C3HerPage"), TEXT("C3HisPage"), TEXT("C3Warning"),
        TEXT("C3Sash0"), TEXT("C3Sash1"), TEXT("C3OldBoards0"), TEXT("C3OldBoards1"), TEXT("C3List"), TEXT("OfficeTable"), TEXT("C3CashTin"), TEXT("C3Masks") };
    for (const TCHAR* Id : Loose)
    {
        Thing(Id)->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
        ShowThing(Id, false);
    }
    ShowThing(TEXT("C3Pencil"), false);
    for (TActorIterator<ATNWKGreyboxFire> It(GetWorld()); It; ++It)
    {
        if (!It->ActorHasTag(TEXT("C3Burning"))) { continue; }
        It->SetLit(false);
        It->SetActorHiddenInGame(true);
    }
    // Strawberry's street (C2_04) was put on the same ground as the west road: one of them is there at a time.
    {
        static const FName Aside(TEXT("C3Aside"));
        const bool bStrawberry = RunningMission == FName(TEXT("C2_04"));
        TSet<const AActor*> Ours;
        for (const TPair<FName, TObjectPtr<ATNWKGreyboxSet>>& Each : Things) { if (Each.Key.ToString().StartsWith(TEXT("C3"))) { Ours.Add(Each.Value); } }
        const auto Yield = [bStrawberry, &Ours](AActor* One)
        {
            const FVector Off = One->GetActorLocation() - C3West;
            if (Ours.Contains(One) || FMath::Abs(Off.X) > 2500.0 || Off.Y < -500.0 || Off.Y > 7000.0) { return; }
            if (!bStrawberry && !One->IsHidden()) { One->Tags.AddUnique(Aside); }
            else if (!bStrawberry || !One->ActorHasTag(Aside)) { return; }
            else { One->Tags.Remove(Aside); }
            One->SetActorHiddenInGame(!bStrawberry);
            One->SetActorEnableCollision(bStrawberry);
        };
        for (TActorIterator<ATNWKGreyboxSet> It(GetWorld()); It; ++It) { Yield(*It); }
        for (const TPair<FName, TObjectPtr<ATNWKGreyboxWagon>>& Each : Wagons) { Yield(Each.Value); }
        for (const TCHAR* Id : { TEXT("C3WestRoad"), TEXT("C3AmbushRocks"), TEXT("C3Lark"), TEXT("C3Lot") }) { ShowThing(Id, !bStrawberry); }
    }
    // What the story leaves standing.
    const bool bGlass = IsDone(TEXT("C3_05"));
    const bool bGone = IsDone(TEXT("C5_02")); // Mercy is empty.
    ShowThing(TEXT("C3PegRail"), IsDone(TEXT("C1_01")));
    ShowThing(TEXT("C3Masks"), IsDone(TEXT("C1_01")) && !IsDone(TEXT("C3_02")));
    PlaceThing(TEXT("C3Masks"), C3Pegs, C3PegYaw);
    if (!IsDone(TEXT("C1_01")) || IsDone(TEXT("C3_02"))) { ShowThing(TEXT("C3Masks"), false); }
    ShowThing(TEXT("MercySlate"), IsDone(TEXT("C3_03")) && !bGone);
    ShowThing(TEXT("C3Pinned"), IsDone(TEXT("C3_04")) && !bGone);
    ShowThing(TEXT("C3Shelf"), bGlass);
    ShowThing(TEXT("EscapeWagon"), bGlass && !IsDone(TEXT("C5_05")));
    for (int32 Window = 0; Window < 2; ++Window)
    {
        C3Boards(*GetWorld(), Window, !bGlass);
        if (bGlass) { PlaceThing(FName(*FString::Printf(TEXT("C3Sash%d"), Window)), C3Windows[Window], 90.0f); }
    }
    if (bGlass)
    {
        PlaceThing(TEXT("OfficeTable"), C3Office);
        ShowThing(TEXT("C3Pencil"), true);
    }
}

// ---------------------------------------------------------------------------------------------------------------
// C3_01 Her Own Horse. The player is Nell.

void ATNWKOpeningDirector::BuildC3_01(FName Stage)
{
    const FC3Road& Road = C3SouthRoad();
    ATNWKGreyboxPerson* Rosa = Person(TEXT("rosa"));
    ATNWKGreyboxPerson* Tomas = Person(TEXT("tomas"));
    const FVector Porch = C3Home(150, -335) + FVector(0, 0, 22);
    // People walk level; the valley doesn't.
    const auto Grounded = [](std::initializer_list<ATNWKGreyboxPerson*> Who)
    {
        for (ATNWKGreyboxPerson* Each : Who)
        {
            const FVector Here = Each->GetActorLocation();
            if (Each->IsHidden() || Each->IsSeated() || Here.Y < -80000.0) { continue; }
            FVector Feet = C3On(FVector2D(Here));
            const FVector Off = FRotator(0, -C3HomeYaw, 0).RotateVector(FVector(FVector2D(Here) - C3HomeAt, 0));
            if (FMath::Abs(Off.X) < 280.0 && Off.Y > -425.0 && Off.Y < -240.0) { Feet.Z = C3Home(0, -335).Z + 22.0; } // Up on his porch.
            Each->SetActorLocation(Feet);
        }
    };
    const auto AtHome = [this, Tomas]()
    {
        ShowPerson(TEXT("tomas"), C3Home(440, -560), C3HomeOut);
        PlaceThing(TEXT("C3Wood"), C3Home(560, -640) + FVector(0, 0, 66), C3HomeYaw);
        PlaceThing(TEXT("C3Wood2"), C3Home(500, -640) + FVector(0, 0, 66), C3HomeYaw + 8.0f);
    };

    if (Stage == TEXT("ride"))
    {
        StageMercy(true, true);
        SetTime(10, 20);
        const double From = Road.Along(FVector2D(-9300, -4600));
        const float Yaw = static_cast<float>(FVector(Road.Way(From), 0).Rotation().Yaw);
        PlaceHorse(C3On(Road.At(From, -80)), Yaw);
        PlacePlayer(C3On(Road.At(From - 170, -270)), Yaw + 25.0f);
        ShowPerson(TEXT("rosa"), C3On(Road.At(From + 110, 150)), Yaw)->SetOnHorse(true);
        AtHome();
        const double RaceFrom = Road.Along(FVector2D(-28000, -14500));
        const double GateAt = Road.Along(C3Gate);

        Add(MountUp(LOCTEXT("NellMounts", "You are Nell today. Mount up: this horse is your own")));
        Add(Do([this, Rosa, Grounded, &Road]()
        {
            Escort = [this, Rosa, Grounded, &Road](float)
            {
                // Beside her, knee to knee over the bridge, wherever she rides.
                const double Far = Road.Along(FVector2D(PlayerLocation())) + 40.0;
                const double Bridge = FMath::Abs(Far - Road.Along(FTNWKValleyShape::Bridge()));
                const FVector Want = C3On(Road.At(Far, FMath::GetMappedRangeValueClamped(FVector2D(1700.0, 2700.0), FVector2D(95.0, 190.0), Bridge)));
                const double Away = FVector::Dist2D(Want, Rosa->GetActorLocation());
                if (Away > 90.0) { Rosa->WalkTo(Want, static_cast<float>(FMath::Clamp(Away * 1.3, 170.0, 1300.0))); }
                Grounded({ Rosa });
            };
            Talk({ TEXT("c3_01_rosa_0010"), TEXT("c3_01_nell_0010"), TEXT("c3_01_rosa_0020"), TEXT("c3_01_nell_0020"), TEXT("c3_01_rosa_0030"), TEXT("c3_01_nell_0030"), TEXT("c3_01_rosa_0040"), TEXT("c3_01_nell_0040") });
        }));
        const double Bridge = Road.Along(FTNWKValleyShape::Bridge());
        Add(RideTo(LOCTEXT("RideSouth", "Ride south with Rosa, over the bridge"), C3On(Road.At(Bridge + 1900.0, 0)), 460.0f, {}));
        Add(RideTo(LOCTEXT("RideOn", "Ride on down the south road with Rosa"), C3On(Road.At(RaceFrom, 0)), 620.0f, {}));
        Add(Until(FText(), [this](float) { return !IsTalking(LatestTalk); }));
        Add(Say({ TEXT("c3_01_nell_0050"), TEXT("c3_01_rosa_0050"), TEXT("c3_01_nell_0060") }));
        const TSharedRef<int32> First = MakeShared<int32>(0); // 1 Nell, 2 Rosa.
        Add(Do([this, Rosa, Grounded, &Road, First, GateAt]()
        {
            Rosa->StandStill();
            Rosa->LookAt(nullptr);
            const TSharedRef<double> Far = MakeShared<double>(Road.Along(FVector2D(Rosa->GetActorLocation())));
            const TSharedRef<double> Pace = MakeShared<double>(200.0);
            Escort = [this, Rosa, Grounded, &Road, First, GateAt, Far, Pace](float DeltaSeconds)
            {
                // Her horse has a good canter and a short gallop: Nell's, ridden flat out, has the beating of it.
                const double Left = GateAt + 120.0 - *Far;
                const double Best = AutoOption == 0 ? 360.0 : 960.0;
                *Pace = FMath::FInterpConstantTo(*Pace, FMath::Min(Best, FMath::Sqrt(FMath::Max(0.0, Left) * 900.0)), static_cast<double>(DeltaSeconds), 460.0);
                *Far += *Pace * DeltaSeconds;
                Rosa->SetActorLocationAndRotation(C3On(Road.At(*Far, 190.0)), FRotator(0, FVector(Road.Way(*Far), 0).Rotation().Yaw, 0));
                if (*First == 0) { *First = Road.Along(FVector2D(PlayerLocation())) > GateAt - 420.0 ? 1 : *Far > GateAt - 420.0 ? 2 : 0; }
            };
        }));
        Add(RideTo(LOCTEXT("Race", "Race Rosa to the gate"), C3On(C3Gate), 480.0f, {}));
        Add(Do([this, First]()
        {
            Add(Say(*First == 2 ? TArray<FName>({ TEXT("c3_01_rosa_0070"), TEXT("c3_01_nell_0080") }) : TArray<FName>({ TEXT("c3_01_rosa_0060"), TEXT("c3_01_nell_0070") })));
        }));
    }
    else if (Stage == TEXT("interview"))
    {
        if (CoverApi->IsCovered())
        {
            SetTime(10, 50);
            StageMercy(true, true);
            AtHome();
            PlaceHorse(C3On(C3Gate + FVector2D(150, 60)), -170.0f);
            PlacePlayer(C3Home(-60, -1000), C3HomeOut + 180.0f);
            ShowPerson(TEXT("rosa"), C3Home(-170, -900), C3HomeOut + 180.0f);
        }
        Add(Do([Grounded, Rosa, Tomas, this]() { Escort = [Grounded, Rosa, Tomas](float) { if (!Rosa->IsOnHorse()) { Grounded({ Rosa }); } Grounded({ Tomas }); }; }));
        Add(GetDown(LOCTEXT("DownGate", "Get down at the gate")));
        Add(Do([this, Rosa, Tomas]()
        {
            if (Rosa->IsOnHorse())
            {
                const FVector Here = Rosa->GetActorLocation();
                const float Yaw = static_cast<float>(Rosa->GetActorRotation().Yaw);
                Rosa->SetOnHorse(false);
                Rosa->Place(C3On(FVector2D(Here + FRotator(0, Yaw, 0).RotateVector(FVector(0, 90, 0)))), Yaw);
                PlaceThing(TEXT("C3RosaHorse"), Here, Yaw);
            }
            Rosa->WalkTo(C3Home(190, -720), 170.0f);
            Tomas->LookAt(Player());
        }));
        Add(UseOn(LOCTEXT("MeetTomas", "Tom\u00e1s Ortega lost his brother at Black Creek. Go and tell him who you are"), Tomas, FVector(0, 0, 100), LOCTEXT("MeetVerb", "Say who you are"), 240.0f, 125.0));
        Add(Say({ TEXT("c3_01_tomas_0010"), TEXT("c3_01_nell_0090"), TEXT("c3_01_tomas_0020"), TEXT("c3_01_nell_0100"), TEXT("c3_01_tomas_0030") }));
        const FText Carry = LOCTEXT("CarryWood", "He talks better working. Carry wood to the porch with him");
        Add(Do([this, Tomas]()
        {
            ATNWKGreyboxSet* His = Thing(TEXT("C3Wood2"));
            His->AttachToActor(Tomas, FAttachmentTransformRules::KeepWorldTransform);
            His->SetActorRelativeLocation(FVector(36, 0, 96));
            His->SetActorRelativeRotation(FRotator::ZeroRotator);
            Tomas->GetFigure()->SetPose(ETNWKGreyPose::Carry);
            Tomas->WalkTo(C3Home(-60, -350), 105.0f);
        }));
        Add(Use(Carry, C3Home(560, -640) + FVector(0, 0, 60), LOCTEXT("Armful", "Take an armful"), 0.0f, 210.0f));
        Add(TakeUp(Thing(TEXT("C3Wood")), FVector(38, 0, 4)));
        Add(Use(Carry, Porch + FVector(0, 0, 40), LOCTEXT("SetWood", "Set it down"), 0.0f, 190.0f));
        Add(PutDown(Thing(TEXT("C3Wood")), nullptr, C3Home(130, -285) + FVector(0, 0, 22), C3HomeYaw + 6.0f));
        Add(Until(FText(), [Tomas, Waited = MakeShared<float>(0.0f)](float DeltaSeconds) { return !Tomas->IsWalking() || (*Waited += DeltaSeconds) > 10.0f; }));
        Add(PutDown(Thing(TEXT("C3Wood2")), nullptr, C3Home(60, -280) + FVector(0, 0, 22), C3HomeYaw - 5.0f));
        Add(Do([this, Rosa, Tomas]()
        {
            Tomas->Sit(C3Home(-60, -415), C3HomeOut, 30.0f);
            Tomas->LookAt(Player());
            Rosa->WalkTo(C3Home(-230, -560), 140.0f);
        }));
        Add(GoTo(LOCTEXT("HearTomas", "Hear what he has to say"), C3Home(-10, -600), 150.0f));
        Add(TurnToPerson(TEXT("tomas")));
        Add(Say({ TEXT("c3_01_tomas_0040"), TEXT("c3_01_nell_0110") }));
        FTNWKOpeningTarget Give;
        Give.On = Tomas;
        Give.Location = FVector(20, 0, 100);
        Give.Verb = LOCTEXT("GiveLedger", "Hand him your ledger and the pencil");
        Give.HoldSeconds = 0.8f;
        Give.Range = 230.0f;
        Add(UseOneOf(LOCTEXT("TheNames", "Have him write the names himself"), { Give }, nullptr));
        Add(Do([this]()
        {
            Sound->PlayFlat(ETNWKSynthSound::Paper, 0.4f);
            PlaceThing(TEXT("C3Ledger"), C3Home(-60, -447) + FVector(0, 0, 47), C3HomeYaw + 180.0f);
            Caption(LOCTEXT("Writes", "[He writes two names in her ledger. He goes over one letter twice.]"), 4.0f);
        }));
        Add(Wait(4.0f));
        Add(Say({ TEXT("c3_01_tomas_0050"), TEXT("c3_01_nell_0120"), TEXT("c3_01_tomas_0060") }));
        Add(Choose({ LOCTEXT("AskHeard", "Ask him what he heard"), LOCTEXT("AskCousin", "Ask where his cousin is") }, [this](int32 Option)
        {
            Add(Say(Option == 0 ? TArray<FName>({ TEXT("c3_01_nell_0130"), TEXT("c3_01_tomas_0070") }) : TArray<FName>({ TEXT("c3_01_nell_0140"), TEXT("c3_01_tomas_0080"), TEXT("c3_01_nell_0150") })));
            Add(Do([this]() { ShowThing(TEXT("C3Ledger"), false); }));
            Add(Say({ TEXT("c3_01_tomas_0090"), TEXT("c3_01_nell_0160"), TEXT("c3_01_tomas_0100") }));
            Add(Wait(0.8f));
        }));
    }
    else if (Stage == TEXT("decide"))
    {
        const FVector Foot(-198, 1128, 76);
        const FVector Ledger(-205, 1262, 76);
        const FVector Case = FTNWKOpeningPlaces::TypeCase;
        FTNWKCoverCard Card;
        Card.Kind = ETNWKCoverCardKind::Dated;
        Card.Title = LOCTEXT("NightTitle", "Mercy");
        Card.Line = LOCTEXT("NightLine", "That night. Nell decides what is ready to print");
        Add(Cover(Card, [this, Rosa, Foot, Ledger]()
        {
            Escort = nullptr;
            StageMercy(true, true);
            SetTime(20, 30);
            PlaceThing(TEXT("C3Chair0"), FVector(-306, 1190, 0), C3ChairYaw(0.0f));
            ShowPerson(TEXT("rosa"), FVector(-306, 1190, 0), 0.0f)->Sit(FVector(-306, 1190, 0), 0.0f);
            Rosa->LookAt(Player());
            PlaceThing(TEXT("C3Ledger"), Ledger, 90.0f);
            for (int32 Note = 0; Note < 3; ++Note) { PlaceThing(FName(*FString::Printf(TEXT("C3Note%d"), Note + 1)), Foot + FVector(4.0 * (Note % 2), 38.0 * Note, 0), 84.0f + 6.0f * Note); }
            PlacePlayer(FVector(-90, 1130, 0), 165.0f);
        }));
        const FText Sort = LOCTEXT("Sort", "Take each note to the type case to be printed, or put it in the ledger until somebody else says it");
        const FText Reads[] = {
            LOCTEXT("Note1", "[First note: his brother and his brother's wife were in the bunkhouse. He wrote their names himself.]"),
            LOCTEXT("Note2", "[Second note: company coats at the doors. He saw them himself, and so did Bertha Kells.]"),
            LOCTEXT("Note3", "[Third note: whose faces they were. His cousin told him.]") };
        const TSharedRef<TArray<bool>> Prints = MakeShared<TArray<bool>>();
        for (int32 Note = 0; Note < 3; ++Note)
        {
            const FName Id(*FString::Printf(TEXT("C3Note%d"), Note + 1));
            Add(Use(LOCTEXT("PickNote", "Go through what Tom\u00e1s Ortega told you"), Foot + FVector(0, 38.0 * Note, 12), LOCTEXT("PickNoteVerb", "Pick up the next note"), 0.0f, 150.0f));
            Add(Do([this, Line = Reads[Note]]()
            {
                Sound->PlayFlat(ETNWKSynthSound::Paper, 0.35f);
                Caption(Line, 7.0f);
            }));
            Add(TakeUp(Thing(Id), FVector(38, 4, 26)));
            FTNWKOpeningTarget Print;
            Print.Location = Case + FVector(0, -30, 112);
            Print.Verb = LOCTEXT("ToPrint", "Ready: set it in type");
            Print.Range = 140.0f;
            Print.ArrowAbove = 45.0;
            FTNWKOpeningTarget Keep;
            Keep.Location = Ledger + FVector(0, 0, 14);
            Keep.Verb = LOCTEXT("ToLedger", "Not yet: keep it in the ledger");
            Keep.Range = 140.0f;
            Keep.ArrowAbove = 45.0;
            Add(UseOneOf(Sort, { Print, Keep }, [this, Note, Id, Prints, Case, Ledger](int32 Option)
            {
                bCarrying = false;
                Prints->Add(Option == 0);
                PlaceThing(Id, Option == 0 ? Case + FVector(-24.0 + 24.0 * Note, -6, 109) : Ledger + FVector(0, -6.0 + 5.0 * Note, 5.2 + 0.9 * Note), Option == 0 ? 0.0f : 90.0f);
                Sound->PlayFlat(ETNWKSynthSound::Paper, 0.35f);
                if (Note < 2) { return; }
                // The last one is the cousin's. She takes it back out if she let it in: that is who she is.
                Add(TurnToPerson(TEXT("rosa")));
                if (Option == 0)
                {
                    Add(Say({ TEXT("c3_01_rosa_0080"), TEXT("c3_01_nell_0170") }));
                    Add(Use(LOCTEXT("TakeBack", "Take the cousin's story back out"), Case + FVector(20, -30, 112), LOCTEXT("TakeBackVerb", "Take it out"), 0.0f, 150.0f));
                    Add(Do([this, Id, Ledger]() { PlaceThing(Id, Ledger + FVector(0, 4, 8), 90.0f); }));
                }
                else { Add(Say({ TEXT("c3_01_rosa_0090"), TEXT("c3_01_nell_0180") })); }
                Add(TurnToPerson(TEXT("rosa")));
                Add(Say({ TEXT("c3_01_nell_0190"), TEXT("c3_01_rosa_0100"), TEXT("c3_01_nell_0200") }));
                Add(Do([this]()
                {
                    ATNWKGreyboxPerson* Reader = Person(TEXT("rosa"));
                    Reader->WalkTo(FVector(118, 1205, 0), 130.0f);
                }));
                Add(Use(LOCTEXT("PullProof", "Pull a proof of what is ready"), FTNWKOpeningPlaces::Press + FVector(0, -40, 110), LOCTEXT("PullProofVerb", "Pull the bar"), 1.4f, 150.0f));
                Add(Do([this, Prints]()
                {
                    Sound->PlayAt(ETNWKSynthSound::Paper, FTNWKOpeningPlaces::Press + FVector(0, 0, 110), 0.7f);
                    Sheet->SetActorHiddenInGame(false);
                    const bool bNames = (*Prints)[0], bCoats = (*Prints)[1];
                    Caption(bNames && bCoats ? LOCTEXT("ProofBoth", "[BLACK CREEK, 1891. Two more names, spelled by the man who knew them. Company men stood at the doors.]")
                        : bNames ? LOCTEXT("ProofNames", "[BLACK CREEK, 1891. Two more names, spelled by the man who knew them.]")
                        : bCoats ? LOCTEXT("ProofCoats", "[BLACK CREEK, 1891. Company men stood at the doors. Two people saw them.]")
                        : LOCTEXT("ProofAsk", "[BLACK CREEK, 1891. Were you there? Write to N. Duarte, Mercy.]"), 6.5f);
                }));
                Add(Wait(5.5f));
                Add(TurnToPerson(TEXT("rosa")));
                Add(Say({ TEXT("c3_01_rosa_0110"), TEXT("c3_01_nell_0210"), TEXT("c3_01_rosa_0120") }));
                Add(Wait(1.2f));
            }));
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------
// C3_02 The Vote

void ATNWKOpeningDirector::BuildC3_02(FName Stage)
{
    const auto ChairId = [](int32 Seat) { return FName(*FString::Printf(TEXT("C3Chair%d"), Seat)); };
    // Everybody but Amos and Silas has sat down; their two chairs are still by the wall.
    const auto Room = [this, ChairId](bool bAllDown)
    {
        StageMercy(true, true);
        SetTime(14, 40);
        TableYaw = 0.0f;
        Table->SetActorLocationAndRotation(FVector(-215, 1446, 0), FRotator::ZeroRotator); // Pushed back to make room.
        for (int32 Seat = 0; Seat < UE_ARRAY_COUNT(C3Seats); ++Seat)
        {
            const FC3Seat& Each = C3Seats[Seat];
            const bool bWaits = !bAllDown && (Seat == 0 || Seat == 5);
            PlaceThing(ChairId(Seat), bWaits ? FVector(Seat == 0 ? 300 : 352, 1215, 0) : Each.At, bWaits ? C3ChairYaw(180.0f) : C3ChairYaw(Each.Yaw));
            if (Seat > 0 && !bWaits) { ShowPerson(Each.Who, Each.At, Each.Yaw)->Sit(Each.At, Each.Yaw); }
        }
    };
    const auto Hand = [this](FName Who, bool bUp)
    {
        if (ATNWKGreyboxPerson* Someone = Person(Who))
        {
            Someone->GetFigure()->SetHands({}, bUp ? TOptional<FVector>(C3HandUp(Someone->GetActorLocation(), static_cast<float>(Someone->GetActorRotation().Yaw))) : TOptional<FVector>());
        }
    };
    const FVector Mine = C3Seats[0].At;

    if (Stage == TEXT("meeting"))
    {
        Room(false);
        PlacePlayer(FVector(70, 1040, 0), 125.0f);
        ShowPerson(TEXT("silas"), FVector(-135, 985, 0), 80.0f)->LookAt(Player());
        for (const TCHAR* Who : { TEXT("bea"), TEXT("nell"), TEXT("rosa"), TEXT("tom") }) { Person(Who)->LookAt(Player()); }
        Add(Say({ TEXT("c3_02_bea_0010") }));
        const FText Chairs = LOCTEXT("Chairs", "Bring the last two chairs into the ring: one for you, one for Silas");
        Add(Use(Chairs, FVector(300, 1215, 60), LOCTEXT("TakeChair", "Pick up a chair"), 0.0f, 150.0f));
        Add(TakeUp(Thing(ChairId(0)), FVector(48, 0, -50)));
        Add(Use(Chairs, C3Seats[5].At + FVector(0, 0, 60), LOCTEXT("SetChairSilas", "Set it down for Silas"), 0.0f, 150.0f));
        Add(PutDown(Thing(ChairId(0)), nullptr, C3Seats[5].At, C3ChairYaw(C3Seats[5].Yaw)));
        Add(Do([this]() { Person(TEXT("silas"))->Sit(C3Seats[5].At, C3Seats[5].Yaw); }));
        Add(Use(Chairs, FVector(352, 1215, 60), LOCTEXT("TakeChair", "Pick up a chair"), 0.0f, 150.0f));
        Add(TakeUp(Thing(ChairId(5)), FVector(48, 0, -50)));
        Add(Use(Chairs, Mine + FVector(0, 0, 60), LOCTEXT("SetChairMine", "Set yours down"), 0.0f, 150.0f));
        Add(PutDown(Thing(ChairId(5)), nullptr, Mine, C3ChairYaw(180.0f)));
        Add(Use(LOCTEXT("SitMeeting", "Sit down with the crew"), Mine + FVector(0, 0, 60), LOCTEXT("SitVerb", "Sit"), 0.0f, 170.0f));
        Add(Do([this, Mine]()
        {
            SeatPlayer(Mine, 180.0f);
            FaceCamera();
        }));
        Add(Do([this]()
        {
            Caption(LOCTEXT("Spoon", "[Bea taps her spoon on her cup.]"), 3.0f);
            Sound->PlayAt(ETNWKSynthSound::Bell, Person(TEXT("bea"))->GetActorLocation() + FVector(0, 0, 100), 0.5f);
        }));
        Add(Wait(0.5f));
        Add(Do([this]() { Sound->PlayAt(ETNWKSynthSound::Bell, Person(TEXT("bea"))->GetActorLocation() + FVector(0, 0, 100), 0.5f); }));
        Add(Wait(1.4f));
        Add(Say({ TEXT("c3_02_bea_0020"), TEXT("c3_02_silas_0010"), TEXT("c3_02_bea_0030"), TEXT("c3_02_tom_0010") }));
    }
    else if (Stage == TEXT("debate"))
    {
        if (CoverApi->IsCovered())
        {
            Room(true);
            SeatPlayer(Mine, 180.0f);
            bCameraStale = true;
        }
        Add(Until(LOCTEXT("Debate", "Hear them out, then have your say"), nullptr));
        Add(Say({ TEXT("c3_02_silas_0020"), TEXT("c3_02_rosa_0010"), TEXT("c3_02_nell_0010"), TEXT("c3_02_silas_0030") }));
        Add(Choose({ LOCTEXT("AcceptVote", "Do what the room says"), LOCTEXT("TakeControl", "Offer to decide the jobs yourself") }, [this](int32 Option)
        {
            Commit(TEXT("c3_02.amos_stance"), FTNWKChoiceValue::MakeString(Option == 0 ? TEXT("accept_vote") : TEXT("take_control")));
            Add(Say(Option == 0 ? TArray<FName>({ TEXT("c3_02_amos_0020"), TEXT("c3_02_bea_0050") }) : TArray<FName>({ TEXT("c3_02_amos_0010"), TEXT("c3_02_bea_0040") })));
        }));
    }
    else if (Stage == TEXT("vote"))
    {
        if (CoverApi->IsCovered())
        {
            Room(true);
            SeatPlayer(Mine, 180.0f);
            bCameraStale = true;
        }
        Add(Until(LOCTEXT("VoteLine", "The vote: end the Ward crew when the year ends"), nullptr));
        Add(Say({ TEXT("c3_02_bea_0060") }));
        for (const TCHAR* Who : { TEXT("nell"), TEXT("rosa"), TEXT("tom") })
        {
            Add(Do([Hand, Who]() { Hand(Who, true); }));
            Add(Wait(0.55f));
        }
        Add(Say({ TEXT("c3_02_bea_0070") }));
        // His own hand: held up, or left where it is. Bea waits for him, and then she counts what she sees.
        const TSharedRef<bool> bRaised = MakeShared<bool>(false);
        Add(Until(LOCTEXT("YourHand", "Bea looks at you. Raise your hand to end it, or leave it down"), [this, bRaised, Held = MakeShared<float>(0.0f), Waited = MakeShared<float>(0.0f), bWorking = MakeShared<bool>(false)](float DeltaSeconds)
        {
            Goal.bHoldPrimary = AutoOption != 1;
            const float Seconds = HoldTime(0.8f);
            *Held = IsWorking(*bWorking) ? *Held + DeltaSeconds : 0.0f;
            const FVector Feet = Player()->GetActorLocation() - FVector(0, 0, 88);
            PlayerFigure->SetHands({}, *Held > 0.0f ? TOptional<FVector>(C3HandUp(Feet, 180.0f)) : TOptional<FVector>());
            *bRaised = *Held >= Seconds;
            *Waited = *Held > 0.0f ? 0.0f : *Waited + DeltaSeconds;
            if (*bRaised || *Waited > 12.0f)
            {
                Hud->ClearPrompt();
                return true;
            }
            FTNWKPlayPrompt Prompt;
            Prompt.Verb = LOCTEXT("RaiseHand", "Raise your hand");
            Prompt.bHold = true;
            Prompt.Progress = *Held / Seconds;
            Hud->SetPrompt(Prompt);
            return false;
        }));
        Add(Do([this, bRaised, Hand, Mine]()
        {
            Add(Say({ *bRaised ? FName(TEXT("c3_02_bea_0080")) : FName(TEXT("c3_02_bea_0090")) }));
            Add(Say({ TEXT("c3_02_bea_0100"), TEXT("c3_02_silas_0040"), TEXT("c3_02_tom_0020") }));
            Add(Do([this, Hand]()
            {
                Hand(TEXT("silas"), true);
                Caption(LOCTEXT("SilasHand", "[Silas looks at Amos, then puts his hand up.]"), 3.5f);
            }));
            Add(Wait(2.6f));
            Add(Do([this, Hand]()
            {
                Hand(TEXT("bea"), true);
                Caption(LOCTEXT("BeaHand", "[Bea's own hand goes up last.]"), 3.0f);
            }));
            Add(Wait(2.2f));
            Add(Say({ TEXT("c3_02_bea_0110"), TEXT("c3_02_nell_0020") }));
            Add(Do([this, Hand]()
            {
                for (const FC3Seat& Each : C3Seats) { if (Each.Who != FString(TEXT("amos"))) { Hand(Each.Who, false); } }
                PlayerFigure->SetHands({}, {});
            }));
            Add(Say({ TEXT("c3_02_bea_0120"), TEXT("c3_02_nell_0030") }));
            Add(Do([this]() { Caption(LOCTEXT("TallyBook", "[In Bea's tally book: \"Ward crew, to end with the year. Carried.\"]"), 5.0f); }));
            Add(Wait(3.5f));
            Add(Say({ TEXT("c3_02_bea_0130") }));
            Add(Do([this, Mine]() { StandPlayer(Mine + FVector(55, -20, 0), -30.0f); }));
            Add(Use(LOCTEXT("MasksDown", "Take the crew's masks down off the wall"), C3Pegs + FVector(14, 0, -10), LOCTEXT("MasksVerb", "Take the masks down"), 1.0f, 215.0f));
            Add(TakeUp(Thing(TEXT("C3Masks")), FVector(40, 0, 12)));
            Add(Do([this]() { Person(TEXT("tom"))->LookAt(Player()); }));
            FTNWKOpeningTarget Give;
            Give.On = Person(TEXT("tom"));
            Give.Location = FVector(20, 0, 110);
            Give.Verb = LOCTEXT("GiveMasks", "Give them to Tom");
            Give.Range = 170.0f;
            Give.ArrowAbove = 60.0;
            Add(UseOneOf(LOCTEXT("MasksTom", "Give the masks to Tom"), { Give }, nullptr));
            Add(Do([this]()
            {
                bCarrying = false;
                Thing(TEXT("C3Masks"))->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
                ShowThing(TEXT("C3Masks"), false);
            }));
            Add(Say({ TEXT("c3_02_tom_0030") }));
            Add(Wait(1.5f));
        }));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// C3_03 Westbound Freight

void ATNWKOpeningDirector::BuildC3_03(FName Stage)
{
    const FVector Here = C3West + FVector(0, C3AmbushY, 0);
    const FVector CrateFell = Here + FVector(330, -260, 0);
    ATNWKGreyboxPerson* Walt = Person(TEXT("walt"));
    ATNWKGreyboxPerson* Ida = Person(TEXT("ida"));
    ATNWKGreyboxPerson* Lucy = Person(TEXT("lucy"));
    static const TCHAR* const Thieves[] = { TEXT("c3_thief"), TEXT("c3_thief_2"), TEXT("c3_thief_3") };
    const FVector Hides[] = { Here + FVector(930, 900, 0), Here + FVector(1160, 1660, 0), Here + FVector(870, 2310, 0) };
    const auto Aboard = [this](FName Id, const FVector& At, float Yaw = 0.0f)
    {
        ShowThing(Id, true);
        ATNWKGreyboxSet* One = Thing(Id);
        One->SetActorEnableCollision(false);
        One->AttachToActor(Wagon, FAttachmentTransformRules::KeepWorldTransform);
        One->SetActorRelativeLocation(At);
        One->SetActorRelativeRotation(FRotator(0, Yaw, 0));
    };
    const auto SeatThem = [this, Walt, Ida, Lucy]()
    {
        for (ATNWKGreyboxPerson* Each : { Walt, Ida, Lucy }) { Each->SetActorHiddenInGame(false); }
        Wagon->Seat(Walt, 0);
        Wagon->Seat(Ida, 1);
        Lucy->Sit(FVector::ZeroVector, 0.0f, 40.0f);
        Lucy->AttachToActor(Wagon, FAttachmentTransformRules::KeepRelativeTransform);
        Lucy->SetActorRelativeLocation(C3OnLucy);
        Lucy->SetActorRelativeRotation(FRotator(0, 180, 0)); // Watching where they have been.
    };
    const auto Load = [this, Aboard](bool bCrate)
    {
        Aboard(C3Cargo[0], C3OnBedstead);
        Aboard(C3Cargo[1], C3OnRocker, 120.0f);
        Aboard(C3Cargo[2], C3OnTrunk, 90.0f);
        if (bCrate) { Aboard(TEXT("C3Crate"), C3OnCrate, 12.0f); }
    };
    const auto Sling = [this, Lucy]()
    {
        ShowThing(TEXT("C3Sling"), true);
        ATNWKGreyboxSet* Cloth_ = Thing(TEXT("C3Sling"));
        Cloth_->SetActorEnableCollision(false);
        Cloth_->AttachToActor(Lucy, FAttachmentTransformRules::KeepRelativeTransform);
        Cloth_->SetActorRelativeLocation(FVector(13, 7, 88));
        Cloth_->SetActorRelativeRotation(FRotator::ZeroRotator);
    };
    const auto Burn = [this, CrateFell](bool bOn)
    {
        for (TActorIterator<ATNWKGreyboxFire> It(GetWorld()); It; ++It)
        {
            if (!It->ActorHasTag(TEXT("C3Burning"))) { continue; }
            It->SetActorHiddenInGame(!bOn);
            It->SetLit(bOn);
        }
    };
    const auto Hide = [this, Hides]() { for (int32 Index = 0; Index < UE_ARRAY_COUNT(Thieves); ++Index) { ShowPerson(Thieves[Index], Hides[Index], -120.0f); } };

    if (Stage == TEXT("escort"))
    {
        const FVector By = FTNWKOpeningPlaces::MercyWagon;
        StageMercy(true, true);
        SetTime(9, 10);
        Load(false);
        PlaceHorse(By + FVector(760, -430, 0), 90.0f);
        PlacePlayer(By + FVector(500, -330, 0), 145.0f);
        ShowPerson(TEXT("walt"), By + FVector(200, 60, 0), -30.0f)->LookAt(Player());
        ShowPerson(TEXT("ida"), By + FVector(255, -75, 0), -30.0f)->LookAt(Player());
        ShowPerson(TEXT("lucy"), By + FVector(160, -190, 0), 0.0f)->LookAt(Player());
        ShowPerson(TEXT("tom"), By + FVector(640, 330, 0), -150.0f)->LookAt(Walt);
        const FVector Crate = By + FVector(560, -60, 0);
        PlaceThing(TEXT("C3Crate"), Crate, 25.0f);
        PlaceThing(TEXT("C3Jar"), By + FVector(500, 240, 0));

        Add(Say({ TEXT("c3_03_walt_0010"), TEXT("c3_03_ida_0010"), TEXT("c3_03_amos_0010"), TEXT("c3_03_ida_0020") }));
        const FText Last = LOCTEXT("LastCrate", "Load Ida's crate of preserves on the wagon");
        Add(Use(Last, Crate + FVector(0, 0, 40), LOCTEXT("TakeCrate", "Pick up the crate"), 0.0f, 180.0f));
        Add(TakeUp(Thing(TEXT("C3Crate")), FVector(44, 0, -14)));
        Add(UseOn(Last, Wagon, FVector(-120, -20, 100), LOCTEXT("SetCrate", "Set it down gently"), 270.0f, 85.0));
        Add(PutDown(Thing(TEXT("C3Crate")), Wagon, C3OnCrate, 12.0f));
        Add(Say({ TEXT("c3_03_walt_0020") }));
        FTNWKOpeningTarget Give;
        Give.On = Walt;
        Give.Location = FVector(0, 0, 100);
        Give.Verb = LOCTEXT("GiveForty", "Count forty dollars back into his hand");
        Give.Range = 150.0f;
        Give.ArrowAbove = 125.0;
        FTNWKOpeningTarget Keep;
        Keep.Location = By + FVector(500, 240, 100);
        Keep.Verb = LOCTEXT("KeepForty", "Put the lid back on the fund jar");
        Keep.Range = 150.0f;
        Add(UseOneOf(LOCTEXT("Forty", "The Haddons' forty dollars is in Mercy's fund jar. Give it back to Walt, or put the lid on"), { Give, Keep }, [this, SeatThem, Load, Hide](int32 Option)
        {
            Commit(TEXT("c3_03.contribution"), FTNWKChoiceValue::MakeString(Option == 0 ? TEXT("returned") : TEXT("withheld")));
            Sound->PlayFlat(Option == 0 ? ETNWKSynthSound::Paper : ETNWKSynthSound::Knock, 0.4f);
            Add(Say(Option == 0 ? TArray<FName>({ TEXT("c3_03_amos_0020"), TEXT("c3_03_ida_0030") }) : TArray<FName>({ TEXT("c3_03_amos_0030"), TEXT("c3_03_ida_0040") })));
            FTNWKCoverCard Card;
            Card.Kind = ETNWKCoverCardKind::Dated;
            Card.Title = LOCTEXT("WestRoad", "The west road");
            Card.Line = LOCTEXT("WestRoadLine", "Late the same day. Amos rides beside the Haddons");
            Add(Cover(Card, [this, SeatThem, Load, Hide]()
            {
                StageMercy(true, true);
                SetTime(18, 40);
                Wagon->SetActorLocationAndRotation(C3West + FVector(-120, 1300, 0), FRotator(0, 90, 0));
                SeatThem();
                Load(true);
                Hide();
                PlaceHorse(C3West + FVector(200, 950, 0), 90.0f);
                PlacePlayer(C3West + FVector(330, 780, 0), 105.0f);
            }));
            Add(MountUp(LOCTEXT("MountWest", "Mount up and see the Haddons down the road")));
            Add(Do([this]() { Escort = [this](float) { UpdateWagonEscort(C3West.Y + C3AmbushY); }; }));
            Add(RideTo(LOCTEXT("RideWest", "Ride west with the Haddons to Lark Siding"), C3West + FVector(170, C3AmbushY - 420, 0), 430.0f,
                { TEXT("c3_03_lucy_0010"), TEXT("c3_03_ida_0050"), TEXT("c3_03_amos_0040"), TEXT("c3_03_lucy_0020"), TEXT("c3_03_amos_0050"), TEXT("c3_03_ida_0060"), TEXT("c3_03_amos_0060"),
                    TEXT("c3_03_lucy_0030"), TEXT("c3_03_amos_0070") }));
            Add(Until(FText(), [this](float) { return Wagon->GetSpeed() < 1.0f; }));
        }));
    }
    else if (Stage == TEXT("ambush"))
    {
        if (CoverApi->IsCovered())
        {
            StageMercy(true, true);
            SetTime(18, 40);
            Wagon->SetActorLocationAndRotation(Here + FVector(-120, 0, 0), FRotator(0, 90, 0));
            SeatThem();
            Load(true);
            Hide();
            PlaceHorse(Here + FVector(-420, -900, 0), 90.0f);
            PlacePlayer(Here + FVector(60, -430, 0), 90.0f);
        }
        const auto Shots = [this, Hides]()
        {
            // Over their heads, from behind the rocks, until somebody does something about it.
            return [this, Hides, Next = MakeShared<float>(0.2f), Which = MakeShared<int32>(0)](float DeltaSeconds)
            {
                if ((*Next -= DeltaSeconds) > 0.0f) { return; }
                *Next = FMath::FRandRange(1.3f, 2.6f);
                Sound->PlayAt(ETNWKSynthSound::Shot, Hides[(*Which)++ % 3] + FVector(0, 0, 150), 0.7f, FMath::FRandRange(0.92f, 1.08f));
            };
        };
        ATNWKGreyboxSet* Crate = Thing(TEXT("C3Crate"));
        Add(Do([this, Shots, Crate]()
        {
            bHoldSaves = true;
            Wagon->SetTargetSpeed(0.0f);
            Escort = [Fire_ = Shots()](float DeltaSeconds) { Fire_(DeltaSeconds); };
            Caption(LOCTEXT("Ambush", "[Shots, from the rocks on the right. The team shies, and Ida's crate goes over the tailboard.]"), 5.5f);
            Crate->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
            Sound->PlayAt(ETNWKSynthSound::Scrape, Crate->GetActorLocation(), 0.6f);
        }));
        Add(Slide(Crate, FTransform(FRotator(0, 30, 0), CrateFell), 0.8f));
        Add(GetDown(LOCTEXT("DownAmbush", "Thieves in the rocks. Get down off the horse")));
        Add(Do([Walt, Ida, Lucy, Here]()
        {
            Walt->Place(Here + FVector(-240, 130, 0), 180.0f);
            Ida->Place(Here + FVector(-240, 60, 0), 180.0f);
            Walt->WalkTo(Here + FVector(-330, 40, 0), 230.0f);
            Ida->WalkTo(Here + FVector(-300, -50, 0), 230.0f);
        }));
        Add(Say({ TEXT("c3_03_walt_0030"), TEXT("c3_03_amos_0080") }));
        Add(Do([Walt, Ida, Here]()
        {
            Walt->Sit(Here + FVector(-330, 40, 0), 0.0f, 14.0f);
            Ida->Sit(Here + FVector(-300, -50, 0), 0.0f, 14.0f);
        }));
        FTNWKOpeningTarget First;
        First.On = Wagon;
        First.Location = FVector(-165, 34, 100);
        First.Verb = LOCTEXT("LiftLucy", "Lift Lucy down");
        First.Range = 190.0f;
        FTNWKOpeningTarget Other;
        Other.Location = CrateFell + FVector(0, 0, 40);
        Other.Verb = LOCTEXT("SaveCrate", "Go after the crate");
        Other.Range = 170.0f;
        Add(UseOneOf(LOCTEXT("PeopleOrCargo", "Lucy is still on the wagon. Ida's crate is in the road. Which first?"), { First, Other }, [=, this](int32 Option)
        {
            const bool bPeople = Option == 0;
            Commit(TEXT("c3_03.priority"), FTNWKChoiceValue::MakeString(bPeople ? TEXT("people") : TEXT("cargo")));
            if (bPeople)
            {
                Add(LiftPerson(TEXT("lucy")));
                Add(Do([this, Burn]()
                {
                    Burn(true);
                    Caption(LOCTEXT("CrateBurns", "[A shot breaks the wagon lamp over the crate. The packing straw catches.]"), 5.0f);
                }));
                Add(Use(LOCTEXT("LucyBehind", "Get Lucy down behind the wagon with her mother"), Here + FVector(-350, -130, 50), LOCTEXT("SetLucy", "Set her down"), 0.0f, 170.0f));
                Add(SetPersonDown(TEXT("lucy"), Here + FVector(-290, -130, 0), 0.0f));
            }
            else
            {
                Add(TakeUp(Crate, FVector(44, 0, -14)));
                Add(UseOn(LOCTEXT("CrateBack", "Get the crate back on the wagon"), Wagon, FVector(-150, -30, 100), LOCTEXT("ShoveCrate", "Shove it aboard"), 250.0f, 85.0));
                Add(PutDown(Crate, Wagon, C3OnCrate, 12.0f));
                Add(Do([this, Lucy, Here]()
                {
                    Lucy->Place(Here + FVector(-290, -130, 0), 0.0f);
                    Lucy->Sit(Here + FVector(-290, -130, 0), 0.0f, 14.0f);
                    Caption(LOCTEXT("LucyFalls", "[Lucy gets down by herself. She lands on her arm, and Ida pulls her in behind the wheel.]"), 5.5f);
                }));
                Add(Wait(3.0f));
            }
            Add(Choose({ LOCTEXT("HoldThem", "Hold them off from here"), LOCTEXT("DriveOn", "Get them aboard and drive on") }, [=, this](int32 How)
            {
                const auto After = [=, this]()
                {
                    // Whatever was saved, somebody has to be looked after.
                    if (bPeople)
                    {
                        Add(Do([this]() { bHoldSaves = false; }));
                        Add(Say({ TEXT("c3_03_ida_0070"), TEXT("c3_03_walt_0040") }));
                        Add(Wait(0.8f));
                        return;
                    }
                    if (How == 1) { Add(GetDown(LOCTEXT("DownLucy", "Lucy is holding her arm. Get down and see to it"))); }
                    FTNWKOpeningTarget Arm;
                    Arm.On = Lucy;
                    Arm.Location = FVector(10, 0, 90);
                    Arm.Verb = LOCTEXT("TieArm", "Tie her arm up in a cloth");
                    Arm.HoldSeconds = 1.4f;
                    Arm.Range = How == 1 ? 260.0f : 200.0f;
                    Add(UseOneOf(LOCTEXT("SeeLucy", "See to Lucy's arm"), { Arm }, nullptr));
                    Add(Do([this, Sling]() { Sling(); bHoldSaves = false; }));
                    Add(Say({ TEXT("c3_03_lucy_0040"), TEXT("c3_03_amos_0110"), TEXT("c3_03_ida_0080") }));
                    Add(Wait(0.8f));
                };
                if (How == 0)
                {
                    Add(Say({ TEXT("c3_03_amos_0090") }));
                    Add(Do([this]() { Escort = nullptr; }));
                    TArray<FTNWKGunman> Foes;
                    const float Nerves[] = { 0.15f, 0.3f, 0.2f };
                    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Thieves); ++Index)
                    {
                        FTNWKGunman& Foe = Foes.AddDefaulted_GetRef();
                        Foe.Who = Thieves[Index];
                        Foe.At = Hides[Index];
                        Foe.Cover = { Hides[Index], Hides[(Index + 1) % 3] };
                        Foe.After = 0.6f + 2.2f * Index;
                        Foe.Nerve = Nerves[Index];
                    }
                    FTNWKGunfightRules Rules;
                    Rules.Enough = 2;
                    Add(Fight->Gunfight(LOCTEXT("Gunfight", "Keep them off the Haddons. A warning may be enough"), Foes, Rules));
                    Add(Do([this]() { Caption(LOCTEXT("TheyGo", "[Hooves behind the rocks, going away. They wanted a wagon nobody was guarding.]"), 5.0f); }));
                    Add(Wait(2.5f));
                    After();
                    return;
                }
                Add(Say({ TEXT("c3_03_amos_0100") }));
                Add(Do([this, SeatThem]() { SeatThem(); }));
                Add(Do([this, Here]() { if (FVector::Dist2D(Horse->GetActorLocation(), PlayerLocation()) > 900.0) { PlaceHorse(Here + FVector(-360, -520, 0), 90.0f); } }));
                Add(MountUp(LOCTEXT("MountDrive", "Mount up and stay with the wagon")));
                Add(Do([this, Here, Shots]()
                {
                    Escort = [this, Here, Fire_ = Shots(), For = MakeShared<float>(0.0f)](float DeltaSeconds)
                    {
                        const double Left = Here.Y + 4700.0 - Wagon->GetActorLocation().Y;
                        const double Ahead = Wagon->GetActorLocation().Y - PlayerLocation().Y;
                        Wagon->SetTargetSpeed(Left <= FMath::Square(Wagon->GetSpeed()) / 440.0 + 30.0 ? 0.0f : Ahead > 1500.0 ? 260.0f : 620.0f);
                        if ((*For += DeltaSeconds) < 7.0f) { Fire_(DeltaSeconds); }
                    };
                }));
                Add(RideTo(LOCTEXT("DriveLine", "Don't stop. Ride past the rocks with the wagon"), Here + FVector(170, 4500, 0), 520.0f, {}));
                Add(Until(FText(), [this](float) { return Wagon->GetSpeed() < 1.0f; }));
                Add(Do([this, Burn]()
                {
                    Escort = nullptr;
                    Burn(false);
                    Caption(LOCTEXT("FallBack", "[Nobody comes after them. It's a long ride for a bedstead.]"), 4.5f);
                }));
                Add(Wait(2.0f));
                After();
            }));
        }));
    }
    else if (Stage == TEXT("arrive"))
    {
        const bool bCrate = FlagOf(TEXT("c3_03.priority")) == TEXT("cargo");
        FTNWKCoverCard Card;
        Card.Kind = ETNWKCoverCardKind::Dated;
        Card.Title = LOCTEXT("LarkTitle", "Lark Siding");
        Card.Line = LOCTEXT("LarkLine", "Sundown. A flag stop, a sawmill and flat land");
        Add(Cover(Card, [this, bCrate, SeatThem, Load, Sling]()
        {
            Escort = nullptr;
            StageMercy(true, true);
            SetTime(19, 30);
            Wagon->SetActorLocationAndRotation(C3LarkAt + FVector(-120, -4300, 0), FRotator(0, 90, 0));
            SeatThem();
            Load(bCrate);
            if (bCrate) { Sling(); }
            PlaceThing(TEXT("C3Stake1"), C3Lot + FVector(120, 40, 5), 20.0f);
            PlaceThing(TEXT("C3Stake2"), C3Lot + FVector(150, -20, 5), 50.0f);
            for (const TCHAR* Stake : { TEXT("C3Stake1"), TEXT("C3Stake2") }) { Thing(Stake)->SetActorRotation(FRotator(88, 30, 0)); } // Lying in the grass.
            PlaceHorse(C3LarkAt + FVector(190, -4550, 0), 90.0f);
            if (!Player()->IsMounted()) { SitInSaddle(); }
            bCameraStale = true;
        }));
        Add(MountUp(FText()));
        Add(Do([this]() { Escort = [this](float) { UpdateWagonEscort(C3LarkAt.Y - 1500.0); }; }));
        Add(RideTo(LOCTEXT("RideLark", "Ride in to Lark Siding"), C3LarkAt + FVector(170, -1650, 0), 430.0f, { TEXT("c3_03_amos_0120"), TEXT("c3_03_ida_0090") }));
        Add(GetDown(LOCTEXT("DownLark", "Get down and see the Haddons' piece of ground")));
        Add(Do([this, Walt, Ida, Lucy]()
        {
            Escort = nullptr;
            Wagon->SetTargetSpeed(0.0f);
            const FVector By = Wagon->GetActorLocation();
            Walt->Place(By + FVector(-150, 110, 0), 180.0f);
            Ida->Place(By + FVector(-150, 30, 0), 180.0f);
            Lucy->Place(By + FVector(-150, -120, 0), 180.0f);
            Walt->WalkTo(C3Lot + FVector(60, 60, 0), 170.0f);
            Ida->WalkTo(C3Lot + FVector(-130, 130, 0), 150.0f);
            Lucy->WalkTo(C3Lot + FVector(-90, -110, 0), 240.0f);
        }));
        Add(GoTo(FText(), C3Lot + FVector(230, 20, 0), 190.0f));
        Add(Until(FText(), [Walt, Waited = MakeShared<float>(0.0f)](float DeltaSeconds) { return !Walt->IsWalking() || (*Waited += DeltaSeconds) > 9.0f; }));
        Add(Do([this, Walt, Ida, Lucy]() { for (ATNWKGreyboxPerson* Each : { Walt, Ida, Lucy }) { Each->LookAt(Player()); } }));
        Add(TurnToPerson(TEXT("walt")));
        Add(Say({ TEXT("c3_03_walt_0050") }));
        const FText Stakes = LOCTEXT("Stakes", "Drive the last two corner stakes for the Haddons' house");
        const auto DriveStake = [this, Stakes](const TCHAR* Id, const FVector& Lies, const FVector& Corner)
        {
            Add(Use(Stakes, Lies + FVector(0, 0, 25), LOCTEXT("TakeStake", "Pick up a stake"), 0.0f, 170.0f));
            Add(TakeUp(Thing(Id), FVector(40, 0, -18)));
            Add(Use(Stakes, Corner + FVector(0, 0, 50), LOCTEXT("DriveStake", "Drive it in"), 1.3f, 160.0f));
            Add(PutDown(Thing(Id), nullptr, Corner + FVector(0, 0, 4)));
            for (int32 Blow = 1; Blow <= 3; ++Blow)
            {
                Add(Do([this, Id, Corner, Blow]()
                {
                    PlaceThing(Id, Corner - FVector(0, 0, 5.0 * Blow));
                    Sound->PlayAt(ETNWKSynthSound::Knock, Corner + FVector(0, 0, 50), 0.6f, 0.9f + 0.06f * Blow);
                }));
                Add(Wait(0.32f));
            }
        };
        DriveStake(TEXT("C3Stake1"), C3Lot + FVector(120, 40, 0), C3Lot + FVector(280, 230, 0));
        DriveStake(TEXT("C3Stake2"), C3Lot + FVector(150, -20, 0), C3Lot + FVector(280, -230, 0));
        Add(TurnToPerson(TEXT("walt")));
        Add(Say({ TEXT("c3_03_lucy_0050"), TEXT("c3_03_walt_0060"), TEXT("c3_03_amos_0130"), TEXT("c3_03_walt_0070") }));
        Add(Do([this]() { Caption(LOCTEXT("OnTheMap", "[Amos inks Lark Siding onto his map. If Mercy ever has to move, there is somewhere to go.]"), 5.5f); }));
        Add(Wait(5.0f));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// C3_04 A Case With Two Names

void ATNWKOpeningDirector::BuildC3_04(FName Stage)
{
    const FVector Town = FTNWKOpeningPlaces::CountySeat;
    const FVector In = FTNWKOpeningPlaces::PikeRoom;
    ATNWKGreyboxPerson* Nell = Person(TEXT("nell"));
    const auto Office = [this, In]()
    {
        StageMercy(true, true);
        ShowPerson(TEXT("pike"), In, 0.0f)->Sit(In + FVector(0, 172, 0), -90.0f);
        ShowPerson(TEXT("nell"), In + FVector(175, 10, 0), 150.0f)->LookAt(Person(TEXT("pike")));
    };

    if (Stage == TEXT("pike"))
    {
        StageMercy(true, true);
        SetTime(13, 20);
        PlaceHorse(Town + FVector(150, -4600, 0), 90.0f);
        PlacePlayer(Town + FVector(300, -4600, 0), 90.0f);
        SitInSaddle();
        bCameraStale = true;
        Nell->SetActorHiddenInGame(false);
        Nell->Place(Town + FVector(-260, -4300, 0), 90.0f);
        Nell->SetOnHorse(true);
        Add(MountUp(FText()));
        Add(Do([this, Nell, Town]()
        {
            Escort = [this, Nell, Town](float)
            {
                // On her own side of the road, and a length ahead.
                const FVector Want(Town.X - 270.0, FMath::Min(PlayerLocation().Y + 330.0, Town.Y + 660.0), 0);
                const double Behind = Want.Y - Nell->GetActorLocation().Y;
                if (Behind > 100.0) { Nell->WalkTo(Want, static_cast<float>(FMath::Clamp(Behind * 1.1, 170.0, 1200.0))); }
            };
        }));
        Add(RideTo(LOCTEXT("RidePike", "Ride into Blackwater. Harriet Pike is expecting you both"), Town + FVector(40, 560, 0), 380.0f, { TEXT("c3_04_nell_0010"), TEXT("c3_04_amos_0010"), TEXT("c3_04_nell_0020") }));
        Add(GetDown(LOCTEXT("DownPike", "Get down outside the lawyer's")));
        Add(Do([this, Nell, Town]()
        {
            Escort = nullptr;
            Nell->SetOnHorse(false);
            Nell->WalkTo(Town + FVector(-420, 1010, 0), 190.0f);
        }));
        Add(Use(FText(), Town + FVector(-560, 900, 120), LOCTEXT("GoInPike", "Go in"), 0.0f, 250.0f));
        FTNWKCoverCard Card;
        Card.Kind = ETNWKCoverCardKind::Dated;
        Card.Title = LOCTEXT("PikeTitle", "Harriet Pike");
        Card.Line = LOCTEXT("PikeLine", "She acts for the residents of Mercy");
        Add(Cover(Card, [this, Office, In]()
        {
            Office();
            SetTime(13, 40);
            PlacePlayer(In + FVector(-95, -140, 0), 75.0f);
            PlaceThing(TEXT("C3PileOrder"), In + C3Desk + FVector(-52, -4, 0), 4.0f);
            PlaceThing(TEXT("C3PileAct"), In + C3Desk + FVector(-8, 0, 0), -3.0f);
        }));
        Add(Say({ TEXT("c3_04_pike_0010") }));
        const FText Case = LOCTEXT("ThreePiles", "Look at the case: three piles on Miss Pike's desk");
        Add(Use(Case, In + FVector(-52, 60, 92), LOCTEXT("Pile1", "Look at the first pile"), 0.6f, 170.0f));
        Add(Do([this]() { Sound->PlayFlat(ETNWKSynthSound::Paper, 0.4f); }));
        Add(Say({ TEXT("c3_04_pike_0020") }));
        Add(Use(Case, In + FVector(-8, 60, 92), LOCTEXT("Pile2", "Look at the second pile"), 0.6f, 170.0f));
        Add(Do([this]()
        {
            Sound->PlayFlat(ETNWKSynthSound::Paper, 0.4f);
            Caption(LOCTEXT("Roster", "[The duty roster. East door: A. Rook.]"), 4.0f);
        }));
        Add(Say({ TEXT("c3_04_pike_0030") }));
        Add(Use(Case, In + FVector(42, 60, 92), LOCTEXT("Pile3", "Look for the third"), 0.4f, 170.0f));
        Add(Say({ TEXT("c3_04_amos_0020"), TEXT("c3_04_pike_0040") }));
        Add(Use(LOCTEXT("ToTanner", "Go down the hall to Mr. Tanner, your own lawyer"), In + FVector(0, -245, 110), LOCTEXT("GoOut", "Go out"), 0.0f, 170.0f));
    }
    else if (Stage == TEXT("counsel"))
    {
        const FVector At = C3TannerRoom;
        FTNWKCoverCard Card;
        Card.Kind = ETNWKCoverCardKind::Dated;
        Card.Title = LOCTEXT("TannerTitle", "Lyle Tanner");
        Card.Line = LOCTEXT("TannerLine", "Criminal counsel. He acts for Amos and for nobody else");
        Add(Cover(Card, [this, At]()
        {
            StageMercy(true, true);
            SetTime(14, 10);
            ShowPerson(TEXT("tanner"), At, 0.0f)->Sit(At + FVector(0, 172, 0), -90.0f);
            Person(TEXT("tanner"))->LookAt(Player());
            PlacePlayer(At + FVector(-100, -150, 0), 65.0f);
        }));
        Add(Say({ TEXT("c3_04_tanner_0010") }));
        Add(Use(LOCTEXT("SitTanner", "Sit down with Mr. Tanner"), At + FVector(10, -42, 60), LOCTEXT("SitVerb", "Sit"), 0.0f, 170.0f));
        Add(Do([this, At]()
        {
            SeatPlayer(At + FVector(10, -42, 0), 90.0f);
            FaceCamera();
        }));
        Add(Say({ TEXT("c3_04_tanner_0020"), TEXT("c3_04_amos_0030"), TEXT("c3_04_tanner_0030") }));
        Add(Do([this, At]()
        {
            Sound->PlayFlat(ETNWKSynthSound::Paper, 0.4f);
            PlaceThing(TEXT("C3Warning"), At + C3Desk + FVector(8, -8, 0), 0.0f);
        }));
        Add(Use(LOCTEXT("ReadWarning", "Read what Mr. Tanner has written down for you"), At + FVector(8, 68, 90), LOCTEXT("ReadIt", "Read it"), 1.0f, 230.0f));
        Add(Do([this]() { Caption(LOCTEXT("Warning", "[One line. \"The penalty may be death.\"]"), 5.0f); }));
        Add(Wait(3.5f));
        Add(Say({ TEXT("c3_04_tanner_0040"), TEXT("c3_04_amos_0040"), TEXT("c3_04_tanner_0050") }));
        Add(Do([this, At]() { StandPlayer(At + FVector(-75, -95, 0), -90.0f); }));
        Add(Use(LOCTEXT("BackToPike", "Go back up the hall to Miss Pike and Nell"), At + FVector(0, -245, 110), LOCTEXT("GoOut", "Go out"), 0.0f, 170.0f));
    }
    else if (Stage == TEXT("complaint"))
    {
        const FVector Top = In + C3Desk + FVector(4, -8, 0);
        FTNWKCoverCard Card;
        Card.Kind = ETNWKCoverCardKind::Dated;
        Card.Title = LOCTEXT("DraftTitle", "The complaint");
        Card.Line = LOCTEXT("DraftLine", "Miss Pike's office, the same afternoon");
        Add(Cover(Card, [this, Office, In, Top]()
        {
            Office();
            SetTime(14, 50);
            ShowPerson(TEXT("nell"), In + FVector(125, 5, 0), 170.0f)->LookAt(Player());
            PlacePlayer(In + FVector(-75, -110, 0), 65.0f);
            PlaceThing(TEXT("C3HerPage"), Top, 0.0f);
            PlaceThing(TEXT("C3HisPage"), Top + FVector(2, 1, 1), -4.0f);
        }));
        Add(Say({ TEXT("c3_04_nell_0030") }));
        const FText Order = LOCTEXT("Order", "Your statement is on top of the complaint. Put it where it belongs");
        Add(Use(Order, Top + FVector(0, -14, 14), LOCTEXT("LiftPage", "Lift your page off the top"), 0.0f, 170.0f));
        Add(TakeUp(Thing(TEXT("C3HisPage")), FVector(36, 4, 26)));
        Add(Do([this]()
        {
            Sound->PlayFlat(ETNWKSynthSound::Paper, 0.4f);
            Caption(LOCTEXT("Underneath", "[Underneath, in letters twice the size of the rest: ADA DUARTE.]"), 5.0f);
        }));
        Add(Wait(1.6f));
        Add(Use(Order, Top + FVector(0, -14, 14), LOCTEXT("PutUnder", "Put it underneath hers"), 0.8f, 170.0f));
        Add(Do([this, Top]()
        {
            bCarrying = false;
            PlaceThing(TEXT("C3HisPage"), Top + FVector(30, -6, -0.5), -7.0f); // Showing at the edge, no more.
            PlaceThing(TEXT("C3HerPage"), Top + FVector(0, 0, 0.4));
        }));
        Add(Say({ TEXT("c3_04_pike_0050"), TEXT("c3_04_nell_0040"), TEXT("c3_04_pike_0060") }));
        Add(Use(LOCTEXT("SignFirst", "Sign the first part, and only that"), Top + FVector(30, -14, 14), LOCTEXT("SignVerb", "Sign your name"), 1.6f, 170.0f));
        Add(Do([this]()
        {
            Sound->PlayFlat(ETNWKSynthSound::Paper, 0.35f);
            Caption(LOCTEXT("FirstPart", "[The first part: whose orders, and which night. The rest goes back down the hall to Mr. Tanner, unsigned.]"), 6.0f);
        }));
        Add(Wait(4.5f));
        Add(Use(LOCTEXT("LeaveCase", "Go out to the street"), In + FVector(0, -245, 110), LOCTEXT("GoOut", "Go out"), 0.0f, 170.0f));
        Add(Cover(FTNWKCoverCard(), [this, Town]()
        {
            StageMercy(true, true);
            SetTime(15, 30);
            PlaceHorse(Town + FVector(240, 420, 0), 90.0f);
            PlacePlayer(Town + FVector(-430, 860, 22), -20.0f);
            ShowPerson(TEXT("nell"), Town + FVector(-190, 800, 0), 160.0f)->LookAt(Player());
        }));
        Add(GoTo(LOCTEXT("NellWaits", "Nell is waiting in the street"), Town + FVector(-320, 830, 0), 150.0f));
        Add(TurnToPerson(TEXT("nell")));
        Add(Say({ TEXT("c3_04_nell_0050"), TEXT("c3_04_amos_0050"), TEXT("c3_04_nell_0060") }));
        Add(Do([Nell, Town]()
        {
            Nell->LookAt(nullptr);
            Nell->WalkTo(Town + FVector(-120, 200, 0), 140.0f);
        }));
        Add(Wait(2.6f));
    }
}

// ---------------------------------------------------------------------------------------------------------------
// C3_05 A House With Windows

void ATNWKOpeningDirector::BuildC3_05(FName Stage)
{
    ATNWKGreyboxPerson* Nell = Person(TEXT("nell"));
    ATNWKGreyboxPerson* Rosa = Person(TEXT("rosa"));
    const FVector Loose(150, 700, 0); // Her table, outside the door.
    const auto SashId = [](int32 Window) { return FName(*FString::Printf(TEXT("C3Sash%d"), Window)); };
    const auto OldId = [](int32 Window) { return FName(*FString::Printf(TEXT("C3OldBoards%d"), Window)); };
    const FVector Leans[] = { FVector(640, 1010, 0), FVector(640, 1120, 0) };
    const FVector Down[] = { FVector(436, 1205, 0), FVector(446, 1190, 0) };
    // The room as far as the work has got.
    const auto Sashes = [this, SashId]()
    {
        for (int32 Window = 0; Window < 2; ++Window)
        {
            C3Boards(*GetWorld(), Window, false);
            PlaceThing(SashId(Window), C3Windows[Window], 90.0f);
        }
        ShowThing(TEXT("C3Shelf"), true);
        PlaceThing(TEXT("C3List"), FVector(-190, 1165, 76), 80.0f);
    };
    const auto TableOut = [this, Loose]()
    {
        PlaceThing(TEXT("OfficeTable"), Loose, 0.0f);
        ShowThing(TEXT("C3Pencil"), false);
    };

    if (Stage == TEXT("repair"))
    {
        StageMercy(true, true);
        SetTime(8, 20);
        for (int32 Window = 0; Window < 2; ++Window)
        {
            PlaceThing(SashId(Window), Leans[Window], 90.0f);
            Thing(SashId(Window))->SetActorRotation(FRotator(0, 90, 0) + FRotator(0, 0, 0));
        }
        PlacePlayer(FVector(700, 720, 0), 100.0f);
        ShowPerson(TEXT("rosa"), FVector(800, 1010, 0), -110.0f)->LookAt(Player());
        ShowPerson(TEXT("nell"), FVector(318, 1392, 0), 0.0f)->LookAt(Player());
        TableOut();
        Add(Say({ TEXT("c3_05_rosa_0010"), TEXT("c3_05_amos_0010") }));
        const auto Window = [this, SashId, OldId, Leans, Down](int32 Index, const FText& Objective)
        {
            const FVector Frame = C3Windows[Index];
            const FVector Stand = Frame + FVector(30, 0, 50);
            Add(Use(Objective, Stand, LOCTEXT("PryBoards", "Pry the old boards off"), 1.3f, 170.0f));
            Add(Do([this, Index, OldId, Down, Frame]()
            {
                Sound->PlayAt(ETNWKSynthSound::Scrape, Frame, 0.6f);
                C3Boards(*GetWorld(), Index, false);
                PlaceThing(OldId(Index), Down[Index], 90.0f);
                Thing(OldId(Index))->SetActorRotation(FRotator(0, 90, 11)); // Against the wall.
            }));
            Add(Use(Objective, Leans[Index] + FVector(0, 0, 60), LOCTEXT("TakeSash", "Pick up the new window"), 0.0f, 170.0f));
            Add(TakeUp(Thing(SashId(Index)), FVector(46, 0, -40)));
            Add(Do([this, Index, SashId]() { Thing(SashId(Index))->SetActorRelativeRotation(FRotator(0, 90, 0)); }));
            Add(Use(Objective, Stand, LOCTEXT("SetSash", "Set it in the frame"), 1.0f, 170.0f));
            Add(PutDown(Thing(SashId(Index)), nullptr, Frame, 90.0f));
        };
        Window(0, LOCTEXT("FirstWindow", "Take the boards off the first window and put the glass in"));
        Add(Do([this, SashId]() { Thing(SashId(0))->SetActorRotation(FRotator(0, 90, 3.0)); }));
        Add(Say({ TEXT("c3_05_nell_0010"), TEXT("c3_05_amos_0020"), TEXT("c3_05_nell_0020") }));
        Add(Use(LOCTEXT("EaseIt", "Ease the window until it sits"), C3Windows[0] + FVector(30, 0, 50), LOCTEXT("EaseVerb", "Ease it over"), 0.9f, 170.0f));
        Add(Slide(Thing(SashId(0)), FTransform(FRotator(0, 90, 0), C3Windows[0]), 0.4f));
        Window(1, LOCTEXT("SecondWindow", "Now the second window"));
        Add(Do([Nell]() { Nell->WalkTo(FVector(312, 1240, 0), 120.0f); }));
        Add(Say({ TEXT("c3_05_nell_0030") }));
        const FText Shelf = LOCTEXT("Shelf", "Make Nell a shelf out of the old boards");
        Add(Use(Shelf, Down[0] + FVector(20, 0, 60), LOCTEXT("TakeBoards", "Pick up the old boards"), 0.0f, 170.0f));
        Add(Do([this, OldId]() { ShowThing(OldId(1), false); }));
        Add(TakeUp(Thing(OldId(0)), FVector(52, 0, -34)));
        Add(Do([this, OldId, Nell]()
        {
            Thing(OldId(0))->SetActorRelativeRotation(FRotator(0, 90, 0));
            Nell->WalkTo(FVector(175, 1290, 0), 120.0f);
        }));
        Add(Use(Shelf, FVector(372, 1200, 120), LOCTEXT("PutShelf", "Put the shelf up"), 1.6f, 190.0f));
        Add(Do([this, OldId]()
        {
            bCarrying = false;
            Thing(OldId(0))->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
            ShowThing(OldId(0), false);
            ShowThing(TEXT("C3Shelf"), true);
            PlaceThing(TEXT("C3List"), FVector(-190, 1165, 76), 80.0f);
            Sound->PlayAt(ETNWKSynthSound::Knock, FVector(380, 1200, 150), 0.6f);
        }));
        Add(Wait(0.6f));
        Add(Do([Nell]() { Nell->WalkTo(FVector(-95, 1330, 0), 130.0f); }));
        Add(Use(LOCTEXT("BeasList", "Bea has left a list on the table. Read it"), FVector(-190, 1165, 90), LOCTEXT("ReadList", "Read Bea's list"), 0.6f, 160.0f));
        Add(Do([this]() { Caption(LOCTEXT("List1", "[\"The Mercy Cooperative, if Miss Pike says it can be done.\" Under it, everybody who lives here, and what each of them would do with next year.]"), 6.5f); }));
        Add(Wait(6.0f));
        Add(Do([this]() { Caption(LOCTEXT("List2", "[Tom: a kitchen people pay for. Rosa: freight, her own name on it. Nell: a press that earns. Silas: \"asked for a week to think.\" Amos: nothing.]"), 7.0f); }));
        Add(Wait(6.0f));
        Add(Say({ TEXT("c3_05_nell_0040"), TEXT("c3_05_amos_0030"), TEXT("c3_05_nell_0050") }));
    }
    else if (Stage == TEXT("measure"))
    {
        if (CoverApi->IsCovered())
        {
            StageMercy(true, true);
            SetTime(9, 0);
            Sashes();
            TableOut();
            ShowPerson(TEXT("nell"), FVector(-95, 1330, 0), -60.0f);
            PlacePlayer(FVector(-60, 1130, 0), -60.0f);
        }
        const FText Measure = LOCTEXT("Measure", "Nell's office table is outside. Measure the doorway before you move it");
        Add(Do([Nell]() { Nell->WalkTo(FVector(165, 1040, 0), 120.0f); }));
        Add(Use(Measure, FVector(0, 912, 110), LOCTEXT("MeasureDoor", "Measure the doorway"), 1.1f, 170.0f));
        Add(Say({ TEXT("c3_05_nell_0060"), TEXT("c3_05_amos_0040") }));
        Add(Do([Nell]() { Nell->WalkTo(FVector(0, 810, 0), 120.0f); }));
        Add(Use(LOCTEXT("MeasureTable", "Then the table"), Loose + FVector(0, 0, 80), LOCTEXT("MeasureTableVerb", "Measure the table"), 1.0f, 170.0f));
        Add(Do([Nell]() { Nell->WalkTo(FVector(-130, 720, 0), 110.0f); }));
        Add(Use(LOCTEXT("MeasureAgain", "Then the doorway again"), FVector(0, 880, 110), LOCTEXT("MeasureAgainVerb", "Measure it again"), 0.9f, 170.0f));
        Add(Do([this, Nell, Loose]()
        {
            Caption(LOCTEXT("Inches", "[The doorway: thirty-four inches. The table, on its side: thirty.]"), 4.5f);
            Nell->WalkTo(Loose + FVector(-150, 60, 0), 120.0f);
        }));
        const FTransform Upside(FRotator(0, 0, 180), Loose + FVector(0, 0, 76));
        Add(Use(LOCTEXT("TurnTable", "Turn the table over"), Loose + FVector(0, -30, 80), LOCTEXT("TurnTableVerb", "Turn it over"), 0.6f, 170.0f));
        Add(Slide(Thing(TEXT("OfficeTable")), Upside, 0.9f));
        Add(Use(LOCTEXT("WriteNote", "Write a note for whoever moves it next"), Loose + FVector(0, -30, 60), LOCTEXT("WriteVerb", "Write on the underside"), 1.8f, 170.0f));
        Add(Do([this]()
        {
            ShowThing(TEXT("C3Pencil"), true);
            Sound->PlayFlat(ETNWKSynthSound::Paper, 0.3f);
            Caption(LOCTEXT("Pencilled", "[In carpenter's pencil: \"Measure the doorway first.\"]"), 5.5f);
        }));
        Add(Wait(2.5f));
        Add(TurnToPerson(TEXT("nell")));
        Add(Do([this]() { Caption(LOCTEXT("Almost", "[Nell reads it. She almost smiles. She doesn't.]"), 3.5f); }));
        Add(Wait(3.0f));
        Add(Say({ TEXT("c3_05_nell_0070"), TEXT("c3_05_amos_0050") }));
        const FText CarryIn = LOCTEXT("CarryOffice", "Carry the table in, and set it by the north wall for Nell");
        Add(Use(CarryIn, Loose + FVector(0, -30, 80), LOCTEXT("LiftTable", "Pick up the table"), 0.0f, 170.0f));
        Add(TakeUp(Thing(TEXT("OfficeTable")), FVector(66, 0, 16)));
        Add(Do([this, Nell]()
        {
            Thing(TEXT("OfficeTable"))->SetActorRelativeRotation(FRotator(0, 90, 90)); // On its side, legs to the left: thirty inches.
            Nell->WalkTo(FVector(-90, 1250, 0), 190.0f);
        }));
        Add(Use(CarryIn, C3Office + FVector(0, -30, 60), LOCTEXT("SetOffice", "Set it down"), 0.0f, 165.0f));
        Add(PutDown(Thing(TEXT("OfficeTable")), nullptr, C3Office));
        Add(Do([this]() { Sound->PlayAt(ETNWKSynthSound::Knock, C3Office, 0.6f, 0.8f); }));
        Add(Do([Nell]() { Nell->WalkTo(FVector(-25, 1215, 0), 120.0f); }));
        Add(Wait(1.0f));
        Add(TurnToPerson(TEXT("nell")));
        Add(Say({ TEXT("c3_05_nell_0080"), TEXT("c3_05_amos_0060") }));
        Add(Wait(1.0f));
    }
    else if (Stage == TEXT("wagon"))
    {
        const auto Yard = [this]()
        {
            ShowThing(TEXT("EscapeWagon"), true);
            PlaceThing(TEXT("C3CashTin"), C3Escape + FRotator(0, 12, 0).RotateVector(FVector(98, -26, 98)), 12.0f);
            ShowPerson(TEXT("rosa"), C3Escape + FVector(-190, 140, 0), -40.0f);
        };
        if (CoverApi->IsCovered())
        {
            StageMercy(true, true);
            SetTime(9, 40);
            Sashes();
            PlaceThing(TEXT("OfficeTable"), C3Office);
            ShowThing(TEXT("C3Pencil"), true);
            PlacePlayer(FVector(0, 780, 0), -70.0f);
        }
        Yard();
        Add(UseOn(LOCTEXT("RosaWagon", "Rosa is roping a cover over a wagon in the yard. Go and see"), Rosa, FVector(0, 0, 100), LOCTEXT("AskRosa", "Ask her about it"), 250.0f, 125.0));
        Add(Do([Rosa, this]() { Rosa->LookAt(Player()); }));
        Add(Say({ TEXT("c3_05_amos_0070"), TEXT("c3_05_rosa_0020"), TEXT("c3_05_amos_0080"), TEXT("c3_05_rosa_0030") }));
        const FRotator Stands(0, 12, 0);
        Add(Use(LOCTEXT("LastRope", "Give Rosa a hand with the last rope"), C3Escape + Stands.RotateVector(FVector(-60, 95, 110)), LOCTEXT("PullRope", "Pull it tight"), 1.5f, 200.0f));
        Add(Do([this]() { Sound->PlayAt(ETNWKSynthSound::Scrape, C3Escape + FVector(0, 0, 110), 0.4f); }));
        Add(Use(LOCTEXT("UnderSeat", "Look at what she keeps under the seat"), C3Escape + Stands.RotateVector(FVector(105, 95, 100)), LOCTEXT("LookSeat", "Look under the seat"), 0.8f, 200.0f));
        Add(Do([this, Rosa]()
        {
            Caption(LOCTEXT("CashTin", "[A cash tin, and it is heavy. Blankets. Feed for two days. Nobody packs like this for a picnic.]"), 6.0f);
            Rosa->WalkTo(C3Escape + FVector(120, 260, 0), 120.0f);
        }));
        Add(Wait(4.0f));
        Add(TurnToPerson(TEXT("rosa")));
        Add(Say({ TEXT("c3_05_rosa_0040"), TEXT("c3_05_amos_0090"), TEXT("c3_05_rosa_0050") }));
        Add(Do([this]() { Caption(LOCTEXT("StillThere", "[The wagon stays by the north road, packed. Anybody can see it.]"), 4.5f); }));
        Add(Wait(4.0f));
    }
}

#undef LOCTEXT_NAMESPACE
