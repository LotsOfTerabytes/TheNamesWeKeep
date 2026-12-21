#include "Gate/TNWKGateReportCommandlet.h"

#include "Algo/AnyOf.h"
#include "Gate/TNWKGateReport.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

DEFINE_LOG_CATEGORY_STATIC(LogTNWKGate, Log, All);

UTNWKGateReportCommandlet::UTNWKGateReportCommandlet()
{
	IsClient = false;
	IsServer = false;
	IsEditor = true;
	LogToConsole = true;
}

int32 UTNWKGateReportCommandlet::Main(const FString& Params)
{
	// Relative arguments are relative to the project folder.
	const FString ProjectDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir());
	FString Dir = TEXT("Saved/Gate");
	FParse::Value(*Params, TEXT("Dir="), Dir);
	Dir = FPaths::ConvertRelativePathToFull(ProjectDir, Dir);
	int32 SkipFrames = 0;
	FParse::Value(*Params, TEXT("SkipFrames="), SkipFrames);
	FString OutPath = Dir / TEXT("EngineGate_M0.md");
	FParse::Value(*Params, TEXT("Out="), OutPath);
	OutPath = FPaths::ConvertRelativePathToFull(ProjectDir, OutPath);

	TArray<FString> Names;
	IFileManager::Get().FindFiles(Names, *(Dir / TEXT("*")), false, true);
	Names.Sort();
	const FTNWKGateThresholds Thresholds = FTNWKGateThresholds::Laptop();
	TArray<FTNWKGateConfiguration> Configurations;
	for (const FString& Name : Names)
	{
		TArray<FString> Files;
		IFileManager::Get().FindFiles(Files, *(Dir / Name / TEXT("*.csv")), true, false);
		Files.Sort();
		TArray<FTNWKGateCapture> Runs;
		for (const FString& File : Files)
		{
			FString Text;
			FString Error;
			FTNWKGateCapture& Run = Runs.AddDefaulted_GetRef();
			Run.Source = File;
			if (!FFileHelper::LoadFileToString(Text, *(Dir / Name / File)) || !TNWKGate::ParseCsv(Text, Run, Error, FMath::Max(SkipFrames, 0)))
			{
				UE_LOG(LogTNWKGate, Error, TEXT("%s/%s cannot be used: %s."), *Name, *File, Error.IsEmpty() ? TEXT("it could not be read") : *Error);
				return 2;
			}
		}
		if (!Runs.IsEmpty())
		{
			const FTNWKGateConfiguration& Result = Configurations.Add_GetRef(TNWKGate::Evaluate(Name, Runs, Thresholds));
			UE_LOG(LogTNWKGate, Display, TEXT("%s: %s (%d runs)"), *Name, TNWKGate::ToString(Result.Result), Result.Runs);
		}
	}
	if (Configurations.IsEmpty())
	{
		UE_LOG(LogTNWKGate, Error, TEXT("No captures under %s. Put each configuration's CSV files in its own subfolder."), *Dir);
		return 2;
	}
	if (!FFileHelper::SaveStringToFile(TNWKGate::ToMarkdown(Configurations, Thresholds), *OutPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		UE_LOG(LogTNWKGate, Error, TEXT("Could not write %s."), *OutPath);
		return 2;
	}
	UE_LOG(LogTNWKGate, Display, TEXT("Wrote %s"), *OutPath);
	return Algo::AnyOf(Configurations, [](const FTNWKGateConfiguration& Configuration) { return Configuration.Result == ETNWKGateResult::Pass; }) ? 0 : 1;
}
