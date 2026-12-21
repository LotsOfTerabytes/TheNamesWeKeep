#include "Gate/TNWKGateReport.h"

#include "Algo/AnyOf.h"

FTNWKGateThresholds FTNWKGateThresholds::Laptop()
{
	FTNWKGateThresholds Out;
	Out.Passes = {
		{ TEXT("Depth and base pass"), 7.0, { TEXT("Prepass"), TEXT("Basepass"), TEXT("RenderVelocities"), TEXT("BeginOcclusionTests"), TEXT("HZB"), TEXT("GPUSceneUpdate"), TEXT("CustomDepth"), TEXT("CompositionBeforeBasePass"), TEXT("CompositionPreLighting") } },
		{ TEXT("Shadows"), 5.0, { TEXT("ShadowDepths"), TEXT("ShadowProjection"), TEXT("DistanceFieldShadows"), TEXT("CapsuleShadows") } },
		{ TEXT("Global illumination and AO"), 5.0, { TEXT("SSAO"), TEXT("SSAOSetup"), TEXT("SSAOSmooth"), TEXT("GTAO_HorizonSearch"), TEXT("GTAO_HorizonSearchIntegrate"), TEXT("GTAO_InnerIntegrate"), TEXT("GTAO_SpatialFilter"), TEXT("GTAO_TemporalFilter"), TEXT("GTAO_Upsample"), TEXT("DistanceFieldAO"), TEXT("DistanceFields"), TEXT("GlobalDistanceFieldUpdate"), TEXT("SkyLightDiffuse"), TEXT("ReflectionEnvironment"), TEXT("ScreenSpaceReflections"), TEXT("ScreenSpaceDiffuseIndirect"), TEXT("CaptureConvolveSkyEnvMap"), TEXT("LumenIrradianceFieldGather"), TEXT("LumenReflections"), TEXT("LumenSceneLighting"), TEXT("LumenSceneUpdate"), TEXT("LumenScreenProbeGather"), TEXT("UpdateLumenSceneBuffers"), TEXT("UpdateCardSceneBuffer") } },
		{ TEXT("Sky, clouds and fog"), 2.5, { TEXT("SkyAtmosphere"), TEXT("SkyAtmosphereLUTs"), TEXT("Fog"), TEXT("VolumetricFog"), TEXT("VolumetricCloud"), TEXT("VolumetricCloudShadow"), TEXT("VolCloudReconstruction"), TEXT("VolCloudComposeOverScene"), TEXT("LocalFogVolumeVolumes") } },
		{ TEXT("Translucency, effects and precipitation"), 3.0, { TEXT("Translucency"), TEXT("TranslucentLighting"), TEXT("ParticleSimulation"), TEXT("NiagaraGPUSimulation"), TEXT("NiagaraGPU"), TEXT("SingleLayerWater"), TEXT("SingleLayerWaterDepthPrepass") } },
		{ TEXT("Local lights"), 1.5, { TEXT("Lights"), TEXT("LightGrid"), TEXT("ClusteredShading"), TEXT("LightFunctionAtlasGeneration"), TEXT("RenderDeferredLighting") } },
		{ TEXT("Post-processing and upscale"), 4.0, { TEXT("Postprocessing"), TEXT("TemporalSuperResolution"), TEXT("TAA"), TEXT("MotionBlur"), TEXT("DepthOfField"), TEXT("LensFlare"), TEXT("SubsurfaceScattering"), TEXT("CompositionPostLighting"), TEXT("XeSS") } },
		{ TEXT("Interface"), 0.5, { TEXT("SlateUI"), TEXT("Slate UI"), TEXT("HUD") } }
	};
	return Out;
}

namespace TNWKGate
{
	const TCHAR* ToString(ETNWKGateResult Result)
	{
		switch (Result)
		{
		case ETNWKGateResult::Pass: return TEXT("pass");
		case ETNWKGateResult::Fail: return TEXT("FAIL");
		case ETNWKGateResult::Rerun: return TEXT("rerun");
		default: return TEXT("not measured");
		}
	}

	bool ParseCsv(const FString& Text, FTNWKGateCapture& Out, FString& OutError, int32 SkipFrames)
	{
		TArray<FString> Lines;
		Text.ParseIntoArrayLines(Lines, true);
		if (Lines.Num() < 2)
		{
			OutError = TEXT("the file has no samples");
			return false;
		}
		int32 HeaderIndex = 0;
		int32 LastSample = Lines.Num() - 1;
		// Unreal ends the file with a `[Key],Value` line and, for a streamed capture, the complete header above it:
		// stats that first appeared mid-capture are missing from the first line.
		if (Lines.Last().StartsWith(TEXT("[")))
		{
			--LastSample;
			if (Lines.Last().Contains(TEXT("[HasHeaderRowAtEnd],1"), ESearchCase::IgnoreCase))
			{
				HeaderIndex = LastSample--;
			}
		}
		TArray<FString> Names;
		Lines[HeaderIndex].ParseIntoArray(Names, TEXT(","), false);
		TArray<TArray<double>> Values;
		Values.SetNum(Names.Num());
		Out.SkippedFrames = FMath::Min(SkipFrames, LastSample);
		for (int32 LineIndex = 1 + Out.SkippedFrames; LineIndex <= LastSample; ++LineIndex)
		{
			TArray<FString> Cells;
			Lines[LineIndex].ParseIntoArray(Cells, TEXT(","), false);
			if (Cells.Num() > Names.Num())
			{
				OutError = FString::Printf(TEXT("line %d has %d cells for %d columns"), LineIndex + 1, Cells.Num(), Names.Num());
				return false;
			}
			for (int32 Column = 0; Column < Cells.Num(); ++Column)
			{
				double Value = 0.0;
				if (LexTryParseString(Value, *Cells[Column]) && FMath::IsFinite(Value))
				{
					Values[Column].Add(Value);
				}
			}
			++Out.Frames;
		}
		for (int32 Column = 0; Column < Names.Num(); ++Column)
		{
			if (!Values[Column].IsEmpty())
			{
				Out.Columns.Add(Names[Column].TrimStartAndEnd(), MoveTemp(Values[Column]));
			}
		}
		if (Out.Frames == 0 || !Out.Find(TEXT("FrameTime")))
		{
			OutError = TEXT("there is no FrameTime column");
			return false;
		}
		return true;
	}

	double Percentile(TArray<double> Values, double Percent)
	{
		check(!Values.IsEmpty());
		Values.Sort();
		const int32 Rank = FMath::CeilToInt32(Percent / 100.0 * Values.Num());
		return Values[FMath::Clamp(Rank - 1, 0, Values.Num() - 1)];
	}

	namespace
	{
		double Median(TArray<double> Values)
		{
			Values.Sort();
			const int32 Middle = Values.Num() / 2;
			return Values.Num() % 2 ? Values[Middle] : 0.5 * (Values[Middle - 1] + Values[Middle]);
		}

		/** Budgets are written to one decimal place, so values are compared as they would be printed. */
		bool Within(double Value, double Limit)
		{
			return FMath::RoundToDouble(Value * 10.0) <= FMath::RoundToDouble(Limit * 10.0);
		}

		/** The median across runs of one statistic, or the worst run; unset when any run did not measure it. */
		TOptional<double> AcrossRuns(TConstArrayView<FTNWKGateCapture> Runs, const FString& Column, double Percent, bool bWorstRun)
		{
			TArray<double> PerRun;
			for (const FTNWKGateCapture& Run : Runs)
			{
				const TArray<double>* Samples = Run.Find(Column);
				if (!Samples) { return {}; }
				PerRun.Add(Percentile(*Samples, Percent));
			}
			if (PerRun.IsEmpty()) { return {}; }
			return bWorstRun ? FMath::Max(PerRun) : Median(PerRun);
		}

		/** A budget line's cost: its stats summed frame by frame, then the p95. Unset when no stat was captured. */
		TOptional<double> PassP95(const FTNWKGateCapture& Run, const FTNWKGatePass& Pass)
		{
			TArray<double> Sum;
			for (const FString& Stat : Pass.Stats)
			{
				if (const TArray<double>* Samples = Run.Find(TEXT("GPU/") + Stat))
				{
					// Late or skipped GPU frames leave columns of different lengths; line them up from the end.
					if (Sum.Num() < Samples->Num()) { Sum.InsertZeroed(0, Samples->Num() - Sum.Num()); }
					const int32 Offset = Sum.Num() - Samples->Num();
					for (int32 Index = 0; Index < Samples->Num(); ++Index) { Sum[Offset + Index] += (*Samples)[Index]; }
				}
			}
			if (Sum.IsEmpty()) { return {}; }
			return Percentile(MoveTemp(Sum), 95.0);
		}

		void AddRow(FTNWKGateConfiguration& Out, const FString& Metric, const FString& Statistic, TOptional<double> Value, double Limit)
		{
			FTNWKGateRow& Row = Out.Rows.AddDefaulted_GetRef();
			Row.Metric = Metric;
			Row.Statistic = Statistic;
			Row.Value = Value;
			Row.Limit = Limit;
			Row.Result = !Value ? ETNWKGateResult::Incomplete : Within(*Value, Limit) ? ETNWKGateResult::Pass : ETNWKGateResult::Fail;
		}
	}

	FTNWKGateConfiguration Evaluate(const FString& Name, TConstArrayView<FTNWKGateCapture> Runs, const FTNWKGateThresholds& Thresholds)
	{
		FTNWKGateConfiguration Out;
		Out.Name = Name;
		Out.Runs = Runs.Num();

		AddRow(Out, TEXT("Frame time"), TEXT("p99 ms"), AcrossRuns(Runs, TEXT("FrameTime"), 99.0, false), Thresholds.FrameP99Ms);
		// One bad frame in any run fails, so this is the worst run and never a median.
		AddRow(Out, TEXT("Worst frame"), TEXT("max ms"), AcrossRuns(Runs, TEXT("FrameTime"), 100.0, true), Thresholds.FrameMaxMs);
		AddRow(Out, TEXT("GPU total"), TEXT("p95 ms"), AcrossRuns(Runs, TEXT("GPUTime"), 95.0, false), Thresholds.GpuTotalMs);
		for (const FTNWKGatePass& Pass : Thresholds.Passes)
		{
			TArray<double> PerRun;
			for (const FTNWKGateCapture& Run : Runs)
			{
				if (const TOptional<double> Cost = PassP95(Run, Pass)) { PerRun.Add(*Cost); }
			}
			AddRow(Out, Pass.Name, TEXT("GPU p95 ms"),
				!PerRun.IsEmpty() && PerRun.Num() == Runs.Num() ? TOptional<double>(Median(PerRun)) : TOptional<double>(), Pass.MaxMs);
		}
		AddRow(Out, TEXT("Game thread"), TEXT("p95 ms"), AcrossRuns(Runs, TEXT("GameThreadTime"), 95.0, false), Thresholds.GameThreadMs);
		AddRow(Out, TEXT("Render thread"), TEXT("p95 ms"), AcrossRuns(Runs, TEXT("RenderThreadTime"), 95.0, false), Thresholds.RenderThreadMs);
		AddRow(Out, TEXT("RHI thread"), TEXT("p95 ms"), AcrossRuns(Runs, TEXT("RHIThreadTime"), 95.0, false), Thresholds.RhiThreadMs);
		AddRow(Out, TEXT("Process memory"), TEXT("peak MB"), AcrossRuns(Runs, TEXT("PhysicalUsedMB"), 100.0, true), Thresholds.ProcessMB);
		AddRow(Out, TEXT("Draw calls"), TEXT("p95"), AcrossRuns(Runs, TEXT("RHI/DrawCalls"), 95.0, false), Thresholds.DrawCalls);

		// Cost that no budget line pays for must be seen, or a pass could hide outside the table.
		TSet<FString> Assigned = { TEXT("Total") };
		for (const FTNWKGatePass& Pass : Thresholds.Passes) { Assigned.Append(Pass.Stats); }
		TMap<FString, double> Unassigned;
		for (const FTNWKGateCapture& Run : Runs)
		{
			for (const TPair<FString, TArray<double>>& Column : Run.Columns)
			{
				FString Stat = Column.Key;
				if (Stat.RemoveFromStart(TEXT("GPU/")) && !Assigned.Contains(Stat))
				{
					double& Worst = Unassigned.FindOrAdd(Stat);
					Worst = FMath::Max(Worst, Percentile(Column.Value, 95.0));
				}
			}
		}
		for (const TPair<FString, double>& Stat : Unassigned)
		{
			if (Stat.Value >= 0.05) { Out.UnassignedStats.Emplace(Stat.Key, Stat.Value); }
		}
		Out.UnassignedStats.Sort([](const TPair<FString, double>& A, const TPair<FString, double>& B) { return A.Value > B.Value; });

		bool bEnoughEvidence = true;
		if (Runs.Num() < Thresholds.RequiredRuns)
		{
			bEnoughEvidence = false;
			Out.Notes.Add(FString::Printf(TEXT("%d of %d runs supplied."), Runs.Num(), Thresholds.RequiredRuns));
		}
		TArray<double> GpuMedians;
		for (const FTNWKGateCapture& Run : Runs)
		{
			if (Run.SkippedFrames > 0)
			{
				Out.Notes.Add(FString::Printf(TEXT("%s: the first %d frames were left out."), *Run.Source, Run.SkippedFrames));
			}
			if (Run.Frames < Thresholds.MinimumFrames)
			{
				bEnoughEvidence = false;
				Out.Notes.Add(FString::Printf(TEXT("%s has %d frames; a p99 needs at least %d."), *Run.Source, Run.Frames, Thresholds.MinimumFrames));
			}
			if (const TArray<double>* Gpu = Run.Find(TEXT("GPUTime"))) { GpuMedians.Add(Median(*Gpu)); }
		}
		bool bRunsAgree = true;
		if (GpuMedians.Num() > 1)
		{
			const double Low = FMath::Min(GpuMedians);
			const double Spread = Low > 0.0 ? (FMath::Max(GpuMedians) - Low) / Low : 0.0;
			if (Spread > Thresholds.RunSpread + UE_DOUBLE_SMALL_NUMBER)
			{
				bRunsAgree = false;
				Out.Notes.Add(FString::Printf(TEXT("Median GPU time varies by %.1f%% between runs; the limit is %.0f%%."), Spread * 100.0, Thresholds.RunSpread * 100.0));
			}
		}

		const auto Any = [&Out](ETNWKGateResult Result) { return Algo::AnyOf(Out.Rows, [Result](const FTNWKGateRow& Row) { return Row.Result == Result; }); };
		Out.Result = !bRunsAgree ? ETNWKGateResult::Rerun
			: Any(ETNWKGateResult::Fail) ? ETNWKGateResult::Fail
			: Any(ETNWKGateResult::Incomplete) || !bEnoughEvidence ? ETNWKGateResult::Incomplete
			: ETNWKGateResult::Pass;
		return Out;
	}

	FString ToMarkdown(TConstArrayView<FTNWKGateConfiguration> Configurations, const FTNWKGateThresholds& Thresholds)
	{
		FString Out = TEXT("# M0 engine gate: measured numbers\n\n")
			TEXT("The Names We Keep is an unofficial fan concept. Generated by `-run=TNWKGateReport`; do not edit by hand.\n\n")
			TEXT("This report compares captures with the Laptop budget. It cannot see the machine, the 15-minute soak, mains power or the build type, and Unreal's frame time is not PresentMon's, so QA confirms those separately. The engine decision is the owner's.\n\n")
			TEXT("| Configuration | Runs | Result |\n|---|---|---|\n");
		for (const FTNWKGateConfiguration& Configuration : Configurations)
		{
			Out += FString::Printf(TEXT("| %s | %d | %s |\n"), *Configuration.Name, Configuration.Runs,
				Configuration.Result == ETNWKGateResult::Incomplete ? TEXT("incomplete evidence") : ToString(Configuration.Result));
		}
		for (const FTNWKGateConfiguration& Configuration : Configurations)
		{
			Out += FString::Printf(TEXT("\n## %s\n\n| Metric | Statistic | Measured | Limit | Result |\n|---|---|---|---|---|\n"), *Configuration.Name);
			for (const FTNWKGateRow& Row : Configuration.Rows)
			{
				Out += FString::Printf(TEXT("| %s | %s | %s | %.1f | %s |\n"), *Row.Metric, *Row.Statistic,
					Row.Value ? *FString::Printf(TEXT("%.2f"), *Row.Value) : TEXT("none"), Row.Limit, ToString(Row.Result));
			}
			if (!Configuration.UnassignedStats.IsEmpty())
			{
				Out += TEXT("\nGPU time outside every budget line (p95 ms): ");
				Out += FString::JoinBy(Configuration.UnassignedStats, TEXT(", "), [](const TPair<FString, double>& Stat) { return FString::Printf(TEXT("%s %.2f"), *Stat.Key, Stat.Value); });
				Out += TEXT(".\n");
			}
			for (const FString& Note : Configuration.Notes) { Out += TEXT("\n- ") + Note; }
			if (!Configuration.Notes.IsEmpty()) { Out += TEXT("\n"); }
		}
		return Out;
	}
}
