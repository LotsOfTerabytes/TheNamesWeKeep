// The Names We Keep: unofficial fan concept. Line database automation tests (US-AUD-02).
#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "HAL/PlatformTime.h"
#include "Lines/TNWKLineConditionSource.h"
#include "Lines/TNWKLineDatabase.h"
#include "Lines/TNWKLineDatabaseLineSource.h"
#include "Lines/TNWKLineHash.h"
#include "Lines/TNWKLineStoryView.h"
#include "Lines/TNWKLinesJsonProvider.h"
#include "Lines/TNWKSubtitleSplit.h"
#include "Math/RandomStream.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

#define TNWK_LINES_TEST_FLAGS \
    (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ServerContext \
        | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::EngineFilter)

namespace TNWKLineTestsPrivate
{
    // Draft 1 of docs/DIALOGUE_DRAFT.md, as `node tools/import-screenplay.js` reports it. Update with the draft.
    constexpr int32 ExpectedLines = 648;
    constexpr int32 ExpectedScenes = 37; // The missions, and docs/SMALL_TALK.md.
    constexpr int32 ExpectedChoices = 11;
    constexpr int32 ExpectedVariants = 22;
    // lines.json has no variant list yet; 4 of the 22 variant blocks are stage directions with no spoken line.
    constexpr int32 ExpectedSpokenVariantGroups = 18;
    constexpr int32 ExpectedFixed = 5;
    constexpr int32 ExpectedSpeakers = 25;

    class FTestStoryView final : public ITNWKLineStoryView
    {
    public:
        TSet<FName> Facts;
        TSet<FName> Missions;
        virtual bool HasFact(FName FactId) const override { return Facts.Contains(FactId); }
        virtual bool IsMissionComplete(FName MissionId) const override { return Missions.Contains(MissionId); }
    };

    /** Fake world-state conditions: any JSON object compiles; `True` holds the JSON texts that evaluate true. */
    class FFakeConditionSource final : public ITNWKLineConditionSource
    {
    public:
        TSet<FString> True;
        mutable TArray<FString> Compiled;

        virtual int32 Compile(const FString& ConditionJson, FString& OutError) const override
        {
            if (!ConditionJson.StartsWith(TEXT("{")))
            {
                OutError = TEXT("not a condition object");
                return InvalidHandle;
            }
            const int32 Existing = Compiled.IndexOfByKey(ConditionJson);
            return Existing != INDEX_NONE ? Existing : Compiled.Add(ConditionJson);
        }

        virtual bool Evaluate(int32 Handle) const override
        {
            return Compiled.IsValidIndex(Handle) && True.Contains(Compiled[Handle]);
        }
    };

    FTNWKLineDbRecord MakeRecord(const TCHAR* Id, const TCHAR* Speaker, const TCHAR* Text)
    {
        FTNWKLineDbRecord Record;
        Record.LineId = Id;
        Record.Speaker = Speaker;
        Record.SceneId = TEXT("c3_04");
        Record.MissionId = TEXT("C3_04");
        Record.SourceText = Text;
        return Record;
    }

    TStrongObjectPtr<UTNWKLineDatabase> MakeDatabase()
    {
        return TStrongObjectPtr<UTNWKLineDatabase>(NewObject<UTNWKLineDatabase>(GetTransientPackage()));
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKLineHashTest, "TNWK.Dialogue.Lines.Hash", TNWK_LINES_TEST_FLAGS)

bool FTNWKLineHashTest::RunTest(const FString& Parameters)
{
    TestTrue(TEXT("FNV-1a of the empty ID is the offset basis"), TNWKLineHash::Hash(FStringView()) == 0xcbf29ce484222325ull);
    TestTrue(TEXT("FNV-1a 64 of 'a'"), TNWKLineHash::Hash(FStringView(TEXT("a"))) == 0xaf63dc4c8601ec8cull);
    TestTrue(TEXT("p01_nell_0010 matches the Node vector"), TNWKLineHash::Hash(FStringView(TEXT("p01_nell_0010"))) == 0xc5308a5e96ee3f04ull);
    TestTrue(TEXT("Hash folds case"), TNWKLineHash::Hash(FStringView(TEXT("P01_NELL_0010"))) == 0xc5308a5e96ee3f04ull);
    TestTrue(TEXT("FName and string hash alike"), TNWKLineHash::Hash(FName(TEXT("p01_nell_0010"))) == 0xc5308a5e96ee3f04ull);
    TestTrue(TEXT("None hashes to the reserved zero"), TNWKLineHash::Hash(FName()) == 0ull);
    TestTrue(TEXT("Valid ID"), TNWKLineHash::IsValidLineId(TEXT("c2_05_nell_0100")));
    TestFalse(TEXT("Upper case rejected"), TNWKLineHash::IsValidLineId(TEXT("C2_05_nell_0100")));
    TestFalse(TEXT("Spaces rejected"), TNWKLineHash::IsValidLineId(TEXT("c2 05")));
    TestFalse(TEXT("Empty rejected"), TNWKLineHash::IsValidLineId(TEXT("")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKSubtitleSplitTest, "TNWK.Dialogue.Lines.SubtitleSplit", TNWK_LINES_TEST_FLAGS)

bool FTNWKSubtitleSplitTest::RunTest(const FString& Parameters)
{
    TArray<FString> Pages;
    TArray<int32> Breaks;

    const uint16 ShortMarks[] = { 23 };
    TestTrue(TEXT("Short line splits trivially"), TNWKSubtitle::SplitAtPhraseMarks(TEXT("It went in at the shop."), ShortMarks, 84, Pages));
    TestEqual(TEXT("Short line is one page"), Pages.Num(), 1);

    // c1_01_bea_0040 from draft 1, with the importer's marks.
    const FString Bea = TEXT("\"Kept: forty-one dollars, named.\" I write the names too, Amos. That's how we know what we did.");
    const uint16 BeaMarks[] = { 6, 25, 56, 62, 94 };
    TestTrue(TEXT("Bea's tally line splits at a phrase mark"), TNWKSubtitle::SplitAtPhraseMarks(Bea, BeaMarks, 84, Pages, &Breaks));
    if (TestEqual(TEXT("Two pages"), Pages.Num(), 2))
    {
        TestEqual(TEXT("First page"), Pages[0], FString(TEXT("\"Kept: forty-one dollars, named.\" I write the names too, Amos.")));
        TestEqual(TEXT("Second page"), Pages[1], FString(TEXT("That's how we know what we did.")));
        TestEqual(TEXT("Break at mark 62"), Breaks[0], 62);
    }

    const FString NoMarks = FString::ChrN(50, TEXT('a')) + TEXT(" ") + FString::ChrN(50, TEXT('b'));
    TestFalse(TEXT("No usable mark is reported for lint"), TNWKSubtitle::SplitAtPhraseMarks(NoMarks, {}, 84, Pages));
    TestEqual(TEXT("Fallback still splits at the space"), Pages.Num(), 2);
    for (const FString& Page : Pages)
    {
        TestTrue(TEXT("Fallback pages fit"), Page.Len() <= 84);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKLineChunkTest, "TNWK.Dialogue.Lines.ChunkAndNameVariant", TNWK_LINES_TEST_FLAGS)

bool FTNWKLineChunkTest::RunTest(const FString& Parameters)
{
    using namespace TNWKLineTestsPrivate;

    // Duplicate IDs are refused.
    {
        FTNWKLineChunk Bad;
        Bad.ChunkId = TEXT("C3_04");
        Bad.Records.Add(MakeRecord(TEXT("c3_04_pike_0020"), TEXT("pike"), TEXT("One.")));
        Bad.Records.Add(MakeRecord(TEXT("c3_04_pike_0020"), TEXT("pike"), TEXT("Two.")));
        TArray<FString> Problems;
        TestFalse(TEXT("Duplicate ID fails finalize"), Bad.Finalize(Problems));
    }

    // A test-only name variant: the draft has no tagged lines yet, so this pair is fixture data, not script.
    FTNWKLineChunk Chunk;
    Chunk.ChunkId = TEXT("C3_04");
    Chunk.MissionId = TEXT("C3_04");
    FTNWKLineDbRecord Base = MakeRecord(TEXT("c3_04_pike_0090"), TEXT("pike"), TEXT("It's your complaint, Miss Rook."));
    Base.NameTag = TEXT("nell");
    Base.NameVariantId = TEXT("c3_04_pike_0091");
    FTNWKLineDbRecord Variant = MakeRecord(TEXT("c3_04_pike_0091"), TEXT("pike"), TEXT("It's your complaint, Miss Duarte."));
    Variant.Kind = ETNWKLineRecordKind::NameVariant;
    Chunk.Records.Add(Base);
    Chunk.Records.Add(Variant);
    Chunk.Records.Add(MakeRecord(TEXT("c3_04_nell_0090"), TEXT("nell"), TEXT("Her name goes first.")));

    TStrongObjectPtr<UTNWKLineDatabase> Database = MakeDatabase();
    TArray<FString> Problems;
    if (!TestTrue(TEXT("Fixture chunk installs"), Database->InstallChunkNow(MoveTemp(Chunk), Problems)))
    {
        AddError(FString::Join(Problems, TEXT("; ")));
        return false;
    }

    const FTNWKLineDbRecord* Found = Database->FindLine(FName(TEXT("c3_04_nell_0090")));
    TestTrue(TEXT("Lookup by ID"), Found != nullptr && Found->Speaker == FName(TEXT("nell")));
    TestNull(TEXT("Unknown ID misses"), Database->FindLine(FName(TEXT("c3_04_nell_9990"))));

    FTestStoryView Story;
    const FTNWKLineDbRecord* Before = Database->ResolveLine(FName(TEXT("c3_04_pike_0090")), &Story);
    TestTrue(TEXT("Before C2_05 the line plays as written"), Before != nullptr && Before->LineId == FName(TEXT("c3_04_pike_0090")));

    Story.Facts.Add(TEXT("nell.surname"));
    Story.Missions.Add(TEXT("C2_05"));
    const FTNWKLineDbRecord* After = Database->ResolveLine(FName(TEXT("c3_04_pike_0090")), &Story);
    TestTrue(TEXT("After C2_05 the Duarte variant plays"), After != nullptr && After->LineId == FName(TEXT("c3_04_pike_0091")));
    TestNotNull(TEXT("No story view plays the line as written"), Database->ResolveLine(FName(TEXT("c3_04_pike_0090")), nullptr));

    // The director's view of the same line.
    FTNWKLineDatabaseLineSource Source(Database.Get(), &Story);
    const FTNWKLineRecord* DirectorLine = Source.FindLine(TEXT("c3_04_pike_0090"));
    if (TestNotNull(TEXT("Director line source finds the line"), DirectorLine))
    {
        TestTrue(TEXT("Director gets the variant's ID"), DirectorLine->LineId == FName(TEXT("c3_04_pike_0091")));
        TestEqual(TEXT("Director gets the variant's text"), DirectorLine->Text.ToString(), FString(TEXT("It's your complaint, Miss Duarte.")));
        TestTrue(TEXT("Text key is the line ID"), DirectorLine->TextKey == FName(TEXT("c3_04_pike_0091")));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKLineConditionTest, "TNWK.Dialogue.Lines.Conditions", TNWK_LINES_TEST_FLAGS)

bool FTNWKLineConditionTest::RunTest(const FString& Parameters)
{
    using namespace TNWKLineTestsPrivate;

    // Logged once each: the missing source at install, the phrase with no alias and the JSON that fails to compile.
    AddExpectedError(TEXT("No line condition source is set"));
    AddExpectedError(TEXT("c1_01_june_0900: condition"));
    AddExpectedError(TEXT("c1_01_june_0910: condition"));
    FFakeConditionSource Source; // Declared before the database so it outlives it.

    const FString Returned = TEXT("{\"flag\":\"c1_01.wage_packets\",\"eq\":\"returned\"}");
    const FString Kept = TEXT("{\"flag\":\"c1_01.wage_packets\",\"eq\":\"kept\"}");

    // Fixture lines: one plain, one with JSON, one through a writer-phrase alias, one with no alias, one that fails.
    FTNWKLineChunk Chunk;
    Chunk.ChunkId = TEXT("C1_01");
    Chunk.MissionId = TEXT("C1_01");
    Chunk.Records.Add(MakeRecord(TEXT("c1_01_bea_0900"), TEXT("bea"), TEXT("Eat.")));
    FTNWKLineDbRecord WithJson = MakeRecord(TEXT("c1_01_tom_0900"), TEXT("tom"), TEXT("Beans."));
    WithJson.Kind = ETNWKLineRecordKind::Variant;
    WithJson.VariantConditionText = TEXT("wages returned");
    WithJson.ConditionJson = Returned;
    Chunk.Records.Add(WithJson);
    FTNWKLineDbRecord WithAlias = MakeRecord(TEXT("c1_01_tom_0910"), TEXT("tom"), TEXT("Meat."));
    WithAlias.Kind = ETNWKLineRecordKind::Variant;
    WithAlias.VariantConditionText = TEXT("wages kept");
    Chunk.Records.Add(WithAlias);
    FTNWKLineDbRecord NoAlias = MakeRecord(TEXT("c1_01_june_0900"), TEXT("june"), TEXT("Pressure."));
    NoAlias.Kind = ETNWKLineRecordKind::Variant;
    NoAlias.VariantConditionText = TEXT("pressure");
    Chunk.Records.Add(NoAlias);
    FTNWKLineDbRecord Broken = MakeRecord(TEXT("c1_01_june_0910"), TEXT("june"), TEXT("Broken."));
    Broken.ConditionJson = TEXT("not json");
    Chunk.Records.Add(Broken);

    TStrongObjectPtr<UTNWKLineDatabase> Database = MakeDatabase();
    TMap<FString, FString> Aliases;
    Aliases.Add(TEXT("wages kept"), Kept);
    Database->SetConditionAliases(Aliases);
    TArray<FString> Problems;
    if (!TestTrue(TEXT("Fixture chunk installs"), Database->InstallChunkNow(MoveTemp(Chunk), Problems)))
    {
        AddError(FString::Join(Problems, TEXT("; ")));
        return false;
    }

    auto Available = [&Database](const TCHAR* Id)
    {
        const FTNWKLineDbRecord* Record = Database->FindLine(FName(Id));
        return Record != nullptr && Database->IsLineAvailable(*Record);
    };

    // No source: only the unconditioned line is available.
    TestTrue(TEXT("Plain line available without a source"), Available(TEXT("c1_01_bea_0900")));
    TestFalse(TEXT("Conditioned line unavailable without a source"), Available(TEXT("c1_01_tom_0900")));
    TestFalse(TEXT("Alias line unavailable without a source"), Available(TEXT("c1_01_tom_0910")));

    Database->SetConditionSource(&Source);
    TestEqual(TEXT("Each distinct condition compiled once"), Source.Compiled.Num(), 2);
    const FTNWKLineDbRecord* JsonLine = Database->FindLine(FName(TEXT("c1_01_tom_0900")));
    TestTrue(TEXT("Handle replaces None"), JsonLine != nullptr && JsonLine->ConditionHandle != ITNWKLineConditionSource::InvalidHandle);

    TestFalse(TEXT("False condition: unavailable"), Available(TEXT("c1_01_tom_0900")));
    Source.True.Add(Returned);
    TestTrue(TEXT("True condition: available"), Available(TEXT("c1_01_tom_0900")));
    TestFalse(TEXT("The other variant stays unavailable"), Available(TEXT("c1_01_tom_0910")));
    Source.True.Add(Kept);
    TestTrue(TEXT("Writer phrase compiles through its alias"), Available(TEXT("c1_01_tom_0910")));
    TestFalse(TEXT("Phrase without an alias is unavailable"), Available(TEXT("c1_01_june_0900")));
    TestFalse(TEXT("Condition that fails to compile is unavailable"), Available(TEXT("c1_01_june_0910")));
    TestTrue(TEXT("Plain line still available"), Available(TEXT("c1_01_bea_0900")));

    // The director is served only available lines.
    FTNWKLineDatabaseLineSource Lines(Database.Get());
    TestNotNull(TEXT("Director sees the available variant"), Lines.FindLine(TEXT("c1_01_tom_0900")));
    Source.True.Remove(Returned);
    TestNull(TEXT("Director does not see an unavailable variant"), Lines.FindLine(TEXT("c1_01_tom_0900")));
    const FTNWKLineRecord* Converted = Lines.FindLine(TEXT("c1_01_tom_0910"));
    TestTrue(TEXT("Director's condition field is None"), Converted != nullptr && Converted->Condition.IsNone());

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKLinesJsonImportTest, "TNWK.Dialogue.Import.LinesJson", TNWK_LINES_TEST_FLAGS)

bool FTNWKLinesJsonImportTest::RunTest(const FString& Parameters)
{
    using namespace TNWKLineTestsPrivate;

    const FString Path = FTNWKLinesJsonProvider::DefaultPath();
    if (!FPaths::FileExists(Path))
    {
        AddWarning(FString::Printf(TEXT("%s not found; run node tools/import-screenplay.js. Skipped."), *Path));
        return true;
    }

    AddExpectedError(TEXT("No line condition source is set")); // Once, when the first variant chunk installs.
    TSharedRef<FTNWKLinesJsonProvider, ESPMode::ThreadSafe> Provider = MakeShared<FTNWKLinesJsonProvider, ESPMode::ThreadSafe>(Path);
    FString Error;
    if (!TestTrue(TEXT("lines.json loads"), Provider->Load(Error)))
    {
        AddError(Error);
        return false;
    }

    const FTNWKLineScriptSummary Summary = Provider->GetSummary();
    TestEqual(TEXT("Lines"), Summary.Lines, ExpectedLines);
    TestEqual(TEXT("Scenes"), Summary.Scenes, ExpectedScenes);
    TestEqual(TEXT("Choices"), Summary.Choices, ExpectedChoices);
    TestEqual(TEXT("Fixed lines"), Summary.FixedLines, ExpectedFixed);
    TestEqual(TEXT("Speakers"), Summary.Speakers, ExpectedSpeakers);
    if (Summary.DeclaredVariants != INDEX_NONE)
    {
        TestEqual(TEXT("Variants"), Summary.DeclaredVariants, ExpectedVariants);
    }
    else
    {
        TestEqual(TEXT("Spoken variant groups (22 variants less 4 unspoken)"), Summary.SpokenVariantGroups, ExpectedSpokenVariantGroups);
    }

    // Load every mission chunk off the game thread.
    TStrongObjectPtr<UTNWKLineDatabase> Database = MakeDatabase();
    Database->SetChunkProvider(Provider);
    TArray<FName> ChunkIds;
    Provider->GetChunkIds(ChunkIds);
    TestEqual(TEXT("One chunk per mission"), ChunkIds.Num(), ExpectedScenes);
    for (const FName& ChunkId : ChunkIds)
    {
        Database->RequestChunk(ChunkId);
    }
    Database->WaitForPendingLoads();
    TestEqual(TEXT("No load still pending"), Database->GetPendingLoadCount(), 0);
    TestEqual(TEXT("Every line loaded"), Database->GetLoadedLineCount(), ExpectedLines);

    // Without a condition source every conditioned line (the variants) is unavailable.
    int32 Unavailable = 0;
    for (const FName& ChunkId : ChunkIds)
    {
        if (const FTNWKLineChunk* Loaded = Database->FindChunk(ChunkId))
        {
            for (const FTNWKLineDbRecord& Record : Loaded->Records)
            {
                Unavailable += Database->IsLineAvailable(Record) ? 0 : 1;
            }
        }
    }
    TestEqual(TEXT("Only variant lines are unavailable without a source"), Unavailable, Summary.VariantLines);

    const FTNWKLineDbRecord* First = Database->FindLine(FName(TEXT("p01_nell_0010")));
    if (TestNotNull(TEXT("p01_nell_0010 found"), First))
    {
        TestTrue(TEXT("Speaker"), First->Speaker == FName(TEXT("nell")));
        TestTrue(TEXT("Mission"), First->MissionId == FName(TEXT("P01")));
        TestEqual(TEXT("Subtitle"), First->SourceText, FString(TEXT("It went in at the shop.")));
        TestTrue(TEXT("Hash"), First->IdHash == 0xc5308a5e96ee3f04ull);
    }

    const FTNWKLineDbRecord* Option = Database->FindLine(FName(TEXT("p02_amos_0050")));
    if (TestNotNull(TEXT("p02_amos_0050 found"), Option))
    {
        TestTrue(TEXT("Choice option kind"), Option->Kind == ETNWKLineRecordKind::ChoiceOption);
        TestEqual(TEXT("Option label"), Option->ChoiceOptionLabel, FString(TEXT("Intimidate")));
        const FTNWKLineChunk* P02 = Database->FindChunk(TEXT("P02"));
        TestTrue(TEXT("Option points at its choice"), P02 != nullptr && P02->Choices.IsValidIndex(Option->ChoiceIndex));
    }

    const FTNWKLineDbRecord* VariantLine = Database->FindLine(FName(TEXT("c1_01_tom_0010")));
    if (TestNotNull(TEXT("c1_01_tom_0010 found"), VariantLine))
    {
        TestTrue(TEXT("Variant kind"), VariantLine->Kind == ETNWKLineRecordKind::Variant);
        TestEqual(TEXT("Condition text"), VariantLine->VariantConditionText, FString(TEXT("wages returned")));
        TestTrue(TEXT("Variant group set"), VariantLine->VariantGroup != INDEX_NONE);
    }

    // Every line is found by its own ID; long subtitles split at phrase marks or go on the lint list.
    int32 FoundById = 0;
    int32 Split = 0;
    TArray<FString> LintList;
    TArray<FString> Pages;
    TArray<int32> Breaks;
    for (const FName& ChunkId : ChunkIds)
    {
        const FTNWKLineChunk* Chunk = Database->FindChunk(ChunkId);
        if (!TestNotNull(TEXT("Chunk loaded"), Chunk))
        {
            continue;
        }
        for (const FTNWKLineDbRecord& Record : Chunk->Records)
        {
            FoundById += Database->FindLine(Record.LineId) == &Record ? 1 : 0;
            if (Record.SourceText.Len() <= TNWKSubtitle::MaxCharsPerPage)
            {
                continue;
            }
            if (TNWKSubtitle::SplitAtPhraseMarks(Record.SourceText, Record.PhraseMarks, TNWKSubtitle::MaxCharsPerPage, Pages, &Breaks))
            {
                ++Split;
                for (const FString& Page : Pages)
                {
                    TestTrue(FString::Printf(TEXT("%s page fits 84 characters"), *Record.LineId.ToString()), Page.Len() <= TNWKSubtitle::MaxCharsPerPage);
                }
                for (const int32 Break : Breaks)
                {
                    TestTrue(FString::Printf(TEXT("%s breaks at a phrase mark"), *Record.LineId.ToString()),
                        Record.PhraseMarks.Contains(static_cast<uint16>(Break)));
                }
            }
            else
            {
                LintList.Add(FString::Printf(TEXT("%s (%d characters)"), *Record.LineId.ToString(), Record.SourceText.Len()));
            }
        }
    }
    TestEqual(TEXT("Every line found by its ID"), FoundById, ExpectedLines);
    TestEqual(TEXT("Every long subtitle split or listed"), Split + LintList.Num(), Summary.LongSubtitles);
    AddInfo(FString::Printf(TEXT("%d long subtitles split at phrase marks; listed for lint: %s"), Split,
        LintList.Num() > 0 ? *FString::Join(LintList, TEXT(", ")) : TEXT("none")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKLineLookupTimingTest, "TNWK.Dialogue.Lines.LookupTiming", TNWK_LINES_TEST_FLAGS)

bool FTNWKLineLookupTimingTest::RunTest(const FString& Parameters)
{
    // US-AUD-02 criterion 3: a 1,000,000-line index answers in at most 2 microseconds. Sixteen chunks of 62,500
    // hashes, searched the way UTNWKLineDatabase::FindLineByHash does; half the probes miss every chunk.
    constexpr int32 ChunkCount = 16;
    constexpr int32 PerChunk = 62500;
    constexpr int32 Probes = 200000;

    FRandomStream Random(0x4E57);
    auto Next64 = [&Random]() { return (static_cast<uint64>(Random.GetUnsignedInt()) << 32) | Random.GetUnsignedInt(); };

    TArray<TArray<uint64>> Chunks;
    Chunks.SetNum(ChunkCount);
    for (TArray<uint64>& Hashes : Chunks)
    {
        Hashes.Reserve(PerChunk);
        for (int32 Index = 0; Index < PerChunk; ++Index)
        {
            Hashes.Add(Next64() | 1ull);
        }
        Hashes.Sort();
    }

    TArray<uint64> Keys;
    Keys.Reserve(Probes);
    for (int32 Index = 0; Index < Probes; ++Index)
    {
        Keys.Add((Index & 1) ? Chunks[Random.RandHelper(ChunkCount)][Random.RandHelper(PerChunk)] : (Next64() & ~1ull));
    }

    double Best = TNumericLimits<double>::Max();
    int32 Hits = 0;
    for (int32 Round = 0; Round < 5; ++Round)
    {
        Hits = 0;
        const double Start = FPlatformTime::Seconds();
        for (const uint64 Key : Keys)
        {
            for (const TArray<uint64>& Hashes : Chunks)
            {
                if (FTNWKLineChunk::FindSortedHash(Hashes, Key) != INDEX_NONE)
                {
                    ++Hits;
                    break;
                }
            }
        }
        Best = FMath::Min(Best, (FPlatformTime::Seconds() - Start) / Probes);
    }

    TestEqual(TEXT("Every present key is found"), Hits, Probes / 2);
    const double Microseconds = Best * 1.0e6;
    AddInfo(FString::Printf(TEXT("Lookup over 1,000,000 lines: %.3f microseconds average"), Microseconds));
#if !UE_BUILD_DEBUG
    TestTrue(TEXT("Lookup at most 2 microseconds"), Microseconds <= 2.0);
#endif
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
