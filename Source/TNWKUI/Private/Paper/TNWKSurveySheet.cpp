// The drawing itself: docs/MAP_DESIGN.html's places, creek, roads and contour rings, as data.

#include "Paper/TNWKSurveyMap.h"

#define LOCTEXT_NAMESPACE "TNWKSurveySheet"

namespace TNWKSurveySheetPrivate
{
    static const FVector2f MercyAt(215.0f, 275.0f);
    /** The middle of the yard on the town plan. */
    static const FVector2f PlanCentre(520.0f, 320.0f);

    /** Appends a cubic Bezier from the last point. */
    static void Curve(TArray<FVector2f>& Points, const FVector2f& A, const FVector2f& B, const FVector2f& End)
    {
        const FVector2f Start = Points.Last();
        constexpr int32 Steps = 10;
        for (int32 Step = 1; Step <= Steps; ++Step)
        {
            const float T = static_cast<float>(Step) / Steps;
            const float U = 1.0f - T;
            Points.Add(Start * (U * U * U) + A * (3.0f * U * U * T) + B * (3.0f * U * T * T) + End * (T * T * T));
        }
    }

    /** Cuts long straights and gives them the small unsteadiness of a hand. Ends stay exactly where they were. */
    static TArray<FVector2f> ByHand(const TArray<FVector2f>& Points, FRandomStream& Random, float Wobble)
    {
        TArray<FVector2f> Out;
        for (int32 Index = 0; Index + 1 < Points.Num(); ++Index)
        {
            const FVector2f From = Points[Index];
            const FVector2f To = Points[Index + 1];
            const float Length = FVector2f::Distance(From, To);
            const int32 Pieces = FMath::Max(1, FMath::RoundToInt32(Length / 18.0f));
            const FVector2f Along = (To - From) / FMath::Max(Length, 0.001f);
            const FVector2f Side(-Along.Y, Along.X);
            for (int32 Piece = 0; Piece < Pieces; ++Piece)
            {
                const float Off = Piece == 0 ? 0.0f : Random.FRandRange(-Wobble, Wobble);
                Out.Add(FMath::Lerp(From, To, static_cast<float>(Piece) / static_cast<float>(Pieces)) + Side * Off);
            }
        }
        Out.Add(Points.Last());
        return Out;
    }

    static void AddStroke(FTNWKSurveySheet& Sheet, ETNWKMapInk Ink, float WidthPx, TArray<FVector2f>&& Points, FName Id = NAME_None, FName HiddenUntil = NAME_None)
    {
        FTNWKMapStroke& Stroke = Sheet.Strokes.AddDefaulted_GetRef();
        Stroke.Ink = Ink;
        Stroke.WidthPx = WidthPx;
        Stroke.Points = MoveTemp(Points);
        Stroke.Id = Id;
        Stroke.HiddenUntil = HiddenUntil;
    }

    static void AddContours(FTNWKSurveySheet& Sheet)
    {
        struct FPeak { FVector2f At; float Radius; };
        static const FPeak Peaks[] = {
            { { 82.0f, 150.0f }, 50.0f }, { { 280.0f, 50.0f }, 40.0f }, { { 480.0f, 160.0f }, 50.0f }, { { 320.0f, 630.0f }, 60.0f },
            { { 540.0f, 660.0f }, 80.0f }, { { 640.0f, 90.0f }, 42.0f }, { { 1010.0f, 90.0f }, 46.0f }, { { 800.0f, 700.0f }, 70.0f } };
        FRandomStream Random(7);
        for (const FPeak& Peak : Peaks)
        {
            constexpr int32 Corners = 14;
            float Shape[Corners];
            for (float& Each : Shape) { Each = 0.82f + Random.FRand() * 0.32f; }
            for (int32 Ring = 1; Ring <= 4; ++Ring)
            {
                const float Part = static_cast<float>(Ring) / 4.0f;
                const auto Corner = [&](int32 Index)
                {
                    const int32 At = Index % Corners;
                    const float Angle = UE_TWO_PI * static_cast<float>(At) / Corners;
                    const float Radius = Peak.Radius * Part * (1.0f + (Shape[At] - 1.0f) * Part);
                    return Peak.At + FVector2f(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius * 0.78f);
                };
                // Rounded corners: each side's middle to the next, bending through the corner between.
                TArray<FVector2f> Points;
                Points.Reserve(Corners * 4 + 1);
                for (int32 Index = 0; Index < Corners; ++Index)
                {
                    const FVector2f Before = (Corner(Index) + Corner(Index + 1)) * 0.5f;
                    const FVector2f Bend = Corner(Index + 1);
                    const FVector2f After = (Corner(Index + 1) + Corner(Index + 2)) * 0.5f;
                    for (int32 Step = 0; Step < 4; ++Step)
                    {
                        const float T = static_cast<float>(Step) / 4.0f;
                        const float U = 1.0f - T;
                        Points.Add(Before * (U * U) + Bend * (2.0f * U * T) + After * (T * T));
                    }
                }
                const FVector2f First = Points[0];
                Points.Add(First);
                AddStroke(Sheet, ETNWKMapInk::Contour, 1.6f, MoveTemp(Points));
            }
        }
    }

    static void AddTrees(FTNWKSurveySheet& Sheet)
    {
        // Pines on the north slope and along the logging line, clear of the roads and the creek.
        struct FStand { FVector2f At; FVector2f Reach; int32 Count; };
        static const FStand Stands[] = {
            { { 375.0f, 165.0f }, { 75.0f, 60.0f }, 20 }, { { 215.0f, 690.0f }, { 85.0f, 60.0f }, 20 }, { { 575.0f, 215.0f }, { 45.0f, 45.0f }, 10 },
            { { 205.0f, 45.0f }, { 32.0f, 30.0f }, 7 }, { { 460.0f, 575.0f }, { 80.0f, 35.0f }, 11 } };
        TArray<FVector2f> Avoid;
        for (const FTNWKMapStroke& Stroke : Sheet.Strokes)
        {
            if (Stroke.Ink != ETNWKMapInk::Contour) { Avoid.Append(Stroke.Points); }
        }
        for (const FTNWKMapPlace& Place : Sheet.Places) { Avoid.Add(Place.At); }
        FRandomStream Random(1903);
        for (const FStand& Stand : Stands)
        {
            for (int32 Tree = 0; Tree < Stand.Count; ++Tree)
            {
                const FVector2f At = Stand.At + FVector2f(Random.FRandRange(-1.0f, 1.0f) * Stand.Reach.X, Random.FRandRange(-1.0f, 1.0f) * Stand.Reach.Y);
                const float High = Random.FRandRange(7.0f, 10.0f);
                if (Avoid.ContainsByPredicate([&At](const FVector2f& Each) { return FVector2f::DistSquared(Each, At) < 196.0f; })) { continue; }
                AddStroke(Sheet, ETNWKMapInk::Tree, 1.4f, TArray<FVector2f>{ At, At - FVector2f(0.0f, High), At + FVector2f(-3.0f, -High * 0.35f),
                    At + FVector2f(3.0f, -High * 0.35f), At - FVector2f(0.0f, High) });
            }
        }
    }

    static void AddPlaces(FTNWKSurveySheet& Sheet)
    {
        const auto Add = [&Sheet](const TCHAR* Id, const FText& Name, const FText& Note, float X, float Y, float LabelX, float LabelY,
            ETNWKLabelSide Side, ETNWKPlaceKind Kind) -> FTNWKMapPlace&
        {
            FTNWKMapPlace& Place = Sheet.Places.AddDefaulted_GetRef();
            Place.Id = FName(Id);
            Place.Name = Name;
            Place.Note = Note;
            Place.At = FVector2f(X, Y);
            Place.LabelOffset = FVector2f(LabelX - X, LabelY - Y);
            Place.Label = Side;
            Place.Kind = Kind;
            return Place;
        };
        using enum ETNWKLabelSide;

        // Names and positions: MAP_DESIGN.html. Notes: NEW LINES for the writers, cut from that page's place catalogue.
        {
            FTNWKMapPlace& P = Add(TEXT("mercy"), LOCTEXT("Mercy", "Mercy"), LOCTEXT("MercyNote", "Home. The reading room, the press, the yard."),
                215, 275, 196, 283, Left, ETNWKPlaceKind::Home);
            P.bHeardOfFromStart = true;
            P.VisitRadius = 16.0f;
        }
        {
            FTNWKMapPlace& P = Add(TEXT("sunday_pool"), LOCTEXT("SundayPool", "Sunday Pool"), LOCTEXT("SundayPoolNote", "Up the creek from Mercy. Fish in it."),
                198, 170, 212, 176, Right, ETNWKPlaceKind::Small);
            P.bHeardOfFromStart = true;
        }
        {
            FTNWKMapPlace& P = Add(TEXT("lindqvist_claim"), LOCTEXT("Lindqvist", "Lindqvist claim"), LOCTEXT("LindqvistNote", "Greta and Anders Lindqvist's land, on the north slope."),
                300, 200, 315, 206, Right, ETNWKPlaceKind::Small);
            P.HeardOfWith = FName(TEXT("C2_02"));
        }
        {
            FTNWKMapPlace& P = Add(TEXT("black_creek_archive"), LOCTEXT("Archive", "Black Creek archive"), LOCTEXT("ArchiveNote", "The company's records house. Brick, and still standing."),
                390, 330, 402, 356, Right, ETNWKPlaceKind::Place);
            P.HeardOfWith = FName(TEXT("C2_04"));
            P.CanterMinutesFromMercy = 3;
        }
        {
            FTNWKMapPlace& P = Add(TEXT("black_creek_ruins"), LOCTEXT("Ruins", "Black Creek ruins"), LOCTEXT("RuinsNote", "What is left of the company settlement."),
                380, 430, 364, 445, Left, ETNWKPlaceKind::Place);
            P.HeardOfWith = FName(TEXT("P02"));
        }
        {
            FTNWKMapPlace& P = Add(TEXT("sixmile_cut"), LOCTEXT("Sixmile", "Sixmile Cut"), LOCTEXT("SixmileNote", "Meridian's timber railhead."),
                530, 320, 530, 292, Centre, ETNWKPlaceKind::Place);
            P.bHeardOfFromStart = true;
            P.CanterMinutesFromMercy = 5;
        }
        {
            FTNWKMapPlace& P = Add(TEXT("dry_pass"), LOCTEXT("DryPass", "Dry pass"), LOCTEXT("DryPassNote", "Where the Riggs road goes between the rocks."),
                300, 288, 300, 272, Centre, ETNWKPlaceKind::Small);
            P.HeardOfWith = FName(TEXT("C1_01"));
        }
        {
            FTNWKMapPlace& P = Add(TEXT("hollow_pass"), LOCTEXT("HollowPass", "Hollow Pass"), LOCTEXT("HollowPassNote", "The road north, out of the county."),
                152, 100, 168, 106, Right, ETNWKPlaceKind::Place);
            P.bHeardOfFromStart = true;
            P.CanterMinutesFromMercy = 4;
        }
        {
            FTNWKMapPlace& P = Add(TEXT("line_shack"), LOCTEXT("LineShack", "Line shack"), LOCTEXT("LineShackNote", "A roof on the north road, past the pass."),
                112, 38, 128, 44, Right, ETNWKPlaceKind::Small);
            P.HeardOfWith = FName(TEXT("C5_01"));
        }
        {
            FTNWKMapPlace& P = Add(TEXT("lark_siding"), LOCTEXT("LarkSiding", "Lark Siding"), LOCTEXT("LarkSidingNote", "A flag stop, a mill, and flat land for houses."),
                92, 600, 110, 592, Right, ETNWKPlaceKind::Place);
            P.HiddenUntil = FName(TEXT("C3_03"));
            P.HeardOfWith = FName(TEXT("C3_03"));
            P.CanterMinutesFromMercy = 5;
        }
        {
            FTNWKMapPlace& P = Add(TEXT("riggs_junction"), LOCTEXT("Junction", "Riggs Junction"), LOCTEXT("JunctionNote", "Where the company's spur leaves the line."),
                840, 262, 826, 246, Left, ETNWKPlaceKind::Small);
            P.HeardOfWith = FName(TEXT("C4_02"));
        }
        {
            FTNWKMapPlace& P = Add(TEXT("riggs_station"), LOCTEXT("Riggs", "Riggs Station"), LOCTEXT("RiggsNote", "Mail, telegraph and the train."),
                900, 250, 918, 238, Right, ETNWKPlaceKind::Station);
            P.bHeardOfFromStart = true;
            P.CanterMinutesFromMercy = 8;
        }
        {
            FTNWKMapPlace& P = Add(TEXT("cinder_row"), LOCTEXT("CinderRow", "Cinder Row"), LOCTEXT("CinderRowNote", "A few houses and Bertha Kells's laundry."),
                965, 288, 980, 300, Right, ETNWKPlaceKind::Small);
            P.HeardOfWith = FName(TEXT("C2_01"));
        }
        {
            FTNWKMapPlace& P = Add(TEXT("price_cottage"), LOCTEXT("PriceCottage", "Price cottage"), LOCTEXT("PriceCottageNote", "Nathan, June and Archie's place."),
                1005, 205, 1005, 190, Centre, ETNWKPlaceKind::Small);
            P.HeardOfWith = FName(TEXT("C1_02"));
        }
        {
            FTNWKMapPlace& P = Add(TEXT("strawberry"), LOCTEXT("Strawberry", "Strawberry"), LOCTEXT("StrawberryNote", "Supplies and gossip."),
                760, 150, 760, 128, Centre, ETNWKPlaceKind::Station);
            P.bHeardOfFromStart = true;
            P.CanterMinutesFromMercy = 10;
        }
    }

    static void AddMercyPlan(FTNWKSurveySheet& Sheet)
    {
        const auto Add = [&Sheet](const TCHAR* Id, const FText& Name, float X, float Y, float W, float H, bool bRound = false)
        {
            FTNWKPlanBuilding& Building = Sheet.Mercy.AddDefaulted_GetRef();
            Building.Id = FName(Id);
            Building.Name = Name;
            Building.TopLeft = FVector2f(X, Y);
            Building.Size = FVector2f(W, H);
            Building.bRound = bRound;
        };
        Add(TEXT("reading_room"), LOCTEXT("ReadingRoom", "Reading room"), 420, 90, 220, 110);
        Add(TEXT("press_room"), LOCTEXT("PressRoom", "Press room"), 640, 90, 120, 110);
        Add(TEXT("bunkhouse"), LOCTEXT("Bunkhouse", "Bunkhouse"), 210, 190, 140, 180);
        Add(TEXT("cookhouse"), LOCTEXT("Cookhouse", "Cookhouse"), 700, 240, 120, 90);
        Add(TEXT("wards_office"), LOCTEXT("WardsOffice", "Ward's office"), 420, 450, 170, 80);
        Add(TEXT("wagon_yard"), LOCTEXT("WagonYard", "Wagon yard"), 700, 450, 220, 130);
        Add(TEXT("cottage_1"), FText(), 200, 572, 60, 44);
        Add(TEXT("cottage_2"), FText(), 280, 572, 60, 44);
        Add(TEXT("cottage_3"), LOCTEXT("Cottages", "Cottages"), 360, 572, 60, 44);
        Add(TEXT("cottage_4"), FText(), 440, 572, 60, 44);
        Add(TEXT("cottage_5"), FText(), 520, 572, 60, 44);
        Add(TEXT("water_tower"), LOCTEXT("WaterTower", "Water tower"), 806, 81, 48, 48, true);
        Add(TEXT("trough"), FText(), 495, 300, 70, 16);
    }

    static FTNWKSurveySheet Draw()
    {
        FTNWKSurveySheet Sheet;
        FRandomStream Random(36);
        AddContours(Sheet);

        // The creek, from the pool above Mercy down the valley.
        {
            TArray<FVector2f> Creek = { { 160.0f, 110.0f } };
            Curve(Creek, { 176.0f, 150.0f }, { 200.0f, 222.0f }, { 238.0f, 268.0f });
            Curve(Creek, { 254.0f, 300.0f }, { 270.0f, 340.0f }, { 300.0f, 378.0f });
            Curve(Creek, { 330.0f, 410.0f }, { 350.0f, 422.0f }, { 372.0f, 430.0f });
            Curve(Creek, { 430.0f, 456.0f }, { 520.0f, 470.0f }, { 600.0f, 480.0f });
            Curve(Creek, { 640.0f, 486.0f }, { 690.0f, 502.0f }, { 780.0f, 528.0f });
            AddStroke(Sheet, ETNWKMapInk::Water, 5.0f, MoveTemp(Creek));
        }

        // The railway: the old line past Riggs, the company's live spur, and the rusted stretch on to Mercy.
        AddStroke(Sheet, ETNWKMapInk::Rail, 3.0f, ByHand({ { 1080.0f, 0.0f }, { 930.0f, 110.0f }, { 900.0f, 250.0f }, { 980.0f, 365.0f }, { 1100.0f, 440.0f } }, Random, 1.0f));
        AddStroke(Sheet, ETNWKMapInk::Rail, 3.0f, ByHand({ { 900.0f, 250.0f }, { 840.0f, 262.0f }, { 660.0f, 300.0f }, { 530.0f, 320.0f }, { 390.0f, 330.0f } }, Random, 1.0f));
        AddStroke(Sheet, ETNWKMapInk::OldRail, 2.0f, ByHand({ { 390.0f, 330.0f }, { 228.0f, 283.0f } }, Random, 1.0f));
        AddStroke(Sheet, ETNWKMapInk::Rail, 3.0f, ByHand({ { 0.0f, 560.0f }, { 92.0f, 600.0f }, { 130.0f, 860.0f } }, Random, 1.0f), NAME_None, FName(TEXT("C3_03")));

        // Roads. Each starts at Mercy where it can.
        AddStroke(Sheet, ETNWKMapInk::Road, 2.4f, ByHand({ { 215.0f, 262.0f }, { 300.0f, 288.0f }, { 390.0f, 316.0f }, { 530.0f, 306.0f }, { 650.0f, 288.0f },
            { 700.0f, 304.0f }, { 840.0f, 276.0f }, { 900.0f, 264.0f } }, Random, 1.6f), FName(TEXT("riggs_road")));
        {
            TArray<FVector2f> North = { { 210.0f, 262.0f } };
            Curve(North, { 196.0f, 200.0f }, { 170.0f, 150.0f }, { 152.0f, 100.0f });
            North.Add({ 112.0f, 38.0f });
            North.Add({ 100.0f, 0.0f });
            AddStroke(Sheet, ETNWKMapInk::Road, 2.4f, MoveTemp(North), FName(TEXT("north_road")));
        }
        {
            TArray<FVector2f> West = { { 206.0f, 284.0f } };
            Curve(West, { 170.0f, 360.0f }, { 152.0f, 430.0f }, { 140.0f, 470.0f });
            Curve(West, { 120.0f, 530.0f }, { 102.0f, 570.0f }, { 92.0f, 600.0f });
            AddStroke(Sheet, ETNWKMapInk::Road, 2.4f, MoveTemp(West), FName(TEXT("west_road")));
        }
        AddStroke(Sheet, ETNWKMapInk::Trail, 1.8f, ByHand({ { 390.0f, 330.0f }, { 380.0f, 430.0f } }, Random, 1.6f), FName(TEXT("ruins_trail")));
        AddStroke(Sheet, ETNWKMapInk::Trail, 1.8f, ByHand({ { 300.0f, 288.0f }, { 296.0f, 245.0f }, { 300.0f, 200.0f } }, Random, 1.6f), FName(TEXT("claim_trail")));
        AddStroke(Sheet, ETNWKMapInk::Road, 2.4f, ByHand({ { 900.0f, 250.0f }, { 830.0f, 195.0f }, { 760.0f, 150.0f } }, Random, 1.6f), FName(TEXT("strawberry_road")));

        AddPlaces(Sheet);
        AddMercyPlan(Sheet);
        AddTrees(Sheet);

        const auto Label = [&Sheet](const FText& Text, float X, float Y, float Px, bool bWater = false)
        {
            FTNWKMapLabel& Each = Sheet.Labels.AddDefaulted_GetRef();
            Each.Text = Text;
            Each.At = FVector2f(X, Y);
            Each.SizePx = Px;
            Each.bWater = bWater;
        };
        Label(LOCTEXT("Valley", "Mercy Valley"), 330, 780, 40);
        Label(LOCTEXT("BlackCreek", "Black Creek"), 505, 498, 20, true);
        Label(LOCTEXT("ToBlackwater", "To Blackwater, by train"), 960, 452, 20);
        return Sheet;
    }
}

const FTNWKSurveySheet& FTNWKSurveySheet::Get()
{
    static const FTNWKSurveySheet Sheet = TNWKSurveySheetPrivate::Draw();
    return Sheet;
}

const FTNWKMapPlace* FTNWKSurveySheet::FindPlace(FName Id) const
{
    return Places.FindByPredicate([Id](const FTNWKMapPlace& Each) { return Each.Id == Id; });
}

const FTNWKMapStroke* FTNWKSurveySheet::FindRoad(FName Id) const
{
    return Id.IsNone() ? nullptr : Strokes.FindByPredicate([Id](const FTNWKMapStroke& Each) { return Each.Id == Id; });
}

FVector2f FTNWKSurveySheet::PlanToSheet(const FVector2f& Plan)
{
    return TNWKSurveySheetPrivate::MercyAt + (Plan - TNWKSurveySheetPrivate::PlanCentre) * SheetUnitsPerPlanUnit;
}

ETNWKPlanDrawing FTNWKSurveySheet::DrawingFor(FName Building, FName MercyState)
{
    // mercy.layer's variants, in story order (world-state/data/objects.json). Nothing here says how well anyone did.
    static const FName ReadingRoom(TEXT("reading_room"));
    static const FName PressRoom(TEXT("press_room"));
    const bool bUnfinished = MercyState.IsNone() || MercyState == FName(TEXT("unfinished"));
    if (MercyState == FName(TEXT("evacuated")) || MercyState == FName(TEXT("1910_abandoned")))
    {
        return ETNWKPlanDrawing::Empty;
    }
    if (Building == ReadingRoom)
    {
        return bUnfinished || MercyState == FName(TEXT("press_room")) ? ETNWKPlanDrawing::Unfinished : ETNWKPlanDrawing::Windows;
    }
    if (Building == PressRoom)
    {
        return bUnfinished ? ETNWKPlanDrawing::Unfinished : ETNWKPlanDrawing::Solid;
    }
    return ETNWKPlanDrawing::Solid;
}

#undef LOCTEXT_NAMESPACE
