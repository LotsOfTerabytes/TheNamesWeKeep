#include "STNWKCoverCard.h"

#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/Text/STextBlock.h"



namespace TNWKCoverCardPrivate
{
    /** Subtitle block width (DESIGN.md §4): the widest a single text line on a cover may run. */
    static constexpr float MaxLineWidthPx = 1120.0f;
}

void STNWKCoverCard::Construct(const FArguments& InArgs)
{
    Visuals = InArgs._Visuals;
    const FTNWKCoverCard& Card = InArgs._Card;

    TSharedRef<SWidget> Content = SNullWidget::NullWidget;
    if (!Card.bHideContent && Visuals.IsValid())
    {
        switch (Card.Kind)
        {
        case ETNWKCoverCardKind::Chapter:
            Content = BuildChapter(Card);
            break;
        case ETNWKCoverCardKind::Dated:
        case ETNWKCoverCardKind::TimePasses:
        case ETNWKCoverCardKind::Sleep:
            Content = BuildSmall(Card);
            break;
        case ETNWKCoverCardKind::Restart:
            Content = BuildRestart(Card);
            break;
        default:
            break;
        }
    }

    const TSharedPtr<FTNWKCoverVisuals> V = Visuals;
    ChildSlot
    [
        SNew(SBox)
        .Padding_Lambda([V]() { return V.IsValid() ? V->ContentPadding() : FMargin(0.0f); })
        .HAlign(HAlign_Center)
        .VAlign(VAlign_Center)
        [
            Content
        ]
    ];
}

TSharedRef<SWidget> STNWKCoverCard::BuildRule()
{
    using namespace TNWKCoverLayout;
    const TSharedPtr<FTNWKCoverVisuals> V = Visuals;
    return SNew(SBox)
        .WidthOverride_Lambda([V]() { return FOptionalSize(V.IsValid() ? V->RuleWidth : 128.0f); })
        .HeightOverride(RulePx)
        [
            SNew(SBorder)
            .BorderImage(TNWKCoverWidgets::WhiteBrush())
            .BorderBackgroundColor(CardRed())
            .Padding(0.0f)
        ];
}

TSharedRef<SWidget> STNWKCoverCard::BuildChapter(const FTNWKCoverCard& Card)
{
    using namespace TNWKCoverLayout;
    const TSharedPtr<FTNWKCoverVisuals> V = Visuals;
    return SNew(SVerticalBox)
        + SVerticalBox::Slot()
        .AutoHeight()
        .HAlign(HAlign_Center)
        [
            SNew(STextBlock)
            .Text(Card.NumberLine)
            .Justification(ETextJustify::Center)
            .LineHeightPercentage(PrintLineHeight)
            .ColorAndOpacity(FSlateColor(Ink600()))
            .Font_Lambda([V]() { return V->Font(ETNWKCoverFace::Print, BodyPx, ETNWKTextRole::Body); })
        ]
        + SVerticalBox::Slot()
        .AutoHeight()
        .HAlign(HAlign_Center)
        .Padding(FMargin(0.0f, 16.0f, 0.0f, 0.0f))
        [
            SNew(STextBlock)
            .Text(Card.Title)
            .Justification(ETextJustify::Center)
            .LineHeightPercentage(DisplayLineHeight)
            .WrapTextAt(ReferenceWidth - 2.0f * 96.0f)
            .ColorAndOpacity(FSlateColor(Ink950()))
            .Font_Lambda([V]() { return V->Font(ETNWKCoverFace::Display, DisplayHeroPx, ETNWKTextRole::DisplayHero); })
        ]
        + SVerticalBox::Slot()
        .AutoHeight()
        .HAlign(HAlign_Center)
        .Padding(FMargin(0.0f, RuleGapPx, 0.0f, 0.0f))
        [
            BuildRule()
        ]
        + SVerticalBox::Slot()
        .AutoHeight()
        .HAlign(HAlign_Center)
        .Padding(FMargin(0.0f, RuleGapPx, 0.0f, 0.0f))
        [
            SNew(STextBlock)
            .Text(Card.Line)
            .Justification(ETextJustify::Center)
            .LineHeightPercentage(PrintLineHeight)
            .ColorAndOpacity(FSlateColor(Ink800()))
            .Font_Lambda([V]() { return V->Font(ETNWKCoverFace::PrintItalic, BodyPx, ETNWKTextRole::Body); })
        ];
}

TSharedRef<SWidget> STNWKCoverCard::BuildSmall(const FTNWKCoverCard& Card)
{
    using namespace TNWKCoverLayout;
    const TSharedPtr<FTNWKCoverVisuals> V = Visuals;
    const bool bHasTitle = !Card.Title.IsEmpty();

    return SNew(SVerticalBox)
        + SVerticalBox::Slot()
        .AutoHeight()
        .HAlign(HAlign_Center)
        [
            SNew(STextBlock)
            .Visibility(bHasTitle ? EVisibility::HitTestInvisible : EVisibility::Collapsed)
            .Text(Card.Title)
            .Justification(ETextJustify::Center)
            .LineHeightPercentage(DisplayLineHeight)
            .ColorAndOpacity(FSlateColor(Ink950()))
            .Font_Lambda([V]() { return V->Font(ETNWKCoverFace::Display, DisplayLargePx, ETNWKTextRole::DisplayLarge); })
        ]
        + SVerticalBox::Slot()
        .AutoHeight()
        .HAlign(HAlign_Center)
        .Padding(FMargin(0.0f, bHasTitle ? RuleGapPx : 0.0f, 0.0f, 0.0f))
        [
            BuildRule()
        ]
        + SVerticalBox::Slot()
        .AutoHeight()
        .HAlign(HAlign_Center)
        .Padding(FMargin(0.0f, RuleGapPx, 0.0f, 0.0f))
        [
            SNew(STextBlock)
            .Text(Card.Line)
            .Justification(ETextJustify::Center)
            .LineHeightPercentage(PrintLineHeight)
            .ColorAndOpacity(FSlateColor(Ink800()))
            .Font_Lambda([V]() { return V->Font(ETNWKCoverFace::PrintItalic, BodyPx, ETNWKTextRole::Body); })
        ];
}

TSharedRef<SWidget> STNWKCoverCard::BuildRestart(const FTNWKCoverCard& Card)
{
    using namespace TNWKCoverLayout;
    const TSharedPtr<FTNWKCoverVisuals> V = Visuals;
    return SNew(STextBlock)
        .Text(Card.Line)
        .Justification(ETextJustify::Center)
        .WrapTextAt(TNWKCoverCardPrivate::MaxLineWidthPx)
        .LineHeightPercentage(BodyLineHeight)
        .ColorAndOpacity(FSlateColor(UiInk()))
        .Font_Lambda([V]() { return V->Font(ETNWKCoverFace::Text, BodyPx, ETNWKTextRole::Body); });
}
