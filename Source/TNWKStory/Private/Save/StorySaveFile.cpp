// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-03).

#include "Save/StorySaveFile.h"

#include "Containers/StringConv.h"
#include "GenericPlatform/GenericPlatformFile.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Save/StorySaveFolder.h"
#include "Templates/UniquePtr.h"

bool FStorySaveFile::Write(const FString& Path, const FString& Text, FString& OutError)
{
	if (!FStorySaveFolder::MayUse(Path))
	{
		OutError = TEXT("an automated run may not write a player's save");
		return false;
	}
	const FString Temp = Path + TEXT(".tmp");
	IFileManager& Files = IFileManager::Get();
	Files.MakeDirectory(*FPaths::GetPath(Path), true);
	{
		const TUniquePtr<IFileHandle> File(FPlatformFileManager::Get().GetPlatformFile().OpenWrite(*Temp));
		const FTCHARToUTF8 Bytes(*Text, Text.Len());
		if (!File.IsValid()
			|| !File->Write(reinterpret_cast<const uint8*>(Bytes.Get()), Bytes.Length())
			|| !File->Flush(true))
		{
			OutError = FString::Printf(TEXT("could not write %s"), *Temp);
			return false;
		}
	}
	if (Files.FileExists(*Path) && !Files.Move(*BackupPath(Path), *Path, true, true))
	{
		OutError = FString::Printf(TEXT("could not keep a backup of %s"), *Path);
		return false;
	}
	if (!Files.Move(*Path, *Temp, true, true))
	{
		OutError = FString::Printf(TEXT("could not move %s into place"), *Temp);
		return false;
	}
	return true;
}

bool FStorySaveFile::Read(const FString& Path, FString& OutText, bool& bOutFromBackup)
{
	bOutFromBackup = false;
	if (!FStorySaveFolder::MayUse(Path))
	{
		return false;
	}
	if (IFileManager::Get().FileExists(*Path))
	{
		return FFileHelper::LoadFileToString(OutText, *Path);
	}
	bOutFromBackup = true;
	return IFileManager::Get().FileExists(*BackupPath(Path)) && FFileHelper::LoadFileToString(OutText, *BackupPath(Path));
}

bool FStorySaveFile::Exists(const FString& Path)
{
	return FStorySaveFolder::MayUse(Path) && (IFileManager::Get().FileExists(*Path) || IFileManager::Get().FileExists(*BackupPath(Path)));
}

FDateTime FStorySaveFile::SavedAt(const FString& Path)
{
	if (!FStorySaveFolder::MayUse(Path) || !IFileManager::Get().FileExists(*Path))
	{
		return FDateTime::MinValue();
	}
	// Rounded down to a second: take the end of it, so a damaged newest save still counts as the newest, and is spoken of.
	const FDateTime Modified = IFileManager::Get().GetTimeStamp(*Path) + FTimespan::FromMilliseconds(999);
	const TUniquePtr<IFileHandle> File(FPlatformFileManager::Get().GetPlatformFile().OpenRead(*Path, true));
	uint8 Bytes[512];
	const int64 Wanted = File.IsValid() ? FMath::Min<int64>(File->Size(), UE_ARRAY_COUNT(Bytes)) : 0;
	if (Wanted <= 0 || !File->Read(Bytes, Wanted))
	{
		return Modified;
	}
	const FString Head(static_cast<int32>(Wanted), reinterpret_cast<const ANSICHAR*>(Bytes));
	const FString Key(TEXT("\"savedAt\": \""));
	const int32 From = Head.Find(Key, ESearchCase::CaseSensitive);
	const int32 To = From == INDEX_NONE ? INDEX_NONE : Head.Find(TEXT("\""), ESearchCase::CaseSensitive, ESearchDir::FromStart, From + Key.Len());
	FDateTime Said;
	return To != INDEX_NONE && FDateTime::ParseIso8601(*Head.Mid(From + Key.Len(), To - From - Key.Len()), Said) ? Said : Modified;
}
