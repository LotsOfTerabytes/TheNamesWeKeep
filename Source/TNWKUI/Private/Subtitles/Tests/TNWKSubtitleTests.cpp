#include "Cover/TNWKCoverLayout.h"
#include "Subtitles/TNWKSubtitleLayout.h"
#include "Subtitles/TNWKSubtitleModel.h"
#include "Subtitles/TNWKSubtitleSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Math/RandomStream.h"
#include "Misc/AutomationTest.h"

namespace TNWKSubtitleTests
{
    static constexpr EAutomationTestFlags Flags =
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

    static FTNWKSubtitleLine MakeLine(int64 Key, const TCHAR* Id, const TCHAR* Speaker, const TCHAR* Text, float Duration = 0.0f)
    {
        FTNWKSubtitleLine Line;
        Line.ConversationKey = Key;
        Line.LineId = FName(Id);
        Line.Speaker = FName(Speaker);
        Line.Text = FText::FromString(Text);
        Line.DurationSeconds = Duration;
        return Line;
    }

    /** A sentence of short words with commas and full stops, like the draft script. */
    static FString MakeSentence(FRandomStream& Random)
    {
        static const TCHAR* const Words[] = {
            TEXT("the"), TEXT("table"), TEXT("door"), TEXT("hinges"), TEXT("measure"), TEXT("first"), TEXT("Nell"),
            TEXT("Amos"), TEXT("press"), TEXT("supper"), TEXT("Mercy"), TEXT("knew"), TEXT("still"), TEXT("there"),
            TEXT("train"), TEXT("letter"), TEXT("you"), TEXT("don't"), TEXT("have"), TEXT("to"), TEXT("settle"), TEXT("it")
        };
        FString Out;
        const int32 Phrases = Random.RandRange(1, 6);
        for (int32 Phrase = 0; Phrase < Phrases; ++Phrase)
        {
            const int32 Count = Random.RandRange(2, 7);
            for (int32 Word = 0; Word < Count; ++Word)
            {
                if (!Out.IsEmpty())
                {
                    Out += TEXT(" ");
                }
                Out += Words[Random.RandRange(0, UE_ARRAY_COUNT(Words) - 1)];
            }
            Out += Phrase + 1 == Phrases ? TEXT(".") : (Random.FRand() < 0.5f ? TEXT(",") : TEXT("."));
        }
        return Out;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKSubtitleLayoutTest, "TNWK.UI.Subtitle.Layout", TNWKSubtitleTests::Flags)

bool FTNWKSubtitleLayoutTest::RunTest(const FString& Parameters)
{
    using namespace TNWKSubtitleLayout;

    TestEqual(TEXT("Two lines by default"), MaxLinesPerCard(ETNWKSubtitleSize::Px28), 2);
    TestEqual(TEXT("Three lines at 42 px"), MaxLinesPerCard(ETNWKSubtitleSize::Px42), 3);
    TestEqual(TEXT("Default size 28 px"), SubtitlePx(ETNWKSubtitleSize::Px28), 28.0f);
    TestEqual(TEXT("Default scrim 74%"), ScrimAlpha(ETNWKSubtitleScrim::Percent74, false), 0.74f);
    TestEqual(TEXT("Raised scrim 85%"), ScrimAlpha(ETNWKSubtitleScrim::Percent74, true), 0.85f);
    TestEqual(TEXT("Raising never lowers 100%"), ScrimAlpha(ETNWKSubtitleScrim::Percent100, true), 1.0f);

    const FString Text = TEXT("When you came back for me, did you know my mother was still in there? I knew. You don't have to settle it today.");
    const TArray<int32> Marks = FindPunctuationMarks(Text);
    TestTrue(TEXT("Marks found at punctuation"), Marks.Num() >= 3);

    TArray<FString> Pages;
    TestTrue(TEXT("Splits at phrase marks"), SplitPages(Text, Marks, 84, Pages));
    TestTrue(TEXT("More than one page"), Pages.Num() >= 2);
    for (const FString& Page : Pages)
    {
        TestTrue(FString::Printf(TEXT("Page within 84: '%s'"), *Page), Page.Len() <= 84);
        TestTrue(FString::Printf(TEXT("Page ends at a phrase: '%s'"), *Page),
            Page.EndsWith(TEXT(",")) || Page.EndsWith(TEXT(".")) || Page.EndsWith(TEXT("?")));
        const TArray<FString> Lines = BreakLines(Page, 2);
        TestTrue(TEXT("At most two lines"), Lines.Num() <= 2);
        for (const FString& Line : Lines)
        {
            TestTrue(FString::Printf(TEXT("Line within 42: '%s'"), *Line), Line.Len() <= MaxCharsPerLine);
        }
    }

    TArray<FString> NoMarks;
    TestFalse(TEXT("No marks: reported for lint"), SplitPages(FString::ChrN(50, TEXT('a')) + TEXT(" ") + FString::ChrN(50, TEXT('b')), {}, 84, NoMarks));
    TestEqual(TEXT("Still split so it shows"), NoMarks.Num(), 2);

    TestEqual(TEXT("Short text is one line"), BreakLines(TEXT("I knew."), 2).Num(), 1);
    const TArray<FString> Balanced = BreakLines(TEXT("He measures the doorway first and then the table legs twice"), 2);
    if (TestEqual(TEXT("Two balanced lines"), Balanced.Num(), 2))
    {
        TestTrue(TEXT("Balanced within 12 characters"), FMath::Abs(Balanced[0].Len() - Balanced[1].Len()) <= 12);
    }

    // DLG-13-style sweep over a synthetic script (US-UI-02 criterion 2), at both card sizes.
    FRandomStream Random(1903);
    int32 Lines = 0;
    for (int32 Sample = 0; Sample < 5000; ++Sample)
    {
        const FString Sentence = TNWKSubtitleTests::MakeSentence(Random);
        for (const ETNWKSubtitleSize Size : { ETNWKSubtitleSize::Px28, ETNWKSubtitleSize::Px42 })
        {
            const int32 MaxLines = MaxLinesPerCard(Size);
            TArray<FString> SweepPages;
            const bool bAtMarks = SplitCardPages(Sentence, FindPunctuationMarks(Sentence), MaxLines, SweepPages);
            for (const FString& Page : SweepPages)
            {
                const TArray<FString> PageLines = BreakLines(Page, MaxLines);
                Lines += PageLines.Num();
                if (PageLines.Num() > MaxLines)
                {
                    AddError(FString::Printf(TEXT("Too many lines for '%s'"), *Page));
                }
                for (const FString& Line : PageLines)
                {
                    if (Line.Len() > MaxCharsPerLine)
                    {
                        AddError(FString::Printf(TEXT("Line over 42: '%s'"), *Line));
                    }
                }
            }
            // Phrases in the generator never exceed 7 short words, so every split must land on a mark.
            if (!bAtMarks)
            {
                AddError(FString::Printf(TEXT("Split off a phrase mark: '%s'"), *Sentence));
            }
        }
    }
    TestTrue(TEXT("Sweep laid out lines"), Lines > 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKSubtitleContrastTest, "TNWK.UI.Subtitle.Contrast", TNWKSubtitleTests::Flags)

bool FTNWKSubtitleContrastTest::RunTest(const FString& Parameters)
{
    using namespace TNWKSubtitleLayout;
    const FLinearColor Ground = ScrimOverMidGrey(0.74f);
    for (const TCHAR* Speaker : { TEXT("amos"), TEXT("nell"), TEXT("rosa"), TEXT("bea"), TEXT("harker"), TEXT("tom") })
    {
        const float Ratio = ContrastRatio(SpeakerColour(FName(Speaker)), Ground);
        TestTrue(FString::Printf(TEXT("%s at least 4.5:1 on the 74%% scrim over mid-grey (%.2f)"), Speaker, Ratio), Ratio >= 4.5f);
    }
    TestTrue(TEXT("Line text is AAA"), ContrastRatio(TNWKCoverLayout::UiInk(), Ground) >= 7.0f);
    TestEqual(TEXT("Unknown speakers use UI ink"), SpeakerColour(FName(TEXT("silas"))), TNWKCoverLayout::UiInk());
    TestEqual(TEXT("Names are written out"), SpeakerDisplayName(FName(TEXT("nell"))).ToString(), FString(TEXT("Nell")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKSubtitleTimingTest, "TNWK.UI.Subtitle.Timing", TNWKSubtitleTests::Flags)

bool FTNWKSubtitleTimingTest::RunTest(const FString& Parameters)
{
    using namespace TNWKSubtitleTests;
    using namespace TNWKSubtitleLayout;

    // No audio: time from text length.
    {
        FTNWKSubtitleModel Model;
        TestTrue(TEXT("Subtitles on by default"), Model.AreSubtitlesEnabled());
        TestTrue(TEXT("Captions on by default"), Model.AreCaptionsEnabled());
        const TCHAR* Text = TEXT("Measure the doorway first.");
        TestTrue(TEXT("Line shows"), Model.StartLine(MakeLine(1, TEXT("L1"), TEXT("amos"), Text), 0.0));
        const TArray<FTNWKSubtitleCardView> Cards = Model.GetVisibleCards();
        if (TestEqual(TEXT("One card"), Cards.Num(), 1))
        {
            TestEqual(TEXT("Speaker name"), Cards[0].SpeakerName.ToString(), FString(TEXT("Amos")));
            TestEqual(TEXT("Speaker colour"), Cards[0].SpeakerColour, SpeakerColour(FName(TEXT("amos"))));
        }
        const double Reading = ReadingSeconds(FCString::Strlen(Text));
        Model.EndLine(1, TEXT("L1"), ETNWKSubtitleLineEnd::Completed, 0.1);
        Model.Tick(Reading - 0.05);
        TestEqual(TEXT("Held for its reading time after the line ends"), Model.GetCardCount(), 1);
        Model.Tick(Reading + 0.05);
        TestEqual(TEXT("Gone after its reading time"), Model.GetCardCount(), 0);
    }

    // With audio longer than reading time, the card follows the audio.
    {
        FTNWKSubtitleModel Model;
        Model.StartLine(MakeLine(1, TEXT("L1"), TEXT("nell"), TEXT("I knew."), 6.0f), 0.0);
        Model.Tick(5.9);
        TestEqual(TEXT("Follows the audio"), Model.GetCardCount(), 1);
    }

    // Pages advance; an interruption keeps only the page being spoken.
    {
        FTNWKSubtitleModel Model;
        const TCHAR* Long = TEXT("When you came back for me, did you know my mother was still in there? I knew. You don't have to settle it today, there is still a train.");
        Model.StartLine(MakeLine(7, TEXT("L2"), TEXT("nell"), Long), 0.0);
        const FString First = Model.GetVisibleCards()[0].Text;
        Model.EndLine(7, TEXT("L2"), ETNWKSubtitleLineEnd::Interrupted, 0.2);
        Model.Tick(0.5);
        TestEqual(TEXT("Interrupted card still shows the spoken page"), Model.GetVisibleCards().Num() > 0 ? Model.GetVisibleCards()[0].Text : FString(), First);
        Model.Tick(30.0);
        TestEqual(TEXT("No unspoken page ever appears"), Model.GetCardCount(), 0);
    }

    // A new line in the same conversation replaces the card; another conversation's does not.
    {
        FTNWKSubtitleModel Model;
        Model.StartLine(MakeLine(1, TEXT("A"), TEXT("amos"), TEXT("Lift.")), 0.0);
        Model.StartLine(MakeLine(1, TEXT("B"), TEXT("nell"), TEXT("Hinges first.")), 0.5);
        TestEqual(TEXT("Replaced"), Model.GetCardCount(), 1);
        Model.StartLine(MakeLine(2, TEXT("C"), TEXT("rosa"), TEXT("Supper.")), 0.6);
        TestEqual(TEXT("Second conversation adds a card"), Model.GetCardCount(), 2);
        Model.EndConversation(1);
        TestEqual(TEXT("Conversation end clears its card"), Model.GetCardCount(), 1);
    }

    // Background conversations (DLG-05) only when asked for.
    {
        FTNWKSubtitleModel Model;
        FTNWKSubtitleLine Background = MakeLine(3, TEXT("BG"), TEXT("tom"), TEXT("Pass the salt."));
        Background.Channel = ETNWKSubtitleChannelUI::Background;
        TestFalse(TEXT("Background hidden by default"), Model.StartLine(Background, 0.0));
        Model.SetShowBackground(true);
        TestTrue(TEXT("Background shown when enabled"), Model.StartLine(Background, 0.0));
    }

    // Captions (DLG-14): bracketed, at least 2 s, toggled separately from subtitles.
    {
        FTNWKSubtitleModel Model;
        TestTrue(TEXT("Caption shows"), Model.ShowCaption(TEXT("cap.door_voices"), FText::FromString(TEXT("Voices behind the door")), 0.0));
        const TArray<FTNWKSubtitleCardView> Cards = Model.GetVisibleCards();
        if (TestEqual(TEXT("Caption card"), Cards.Num(), 1))
        {
            TestTrue(TEXT("Caption is bracketed"), Cards[0].Text.StartsWith(TEXT("[")) && Cards[0].Text.EndsWith(TEXT("]")));
            TestTrue(TEXT("Caption has no speaker name"), Cards[0].SpeakerName.IsEmpty());
        }
        Model.Tick(1.9);
        TestEqual(TEXT("Caption stays at least 2 s"), Model.GetCardCount(), 1);
        Model.Tick(2.1);
        TestEqual(TEXT("Caption leaves after 2 s"), Model.GetCardCount(), 0);

        Model.SetCaptionsEnabled(false);
        TestFalse(TEXT("Captions off: no caption"), Model.ShowCaption(TEXT("cap.bar"), FText::FromString(TEXT("The bar drops")), 3.0));
        TestTrue(TEXT("Captions off: lines still show"), Model.StartLine(MakeLine(1, TEXT("L"), TEXT("amos"), TEXT("Lift the bar.")), 3.0));

        Model.SetSubtitlesEnabled(false);
        Model.SetCaptionsEnabled(true);
        TestFalse(TEXT("Subtitles off: no line"), Model.StartLine(MakeLine(1, TEXT("M"), TEXT("amos"), TEXT("Again.")), 4.0));
        TestTrue(TEXT("Subtitles off: captions still show"), Model.ShowCaption(TEXT("cap.press"), FText::FromString(TEXT("The press roller turns")), 4.0));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKSubtitleChoiceRulesTest, "TNWK.UI.Subtitle.ChoiceRules", TNWKSubtitleTests::Flags)

bool FTNWKSubtitleChoiceRulesTest::RunTest(const FString& Parameters)
{
    using namespace TNWKSubtitleLayout;
    TestTrue(TEXT("C2_05 is untimed"), IsUntimedChoiceMission(FName(TEXT("C2_05"))));
    TestTrue(TEXT("C6_01 is untimed"), IsUntimedChoiceMission(FName(TEXT("C6_01"))));
    TestTrue(TEXT("C6_05 is untimed"), IsUntimedChoiceMission(FName(TEXT("C6_05"))));
    TestFalse(TEXT("P01 is not on the list"), IsUntimedChoiceMission(FName(TEXT("P01"))));

    const int64 Key = UTNWKSubtitleSubsystem::MakeConversationKey(3, 7);
    TestEqual(TEXT("Key keeps the index"), static_cast<int32>(Key >> 32), 3);
    TestEqual(TEXT("Key keeps the serial"), static_cast<int32>(Key & 0xffffffff), 7);
    TestTrue(TEXT("Different serials differ"), Key != UTNWKSubtitleSubsystem::MakeConversationKey(3, 8));
    return true;
}

#endif
