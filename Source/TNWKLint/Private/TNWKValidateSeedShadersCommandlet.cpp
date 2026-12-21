#include "TNWKValidateSeedShadersCommandlet.h"

#include "CookMetadata.h"
#include "Dom/JsonObject.h"
#include "HAL/FileManager.h"
#include "Memory/MemoryView.h"
#include "Misc/EngineVersion.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "PipelineCacheUtilities.h"
#include "Serialization/JsonSerializer.h"

UTNWKValidateSeedShadersCommandlet::UTNWKValidateSeedShadersCommandlet()
{
	IsClient = false;
	IsEditor = true;
	IsServer = false;
	LogToConsole = true;
}

int32 UTNWKValidateSeedShadersCommandlet::Main(const FString& Params)
{
	FString MetadataDirectory;
	FString ProjectLibrary;
	FString ReportPath;
	if (!FParse::Value(*Params, TEXT("CookedMetadataDir="), MetadataDirectory) ||
		!FParse::Value(*Params, TEXT("ProjectLibrary="), ProjectLibrary) ||
		!FParse::Value(*Params, TEXT("Report="), ReportPath) || ProjectLibrary.IsEmpty() ||
		ProjectLibrary.Contains(TEXT("/")) || ProjectLibrary.Contains(TEXT("\\")) || ProjectLibrary == TEXT("Global"))
	{
		UE_LOG(LogTemp, Error, TEXT("PsoSeed [tools-pipeline]: provide CookedMetadataDir, ProjectLibrary and Report."));
		return 2;
	}
	MetadataDirectory = FPaths::ConvertRelativePathToFull(MetadataDirectory);
	TSharedRef<FJsonObject> Report = MakeShared<FJsonObject>();
	Report->SetNumberField(TEXT("schemaVersion"), 1);
	Report->SetStringField(TEXT("purpose"), TEXT("pso-seed-shader-validation"));
	Report->SetStringField(TEXT("metadataDirectory"), MetadataDirectory);
	Report->SetStringField(TEXT("projectLibrary"), ProjectLibrary);
	Report->SetStringField(TEXT("shaderFormat"), TEXT("PCD3D_SM5"));
	const FEngineVersion& Engine = FEngineVersion::Current();
	Report->SetStringField(TEXT("engineVersion"), FString::Printf(TEXT("%d.%d.%d"), Engine.GetMajor(), Engine.GetMinor(), Engine.GetPatch()));
	Report->SetNumberField(TEXT("engineChangelist"), Engine.GetChangelist());
	TArray<TSharedPtr<FJsonValue>> StableFiles;
	TArray<FString> Failures;
	TArray<FString> StableFilenames;
	const FString StableDirectory = MetadataDirectory / TEXT("PipelineCaches");
	IFileManager::Get().FindFilesRecursive(StableFilenames, *StableDirectory, TEXT("ShaderStableInfo-*-PCD3D_SM5.shk"), true, false);
	StableFilenames.Sort();
	bool bProjectFound = false;
	bool bGlobalFound = false;
	for (const FString& Filename : StableFilenames)
	{
		const FString StableFilename = FPaths::GetCleanFilename(Filename);
		const FString Library = StableFilename.Mid(UE_ARRAY_COUNT(TEXT("ShaderStableInfo-")) - 1).LeftChop(UE_ARRAY_COUNT(TEXT("-PCD3D_SM5.shk")) - 1);
		bProjectFound |= Library == ProjectLibrary;
		bGlobalFound |= Library == TEXT("Global");
		TArray<FStableShaderKeyAndValue> Keys;
		if (!UE::PipelineCacheUtilities::LoadStableKeysFile(Filename, Keys) || Keys.IsEmpty())
		{
			Failures.Add(FString::Printf(TEXT("Stable key library %s is absent, corrupt or empty."), *Library));
			continue;
		}
		int32 WrongFormat = 0;
		for (const FStableShaderKeyAndValue& Key : Keys)
		{
			if (Key.TargetPlatform != FName(TEXT("PCD3D_SM5")))
			{
				++WrongFormat;
			}
		}
		if (WrongFormat != 0)
		{
			Failures.Add(FString::Printf(TEXT("Stable key library %s has %d entries outside PCD3D_SM5."), *Library, WrongFormat));
		}
		TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
		Entry->SetStringField(TEXT("library"), Library);
		Entry->SetStringField(TEXT("file"), Filename);
		Entry->SetNumberField(TEXT("keyCount"), Keys.Num());
		Entry->SetNumberField(TEXT("wrongFormatCount"), WrongFormat);
		StableFiles.Add(MakeShared<FJsonValueObject>(Entry));
	}
	if (!bProjectFound || !bGlobalFound)
	{
		Failures.Add(TEXT("The cook did not emit both project and Global PCD3D_SM5 stable-key libraries; no empty substitute is allowed."));
	}
	Report->SetArrayField(TEXT("stableKeys"), StableFiles);
	UE::Cook::FCookMetadataState Metadata;
	TArray<uint8> Registry;
	bool bRegistryMatched = false;
	if (!Metadata.ReadFromFile(MetadataDirectory / TEXT("CookMetadata.ucookmeta")) || !Metadata.IsValid() ||
		!FFileHelper::LoadFileToArray(Registry, *(MetadataDirectory / TEXT("DevelopmentAssetRegistry.bin"))) || Registry.IsEmpty())
	{
		Failures.Add(TEXT("CookMetadata and its DevelopmentAssetRegistry are absent or invalid."));
	}
	else
	{
		const uint64 ActualHash = UE::Cook::FCookMetadataState::ComputeHashOfDevelopmentAssetRegistry(MakeMemoryView(Registry));
		bRegistryMatched = ActualHash == Metadata.GetAssociatedDevelopmentAssetRegistryHash() ||
			ActualHash == Metadata.GetAssociatedDevelopmentAssetRegistryHashPostWriteback();
		if (!bRegistryMatched || Metadata.GetPlatform() != TEXT("Windows"))
		{
			Failures.Add(TEXT("CookMetadata does not authenticate the Windows DevelopmentAssetRegistry from this cook."));
		}
		Report->SetStringField(TEXT("cookBuildVersion"), Metadata.GetBuildVersion());
		Report->SetStringField(TEXT("platform"), Metadata.GetPlatform());
	}
	Report->SetBoolField(TEXT("assetRegistryHashMatched"), bRegistryMatched);
	Report->SetStringField(TEXT("status"), Failures.IsEmpty() ? TEXT("passed") : TEXT("failed"));
	TArray<TSharedPtr<FJsonValue>> JsonFailures;
	for (const FString& Failure : Failures)
	{
		JsonFailures.Add(MakeShared<FJsonValueString>(Failure));
		UE_LOG(LogTemp, Error, TEXT("PsoSeed [tools-pipeline]: %s"), *Failure);
	}
	Report->SetArrayField(TEXT("failures"), JsonFailures);
	FString Text;
	FJsonSerializer::Serialize(Report, TJsonWriterFactory<>::Create(&Text));
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(ReportPath), true);
	if (!FFileHelper::SaveStringToFile(Text, *ReportPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		UE_LOG(LogTemp, Error, TEXT("PsoSeed [tools-pipeline]: cannot write native validation report."));
		return 2;
	}
	return Failures.IsEmpty() ? 0 : 1;
}
