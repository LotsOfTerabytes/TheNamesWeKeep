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

FDateTime FStorySaveFile::Modified(const FString& Path)
{
	return FStorySaveFolder::MayUse(Path) ? IFileManager::Get().GetTimeStamp(*Path) : FDateTime::MinValue();
}
