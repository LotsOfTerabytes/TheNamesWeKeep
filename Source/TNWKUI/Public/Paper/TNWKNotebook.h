// The Names We Keep: unofficial fan concept. What the paper says (US-UI-03): Amos's squared notebook, Nell's ruled ledger,
// the fund book, Mercy's slate and printed documents, built from story state as plain text. No widget here.
//
// None of it is a score. The fund book carries the money in and out; the slate counts seats, food and routes; nothing else
// about the story's tracks reaches paper. FTNWKFundLine has no "legitimate" field on purpose.

#pragma once

#include "CoreMinimal.h"
#include "Misc/Optional.h"

class FTNWKSurveyMapModel;

enum class ETNWKHand : uint8
{
    Amos,
    Nell,
    Bea,
    Tom
};

/** One movement of money, as the story journal records it. */
struct TNWKUI_API FTNWKFundLine
{
    /** The world-state fund kind: subscriptions, supplies, wages_kept ... */
    FName Kind;
    /** Dollars; below zero is money out. */
    int32 Amount = 0;
    /** The mission it came from. It decides whose hand wrote it. */
    FName Source;
    /** The day, when the caller knows it. */
    FText Date;
};

/** The slate's practical counts. An unset count is not chalked up. */
struct TNWKUI_API FTNWKSlateCounts
{
    TOptional<int32> Seats;
    TOptional<int32> FoodDays;
    TOptional<int32> Routes;
    bool bRationing = false;
};

/** Everything the paper reads from the story. Fill it from IStoryState when a screen opens. */
struct TNWKUI_API FTNWKPaperStory
{
    /** "amos" or "nell" (IStoryState::Protagonist). */
    FName Protagonist = FName(TEXT("amos"));
    /** The running mission, or NAME_None between missions. */
    FName Mission;
    /** What the player is doing now: the running stage's objective, as the play screen words it. */
    FText Objective;
    /** The story date, already formatted ("18 April 1903"). */
    FText Date;
    /** In the order they were finished. */
    TArray<FName> Completed;
    /** What could be started now (IStoryState::AvailableMissions). */
    TArray<FName> Available;
    /** The mercy.layer variant showing now. */
    FName MercyState;
    /** Mercy's money before the first entry. */
    int32 FundOpening = 80;
    TArray<FTNWKFundLine> Fund;
    TOptional<FTNWKSlateCounts> Slate;
    /** Documents in hand besides the ones finished missions give. */
    TArray<FName> Documents;
};

/** What the notebook knows about a mission. */
struct TNWKUI_API FTNWKMissionNote
{
    FName Id;
    /** The bible's title. */
    FText Title;
    /** A short errand, for the list of what could be done next. */
    FText Errand;
    /** Where it happens on the survey sheet, or NAME_None. */
    FName Place;
    /** What the hand wrote once it was over. True whatever the player chose. */
    FText Log;
};

enum class ETNWKLineStyle : uint8
{
    Entry,
    /** Smaller, secondary ink. */
    Small,
    /** Struck through, and kept. */
    Struck,
    /** A verification mark in link blue (Nell). */
    Mark,
    /** A name that starts a new entry. */
    Name
};

struct TNWKUI_API FTNWKPageLine
{
    FText Text;
    ETNWKLineStyle Style = ETNWKLineStyle::Entry;
};

enum class ETNWKNotebookSection : uint8
{
    Now,
    People,
    Places,
    Days
};

struct TNWKUI_API FTNWKNotebookPage
{
    ETNWKNotebookSection Section = ETNWKNotebookSection::Now;
    FText Heading;
    TArray<FTNWKPageLine> Lines;
    /** Amos's sketch of the doorway and the table (P01). */
    bool bDoorSketch = false;
};

/** How much a page holds at the present text size and window. */
struct TNWKUI_API FTNWKPageFit
{
    int32 CharactersPerLine = 42;
    int32 LinesPerPage = 17;

    int32 LinesFor(const FText& Text) const;
};

struct TNWKUI_API FTNWKNotebook
{
    ETNWKHand Hand = ETNWKHand::Amos;
    TArray<FTNWKNotebookPage> Pages;

    static FTNWKNotebook Build(const FTNWKPaperStory& Story, const FTNWKSurveyMapModel& Map, const FTNWKPageFit& Fit);

    /** The first page of a section, or 0. */
    int32 FindSection(ETNWKNotebookSection Section) const;

    /** The note for a mission, or nullptr for an unknown ID. */
    static const FTNWKMissionNote* FindMission(FName Mission);
    static const TArray<FTNWKMissionNote>& AllMissions();
};

struct TNWKUI_API FTNWKFundRow
{
    FText Date;
    FText What;
    /** One of these is empty. */
    FText In;
    FText Out;
};

struct TNWKUI_API FTNWKFundPage
{
    ETNWKHand Keeper = ETNWKHand::Bea;
    int32 BroughtForward = 0;
    int32 CarriedForward = 0;
    TArray<FTNWKFundRow> Rows;
};

struct TNWKUI_API FTNWKFundBook
{
    static constexpr int32 RowsPerPage = 12;

    /** Bea keeps it; Tom from C4_04; Nell from E01. New detail for the writers: the handover points (US-UI-03). */
    static ETNWKHand KeeperFor(FName SourceMission);
    /** A keeper always starts on a new page. */
    static TArray<FTNWKFundPage> Build(int32 Opening, const TArray<FTNWKFundLine>& Lines);
    static FText Describe(FName Kind);
    static FText KeeperTitle(ETNWKHand Keeper);
};

namespace TNWKSlate
{
    /** The slate's lines, top to bottom. */
    TNWKUI_API TArray<FText> Lines(const FTNWKSlateCounts& Counts);
}

enum class ETNWKPaperStock : uint8
{
    Newsprint,
    Letter,
    /** Meridian's letterhead: a blue-black band with gilt lettering. */
    Meridian
};

/** A printed sheet or a letter, as live text. */
struct TNWKUI_API FTNWKPaperDocument
{
    FName Id;
    /** The name on the list of papers in hand. */
    FText Label;
    FText Masthead;
    FText Headline;
    TArray<FText> Body;
    FText Signature;
    ETNWKPaperStock Stock = ETNWKPaperStock::Newsprint;
    /** In hand once this mission is complete. */
    FName FromMission;

    /** The same words with no page around them, one paragraph after another. */
    FText Transcript() const;

    static const TArray<FTNWKPaperDocument>& All();
    static const FTNWKPaperDocument* Find(FName Id);
    /** What the player holds now, oldest first. */
    static TArray<const FTNWKPaperDocument*> InHand(const FTNWKPaperStory& Story);
};
