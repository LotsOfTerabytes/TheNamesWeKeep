#pragma once

// The Names We Keep: unofficial fan concept. US-ENG-04: turns Unreal CSV captures into the engine-gate numbers.
// It decides nothing. A configuration only meets the numbers; the verdict goes to the owner.

#include "CoreMinimal.h"

/** One line of the Laptop GPU table (WORLD_STREAMING_ARCHITECTURE.md, "GPU budget on the reference laptop"). */
struct FTNWKGatePass
{
	FString Name;
	double MaxMs = 0.0;
	/** Unreal GPU stat names, without the `GPU/` prefix, that this line pays for. Names ignore case. */
	TArray<FString> Stats;
};

/** The go line. Defaults are the architecture's tables; every limit is inclusive. */
struct FTNWKGateThresholds
{
	/** Sum of the pass allocations: 33.3 ms less the 4.8 ms headroom, which must stay unspent. */
	double GpuTotalMs = 28.5;
	double FrameP99Ms = 33.3;
	double FrameMaxMs = 66.7;
	double GameThreadMs = 20.0;
	double RenderThreadMs = 20.0;
	double RhiThreadMs = 12.0;
	double ProcessMB = 10240.0;
	double DrawCalls = 2500.0;
	/** Median GPU time may vary this much between runs before the configuration has to be rerun. */
	double RunSpread = 0.05;
	int32 RequiredRuns = 3;
	/** A shorter capture cannot support a p99. */
	int32 MinimumFrames = 1000;
	TArray<FTNWKGatePass> Passes;

	static FTNWKGateThresholds Laptop();
};

/** One CSV: a column of samples for each stat. */
struct FTNWKGateCapture
{
	FString Source;
	int32 Frames = 0;
	/** Frames left out at the start, such as the map load. */
	int32 SkippedFrames = 0;
	TMap<FString, TArray<double>> Columns;

	const TArray<double>* Find(const FString& Column) const { return Columns.Find(Column); }
};

enum class ETNWKGateResult : uint8
{
	Pass,
	Fail,
	/** Something the gate needs was not measured. Never counts as a pass. */
	Incomplete,
	/** The runs disagree by more than the allowed spread. */
	Rerun
};

struct FTNWKGateRow
{
	FString Metric;
	FString Statistic;
	TOptional<double> Value;
	double Limit = 0.0;
	ETNWKGateResult Result = ETNWKGateResult::Incomplete;
};

struct FTNWKGateConfiguration
{
	FString Name;
	int32 Runs = 0;
	TArray<FTNWKGateRow> Rows;
	/** GPU stats that no budget line pays for, with their p95 in ms, costliest first. */
	TArray<TPair<FString, double>> UnassignedStats;
	TArray<FString> Notes;
	ETNWKGateResult Result = ETNWKGateResult::Incomplete;

	const FTNWKGateRow* FindRow(const FString& Metric) const
	{
		return Rows.FindByPredicate([&Metric](const FTNWKGateRow& Row) { return Row.Metric == Metric; });
	}
};

namespace TNWKGate
{
	/** Reads Unreal's CSV profiler text, with the header at the start or repeated at the end. */
	bool ParseCsv(const FString& Text, FTNWKGateCapture& Out, FString& OutError, int32 SkipFrames = 0);
	/** Nearest-rank percentile, 0 < Percent <= 100. */
	double Percentile(TArray<double> Values, double Percent);
	FTNWKGateConfiguration Evaluate(const FString& Name, TConstArrayView<FTNWKGateCapture> Runs, const FTNWKGateThresholds& Thresholds);
	FString ToMarkdown(TConstArrayView<FTNWKGateConfiguration> Configurations, const FTNWKGateThresholds& Thresholds);
	const TCHAR* ToString(ETNWKGateResult Result);
}
