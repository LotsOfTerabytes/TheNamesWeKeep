#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Cover/TNWKCoverTypes.h"
#include "TNWKCoverStyle.generated.h"

class UFont;

/**
 * Tunables for cover screens (US-UI-04). Colours and type sizes are DESIGN.md tokens and live in code
 * (TNWKCoverLayout.h); this asset holds timings, limits and font assets so they can change without code.
 *
 * Until a project asset exists, the subsystem uses this class's defaults. Values marked "proposal" are not yet
 * in DESIGN.md and need the interface owner's approval before they are treated as final.
 */
UCLASS(BlueprintType)
class TNWKUI_API UTNWKCoverStyle : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    /** Fade from the world to the scrim, #0E0C0A. 300 ms (US-UI-04: proposed DESIGN.md addition). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fades", meta = (ClampMin = "0", Units = "s"))
    float FadeSeconds = 0.3f;

    /** Fade from any cover back to the world. 300 ms (US-UI-04: proposed DESIGN.md addition). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fades", meta = (ClampMin = "0", Units = "s"))
    float RevealSeconds = 0.3f;

    /** Fade-in of paper cards and notices. 600 ms (DESIGN.md §9, Chapter card). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fades", meta = (ClampMin = "0", Units = "s"))
    float CardFadeInSeconds = 0.6f;

    /**
     * With reduced motion on, every fade and card blend uses this instead. Proposal: a short dissolve rather than a
     * hard cut, so a dark world never jumps to white paper in one frame (a full-screen luminance step).
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fades", meta = (ClampMin = "0", Units = "s"))
    float ReducedMotionFadeSeconds = 0.1f;

    /** Minimum time a chapter card stays fully up, for reading. Proposal. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Holds", meta = (ClampMin = "0", Units = "s"))
    float ChapterCardMinHoldSeconds = 3.5f;

    /** Minimum time a dated card stays fully up. Proposal. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Holds", meta = (ClampMin = "0", Units = "s"))
    float DatedCardMinHoldSeconds = 2.5f;

    /** Minimum time a "months pass" card stays fully up. Proposal. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Holds", meta = (ClampMin = "0", Units = "s"))
    float TimePassesMinHoldSeconds = 3.0f;

    /** Minimum time the sleep card stays fully up. Proposal. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Holds", meta = (ClampMin = "0", Units = "s"))
    float SleepMinHoldSeconds = 1.0f;

    /** Minimum time the restart line stays fully up, so it can be read. Proposal. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Holds", meta = (ClampMin = "0", Units = "s"))
    float RestartMinHoldSeconds = 1.5f;

    /** Maximum cover hold for a swap on the reference laptop (WORLD_STREAMING_ARCHITECTURE.md, change policy). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Holds", meta = (ClampMin = "0", Units = "s"))
    float SwapHoldLimitSeconds = 1.5f;

    /** Hold limit for a season change behind a chapter card, and for the dated card before C5_02 (Load times table). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Holds", meta = (ClampMin = "0", Units = "s"))
    float SeasonChangeHoldLimitSeconds = 8.0f;

    /** Hold limit for loading a save in the valley on the reference laptop (Load times table). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Holds", meta = (ClampMin = "0", Units = "s"))
    float LoadHoldLimitSeconds = 15.0f;

    /** A token neither ended nor holding work for this long is logged as CoverStale. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Holds", meta = (ClampMin = "0", Units = "s"))
    float StaleWarningSeconds = 30.0f;

    /** After a notice is fully up, input is ignored this long so a held button from the last screen cannot answer it. Proposal. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Notice", meta = (ClampMin = "0", Units = "s"))
    float NoticeArmSeconds = 0.35f;

    /** If the swap chain stops reporting presented frames for this long, fall back to painted alpha and log it. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation", meta = (ClampMin = "0.1", Units = "s"))
    float PresentStallSeconds = 1.0f;

    /**
     * Reference pixels kept clear at the bottom of every cover for subtitles and captions (caption-safe layout):
     * three 150% subtitle lines (42 px at 1.35), 20 px padding, 64 px above the 32 px HUD margin. Proposal.
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Layout", meta = (ClampMin = "0"))
    float CaptionBandHeight = 288.0f;

    /** Width of the 4 px card-red rule on cards. DESIGN.md gives thickness only; width is a proposal. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Layout", meta = (ClampMin = "0"))
    float RuleWidth = 128.0f;

    /** Text column width on notices, in reference pixels. Proposal. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Layout", meta = (ClampMin = "480"))
    float NoticeColumnWidth = 960.0f;

    /** League Gothic (OFL). Until the font asset is imported, the engine default face is used (TEMP). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fonts")
    TSoftObjectPtr<UFont> DisplayFont;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fonts")
    FName DisplayTypeface = TEXT("Regular");

    /** Old Standard TT (OFL), regular and italic faces in one composite font. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fonts")
    TSoftObjectPtr<UFont> PrintFont;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fonts")
    FName PrintTypeface = TEXT("Regular");

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fonts")
    FName PrintItalicTypeface = TEXT("Italic");

    /** Newsreader (OFL). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fonts")
    TSoftObjectPtr<UFont> TextFont;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fonts")
    FName TextTypeface = TEXT("Regular");

    /** Builds the timing for one cover request. */
    FTNWKCoverTiming ResolveTiming(ETNWKCoverReason Reason, const FTNWKCoverCard& Card, const FTNWKCoverOptions& Options,
        bool bReducedMotion) const;
};

/** One chapter's card text: the bible's chapter names. */
USTRUCT(BlueprintType)
struct TNWKUI_API FTNWKChapterTitle
{
    GENERATED_BODY()

    /** Chapter ID as in world-state/data/calendar.json: P, C1 to C6, E. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chapter")
    FName ChapterId;

    /** "Prologue", "Chapter One" ... "Epilogue". */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chapter")
    FText NumberLine;

    /** The bible's chapter name, such as "Open the Door". */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chapter")
    FText Title;
};

/** Chapter titles for chapter cards. Defaults mirror docs/STORY_BIBLE.md and world-state/data/calendar.json. */
UCLASS(BlueprintType)
class TNWKUI_API UTNWKChapterTitles : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    UTNWKChapterTitles();

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chapters")
    TArray<FTNWKChapterTitle> Chapters;

    const FTNWKChapterTitle* FindChapter(FName ChapterId) const;

    /** The chapter of a bible mission ID: P01 and P02 to P, C5_02 to C5, E01 to E. NAME_None if not recognised. */
    static FName ChapterIdForMission(FName MissionId);
};
