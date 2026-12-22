#pragma once

#include "CoreMinimal.h"
#include "Cover/TNWKCoverVisuals.h"
#include "InputCoreTypes.h"
#include "Layout/Margin.h"
#include "Widgets/SCompoundWidget.h"

class STextBlock;

/** DESIGN.md section 2's paper colours, and small builders shared by the paper and settings screens. */
namespace TNWKPaperUi
{
    inline FLinearColor PaperNell()     { return TNWKCoverLayout::Hex(TEXT("F6F4EC")); }
    inline FLinearColor PaperAmos()     { return TNWKCoverLayout::Hex(TEXT("F3F1EA")); }
    inline FLinearColor PaperLight()    { return TNWKCoverLayout::Hex(TEXT("F8F6F1")); }
    inline FLinearColor GridLine()      { return TNWKCoverLayout::Hex(TEXT("CDD9E2")); }
    inline FLinearColor LedgerRule()    { return TNWKCoverLayout::Hex(TEXT("9DB8D2")); }
    inline FLinearColor LedgerMargin()  { return TNWKCoverLayout::Hex(TEXT("C8463D")); }
    inline FLinearColor Divider()       { return TNWKCoverLayout::Hex(TEXT("DCD6CB")); }
    inline FLinearColor Link()          { return TNWKCoverLayout::Hex(TEXT("2D5573")); }
    inline FLinearColor StruckInk()     { return TNWKCoverLayout::Hex(TEXT("7B7166")); }
    inline FLinearColor SlateGround()   { return TNWKCoverLayout::Hex(TEXT("2F3632")); }
    inline FLinearColor Chalk()         { return TNWKCoverLayout::Hex(TEXT("E9E7DF")); }
    inline FLinearColor MeridianBand()  { return TNWKCoverLayout::Hex(TEXT("1F2A38")); }
    inline FLinearColor MeridianGilt()  { return TNWKCoverLayout::Hex(TEXT("B8923A")); }
    inline FLinearColor RedOnDark()     { return TNWKCoverLayout::Hex(TEXT("F2695E")); }

    inline constexpr float HandPx = 26.0f;
    inline constexpr float SectionPx = 40.0f;
    inline constexpr float MenuItemPx = 30.0f;
    inline constexpr float TabRowPx = 60.0f;

    /** 900p and below: tabs stand in a list, and a notebook shows one page. */
    bool IsCompact(const FTNWKCoverVisuals& Visuals);

    /** A font that follows the window and the player's text size. */
    TAttribute<FSlateFontInfo> Font(const TSharedPtr<FTNWKCoverVisuals>& Visuals, ETNWKCoverFace Face, float Px, TNWKCoverLayout::ETNWKTextRole Role);

    TSharedRef<STextBlock> Text(const TSharedPtr<FTNWKCoverVisuals>& Visuals, const TAttribute<FText>& Words, ETNWKCoverFace Face, float Px,
        TNWKCoverLayout::ETNWKTextRole Role, const FLinearColor& Colour, bool bWrap = false);

    /** A symbol and what it does, for the foot of a screen. Follows the device in use. */
    TSharedRef<SWidget> Hint(const TSharedPtr<FTNWKCoverVisuals>& Visuals, const TAttribute<bool>& UsingController, const FKey& Pad, const FKey& Key,
        const FText& Label, const FLinearColor& Ink);

    /** Two inputs for one hint: nearer and farther, back and on. */
    TSharedRef<SWidget> Hint2(const TSharedPtr<FTNWKCoverVisuals>& Visuals, const TAttribute<bool>& UsingController, const FKey& PadA, const FKey& PadB,
        const FKey& KeyA, const FKey& KeyB, const FText& Label, const FLinearColor& Ink);

    bool IsBackKey(const FKey& Key);
    bool IsAcceptKey(const FKey& Key);
}

enum class ETNWKSheetKind : uint8
{
    Plain,
    /** Amos: 15 px squares. */
    Squared,
    /** Nell and the fund book: rules every 26 px and a double red margin. */
    Ledger
};

/** A sheet of paper with a shadow, holding whatever is written on it. */
class STNWKSheet : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(STNWKSheet)
        : _Kind(ETNWKSheetKind::Plain)
        , _Padding(FMargin(48.0f, 40.0f))
    {}
        SLATE_ARGUMENT(ETNWKSheetKind, Kind)
        SLATE_ARGUMENT(FMargin, Padding)
        SLATE_DEFAULT_SLOT(FArguments, Content)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);
    virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
        FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
    ETNWKSheetKind Kind = ETNWKSheetKind::Plain;
};

/** One tab: 30 px text on paper with a 4 px card-red marker above the active one. Hover looks the same as selected. */
class STNWKPaperTab : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(STNWKPaperTab)
        : _IsActive(false)
    {}
        SLATE_ARGUMENT(TSharedPtr<FTNWKCoverVisuals>, Visuals)
        SLATE_ARGUMENT(FText, Label)
        SLATE_ATTRIBUTE(bool, IsActive)
        SLATE_EVENT(FSimpleDelegate, OnChosen)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);
    virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
        FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
    virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;

private:
    TAttribute<bool> IsActive;
    FSimpleDelegate OnChosen;
};
