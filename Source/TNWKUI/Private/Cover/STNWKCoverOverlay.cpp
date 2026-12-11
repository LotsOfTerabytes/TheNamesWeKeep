#include "STNWKCoverOverlay.h"

#include "RenderingThread.h"
#include "Styling/WidgetStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/SOverlay.h"

void STNWKCoverOverlay::Construct(const FArguments& InArgs)
{
    Visuals = InArgs._Visuals;
    PresentState = InArgs._PresentState;
    GroundFrom = TNWKCoverLayout::Scrim();
    GroundTo = GroundFrom;

    ChildSlot
    [
        SNew(SOverlay)
        + SOverlay::Slot()
        [
            SNew(SBorder)
            .BorderImage(TNWKCoverWidgets::WhiteBrush())
            .BorderBackgroundColor(this, &STNWKCoverOverlay::GetGroundColour)
            .Padding(0.0f)
        ]
        + SOverlay::Slot()
        .HAlign(HAlign_Center)
        .VAlign(VAlign_Center)
        [
            SNew(SDPIScaler)
            .DPIScale(this, &STNWKCoverOverlay::GetDPIScale)
            [
                SNew(SBox)
                .WidthOverride(TNWKCoverLayout::ReferenceWidth)
                .HeightOverride(TNWKCoverLayout::ReferenceHeight)
                [
                    SAssignNew(ContentHost, SBox)
                ]
            ]
        ]
    ];
}

void STNWKCoverOverlay::SetFadeAlpha(float InAlpha)
{
    const float Clamped = FMath::Clamp(InAlpha, 0.0f, 1.0f);
    if (Clamped != FadeAlpha)
    {
        FadeAlpha = Clamped;
        Invalidate(EInvalidateWidgetReason::Paint);
    }
}

void STNWKCoverOverlay::SetContent(const TSharedRef<SWidget>& Content, const FLinearColor& Ground, float BlendSeconds)
{
    const FLinearColor Current = GetGroundColour().GetSpecifiedColor();
    const bool bVisible = FadeAlpha > 0.0f;

    GroundFrom = bVisible ? Current : Ground;
    GroundTo = Ground;
    BlendDuration = bVisible ? FMath::Max(0.0f, BlendSeconds) : 0.0f;
    BlendElapsed = 0.0f;

    if (ContentHost.IsValid())
    {
        ContentHost->SetContent(Content);
        ContentHost->SetRenderOpacity(BlendDuration > 0.0f ? 0.0f : 1.0f);
    }
    Invalidate(EInvalidateWidgetReason::Paint);
}

void STNWKCoverOverlay::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
    SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);

    // The overlay fills the viewport. Its local size times the inherited scale is the viewport in physical pixels.
    InheritedScale = FMath::Max(AllottedGeometry.Scale, 0.01f);
    if (Visuals.IsValid())
    {
        Visuals->PhysicalSize = FVector2f(AllottedGeometry.GetLocalSize()) * InheritedScale;
    }

    if (BlendDuration > 0.0f && BlendElapsed < BlendDuration)
    {
        BlendElapsed = FMath::Min(BlendDuration, BlendElapsed + InDeltaTime);
        if (ContentHost.IsValid())
        {
            ContentHost->SetRenderOpacity(BlendElapsed / BlendDuration);
        }
        Invalidate(EInvalidateWidgetReason::Paint);
    }
}

int32 STNWKCoverOverlay::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
    FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
    const float Composed = InWidgetStyle.GetColorAndOpacityTint().A * FadeAlpha;

    if (PresentState.IsValid())
    {
        const uint64 Serial = PresentState->PaintSerial.fetch_add(1) + 1;
        PresentState->PaintedAlpha.store(Composed);

        if (PresentState->bRenderThreadHook.load())
        {
            // Runs on the render thread before this frame's Slate draw, so the back-buffer callback that follows
            // reports exactly the alpha this paint produced.
            TSharedPtr<FTNWKCoverPresentState, ESPMode::ThreadSafe> State = PresentState;
            ENQUEUE_RENDER_COMMAND(TNWKCoverPaintedAlpha)(
                [State, Composed, Serial](FRHICommandListImmediate&)
                {
                    State->RenderThreadAlpha = Composed;
                    State->RenderThreadSerial = Serial;
                });
        }
    }

    FWidgetStyle Faded(InWidgetStyle);
    Faded.BlendColorAndOpacityTint(FLinearColor(1.0f, 1.0f, 1.0f, FadeAlpha));
    return SCompoundWidget::OnPaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, Faded, bParentEnabled);
}

float STNWKCoverOverlay::GetDPIScale() const
{
    const float Layout = Visuals.IsValid() ? Visuals->GetLayoutScale() : 1.0f;
    return Layout / InheritedScale;
}

FSlateColor STNWKCoverOverlay::GetGroundColour() const
{
    if (BlendDuration <= 0.0f || BlendElapsed >= BlendDuration)
    {
        return FSlateColor(GroundTo);
    }
    // Both grounds are opaque, so the blend is opaque too: a blending cover still hides the world.
    FLinearColor Blend = FMath::Lerp(GroundFrom, GroundTo, BlendElapsed / BlendDuration);
    Blend.A = 1.0f;
    return FSlateColor(Blend);
}
