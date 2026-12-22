#pragma once

#include "CoreMinimal.h"
#include "Cover/TNWKCoverVisuals.h"
#include "InputCoreTypes.h"
#include "Paper/TNWKSurveyMap.h"
#include "Widgets/SCompoundWidget.h"

/**
 * The survey sheet, drawn from FTNWKSurveySheet with Slate lines (US-UI-03). Mouse and touchpad work on it directly: drag
 * to pan, wheel or pinch to zoom, click a place, right-click to pin. The screen that holds it passes keys and sticks in.
 */
class STNWKSurveyMap : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(STNWKSurveyMap) {}
        SLATE_ARGUMENT(TSharedPtr<FTNWKCoverVisuals>, Visuals)
        SLATE_ARGUMENT(TSharedPtr<FTNWKSurveyMapModel>, Model)
        /** The pin moved. */
        SLATE_EVENT(FSimpleDelegate, OnMarksChanged)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);

    virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
        FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
    virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
    virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
    virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
    virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
    virtual void OnMouseLeave(const FPointerEvent& MouseEvent) override;
    virtual FReply OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
    virtual FReply OnTouchGesture(const FGeometry& MyGeometry, const FPointerEvent& GestureEvent) override;
    virtual FCursorReply OnCursorQuery(const FGeometry& MyGeometry, const FPointerEvent& CursorEvent) const override;

    /** Keys and buttons from the screen that has the focus. True when the map used it. */
    bool KeyDown(const FKey& Key, bool bRepeat);
    void KeyUp(const FKey& Key);
    void Stick(const FKey& Axis, float Value);
    /** The focus went elsewhere: nothing is held any more. */
    void ReleaseAll();

    void FindPlayer();
    void TogglePinAtCentre();
    /** Goes to the next known place (+1) or the last (-1) and picks it out. */
    void StepPlace(int32 Delta);

    /** The place under the pointer or picked out, or nullptr. */
    const FTNWKMapPlace* GetPlaceInHand() const;

private:
    struct FCanvas;
    void PaintStrokes(const FCanvas& Canvas) const;
    void PaintMercy(const FCanvas& Canvas) const;
    void PaintPlaces(const FCanvas& Canvas) const;
    void PaintMarks(const FCanvas& Canvas) const;
    void WriteName(const FCanvas& Canvas, const FText& Words, const FVector2f& At, ETNWKLabelSide Side, float Px, const FLinearColor& Colour, bool bItalic, int32 Layer) const;

    void Changed();
    void TogglePinAt(const FVector2f& Sheet);

    TSharedPtr<FTNWKCoverVisuals> Visuals;
    TSharedPtr<FTNWKSurveyMapModel> Model;
    FSimpleDelegate OnMarksChanged;

    FTNWKMapView View;
    FName Selected;
    FName Hovered;
    TArray<FKey, TInlineAllocator<8>> Held;
    FVector2f StickPan = FVector2f::ZeroVector;
    float TriggerOut = 0.0f;
    float TriggerIn = 0.0f;
    float DragTravel = 0.0f;
    bool bDragging = false;
    /** Shows the cross-hair the keys and the controller point with. */
    bool bCrossHair = false;
    bool bPlacedOnce = false;
};
