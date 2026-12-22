// The Names We Keep: unofficial fan concept. The survey sheet of the Mercy valley (US-UI-03): what is drawn on it, where
// the player stands on it, and what they have marked. Places and positions come from docs/MAP_DESIGN.html; the drawing is
// original. No widget here, so all of it runs in tests.
//
// Sheet units are MAP_DESIGN's own (x right is east, y down is south), about 5.2 m each.

#pragma once

#include "CoreMinimal.h"
#include "Misc/Optional.h"

enum class ETNWKPlaceKind : uint8
{
    /** Mercy. */
    Home,
    /** A named place the story uses. */
    Place,
    /** A smaller one: its name shows once the sheet is held closer, or once it has been visited. */
    Small,
    /** A station or a town on the railway. */
    Station
};

/** How well the player knows a place. */
enum class ETNWKPlaceMark : uint8
{
    /** Not on the sheet. */
    Unknown,
    /** Told about: pencilled in, with an open mark. */
    HeardOf,
    /** Been there: inked in. */
    Visited
};

enum class ETNWKLabelSide : uint8
{
    Left,
    Centre,
    Right
};

struct TNWKUI_API FTNWKMapPlace
{
    FName Id;
    FText Name;
    /** One plain line for the notebook and the edge of the sheet. */
    FText Note;
    FVector2f At = FVector2f::ZeroVector;
    /** Baseline anchor of the name, from the mark, in reference pixels at any zoom. */
    FVector2f LabelOffset = FVector2f::ZeroVector;
    ETNWKLabelSide Label = ETNWKLabelSide::Right;
    ETNWKPlaceKind Kind = ETNWKPlaceKind::Place;
    /** Sheet units. Coming this close marks the place as visited. */
    float VisitRadius = 12.0f;
    /** Not on the sheet, however close the player rides, until this mission is complete (Lark Siding after C3_03). */
    FName HiddenUntil;
    /** Told about from the start, or once this mission has started. */
    bool bHeardOfFromStart = false;
    FName HeardOfWith;
    /** Ride time from Mercy at a canter (MAP_DESIGN.html), or 0 when the page gives none. */
    int32 CanterMinutesFromMercy = 0;
};

enum class ETNWKMapInk : uint8
{
    Contour,
    Water,
    Rail,
    /** A line no longer worked: thinner, with every other tie missing. */
    OldRail,
    Road,
    Trail,
    Tree
};

struct TNWKUI_API FTNWKMapStroke
{
    ETNWKMapInk Ink = ETNWKMapInk::Road;
    float WidthPx = 2.0f;
    /** Names a road for FTNWKMapFrame::AlongRoad. */
    FName Id;
    FName HiddenUntil;
    TArray<FVector2f> Points;
};

/** Names of country and water, and notes at the sheet's edge. */
struct TNWKUI_API FTNWKMapLabel
{
    FText Text;
    FVector2f At = FVector2f::ZeroVector;
    float SizePx = 20.0f;
    bool bWater = false;
};

/** One building on Mercy's plan, in the plan's own units (MAP_DESIGN.html, Mercy town plan). */
struct TNWKUI_API FTNWKPlanBuilding
{
    FName Id;
    FText Name;
    FVector2f TopLeft = FVector2f::ZeroVector;
    FVector2f Size = FVector2f::ZeroVector;
    bool bRound = false;
};

/** How a building is drawn for the town's present state (the mercy.layer variant). */
enum class ETNWKPlanDrawing : uint8
{
    Solid,
    /** Standing, not finished: dashed. */
    Unfinished,
    /** Solid with window ticks. */
    Windows,
    /** Standing empty: thin outline, no name. */
    Empty
};

struct TNWKUI_API FTNWKSurveySheet
{
    static constexpr float Width = 1100.0f;
    static constexpr float Height = 860.0f;
    static constexpr float MetresPerUnit = 5.2f;

    TArray<FTNWKMapPlace> Places;
    TArray<FTNWKMapStroke> Strokes;
    TArray<FTNWKMapLabel> Labels;
    TArray<FTNWKPlanBuilding> Mercy;

    /** The one sheet; built the first time it is asked for. */
    static const FTNWKSurveySheet& Get();

    const FTNWKMapPlace* FindPlace(FName Id) const;
    const FTNWKMapStroke* FindRoad(FName Id) const;

    /** Mercy's plan units to sheet units; the middle of the yard is Mercy's mark. */
    static FVector2f PlanToSheet(const FVector2f& Plan);
    static constexpr float SheetUnitsPerPlanUnit = 0.03f;

    static ETNWKPlanDrawing DrawingFor(FName Building, FName MercyState);
};

/**
 * Places part of the world on the sheet. The valley is one frame. While sets stand apart (the grey-box opening), each set
 * is its own frame, and a stretch of road can be laid along a road on the sheet.
 */
struct TNWKUI_API FTNWKMapFrame
{
    /** World area this frame answers for, in centimetres. The first frame that contains the player is used. */
    FBox2D WorldBounds = FBox2D(ForceInit);

    /** A patch of ground. NorthYaw is the world yaw that points north on the sheet. */
    static FTNWKMapFrame Ground(const FBox2D& WorldBounds, const FVector2D& WorldAt, const FVector2f& SheetAt, float NorthYaw,
        float SheetUnitsPerMetre = 1.0f / FTNWKSurveySheet::MetresPerUnit);

    /** Mercy's yard laid over the town plan, so the marker stands in the right room. MetresPerPlanUnit fits the set. */
    static FTNWKMapFrame Yard(const FBox2D& WorldBounds, const FVector2D& WorldAt, const FVector2f& PlanAt, float NorthYaw, float MetresPerPlanUnit);

    /** A straight stretch of world from Start to End, laid along part of a named road (0 is where the road leaves Mercy). */
    static FTNWKMapFrame AlongRoad(const FBox2D& WorldBounds, const FVector2D& Start, const FVector2D& End, FName Road, float FromAlong = 0.0f,
        float ToAlong = 1.0f);

    /** Sheet position and heading (degrees clockwise from north). */
    void ToSheet(const FVector2D& World, float WorldYaw, FVector2f& OutSheet, float& OutHeading) const;
    /** World position of a sheet point. Only patches of ground can answer. */
    bool ToWorld(const FVector2f& Sheet, FVector2D& OutWorld) const;

private:
    FVector2D WorldAnchor = FVector2D::ZeroVector;
    FVector2D WorldEnd = FVector2D::ZeroVector;
    FVector2f SheetAnchor = FVector2f::ZeroVector;
    float UnitsPerCm = 0.0f;
    float North = 0.0f;
    FName RoadId;
    float RoadFrom = 0.0f;
    float RoadTo = 1.0f;
};

/** What the player has made of the sheet. Keep this with the save. */
struct TNWKUI_API FTNWKMapMarks
{
    TArray<FName> Visited;
    TOptional<FVector2f> Pin;

    FString ToString() const;
    static FTNWKMapMarks FromString(const FString& Text);
};

/** The map as this playthrough knows it. */
class TNWKUI_API FTNWKSurveyMapModel
{
public:
    FTNWKSurveyMapModel();

    /** World-to-sheet frames, most particular first. */
    TArray<FTNWKMapFrame> Frames;

    /** Missions decide what has been heard of and what is still hidden. Started includes complete ones. */
    void SetStory(const TArray<FName>& StartedMissions, const TArray<FName>& CompletedMissions, FName InMercyState);
    FName GetMercyState() const { return MercyState; }

    /**
     * Call a few times a second. Moves the marker and marks places as the player comes to them. Returns the place reached for
     * the first time, or NAME_None. Costs a walk over the places and allocates only when one is reached.
     */
    FName UpdatePlayer(const FVector& WorldLocation, float WorldYaw);
    /** Marks a place without going there: a scene took the player inside. Returns true the first time. */
    bool MarkVisited(FName Place);

    bool HasPlayer() const { return bHasPlayer; }
    const FVector2f& GetPlayer() const { return Player; }
    /** Degrees clockwise from north. */
    float GetHeading() const { return Heading; }

    /** Somebody or a signpost has named a place: it is pencilled in. Whoever says so keeps it; it is not in GetMarks(). */
    void HearOf(FName Place) { Told.Add(Place); }

    /**
     * Draws the roads and the creek where the world really has them. Inside Frame's bounds the sheet's own roads (and its
     * creek, when one is given) make way; outside, they carry on. Points are world centimetres. Call once per level.
     */
    void SetSurvey(const FTNWKMapFrame& Frame, const TArray<TArray<FVector2D>>& Roads, const TArray<FVector2D>& Creek);
    const TArray<FTNWKMapStroke>& GetSurvey() const { return Survey; }

    ETNWKPlaceMark GetMark(const FTNWKMapPlace& Place) const;
    bool IsStrokeShown(const FTNWKMapStroke& Stroke) const;

    /** Where the current errand is, ringed in pencil. NAME_None when there is none. */
    void SetErrand(FName Place) { Errand = Place; }
    FName GetErrand() const { return Errand; }

    void SetPin(const FVector2f& Sheet);
    void ClearPin() { Marks.Pin.Reset(); }
    const TOptional<FVector2f>& GetPin() const { return Marks.Pin; }

    const FTNWKMapMarks& GetMarks() const { return Marks; }
    void SetMarks(const FTNWKMapMarks& InMarks);

    /** "North-west, about 4 minutes at a canter." From the player's position; empty when it is not known. */
    FText DescribeWay(const FVector2f& To) const;
    FText DescribeWay(const FTNWKMapPlace& Place) const;

    /** The nearest known place within Radius sheet units, or nullptr. */
    const FTNWKMapPlace* PlaceNear(const FVector2f& Sheet, float Radius) const;

private:
    FTNWKMapMarks Marks;
    TSet<FName> Started;
    TSet<FName> Completed;
    TSet<FName> Told;
    TArray<FTNWKMapStroke> Survey;
    bool bSurveyedWater = false;
    FName MercyState;
    FName Errand;
    FVector2f Player = FVector2f::ZeroVector;
    float Heading = 0.0f;
    bool bHasPlayer = false;
};

/** The window onto the sheet: pan and zoom. Canvas values are the widget's reference pixels. */
struct TNWKUI_API FTNWKMapView
{
    /** 1 shows the whole sheet. */
    static constexpr float MinZoom = 1.0f;
    static constexpr float MaxZoom = 20.0f;

    FVector2f Canvas = FVector2f(1200.0f, 800.0f);
    FVector2f Centre = FVector2f(FTNWKSurveySheet::Width * 0.5f, FTNWKSurveySheet::Height * 0.5f);
    float Zoom = 1.0f;

    float PixelsPerUnit() const;
    FVector2f ToCanvas(const FVector2f& Sheet) const;
    FVector2f ToSheet(const FVector2f& CanvasPoint) const;
    void Pan(const FVector2f& CanvasPixels);
    /** Zooms so that the point under the pointer stays under it. */
    void ZoomAt(const FVector2f& CanvasPoint, float Factor);
    /** Keeps some of the sheet in the window. */
    void Clamp();
};
