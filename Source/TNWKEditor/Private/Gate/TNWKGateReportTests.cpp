#include "Gate/TNWKGateReport.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

namespace TNWKGateReportTest
{
	/** A capture that sits exactly on every limit, except the passes, which sit on theirs one stat each. */
	FTNWKGateCapture AtLimits(const FTNWKGateThresholds& Limits)
	{
		FTNWKGateCapture Run;
		Run.Source = TEXT("synthetic.csv");
		Run.Frames = Limits.MinimumFrames;
		const auto Fill = [&Run](const FString& Column, double Value) { Run.Columns.Add(Column).Init(Value, Run.Frames); };
		Fill(TEXT("FrameTime"), Limits.FrameP99Ms);
		Fill(TEXT("GPUTime"), Limits.GpuTotalMs);
		Fill(TEXT("GameThreadTime"), Limits.GameThreadMs);
		Fill(TEXT("RenderThreadTime"), Limits.RenderThreadMs);
		Fill(TEXT("RHIThreadTime"), Limits.RhiThreadMs);
		Fill(TEXT("PhysicalUsedMB"), Limits.ProcessMB);
		Fill(TEXT("RHI/DrawCalls"), Limits.DrawCalls);
		for (const FTNWKGatePass& Pass : Limits.Passes) { Fill(TEXT("GPU/") + Pass.Stats[0], Pass.MaxMs); }
		Run.Columns[TEXT("FrameTime")][10] = Limits.FrameMaxMs;
		return Run;
	}

	ETNWKGateResult RowResult(const FTNWKGateConfiguration& Configuration, const TCHAR* Metric)
	{
		const FTNWKGateRow* Row = Configuration.FindRow(Metric);
		return Row ? Row->Result : ETNWKGateResult::Incomplete;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKGateReportVerdictTest, "TNWK.Editor.GateReport.Verdict",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTNWKGateReportVerdictTest::RunTest(const FString& Parameters)
{
	using namespace TNWKGateReportTest;
	const FTNWKGateThresholds Limits = FTNWKGateThresholds::Laptop();
	const FTNWKGateCapture Good = AtLimits(Limits);
	const auto Judge = [&Limits](const FTNWKGateCapture& A, const FTNWKGateCapture& B, const FTNWKGateCapture& C)
	{
		return TNWKGate::Evaluate(TEXT("Test"), { A, B, C }, Limits);
	};

	double Allocated = 0.0;
	TSet<FString> Seen;
	for (const FTNWKGatePass& Pass : Limits.Passes)
	{
		Allocated += Pass.MaxMs;
		for (const FString& Stat : Pass.Stats)
		{
			bool bRepeated = false;
			Seen.Add(Stat, &bRepeated);
			// FString keys ignore case, so a second spelling would count the same column twice.
			TestFalse(Stat + TEXT(" is counted once"), bRepeated);
		}
	}
	TestEqual(TEXT("The passes add up to the total with headroom unspent"), Allocated, Limits.GpuTotalMs, 0.001);

	TestEqual(TEXT("Exactly on every limit passes"), Judge(Good, Good, Good).Result, ETNWKGateResult::Pass);

	FTNWKGateCapture SlowGI = Good;
	SlowGI.Columns[TEXT("GPU/SSAO")].Init(3.0, Good.Frames);
	SlowGI.Columns.Add(TEXT("GPU/DistanceFieldAO")).Init(2.1, Good.Frames);
	const FTNWKGateConfiguration Overrun = Judge(SlowGI, SlowGI, SlowGI);
	TestEqual(TEXT("5.1 ms of GI fails"), Overrun.Result, ETNWKGateResult::Fail);
	TestEqual(TEXT("The GI line is the one that fails"), RowResult(Overrun, TEXT("Global illumination and AO")), ETNWKGateResult::Fail);
	TestEqual(TEXT("Shadows still pass"), RowResult(Overrun, TEXT("Shadows")), ETNWKGateResult::Pass);
	TestTrue(TEXT("The report names the failing pass"), TNWKGate::ToMarkdown({ Overrun }, Limits).Contains(TEXT("| Global illumination and AO | GPU p95 ms | 5.10 | 5.0 | FAIL |")));

	FTNWKGateCapture Hitch = Good;
	Hitch.Columns[TEXT("FrameTime")][500] = 70.0;
	const FTNWKGateConfiguration OneHitch = Judge(Good, Hitch, Good);
	TestEqual(TEXT("One 70 ms frame in one run fails"), OneHitch.Result, ETNWKGateResult::Fail);
	TestEqual(TEXT("It fails on the worst frame"), RowResult(OneHitch, TEXT("Worst frame")), ETNWKGateResult::Fail);
	TestEqual(TEXT("Its p99 still passes"), RowResult(OneHitch, TEXT("Frame time")), ETNWKGateResult::Pass);

	FTNWKGateCapture Heavy = Good;
	Heavy.Columns[TEXT("PhysicalUsedMB")][3] = 10.1 * 1024.0;
	TestEqual(TEXT("10.1 GB in one run fails"), RowResult(Judge(Good, Good, Heavy), TEXT("Process memory")), ETNWKGateResult::Fail);

	// Every limit, just over.
	const TPair<const TCHAR*, const TCHAR*> Columns[] = {
		{ TEXT("FrameTime"), TEXT("Frame time") }, { TEXT("GPUTime"), TEXT("GPU total") }, { TEXT("GameThreadTime"), TEXT("Game thread") },
		{ TEXT("RenderThreadTime"), TEXT("Render thread") }, { TEXT("RHIThreadTime"), TEXT("RHI thread") }, { TEXT("RHI/DrawCalls"), TEXT("Draw calls") } };
	for (const TPair<const TCHAR*, const TCHAR*>& Column : Columns)
	{
		FTNWKGateCapture Over = Good;
		for (double& Value : Over.Columns[Column.Key]) { Value += 0.1; }
		TestEqual(FString::Printf(TEXT("%s just over its limit fails"), Column.Value), RowResult(Judge(Over, Over, Over), Column.Value), ETNWKGateResult::Fail);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKGateReportEvidenceTest, "TNWK.Editor.GateReport.Evidence",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FTNWKGateReportEvidenceTest::RunTest(const FString& Parameters)
{
	using namespace TNWKGateReportTest;
	const FTNWKGateThresholds Limits = FTNWKGateThresholds::Laptop();
	const FTNWKGateCapture Good = AtLimits(Limits);

	TestEqual(TEXT("Two runs are not enough"), TNWKGate::Evaluate(TEXT("Test"), { Good, Good }, Limits).Result, ETNWKGateResult::Incomplete);
	TestEqual(TEXT("No runs is not a pass"), TNWKGate::Evaluate(TEXT("Test"), {}, Limits).Result, ETNWKGateResult::Incomplete);

	FTNWKGateCapture Unmeasured = Good;
	Unmeasured.Columns.Remove(TEXT("GPU/ShadowDepths"));
	const FTNWKGateConfiguration Missing = TNWKGate::Evaluate(TEXT("Test"), { Good, Unmeasured, Good }, Limits);
	TestEqual(TEXT("A pass missing from one run is not a pass"), Missing.Result, ETNWKGateResult::Incomplete);
	TestFalse(TEXT("And it reports no number"), Missing.FindRow(TEXT("Shadows"))->Value.IsSet());

	FTNWKGateCapture Short = Good;
	Short.Frames = Limits.MinimumFrames - 1;
	TestEqual(TEXT("A short capture is not enough"), TNWKGate::Evaluate(TEXT("Test"), { Good, Good, Short }, Limits).Result, ETNWKGateResult::Incomplete);

	FTNWKGateCapture Faster = Good;
	for (double& Value : Faster.Columns[TEXT("GPUTime")]) { Value /= 1.06; }
	TestEqual(TEXT("Runs 6% apart are rerun"), TNWKGate::Evaluate(TEXT("Test"), { Good, Good, Faster }, Limits).Result, ETNWKGateResult::Rerun);

	FTNWKGateCapture Hidden = Good;
	Hidden.Columns.Add(TEXT("GPU/HairRendering")).Init(2.0, Good.Frames);
	const FTNWKGateConfiguration Outside = TNWKGate::Evaluate(TEXT("Test"), { Hidden, Hidden, Hidden }, Limits);
	TestTrue(TEXT("Cost outside the table is listed"), Outside.UnassignedStats.Num() == 1 && Outside.UnassignedStats[0].Key == TEXT("HairRendering"));

	FTNWKGateCapture Parsed;
	FString Error;
	const FString Csv = TEXT("EVENTS,FrameTime\n,33.3,\nMap/Loaded,40.0,7.5\nEVENTS,FrameTime,GPUTime\n[Platform],Windows,[HasHeaderRowAtEnd],1\n");
	TestTrue(TEXT("A header repeated at the end is used"), TNWKGate::ParseCsv(Csv, Parsed, Error));
	TestEqual(TEXT("Both frames are read"), Parsed.Frames, 2);
	TestTrue(TEXT("A stat that appears mid-capture is read"), Parsed.Find(TEXT("GPUTime")) && Parsed.Find(TEXT("GPUTime"))->Num() == 1);
	FTNWKGateCapture Skipped;
	TestTrue(TEXT("The first frame can be left out"), TNWKGate::ParseCsv(Csv, Skipped, Error, 1) && Skipped.Frames == 1 && Skipped.SkippedFrames == 1);
	FTNWKGateCapture Rejected;
	TestFalse(TEXT("A file without frame times is refused"), TNWKGate::ParseCsv(TEXT("A,B\n1,2\n"), Rejected, Error));
	TestEqual(TEXT("Nearest-rank percentile"), TNWKGate::Percentile({ 4.0, 1.0, 3.0, 2.0 }, 50.0), 2.0);
	return true;
}

#endif
