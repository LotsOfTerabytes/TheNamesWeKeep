#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Cover/TNWKCoverTypes.h"
#include "Cover/TNWKCoverVisuals.h"

/**
 * The card content of a cover, laid out in the 1920 x 1080 reference box (US-UI-04, DESIGN.md §4 and §9).
 *
 * Chapter: number line in Old Standard TT 24 px #5B544B; title in League Gothic 96 px #1A1714, line height 1.0;
 * one 4 px #B3192B rule 24 px below; dateline in Old Standard TT Italic 24 px #3A352F.
 * Dated, TimePasses, Sleep (the smaller layout): optional title in League Gothic 60 px, the rule, the dateline.
 * Restart: the restart line in Newsreader 24 px #F3EFE6 on the scrim.
 *
 * The paper or scrim ground is drawn by STNWKCoverOverlay; this widget draws only the text and rule, inside the HUD
 * margin and above the caption band so subtitles and captions shown during a cover are never overlapped.
 */
class STNWKCoverCard : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(STNWKCoverCard) {}
        SLATE_ARGUMENT(FTNWKCoverCard, Card)
        SLATE_ARGUMENT(TSharedPtr<FTNWKCoverVisuals>, Visuals)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);

private:
    TSharedRef<SWidget> BuildChapter(const FTNWKCoverCard& Card);
    TSharedRef<SWidget> BuildSmall(const FTNWKCoverCard& Card);
    TSharedRef<SWidget> BuildRestart(const FTNWKCoverCard& Card);
    TSharedRef<SWidget> BuildRule();

    TSharedPtr<FTNWKCoverVisuals> Visuals;
};
