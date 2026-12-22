#include "Paper/STNWKSurveyMap.h"

#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/Events.h"
#include "Paper/TNWKPaperWidgets.h"
#include "Prompts/STNWKSymbol.h"
#include "Rendering/DrawElements.h"

using namespace TNWKCoverLayout;

namespace TNWKSurveyMapPaint
{
    static constexpr float PanPixelsPerSecond = 900.0f;
    static constexpr float ZoomPerSecond = 3.0f;
    static constexpr float ClickPx = 6.0f;
    static constexpr float PickPx = 30.0f;
    static constexpr float SmallNamesZoom = 1.5f;
    /** From here on Mercy is a town plan, not a mark. */
    static constexpr float PlanZoom = 5.0f;
    static constexpr float PlanNamesZoom = 10.0f;

    static FLinearColor ContourInk() { return Hex(TEXT("8A5A2B"), 0.55f); }
    static FLinearColor WaterInk() { return Hex(TEXT("6E9BB8")); }
    /** Names of water: darker than the water itself, for contrast on paper. */
    static FLinearColor WaterName() { return Hex(TEXT("3F6F8F")); }

    static bool IsPanKey(const FKey& Key, FVector2f& OutDirection)
    {
        if (Key == EKeys::Left || Key == EKeys::A) { OutDirection = FVector2f(-1.0f, 0.0f); return true; }
        if (Key == EKeys::Right || Key == EKeys::D) { OutDirection = FVector2f(1.0f, 0.0f); return true; }
        if (Key == EKeys::Up || Key == EKeys::W) { OutDirection = FVector2f(0.0f, -1.0f); return true; }
        if (Key == EKeys::Down || Key == EKeys::S) { OutDirection = FVector2f(0.0f, 1.0f); return true; }
        return false;
    }

    static bool IsNearer(const FKey& Key) { return Key == EKeys::Equals || Key == EKeys::Add; }
    static bool IsFarther(const FKey& Key) { return Key == EKeys::Hyphen || Key == EKeys::Subtract; }
}

struct STNWKSurveyMap::FCanvas
{
    FSlateWindowElementList& Out;
    const FGeometry& Geometry;
    int32 Layer;
    FVector2f Size;

    bool Shows(const FVector2f& Point, float Margin) const
    {
        return Point.X > -Margin && Point.Y > -Margin && Point.X < Size.X + Margin && Point.Y < Size.Y + Margin;
    }
};

void STNWKSurveyMap::Construct(const FArguments& InArgs)
{
    Visuals = InArgs._Visuals;
    Model = InArgs._Model;
    OnMarksChanged = InArgs._OnMarksChanged;
    SetClipping(EWidgetClipping::ClipToBounds);
}

// ---------------------------------------------------------------------------------------------------------------
// Drawing

int32 STNWKSurveyMap::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
    FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
    const FCanvas Canvas{ OutDrawElements, AllottedGeometry, LayerId, FVector2f(AllottedGeometry.GetLocalSize()) };
    TNWKInk::Fill(OutDrawElements, LayerId, AllottedGeometry, FVector2f::ZeroVector, Canvas.Size, Paper());

    // The edge of the sheet: a thin double line, as a surveyor rules it.
    const FVector2f TopLeft = View.ToCanvas(FVector2f::ZeroVector);
    const FVector2f Far = View.ToCanvas(FVector2f(FTNWKSurveySheet::Width, FTNWKSurveySheet::Height));
    for (const float Inset : { 3.0f, 8.0f })
    {
        TNWKInk::Path(OutDrawElements, LayerId + 1, AllottedGeometry, TArray<FVector2f>{ TopLeft + FVector2f(Inset, Inset), FVector2f(Far.X - Inset, TopLeft.Y + Inset),
            Far - FVector2f(Inset, Inset), FVector2f(TopLeft.X + Inset, Far.Y - Inset), TopLeft + FVector2f(Inset, Inset) }, Ink800(), Inset < 5.0f ? 2.0f : 1.0f);
    }

    PaintStrokes(Canvas);
    if (View.Zoom >= TNWKSurveyMapPaint::PlanZoom)
    {
        PaintMercy(Canvas);
    }
    PaintPlaces(Canvas);
    PaintMarks(Canvas);

    // North, in the corner.
    const FVector2f North(Canvas.Size.X - 46.0f, 78.0f);
    TNWKInk::Line(OutDrawElements, LayerId + 9, AllottedGeometry, North + FVector2f(0.0f, 24.0f), North - FVector2f(0.0f, 26.0f), Ink950(), 2.0f);
    TNWKInk::Path(OutDrawElements, LayerId + 9, AllottedGeometry, TArray<FVector2f>{ North + FVector2f(-7.0f, -12.0f), North - FVector2f(0.0f, 26.0f), North + FVector2f(7.0f, -12.0f) },
        Ink950(), 2.0f);
    WriteName(Canvas, NSLOCTEXT("TNWKSurveyMap", "NorthLetter", "N"), North - FVector2f(0.0f, 32.0f), ETNWKLabelSide::Centre, MinTextPxAtReference, Ink950(), false, LayerId + 9);

    return LayerId + 11;
}

void STNWKSurveyMap::PaintStrokes(const FCanvas& Canvas) const
{
    const float Nearer = FMath::Clamp(FMath::Sqrt(View.Zoom), 1.0f, 3.0f);
    const auto Draw = [&](const FTNWKMapStroke& Stroke)
    {
        if (!Model->IsStrokeShown(Stroke)) { return; }
        TArray<FVector2f> Points;
        Points.Reserve(Stroke.Points.Num());
        FVector2f Least(UE_BIG_NUMBER, UE_BIG_NUMBER);
        FVector2f Most(-UE_BIG_NUMBER, -UE_BIG_NUMBER);
        for (const FVector2f& Each : Stroke.Points)
        {
            const FVector2f At = View.ToCanvas(Each);
            Least = FVector2f::Min(Least, At);
            Most = FVector2f::Max(Most, At);
            Points.Add(At);
        }
        if (Most.X < -10.0f || Most.Y < -10.0f || Least.X > Canvas.Size.X + 10.0f || Least.Y > Canvas.Size.Y + 10.0f) { return; }

        const float Scale = Canvas.Geometry.Scale;
        switch (Stroke.Ink)
        {
        case ETNWKMapInk::Contour:
            TNWKInk::Path(Canvas.Out, Canvas.Layer + 1, Canvas.Geometry, MoveTemp(Points), TNWKSurveyMapPaint::ContourInk(), Stroke.WidthPx);
            break;
        case ETNWKMapInk::Water:
            TNWKInk::Path(Canvas.Out, Canvas.Layer + 2, Canvas.Geometry, MoveTemp(Points), TNWKSurveyMapPaint::WaterInk(), Stroke.WidthPx * Nearer);
            break;
        case ETNWKMapInk::Tree:
            TNWKInk::Path(Canvas.Out, Canvas.Layer + 2, Canvas.Geometry, MoveTemp(Points), TNWKInk::Alpha(Ink600(), 0.8f), Stroke.WidthPx);
            break;
        case ETNWKMapInk::Road:
        case ETNWKMapInk::Trail:
            FSlateDrawElement::MakeDashedLines(Canvas.Out, Canvas.Layer + 3, Canvas.Geometry.ToPaintGeometry(), MoveTemp(Points), ESlateDrawEffect::None,
                Ink950(), TNWKInk::Stroke(Stroke.WidthPx, Canvas.Geometry), (Stroke.Ink == ETNWKMapInk::Road ? 9.0f : 5.0f) * Scale);
            break;
        case ETNWKMapInk::Rail:
        case ETNWKMapInk::OldRail:
        {
            // Ties across the line; the rusted stretch has lost every other one.
            const float Spacing = Stroke.Ink == ETNWKMapInk::Rail ? 11.0f : 22.0f;
            float Next = Spacing * 0.5f;
            float Gone = 0.0f;
            for (int32 Index = 1; Index < Points.Num(); ++Index)
            {
                const FVector2f From = Points[Index - 1];
                const float Length = FVector2f::Distance(From, Points[Index]);
                if (Length <= UE_KINDA_SMALL_NUMBER) { continue; }
                const FVector2f Along = (Points[Index] - From) / Length;
                const FVector2f Side(-Along.Y * 5.0f, Along.X * 5.0f);
                for (; Next <= Gone + Length; Next += Spacing)
                {
                    const FVector2f At = From + Along * (Next - Gone);
                    if (Canvas.Shows(At, 8.0f)) { TNWKInk::Line(Canvas.Out, Canvas.Layer + 3, Canvas.Geometry, At - Side, At + Side, Ink800(), 1.6f); }
                }
                Gone += Length;
            }
            TNWKInk::Path(Canvas.Out, Canvas.Layer + 3, Canvas.Geometry, MoveTemp(Points), Ink800(), Stroke.WidthPx);
            break;
        }
        }
    };
    for (const FTNWKMapStroke& Stroke : FTNWKSurveySheet::Get().Strokes) { Draw(Stroke); }
    for (const FTNWKMapStroke& Stroke : Model->GetSurvey()) { Draw(Stroke); }

    for (const FTNWKMapLabel& Label : FTNWKSurveySheet::Get().Labels)
    {
        const FVector2f At = View.ToCanvas(Label.At);
        if (Canvas.Shows(At, 300.0f))
        {
            WriteName(Canvas, Label.Text, At, ETNWKLabelSide::Centre, Label.SizePx, Label.bWater ? TNWKSurveyMapPaint::WaterName() : Ink600(), true, Canvas.Layer + 4);
        }
    }
}

void STNWKSurveyMap::PaintMercy(const FCanvas& Canvas) const
{
    const FTNWKSurveySheet& Sheet = FTNWKSurveySheet::Get();
    // The yard, trodden bare.
    const FVector2f YardAt = View.ToCanvas(FTNWKSurveySheet::PlanToSheet(FVector2f(380.0f, 220.0f)));
    const FVector2f YardTo = View.ToCanvas(FTNWKSurveySheet::PlanToSheet(FVector2f(660.0f, 420.0f)));
    TNWKInk::Fill(Canvas.Out, Canvas.Layer + 4, Canvas.Geometry, YardAt, YardTo - YardAt, Hex(TEXT("E7E1D4")));

    for (const FTNWKPlanBuilding& Building : Sheet.Mercy)
    {
        const FVector2f At = View.ToCanvas(FTNWKSurveySheet::PlanToSheet(Building.TopLeft));
        const FVector2f To = View.ToCanvas(FTNWKSurveySheet::PlanToSheet(Building.TopLeft + Building.Size));
        const FVector2f Size = To - At;
        const ETNWKPlanDrawing Drawing = FTNWKSurveySheet::DrawingFor(Building.Id, Model->GetMercyState());
        const bool bEmpty = Drawing == ETNWKPlanDrawing::Empty;
        const FLinearColor Ink = bEmpty ? Ink400() : Ink950();
        TArray<FVector2f> Outline;
        if (Building.bRound)
        {
            TNWKInk::Arc(Outline, At + Size * 0.5f, Size.X * 0.5f, 0.0f, 360.0f, 28);
        }
        else
        {
            TNWKInk::Fill(Canvas.Out, Canvas.Layer + 5, Canvas.Geometry, At, Size, TNWKPaperUi::PaperLight());
            Outline = { At, FVector2f(To.X, At.Y), To, FVector2f(At.X, To.Y), At };
        }
        if (Drawing == ETNWKPlanDrawing::Unfinished)
        {
            FSlateDrawElement::MakeDashedLines(Canvas.Out, Canvas.Layer + 6, Canvas.Geometry.ToPaintGeometry(), MoveTemp(Outline), ESlateDrawEffect::None, Ink,
                TNWKInk::Stroke(2.0f, Canvas.Geometry), 6.0f * Canvas.Geometry.Scale);
        }
        else
        {
            TNWKInk::Path(Canvas.Out, Canvas.Layer + 6, Canvas.Geometry, MoveTemp(Outline), Ink, bEmpty ? 1.0f : 2.0f);
        }
        if (Drawing == ETNWKPlanDrawing::Windows)
        {
            // Three window ticks on the wall that faces the yard.
            for (const float Share : { 0.2f, 0.65f, 0.85f })
            {
                TNWKInk::Line(Canvas.Out, Canvas.Layer + 7, Canvas.Geometry, FVector2f(At.X + Size.X * Share - 5.0f, To.Y), FVector2f(At.X + Size.X * Share + 5.0f, To.Y), Ink, 5.0f);
            }
        }
        if (!bEmpty && !Building.Name.IsEmpty() && View.Zoom >= TNWKSurveyMapPaint::PlanNamesZoom)
        {
            WriteName(Canvas, Building.Name, FVector2f(At.X + Size.X * 0.5f, Building.bRound ? To.Y + 24.0f : At.Y + Size.Y * 0.5f + 7.0f), ETNWKLabelSide::Centre,
                MinTextPxAtReference, Ink800(), false, Canvas.Layer + 7);
        }
    }
}

void STNWKSurveyMap::PaintPlaces(const FCanvas& Canvas) const
{
    const FTNWKMapPlace* InHand = GetPlaceInHand();
    for (const FTNWKMapPlace& Place : FTNWKSurveySheet::Get().Places)
    {
        const ETNWKPlaceMark Mark = Model->GetMark(Place);
        const FVector2f At = View.ToCanvas(Place.At);
        if (Mark == ETNWKPlaceMark::Unknown || !Canvas.Shows(At, 260.0f)) { continue; }

        const bool bInHand = InHand == &Place;
        const bool bVisited = Mark == ETNWKPlaceMark::Visited;
        const bool bPlan = Place.Kind == ETNWKPlaceKind::Home && View.Zoom >= TNWKSurveyMapPaint::PlanZoom;
        const float Half = Place.Kind == ETNWKPlaceKind::Home ? 9.0f : Place.Kind == ETNWKPlaceKind::Small ? 5.0f : 7.0f;
        const int32 Layer = Canvas.Layer + 8;
        if (!bPlan)
        {
            if (Place.Kind == ETNWKPlaceKind::Station)
            {
                TNWKInk::Disc(Canvas.Out, Layer, Canvas.Geometry, At, 9.0f, Paper());
                TArray<FVector2f> Ring;
                TNWKInk::Arc(Ring, At, 9.0f, 0.0f, 360.0f, 28);
                TNWKInk::Path(Canvas.Out, Layer, Canvas.Geometry, MoveTemp(Ring), bVisited ? Ink950() : Ink600(), bVisited ? 3.0f : 1.5f);
                if (bVisited) { TNWKInk::Disc(Canvas.Out, Layer, Canvas.Geometry, At, 3.5f, Ink950()); }
            }
            else
            {
                const FVector2f Corner(Half, Half);
                TNWKInk::Fill(Canvas.Out, Layer, Canvas.Geometry, At - Corner, Corner * 2.0f, bVisited ? Ink950() : Paper());
                if (!bVisited)
                {
                    TNWKInk::Path(Canvas.Out, Layer, Canvas.Geometry, TArray<FVector2f>{ At - Corner, At + FVector2f(Half, -Half), At + Corner, At + FVector2f(-Half, Half), At - Corner },
                        Ink600(), 1.5f);
                }
            }
        }
        if (Place.Id == Model->GetErrand())
        {
            // Ringed twice in pencil, not quite on the same line.
            TArray<FVector2f> Loop;
            TNWKInk::Arc(Loop, At, 23.0f, -100.0f, 250.0f, 36);
            TNWKInk::Arc(Loop, At + FVector2f(1.5f, -1.0f), 26.0f, -110.0f, 220.0f, 36);
            TNWKInk::Path(Canvas.Out, Layer, Canvas.Geometry, MoveTemp(Loop), Ink800(), 1.6f);
        }
        if (bInHand)
        {
            TArray<FVector2f> Ring;
            TNWKInk::Arc(Ring, At, 17.0f, 0.0f, 360.0f, 32);
            TNWKInk::Path(Canvas.Out, Layer, Canvas.Geometry, MoveTemp(Ring), CardRed(), FocusRingPx);
        }
        if (!bPlan && (Place.Kind != ETNWKPlaceKind::Small || bInHand || Place.Id == Model->GetErrand() || View.Zoom >= TNWKSurveyMapPaint::SmallNamesZoom))
        {
            const float Px = Place.Kind == ETNWKPlaceKind::Home ? 30.0f : Place.Kind == ETNWKPlaceKind::Small ? MinTextPxAtReference : 24.0f;
            WriteName(Canvas, Place.Name, At + Place.LabelOffset, Place.Label, Px, bVisited ? Ink950() : Ink600(), !bVisited, Layer);
        }
    }
}

void STNWKSurveyMap::PaintMarks(const FCanvas& Canvas) const
{
    const int32 Layer = Canvas.Layer + 9;
    if (Model->GetPin().IsSet())
    {
        // A pin with a small pennant, standing on its point.
        const FVector2f At = View.ToCanvas(Model->GetPin().GetValue());
        const FVector2f Top = At - FVector2f(0.0f, 34.0f);
        TNWKInk::Path(Canvas.Out, Layer, Canvas.Geometry, TArray<FVector2f>{ Top, Top + FVector2f(20.0f, 7.0f), Top + FVector2f(0.0f, 14.0f) }, Ink950(), 3.0f);
        TNWKInk::Line(Canvas.Out, Layer, Canvas.Geometry, At, Top, Ink950(), 3.0f);
        TNWKInk::Disc(Canvas.Out, Layer, Canvas.Geometry, At, 3.5f, Ink950());
    }
    if (Model->HasPlayer())
    {
        const FVector2f At = View.ToCanvas(Model->GetPlayer());
        const float Radians = FMath::DegreesToRadians(Model->GetHeading());
        const FVector2f Ahead(FMath::Sin(Radians), -FMath::Cos(Radians));
        const FVector2f Side(-Ahead.Y, Ahead.X);
        const auto Arrow = [&]()
        {
            return TArray<FVector2f>{ At + Ahead * 17.0f, At - Ahead * 11.0f + Side * 11.0f, At - Ahead * 5.0f, At - Ahead * 11.0f - Side * 11.0f, At + Ahead * 17.0f };
        };
        TNWKInk::Path(Canvas.Out, Layer, Canvas.Geometry, Arrow(), Paper(), 8.0f);
        TNWKInk::Path(Canvas.Out, Layer + 1, Canvas.Geometry, Arrow(), Ink950(), 3.0f);
    }
    if (bCrossHair)
    {
        const FVector2f Middle = Canvas.Size * 0.5f;
        for (const FVector2f& Way : { FVector2f(1.0f, 0.0f), FVector2f(-1.0f, 0.0f), FVector2f(0.0f, 1.0f), FVector2f(0.0f, -1.0f) })
        {
            TNWKInk::Line(Canvas.Out, Layer, Canvas.Geometry, Middle + Way * 7.0f, Middle + Way * 20.0f, Ink950(), 2.0f);
        }
    }
}

void STNWKSurveyMap::WriteName(const FCanvas& Canvas, const FText& Words, const FVector2f& At, ETNWKLabelSide Side, float Px, const FLinearColor& Colour,
    bool bItalic, int32 Layer) const
{
    if (!FSlateApplication::IsInitialized()) { return; }
    const FSlateFontInfo Font = Visuals->Font(bItalic ? ETNWKCoverFace::TextItalic : ETNWKCoverFace::Text, Px, Px <= MinTextPxAtReference ? ETNWKTextRole::Small : ETNWKTextRole::DisplayLarge);
    const FVector2f Size = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Words, Font);
    // At is on the baseline, as the map page places it; the text box starts about four fifths of a line above.
    FVector2f TopLeft(At.X, At.Y - Size.Y * 0.78f);
    if (Side == ETNWKLabelSide::Centre) { TopLeft.X -= Size.X * 0.5f; }
    else if (Side == ETNWKLabelSide::Left) { TopLeft.X -= Size.X; }
    TNWKInk::Fill(Canvas.Out, Layer, Canvas.Geometry, TopLeft - FVector2f(3.0f, -2.0f), Size + FVector2f(6.0f, -4.0f), TNWKInk::Alpha(Paper(), 0.72f));
    FSlateDrawElement::MakeText(Canvas.Out, Layer + 1, Canvas.Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(TopLeft)), Words, Font, ESlateDrawEffect::None, Colour);
}

// ---------------------------------------------------------------------------------------------------------------
// Moving about

void STNWKSurveyMap::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
    SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
    View.Canvas = FVector2f(AllottedGeometry.GetLocalSize());
    if (!bPlacedOnce && View.Canvas.X > 1.0f)
    {
        // Opens a little closer than the whole sheet, on the player.
        bPlacedOnce = true;
        View.Zoom = 1.8f;
        if (Model->HasPlayer()) { View.Centre = Model->GetPlayer(); }
        View.Clamp();
    }

    const float Delta = FMath::Min(InDeltaTime, 0.1f);
    FVector2f Push = StickPan;
    float Nearer = TriggerIn - TriggerOut;
    for (const FKey& Key : Held)
    {
        FVector2f Direction;
        if (TNWKSurveyMapPaint::IsPanKey(Key, Direction)) { Push += Direction; }
        else if (TNWKSurveyMapPaint::IsNearer(Key)) { Nearer += 1.0f; }
        else if (TNWKSurveyMapPaint::IsFarther(Key)) { Nearer -= 1.0f; }
    }
    if (Push.SizeSquared() > 1.0f) { Push.Normalize(); }
    if (!Push.IsNearlyZero())
    {
        View.Pan(-Push * TNWKSurveyMapPaint::PanPixelsPerSecond * Delta);
        // Whatever comes under the cross-hair is picked out.
        const FTNWKMapPlace* Under = Model->PlaceNear(View.Centre, TNWKSurveyMapPaint::PickPx / View.PixelsPerUnit());
        Selected = Under ? Under->Id : FName();
    }
    if (!FMath::IsNearlyZero(Nearer))
    {
        View.ZoomAt(View.Canvas * 0.5f, FMath::Pow(TNWKSurveyMapPaint::ZoomPerSecond, FMath::Clamp(Nearer, -1.0f, 1.0f) * Delta));
    }
}

bool STNWKSurveyMap::KeyDown(const FKey& Key, bool bRepeat)
{
    FVector2f Direction;
    if (TNWKSurveyMapPaint::IsPanKey(Key, Direction) || TNWKSurveyMapPaint::IsNearer(Key) || TNWKSurveyMapPaint::IsFarther(Key))
    {
        Held.AddUnique(Key);
        bCrossHair = true;
        return true;
    }
    if (bRepeat)
    {
        return false;
    }
    if (Key == EKeys::Gamepad_FaceButton_Bottom || Key == EKeys::SpaceBar || Key == EKeys::Enter) { bCrossHair = true; TogglePinAtCentre(); return true; }
    if (Key == EKeys::Gamepad_FaceButton_Left || Key == EKeys::F || Key == EKeys::Home) { FindPlayer(); return true; }
    if (Key == EKeys::Gamepad_DPad_Right || Key == EKeys::Gamepad_DPad_Down || Key == EKeys::PageDown) { StepPlace(1); return true; }
    if (Key == EKeys::Gamepad_DPad_Left || Key == EKeys::Gamepad_DPad_Up || Key == EKeys::PageUp) { StepPlace(-1); return true; }
    return false;
}

void STNWKSurveyMap::KeyUp(const FKey& Key)
{
    Held.Remove(Key);
}

void STNWKSurveyMap::Stick(const FKey& Axis, float Value)
{
    const float Past = FMath::Abs(Value) < 0.15f ? 0.0f : Value;
    if (Axis == EKeys::Gamepad_LeftX) { StickPan.X = Past; }
    else if (Axis == EKeys::Gamepad_LeftY) { StickPan.Y = -Past; }
    else if (Axis == EKeys::Gamepad_LeftTriggerAxis) { TriggerOut = Past; }
    else if (Axis == EKeys::Gamepad_RightTriggerAxis) { TriggerIn = Past; }
    bCrossHair |= Past != 0.0f;
}

void STNWKSurveyMap::ReleaseAll()
{
    Held.Reset();
    StickPan = FVector2f::ZeroVector;
    TriggerIn = TriggerOut = 0.0f;
}

void STNWKSurveyMap::FindPlayer()
{
    if (Model->HasPlayer())
    {
        View.Centre = Model->GetPlayer();
        View.Zoom = FMath::Max(View.Zoom, 2.5f);
        View.Clamp();
    }
}

void STNWKSurveyMap::StepPlace(int32 Delta)
{
    const TArray<FTNWKMapPlace>& Places = FTNWKSurveySheet::Get().Places;
    const FName From = Selected;
    int32 Index = Places.IndexOfByPredicate([From](const FTNWKMapPlace& Each) { return Each.Id == From; });
    if (Index == INDEX_NONE) { Index = Delta > 0 ? -1 : 0; }
    for (int32 Tried = 0; Tried < Places.Num(); ++Tried)
    {
        Index = (Index + Delta + Places.Num()) % Places.Num();
        if (Model->GetMark(Places[Index]) != ETNWKPlaceMark::Unknown)
        {
            Selected = Places[Index].Id;
            Hovered = NAME_None;
            View.Centre = Places[Index].At;
            View.Clamp();
            return;
        }
    }
}

void STNWKSurveyMap::TogglePinAtCentre()
{
    TogglePinAt(View.ToSheet(View.Canvas * 0.5f));
}

void STNWKSurveyMap::TogglePinAt(const FVector2f& Sheet)
{
    const float Reach = TNWKSurveyMapPaint::PickPx / View.PixelsPerUnit();
    if (Model->GetPin().IsSet() && FVector2f::Distance(Model->GetPin().GetValue(), Sheet) < Reach)
    {
        Model->ClearPin();
    }
    else
    {
        // Close to a place, the pin goes on the place.
        const FTNWKMapPlace* Near = Model->PlaceNear(Sheet, Reach * 0.6f);
        Model->SetPin(Near ? Near->At : Sheet);
    }
    Changed();
}

void STNWKSurveyMap::Changed()
{
    OnMarksChanged.ExecuteIfBound();
}

const FTNWKMapPlace* STNWKSurveyMap::GetPlaceInHand() const
{
    const FTNWKMapPlace* Place = FTNWKSurveySheet::Get().FindPlace(Hovered.IsNone() ? Selected : Hovered);
    return Place && Model->GetMark(*Place) != ETNWKPlaceMark::Unknown ? Place : nullptr;
}

FReply STNWKSurveyMap::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
    if (MouseEvent.GetEffectingButton() == EKeys::RightMouseButton)
    {
        const FVector2f At = MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition());
        TogglePinAt(View.ToSheet(At));
        return FReply::Handled();
    }
    if (MouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
    {
        return FReply::Unhandled();
    }
    bDragging = true;
    bCrossHair = false;
    DragTravel = 0.0f;
    return FReply::Handled().CaptureMouse(SharedThis(this));
}

FReply STNWKSurveyMap::OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
    if (MouseEvent.GetEffectingButton() != EKeys::LeftMouseButton || !bDragging)
    {
        return FReply::Unhandled();
    }
    bDragging = false;
    if (DragTravel < TNWKSurveyMapPaint::ClickPx)
    {
        const FVector2f At = MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition());
        const FTNWKMapPlace* Place = Model->PlaceNear(View.ToSheet(At), TNWKSurveyMapPaint::PickPx / View.PixelsPerUnit());
        Selected = Place ? Place->Id : FName();
    }
    return FReply::Handled().ReleaseMouseCapture();
}

FReply STNWKSurveyMap::OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
    if (bDragging && HasMouseCapture())
    {
        const FVector2f Moved = FVector2f(MouseEvent.GetCursorDelta()) / FMath::Max(MyGeometry.Scale, 0.01f);
        DragTravel += Moved.Size();
        if (DragTravel >= TNWKSurveyMapPaint::ClickPx) { View.Pan(Moved); }
        return FReply::Handled();
    }
    const FVector2f At = MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition());
    const FTNWKMapPlace* Place = Model->PlaceNear(View.ToSheet(At), TNWKSurveyMapPaint::PickPx / View.PixelsPerUnit());
    Hovered = Place ? Place->Id : FName();
    return FReply::Handled();
}

void STNWKSurveyMap::OnMouseLeave(const FPointerEvent& MouseEvent)
{
    SCompoundWidget::OnMouseLeave(MouseEvent);
    Hovered = NAME_None;
}

FReply STNWKSurveyMap::OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
    const FVector2f At = MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition());
    View.ZoomAt(At, FMath::Pow(1.2f, MouseEvent.GetWheelDelta()));
    return FReply::Handled();
}

FReply STNWKSurveyMap::OnTouchGesture(const FGeometry& MyGeometry, const FPointerEvent& GestureEvent)
{
    if (GestureEvent.GetGestureType() == EGestureEvent::Magnify)
    {
        const FVector2f At = MyGeometry.AbsoluteToLocal(GestureEvent.GetScreenSpacePosition());
        const FVector2f Amount = GestureEvent.GetGestureDelta();
        View.ZoomAt(At, FMath::Clamp(1.0f + Amount.X, 0.5f, 2.0f));
        return FReply::Handled();
    }
    return FReply::Unhandled();
}

FCursorReply STNWKSurveyMap::OnCursorQuery(const FGeometry& MyGeometry, const FPointerEvent& CursorEvent) const
{
    return FCursorReply::Cursor(bDragging ? EMouseCursor::GrabHandClosed : EMouseCursor::Default);
}
