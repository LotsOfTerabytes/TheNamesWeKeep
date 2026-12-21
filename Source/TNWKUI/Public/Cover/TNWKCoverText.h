#pragma once

#include "CoreMinimal.h"
#include "Cover/TNWKCoverTypes.h"

class UTNWKChapterTitles;

/**
 * Builders for cover cards and notices. All wording here that the bible does not state is a draft
 * ("New detail" for the writers to approve): the dateline's place name and the warning's wording are open
 * questions in US-UI-04.
 */
namespace TNWKCoverText
{
    /** "18 April 1903", or "Mercy, 18 April 1903" when a place is given. Empty for an invalid date. */
    TNWKUI_API FText FormatDateline(const FTNWKCoverStoryDate& Date, const FText& Place = FText::GetEmpty());

    /** The full chapter card. Falls back to the class defaults when Titles is null. */
    TNWKUI_API FTNWKCoverCard MakeChapterCard(const UTNWKChapterTitles* Titles, FName ChapterId,
        const FTNWKCoverStoryDate& Date, const FText& Place = FText::GetEmpty());

    /** The small dated card (for example before C5_02). */
    TNWKUI_API FTNWKCoverCard MakeDatedCard(const FTNWKCoverStoryDate& Date, const FText& Place = FText::GetEmpty());

    /** The C6_04 "months pass" card. Title defaults to "Months pass" (New detail: wording for the writers). */
    TNWKUI_API FTNWKCoverCard MakeTimePassesCard(const FTNWKCoverStoryDate& Date, const FText& Title = FText::GetEmpty(),
        const FText& Place = FText::GetEmpty());

    /** The sleep card: an optional short title such as "Morning", and the date. */
    TNWKUI_API FTNWKCoverCard MakeSleepCard(const FTNWKCoverStoryDate& Date, const FText& Title = FText::GetEmpty());

    /** The restart cover with the mission's plain restart line, such as "Back to the yard". */
    TNWKUI_API FTNWKCoverCard MakeRestartCard(const FText& RestartLine);

    /**
     * Runtime guard for restart lines (US-UI-04 criterion 7). Content lint (tools-pipeline) is the real gate;
     * this refuses punitive wording that slips through. Case-insensitive.
     */
    TNWKUI_API bool IsRestartLineAllowed(const FString& Line);

    /** Draft wording for the continuous-sequence warning before C5_04. */
    TNWKUI_API FTNWKNoticeRequest MakeContinuousSequenceNotice(FName MissionId, const TArray<FText>& ExpiringArcTitles);

    /** Draft wording for the content and photosensitivity notice before P02 and C5_04. */
    TNWKUI_API FTNWKNoticeRequest MakeContentNotice(FName MissionId);
}

/**
 * Where the notice gets the open companion arcs that expire before a mission.
 *
 * The live source is narrative-systems' ITNWKExpiringArcs (US-NAR-04, through IStoryState's ExpiringArcs read).
 * This UI-side interface keeps TNWKUI from depending on TNWKStory; narrative-systems or gameplay-missions adapts
 * the live interface to it. FTNWKCoverArcStub is the M1 stub.
 */
class TNWKUI_API ITNWKCoverArcSource
{
public:
    virtual ~ITNWKCoverArcSource() = default;

    /** Titles of the arcs still open that expire before MissionId, in data order. */
    virtual TArray<FText> GetOpenArcTitlesBefore(FName MissionId) const = 0;
};

/**
 * M1 stub over a compiled-in copy of world-state/data/arcs.json (ids, titles, expiresBefore).
 * TEMP: remove when US-NAR-04 lands. Resolved arcs are supplied by the caller (from a golden save in tests).
 */
class TNWKUI_API FTNWKCoverArcStub final : public ITNWKCoverArcSource
{
public:
    struct FArc
    {
        FName Id;
        FText Title;
        FName ExpiresBefore;
    };

    FTNWKCoverArcStub();

    void SetResolvedArcs(const TSet<FName>& InResolvedArcIds) { ResolvedArcIds = InResolvedArcIds; }
    const TArray<FArc>& GetArcs() const { return Arcs; }

    virtual TArray<FText> GetOpenArcTitlesBefore(FName MissionId) const override;

private:
    TArray<FArc> Arcs;
    TSet<FName> ResolvedArcIds;
};
