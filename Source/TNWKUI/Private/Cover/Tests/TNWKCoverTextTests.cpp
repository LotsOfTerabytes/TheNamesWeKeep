#include "Cover/TNWKCoverLayout.h"
#include "Cover/TNWKCoverStyle.h"
#include "Cover/TNWKCoverText.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

namespace TNWKCoverTextTests
{
    static constexpr EAutomationTestFlags Flags =
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKCoverTextTest, "TNWK.UI.Cover.Text", TNWKCoverTextTests::Flags)

bool FTNWKCoverTextTest::RunTest(const FString& Parameters)
{
    FTNWKCoverStoryDate Date;
    Date.Year = 1903;
    Date.Month = 4;
    Date.Day = 18;
    TestEqual(TEXT("Dateline from the story date"), TNWKCoverText::FormatDateline(Date).ToString(), FString(TEXT("18 April 1903")));
    TestEqual(TEXT("Dateline with a place"),
        TNWKCoverText::FormatDateline(Date, FText::FromString(TEXT("Mercy"))).ToString(), FString(TEXT("Mercy, 18 April 1903")));

    FTNWKCoverStoryDate Bad;
    Bad.Year = 1903;
    Bad.Month = 2;
    Bad.Day = 30;
    TestFalse(TEXT("30 February is invalid"), Bad.IsValid());

    TestEqual(TEXT("P02 is in the prologue"), UTNWKChapterTitles::ChapterIdForMission(TEXT("P02")), FName(TEXT("P")));
    TestEqual(TEXT("C5_02 is in Chapter Five"), UTNWKChapterTitles::ChapterIdForMission(TEXT("C5_02")), FName(TEXT("C5")));
    TestEqual(TEXT("E04 is in the epilogue"), UTNWKChapterTitles::ChapterIdForMission(TEXT("E04")), FName(TEXT("E")));
    TestEqual(TEXT("Unknown ids map to none"), UTNWKChapterTitles::ChapterIdForMission(TEXT("A_ROSA_1")), FName());

    FTNWKCoverStoryDate October;
    October.Year = 1903;
    October.Month = 10;
    October.Day = 1;
    const FTNWKCoverCard Card = TNWKCoverText::MakeChapterCard(nullptr, TEXT("C5"), October);
    TestEqual(TEXT("Chapter card kind"), Card.Kind, ETNWKCoverCardKind::Chapter);
    TestEqual(TEXT("Number line"), Card.NumberLine.ToString(), FString(TEXT("Chapter Five")));
    TestEqual(TEXT("Title from the bible"), Card.Title.ToString(), FString(TEXT("Open the Door")));
    TestEqual(TEXT("Dateline"), Card.Line.ToString(), FString(TEXT("1 October 1903")));
    TestTrue(TEXT("Chapter cards are paper"), Card.IsPaper());
    TestFalse(TEXT("Restart covers are on the scrim"), TNWKCoverText::MakeRestartCard(FText::GetEmpty()).IsPaper());

    // US-UI-04 criterion 7: no punitive restart wording.
    TestTrue(TEXT("Plain restart line"), TNWKCoverText::IsRestartLineAllowed(TEXT("Back to the yard")));
    TestFalse(TEXT("'failed'"), TNWKCoverText::IsRestartLineAllowed(TEXT("Mission failed")));
    TestFalse(TEXT("'Game Over'"), TNWKCoverText::IsRestartLineAllowed(TEXT("Game Over")));
    TestFalse(TEXT("'you died'"), TNWKCoverText::IsRestartLineAllowed(TEXT("You died")));
    TestFalse(TEXT("'wasted'"), TNWKCoverText::IsRestartLineAllowed(TEXT("WASTED")));

    // US-UI-04 criterion 5 with the M1 stub: Rosa's tariff book and the Price house open, Tom's recipe complete.
    FTNWKCoverArcStub Arcs;
    TSet<FName> Resolved;
    for (const FTNWKCoverArcStub::FArc& Arc : Arcs.GetArcs())
    {
        if (Arc.Id != FName(TEXT("arc.rosa_tariff")) && Arc.Id != FName(TEXT("arc.price_house")))
        {
            Resolved.Add(Arc.Id);
        }
    }
    Arcs.SetResolvedArcs(Resolved);
    const TArray<FText> Open = Arcs.GetOpenArcTitlesBefore(TEXT("C5_04"));
    if (TestEqual(TEXT("Exactly the open arcs"), Open.Num(), 2))
    {
        TestEqual(TEXT("Rosa's tariff book"), Open[0].ToString(), FString(TEXT("Rosa's tariff book")));
        TestEqual(TEXT("The Price house"), Open[1].ToString(), FString(TEXT("The Price house")));
    }
    Resolved.Remove(FName(TEXT("arc.headstones")));
    Arcs.SetResolvedArcs(Resolved);
    TestEqual(TEXT("The headstones arc expires before E02, not C5_04"), Arcs.GetOpenArcTitlesBefore(TEXT("E02")).Num(), 1);

    const FTNWKNoticeRequest Notice = TNWKCoverText::MakeContinuousSequenceNotice(TEXT("C5_04"), Open);
    TestEqual(TEXT("Notice lists the arcs"), Notice.ExpiringArcTitles.Num(), 2);
    TestTrue(TEXT("Notice says free roaming as Amos ends"), Notice.ClosingLine.ToString().Contains(TEXT("Free roaming as Amos ends")));
    TestEqual(TEXT("Content notice kind"), TNWKCoverText::MakeContentNotice(TEXT("P02")).Kind, ETNWKNoticeKind::ContentAndPhotosensitivity);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKCoverScaleTest, "TNWK.UI.Cover.Scale", TNWKCoverTextTests::Flags)

bool FTNWKCoverScaleTest::RunTest(const FString& Parameters)
{
    using namespace TNWKCoverLayout;
    const FVector2f P1080(1920.0f, 1080.0f);
    const FVector2f P768(1366.0f, 768.0f);
    const FVector2f P1440(2560.0f, 1440.0f);
    const FVector2f Ultrawide(3440.0f, 1440.0f);

    // US-UI-04 criterion 4 and DESIGN.md §8.
    TestEqual(TEXT("Title 96 px at 1080p"), EffectiveTextPx(DisplayHeroPx, ETNWKTextRole::DisplayHero, ETNWKTextSize::Percent100, P1080), 96.0f);
    TestEqual(TEXT("Dateline 24 px at 1080p"), EffectiveTextPx(BodyPx, ETNWKTextRole::Body, ETNWKTextSize::Percent100, P1080), 24.0f);
    TestTrue(TEXT("Dateline at least 20 px at 1366 x 768"),
        EffectiveTextPx(BodyPx, ETNWKTextRole::Body, ETNWKTextSize::Percent100, P768) >= MinTextPxAtReference);
    TestTrue(TEXT("Nothing below 17 px anywhere"),
        EffectiveTextPx(MinTextPxAtReference, ETNWKTextRole::Small, ETNWKTextSize::Percent100, P768) >= MinTextPxAnywhere);
    TestEqual(TEXT("Text floor at 768p"), TextScale(P768), TextScaleFloor);
    TestEqual(TEXT("1440p scales text by 1.33"), TextScale(P1440), 2560.0f / 1920.0f, 0.001f);
    TestEqual(TEXT("Ultrawide keeps the 16:9 height"), LayoutScale(Ultrawide), 1440.0f / 1080.0f, 0.001f);

    TestEqual(TEXT("Display Hero ignores the text-size setting"),
        EffectiveTextPx(DisplayHeroPx, ETNWKTextRole::DisplayHero, ETNWKTextSize::Percent150, P1080), 96.0f);
    TestEqual(TEXT("Body at 125%"), EffectiveTextPx(BodyPx, ETNWKTextRole::Body, ETNWKTextSize::Percent125, P1080), 30.0f);
    TestEqual(TEXT("Body at 150%"), EffectiveTextPx(BodyPx, ETNWKTextRole::Body, ETNWKTextSize::Percent150, P1080), 36.0f);
    TestEqual(TEXT("Small at 125%"), EffectiveTextPx(20.0f, ETNWKTextRole::Small, ETNWKTextSize::Percent125, P1080), 24.0f);

    TestEqual(TEXT("Slate size for 24 px"), PxToSlateFontSize(24.0f), 18.0f);
    TestEqual(TEXT("HUD margin"), HudMargin(false).Left, 48.0f);
    TestEqual(TEXT("Wide HUD margin"), HudMargin(true).Top, 64.0f);

    const FLinearColor Paper = Hex(TEXT("F3F1EC"));
    TestEqual(TEXT("Paper round-trips to its hex"), Paper.ToFColor(true), FColor(0xF3, 0xF1, 0xEC, 0xFF));
    return true;
}

#endif
