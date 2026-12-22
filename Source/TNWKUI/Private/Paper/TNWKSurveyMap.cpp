#include "Paper/TNWKSurveyMap.h"

#define LOCTEXT_NAMESPACE "TNWKSurveyMap"

namespace TNWKSurveyMapPrivate
{
    /** Sheet units a horse covers in a minute at a canter, fitted to MAP_DESIGN's ride times. */
    static constexpr float CanterUnitsPerMinute = 65.0f;
    static constexpr float CloseByUnits = 16.0f;

    static float Length(const TArray<FVector2f>& Points)
    {
        float Total = 0.0f;
        for (int32 Index = 1; Index < Points.Num(); ++Index) { Total += FVector2f::Distance(Points[Index - 1], Points[Index]); }
        return Total;
    }

    /** The point a share of the way along a line, and the direction there. */
    static void Along(const TArray<FVector2f>& Points, float Share, FVector2f& OutPoint, FVector2f& OutDirection)
    {
        OutPoint = Points[0];
        OutDirection = FVector2f(0.0f, -1.0f);
        float Left = FMath::Clamp(Share, 0.0f, 1.0f) * Length(Points);
        for (int32 Index = 1; Index < Points.Num(); ++Index)
        {
            const float Piece = FVector2f::Distance(Points[Index - 1], Points[Index]);
            if (Piece <= UE_KINDA_SMALL_NUMBER) { continue; }
            OutDirection = (Points[Index] - Points[Index - 1]) / Piece;
            if (Left <= Piece)
            {
                OutPoint = Points[Index - 1] + OutDirection * Left;
                return;
            }
            Left -= Piece;
            OutPoint = Points[Index];
        }
    }

    /** Degrees clockwise from north for a direction on the sheet. */
    static float HeadingOf(const FVector2f& Direction)
    {
        return FRotator3f::ClampAxis(FMath::RadiansToDegrees(FMath::Atan2(Direction.X, -Direction.Y)));
    }

    static FText Compass(float Heading)
    {
        switch (FMath::RoundToInt32(FRotator3f::ClampAxis(Heading) / 45.0f) % 8)
        {
        case 0: return LOCTEXT("North", "North");
        case 1: return LOCTEXT("NorthEast", "North-east");
        case 2: return LOCTEXT("East", "East");
        case 3: return LOCTEXT("SouthEast", "South-east");
        case 4: return LOCTEXT("South", "South");
        case 5: return LOCTEXT("SouthWest", "South-west");
        case 6: return LOCTEXT("West", "West");
        default: return LOCTEXT("NorthWest", "North-west");
        }
    }

    static FText Way(const FVector2f& From, const FVector2f& To, int32 KnownMinutes)
    {
        const float Distance = FVector2f::Distance(From, To);
        if (Distance < CloseByUnits)
        {
            return LOCTEXT("CloseBy", "Close by.");
        }
        const int32 Minutes = KnownMinutes > 0 ? KnownMinutes : FMath::Max(1, FMath::RoundToInt32(Distance / CanterUnitsPerMinute));
        return FText::Format(LOCTEXT("Way", "{0}, about {1} {1}|plural(one=minute,other=minutes) at a canter."), Compass(HeadingOf(To - From)), Minutes);
    }
}

// ---------------------------------------------------------------------------------------------------------------
// Frames

FTNWKMapFrame FTNWKMapFrame::Ground(const FBox2D& Bounds, const FVector2D& WorldAt, const FVector2f& SheetAt, float NorthYaw, float SheetUnitsPerMetre)
{
    FTNWKMapFrame Frame;
    Frame.WorldBounds = Bounds;
    Frame.WorldAnchor = WorldAt;
    Frame.SheetAnchor = SheetAt;
    Frame.North = NorthYaw;
    Frame.UnitsPerCm = SheetUnitsPerMetre / 100.0f;
    return Frame;
}

FTNWKMapFrame FTNWKMapFrame::Yard(const FBox2D& Bounds, const FVector2D& WorldAt, const FVector2f& PlanAt, float NorthYaw, float MetresPerPlanUnit)
{
    return Ground(Bounds, WorldAt, FTNWKSurveySheet::PlanToSheet(PlanAt), NorthYaw,
        FTNWKSurveySheet::SheetUnitsPerPlanUnit / FMath::Max(MetresPerPlanUnit, 0.001f));
}

FTNWKMapFrame FTNWKMapFrame::AlongRoad(const FBox2D& Bounds, const FVector2D& Start, const FVector2D& End, FName Road, float FromAlong, float ToAlong)
{
    FTNWKMapFrame Frame;
    Frame.WorldBounds = Bounds;
    Frame.WorldAnchor = Start;
    Frame.WorldEnd = End;
    Frame.RoadId = Road;
    Frame.RoadFrom = FromAlong;
    Frame.RoadTo = ToAlong;
    return Frame;
}

void FTNWKMapFrame::ToSheet(const FVector2D& World, float WorldYaw, FVector2f& OutSheet, float& OutHeading) const
{
    if (const FTNWKMapStroke* Road = FTNWKSurveySheet::Get().FindRoad(RoadId))
    {
        const FVector2D Stretch = WorldEnd - WorldAnchor;
        const double Size = FMath::Max(Stretch.SizeSquared(), 1.0);
        const float Share = static_cast<float>(FMath::Clamp(FVector2D::DotProduct(World - WorldAnchor, Stretch) / Size, 0.0, 1.0));
        FVector2f Direction;
        TNWKSurveyMapPrivate::Along(Road->Points, FMath::Lerp(RoadFrom, RoadTo, Share), OutSheet, Direction);
        // Facing along the stretch is facing along the road, whichever way the road runs on the sheet.
        const float StretchYaw = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Stretch.Y, Stretch.X)));
        const float RoadHeading = TNWKSurveyMapPrivate::HeadingOf(RoadTo >= RoadFrom ? Direction : -Direction);
        OutHeading = FRotator3f::ClampAxis(RoadHeading + WorldYaw - StretchYaw);
        return;
    }
    const double Radians = FMath::DegreesToRadians(static_cast<double>(North));
    const FVector2D NorthAxis(FMath::Cos(Radians), FMath::Sin(Radians));
    const FVector2D EastAxis(-NorthAxis.Y, NorthAxis.X); // Yaw runs clockwise from above, so east is north plus 90.
    const FVector2D Offset = World - WorldAnchor;
    OutSheet = SheetAnchor + FVector2f(static_cast<float>(FVector2D::DotProduct(Offset, EastAxis)) * UnitsPerCm,
        static_cast<float>(-FVector2D::DotProduct(Offset, NorthAxis)) * UnitsPerCm);
    OutHeading = FRotator3f::ClampAxis(WorldYaw - North);
}

bool FTNWKMapFrame::ToWorld(const FVector2f& Sheet, FVector2D& OutWorld) const
{
    if (!RoadId.IsNone() || UnitsPerCm <= 0.0f)
    {
        return false;
    }
    const double Radians = FMath::DegreesToRadians(static_cast<double>(North));
    const FVector2D NorthAxis(FMath::Cos(Radians), FMath::Sin(Radians));
    const FVector2D EastAxis(-NorthAxis.Y, NorthAxis.X);
    const FVector2f Offset = (Sheet - SheetAnchor) / UnitsPerCm;
    OutWorld = WorldAnchor + EastAxis * static_cast<double>(Offset.X) - NorthAxis * static_cast<double>(Offset.Y);
    return true;
}

// ---------------------------------------------------------------------------------------------------------------
// Marks

FString FTNWKMapMarks::ToString() const
{
    FString Out;
    for (const FName Place : Visited)
    {
        if (!Out.IsEmpty()) { Out += TEXT(","); }
        Out += Place.ToString();
    }
    if (Pin.IsSet())
    {
        Out += FString::Printf(TEXT(";%.1f;%.1f"), Pin->X, Pin->Y);
    }
    return Out;
}

FTNWKMapMarks FTNWKMapMarks::FromString(const FString& Text)
{
    FTNWKMapMarks Marks;
    TArray<FString> Parts;
    Text.ParseIntoArray(Parts, TEXT(";"), /*CullEmpty*/ false);
    if (Parts.Num() > 0)
    {
        TArray<FString> Ids;
        Parts[0].ParseIntoArray(Ids, TEXT(","));
        for (const FString& Id : Ids)
        {
            // Unknown names come from a newer or an older build; they are dropped, not kept as ghosts.
            if (FTNWKSurveySheet::Get().FindPlace(FName(*Id))) { Marks.Visited.AddUnique(FName(*Id)); }
        }
    }
    if (Parts.Num() == 3)
    {
        const FVector2f At(FCString::Atof(*Parts[1]), FCString::Atof(*Parts[2]));
        if (At.X >= 0.0f && At.Y >= 0.0f && At.X <= FTNWKSurveySheet::Width && At.Y <= FTNWKSurveySheet::Height) { Marks.Pin = At; }
    }
    return Marks;
}

// ---------------------------------------------------------------------------------------------------------------
// Model

FTNWKSurveyMapModel::FTNWKSurveyMapModel()
{
    Marks.Visited.Add(FName(TEXT("mercy")));
}

void FTNWKSurveyMapModel::SetStory(const TArray<FName>& StartedMissions, const TArray<FName>& CompletedMissions, FName InMercyState)
{
    Started.Reset();
    Started.Append(StartedMissions);
    Started.Append(CompletedMissions);
    Completed.Reset();
    Completed.Append(CompletedMissions);
    MercyState = InMercyState;
}

void FTNWKSurveyMapModel::SetMarks(const FTNWKMapMarks& InMarks)
{
    Marks = InMarks;
    Marks.Visited.AddUnique(FName(TEXT("mercy")));
}

FName FTNWKSurveyMapModel::UpdatePlayer(const FVector& WorldLocation, float WorldYaw)
{
    const FVector2D World(WorldLocation.X, WorldLocation.Y);
    bHasPlayer = false;
    for (const FTNWKMapFrame& Frame : Frames)
    {
        if (Frame.WorldBounds.IsInside(World))
        {
            Frame.ToSheet(World, WorldYaw, Player, Heading);
            bHasPlayer = true;
            break;
        }
    }
    if (!bHasPlayer)
    {
        return NAME_None;
    }
    for (const FTNWKMapPlace& Place : FTNWKSurveySheet::Get().Places)
    {
        if (FVector2f::DistSquared(Place.At, Player) <= FMath::Square(Place.VisitRadius) && MarkVisited(Place.Id))
        {
            return Place.Id;
        }
    }
    return NAME_None;
}

bool FTNWKSurveyMapModel::MarkVisited(FName Id)
{
    const FTNWKMapPlace* Place = FTNWKSurveySheet::Get().FindPlace(Id);
    if (!Place || Marks.Visited.Contains(Id) || (!Place->HiddenUntil.IsNone() && !Completed.Contains(Place->HiddenUntil)))
    {
        return false;
    }
    Marks.Visited.Add(Id);
    return true;
}

ETNWKPlaceMark FTNWKSurveyMapModel::GetMark(const FTNWKMapPlace& Place) const
{
    if (!Place.HiddenUntil.IsNone() && !Completed.Contains(Place.HiddenUntil))
    {
        return ETNWKPlaceMark::Unknown;
    }
    if (Marks.Visited.Contains(Place.Id))
    {
        return ETNWKPlaceMark::Visited;
    }
    const bool bHeardOf = Place.bHeardOfFromStart || Place.Id == Errand || (!Place.HeardOfWith.IsNone() && Started.Contains(Place.HeardOfWith));
    return bHeardOf ? ETNWKPlaceMark::HeardOf : ETNWKPlaceMark::Unknown;
}

bool FTNWKSurveyMapModel::IsStrokeShown(const FTNWKMapStroke& Stroke) const
{
    return Stroke.HiddenUntil.IsNone() || Completed.Contains(Stroke.HiddenUntil);
}

void FTNWKSurveyMapModel::SetPin(const FVector2f& Sheet)
{
    Marks.Pin = FVector2f(FMath::Clamp(Sheet.X, 0.0f, FTNWKSurveySheet::Width), FMath::Clamp(Sheet.Y, 0.0f, FTNWKSurveySheet::Height));
}

FText FTNWKSurveyMapModel::DescribeWay(const FVector2f& To) const
{
    return bHasPlayer ? TNWKSurveyMapPrivate::Way(Player, To, 0) : FText();
}

FText FTNWKSurveyMapModel::DescribeWay(const FTNWKMapPlace& Place) const
{
    if (!bHasPlayer)
    {
        return FText();
    }
    // From home, the sheet's own ride times. From anywhere else, the distance.
    const FTNWKMapPlace* Home = FTNWKSurveySheet::Get().FindPlace(FName(TEXT("mercy")));
    const bool bFromHome = Home && FVector2f::Distance(Home->At, Player) < Home->VisitRadius * 1.5f;
    return TNWKSurveyMapPrivate::Way(Player, Place.At, bFromHome ? Place.CanterMinutesFromMercy : 0);
}

const FTNWKMapPlace* FTNWKSurveyMapModel::PlaceNear(const FVector2f& Sheet, float Radius) const
{
    const FTNWKMapPlace* Best = nullptr;
    float BestSquared = FMath::Square(Radius);
    for (const FTNWKMapPlace& Place : FTNWKSurveySheet::Get().Places)
    {
        const float Squared = FVector2f::DistSquared(Place.At, Sheet);
        if (Squared <= BestSquared && GetMark(Place) != ETNWKPlaceMark::Unknown)
        {
            Best = &Place;
            BestSquared = Squared;
        }
    }
    return Best;
}

// ---------------------------------------------------------------------------------------------------------------
// View

float FTNWKMapView::PixelsPerUnit() const
{
    const float Fit = FMath::Min(Canvas.X / FTNWKSurveySheet::Width, Canvas.Y / FTNWKSurveySheet::Height);
    return FMath::Max(Fit, 0.05f) * Zoom;
}

FVector2f FTNWKMapView::ToCanvas(const FVector2f& Sheet) const
{
    return Canvas * 0.5f + (Sheet - Centre) * PixelsPerUnit();
}

FVector2f FTNWKMapView::ToSheet(const FVector2f& CanvasPoint) const
{
    return Centre + (CanvasPoint - Canvas * 0.5f) / PixelsPerUnit();
}

void FTNWKMapView::Pan(const FVector2f& CanvasPixels)
{
    Centre -= CanvasPixels / PixelsPerUnit();
    Clamp();
}

void FTNWKMapView::ZoomAt(const FVector2f& CanvasPoint, float Factor)
{
    const FVector2f Under = ToSheet(CanvasPoint);
    Zoom = FMath::Clamp(Zoom * Factor, MinZoom, MaxZoom);
    Centre = Under - (CanvasPoint - Canvas * 0.5f) / PixelsPerUnit();
    Clamp();
}

void FTNWKMapView::Clamp()
{
    Zoom = FMath::Clamp(Zoom, MinZoom, MaxZoom);
    const FVector2f Half = Canvas * 0.5f / PixelsPerUnit();
    const auto Keep = [](float Value, float HalfWindow, float Size)
    {
        return HalfWindow * 2.0f >= Size ? Size * 0.5f : FMath::Clamp(Value, HalfWindow, Size - HalfWindow);
    };
    Centre.X = Keep(Centre.X, Half.X, FTNWKSurveySheet::Width);
    Centre.Y = Keep(Centre.Y, Half.Y, FTNWKSurveySheet::Height);
}

#undef LOCTEXT_NAMESPACE
