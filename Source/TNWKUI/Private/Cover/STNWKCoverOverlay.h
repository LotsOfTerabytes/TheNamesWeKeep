#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Cover/TNWKCoverVisuals.h"

class SBox;

/**
 * The full-screen cover, added once to the game viewport by UTNWKCoverSubsystem.
 *
 * - Draws an opaque ground (#0E0C0A scrim or #F3F1EC paper) and the card or notice content, all multiplied by the
 *   fade alpha the subsystem pushes each frame. At alpha 1 every pixel is opaque.
 * - Content sits in the 1920 x 1080 reference box, scaled by min(width / 1920, height / 1080) and centred, so
 *   ultrawide screens keep the 16:9 area (DESIGN.md §8). Text keeps the 0.85 floor (FTNWKCoverVisuals::Font).
 * - Every paint records its composed alpha and a serial, and enqueues them to the render thread, so the subsystem
 *   can tell when a fully opaque frame was actually presented (US-UI-04 technical approach).
 * - Drawn by Slate at native resolution, never through the world's upscaler. No blur, no post-process.
 */
class STNWKCoverOverlay : public SCompoundWidget
{
public:
    /** Named so the comma does not split SLATE_ARGUMENT's parameters. */
    using FPresentStatePtr = TSharedPtr<FTNWKCoverPresentState, ESPMode::ThreadSafe>;

    SLATE_BEGIN_ARGS(STNWKCoverOverlay) {}
        SLATE_ARGUMENT(TSharedPtr<FTNWKCoverVisuals>, Visuals)
        SLATE_ARGUMENT(FPresentStatePtr, PresentState)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);

    /** The cover's alpha for this frame (from FTNWKCoverStack::GetRequestedAlpha). */
    void SetFadeAlpha(float InAlpha);

    /**
     * Shows new content over a new ground. If the cover is already visible, the ground and content blend over
     * BlendSeconds (a mission-end fade turning into a chapter card); otherwise they switch at once, since the
     * fade itself is the transition.
     */
    void SetContent(const TSharedRef<SWidget>& Content, const FLinearColor& Ground, float BlendSeconds);

    virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

    virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
        FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle,
        bool bParentEnabled) const override;

private:
    float GetDPIScale() const;
    FSlateColor GetGroundColour() const;

    TSharedPtr<FTNWKCoverVisuals> Visuals;
    TSharedPtr<FTNWKCoverPresentState, ESPMode::ThreadSafe> PresentState;
    TSharedPtr<SBox> ContentHost;

    float FadeAlpha = 0.0f;
    float InheritedScale = 1.0f;

    FLinearColor GroundFrom = FLinearColor::Black;
    FLinearColor GroundTo = FLinearColor::Black;
    float BlendDuration = 0.0f;
    float BlendElapsed = 0.0f;
};
