#include "LookCam/TNWKLookCamCommandlet.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "LookCam/TNWKLookCam.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "TNWKPresetSubsystem.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogTNWKLookCam, Log, All);

namespace TNWKLookCamRun
{
	constexpr int32 TrendNights = 30;

	bool MeasureFile(const FString& Path, FTNWKLookMeasure& Out)
	{
		FImage Image;
		if (!FImageUtils::LoadImage(*Path, Image))
		{
			return false;
		}
		Image.ChangeFormat(ERawImageFormat::BGRA8, EGammaSpace::sRGB);
		return TNWKLookCam::Measure(Image.AsBGRA8(), Image.SizeX, Image.SizeY, Out);
	}
}

UTNWKLookCamCommandlet::UTNWKLookCamCommandlet()
{
	IsClient = false;
	IsServer = false;
	IsEditor = true;
	LogToConsole = true;
}

int32 UTNWKLookCamCommandlet::Main(const FString& Params)
{
	// Relative arguments are relative to the project folder.
	const FString ProjectDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir());
	FString Dir = TEXT("Saved/LookCam");
	FParse::Value(*Params, TEXT("Dir="), Dir);
	Dir = FPaths::ConvertRelativePathToFull(ProjectDir, Dir);
	FString Page = TEXT("docs/VISUAL_REQUIREMENTS.html");
	FParse::Value(*Params, TEXT("Page="), Page);
	Page = FPaths::ConvertRelativePathToFull(ProjectDir, Page);
	FString Date = FDateTime::Now().ToString(TEXT("%Y-%m-%d"));
	FParse::Value(*Params, TEXT("Date="), Date);
	FString BuiltList;
	FParse::Value(*Params, TEXT("Built="), BuiltList, false); // Do not stop at the commas.
	TArray<FString> Built;
	BuiltList.ParseIntoArray(Built, TEXT(","));

	bool bRed = false;
	FString Html;
	TArray<FString> Differences;
	if (!FFileHelper::LoadFileToString(Html, *Page))
	{
		UE_LOG(LogTNWKLookCam, Error, TEXT("%s could not be read."), *Page);
		return 2;
	}
	if (!TNWKColourScript::MatchesPage(Html, Differences))
	{
		bRed = true;
		for (const FString& Difference : Differences)
		{
			UE_LOG(LogTNWKLookCam, Error, TEXT("%s"), *Difference);
		}
	}

	// date,mission,sky,key,ground
	const FString HistoryPath = Dir / TEXT("history.csv");
	FString HistoryText;
	TArray<FString> History;
	if (FFileHelper::LoadFileToString(HistoryText, *HistoryPath))
	{
		HistoryText.ParseIntoArrayLines(History);
	}
	History.RemoveAll([&Date](const FString& Line) { return Line.StartsWith(Date + TEXT(",")); }); // A second run replaces tonight's.

	TArray<FTNWKLookResult> Results;
	for (const FTNWKColourScriptTile& Tile : TNWKColourScript::GetTiles())
	{
		FTNWKLookResult& Result = Results.AddDefaulted_GetRef();
		Result.Tile = &Tile;
		const FString Name = FString(Tile.MissionId) + TEXT(".png");
		const FString LaptopPath = Dir / TEXT("Laptop") / Name;
		const FString HighPath = Dir / TEXT("High") / Name;
		if (!IFileManager::Get().FileExists(*LaptopPath))
		{
			if (Built.Contains(Tile.MissionId))
			{
				Result.State = ETNWKLookState::Failed;
				bRed = true;
				UE_LOG(LogTNWKLookCam, Error, TEXT("%s: its map is built and there is no capture."), Tile.MissionId);
			}
			continue;
		}
		Result.LaptopImage = TEXT("Laptop/") + Name;
		FTNWKLookMeasure Laptop;
		FTNWKLookMeasure High;
		const bool bHigh = IFileManager::Get().FileExists(*HighPath);
		if (!TNWKLookCamRun::MeasureFile(LaptopPath, Laptop) || (bHigh && !TNWKLookCamRun::MeasureFile(HighPath, High)))
		{
			Result.State = ETNWKLookState::Failed;
		}
		else
		{
			Result.HighImage = bHigh ? TEXT("High/") + Name : FString();
			TNWKLookCam::Compare(Laptop, bHigh ? &High : nullptr, Result);
		}
		if (Result.State == ETNWKLookState::Failed)
		{
			bRed = true;
			UE_LOG(LogTNWKLookCam, Error, TEXT("%s: a capture is black or cannot be read."), Tile.MissionId);
			continue;
		}

		for (int32 Band = 0; Band < TNWKLookBandCount; ++Band)
		{
			const TCHAR* BandName = TNWKLookCam::GetBandName(static_cast<ETNWKLookBand>(Band));
			if (Result.ToTarget[Band] > TNWKLookCam::TargetTolerance)
			{
				UE_LOG(LogTNWKLookCam, Warning, TEXT("%s %s: %.3f from its target. For art review."), Tile.MissionId, BandName, Result.ToTarget[Band]);
			}
			if (Result.HighToLaptop[Band] > TNWKLookCam::PresetTolerance)
			{
				UE_LOG(LogTNWKLookCam, Warning, TEXT("%s %s: High is %.3f from Laptop."), Tile.MissionId, BandName, Result.HighToLaptop[Band]);
			}
		}
		History.Add(FString::Printf(TEXT("%s,%s,%.4f,%.4f,%.4f"), *Date, Tile.MissionId, Result.ToTarget[0], Result.ToTarget[1], Result.ToTarget[2]));
		for (const FString& Line : History)
		{
			TArray<FString> Cells;
			if (Line.ParseIntoArray(Cells, TEXT(",")) == 5 && Cells[1] == Tile.MissionId)
			{
				Result.Trend.Add(FMath::Max3(FCString::Atof(*Cells[2]), FCString::Atof(*Cells[3]), FCString::Atof(*Cells[4])));
			}
		}
		if (Result.Trend.Num() > TNWKLookCamRun::TrendNights)
		{
			Result.Trend.RemoveAt(0, Result.Trend.Num() - TNWKLookCamRun::TrendNights);
		}
	}

	const FString ReportPath = Dir / TEXT("report.html");
	if (!FFileHelper::SaveStringToFile(TNWKLookCam::BuildReport(Results, Date, Differences), *ReportPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)
		|| !FFileHelper::SaveStringToFile(FString::Join(History, TEXT("\n")) + TEXT("\n"), *HistoryPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		UE_LOG(LogTNWKLookCam, Error, TEXT("The report could not be written to %s."), *Dir);
		return 2;
	}
	UE_LOG(LogTNWKLookCam, Display, TEXT("Report: %s"), *ReportPath);
	return bRed ? 1 : 0;
}

#if !UE_BUILD_SHIPPING
// Stands in for the look-cam runner until there are cams to load: shoots the view as it is, where the commandlet looks.
static FAutoConsoleCommandWithWorldAndArgs GTNWKLookCamShoot(TEXT("tnwk.lookcam.shoot"),
	TEXT("tnwk.lookcam.shoot MISSION: saves this view, without the interface, as the mission's look-cam capture for the running preset."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const FTNWKColourScriptTile* Tile = Args.Num() > 0 ? TNWKColourScript::Find(FName(*Args[0])) : nullptr;
		const UGameInstance* Game = World ? World->GetGameInstance() : nullptr;
		const UTNWKPresetSubsystem* Presets = Game ? Game->GetSubsystem<UTNWKPresetSubsystem>() : nullptr;
		if (!Tile || !Presets)
		{
			UE_LOG(LogTNWKLookCam, Display, TEXT("Usage: tnwk.lookcam.shoot MISSION, in a running game."));
			return;
		}
		const ETNWKPreset Preset = Presets->GetCurrentPreset();
		const TCHAR* Folder = Preset == ETNWKPreset::High ? TEXT("High") : Preset == ETNWKPreset::Laptop ? TEXT("Laptop") : TEXT("Lowest");
		const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("LookCam") / Folder / (FString(Tile->MissionId) + TEXT(".png")));
		FScreenshotRequest::RequestScreenshot(Path, false, false);
		UE_LOG(LogTNWKLookCam, Display, TEXT("Shooting %s."), *Path);
	}));
#endif
