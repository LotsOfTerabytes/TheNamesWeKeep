// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-03).

#include "Save/StorySaveFolder.h"

#include "CoreGlobals.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include <atomic>

namespace StorySaveFolderPrivate
{
	/** Only ever turns on. */
	static std::atomic<bool> bLatched{ false };

	static FString NameFrom(const TCHAR* CommandLine)
	{
		FString Name;
		FParse::Value(CommandLine, TEXT("AutomationSaves="), Name);
		// A folder name and nothing else: never a way out of AutomationSaves.
		for (TCHAR& Ch : Name)
		{
			if (!FChar::IsAlnum(Ch) && Ch != TEXT('_') && Ch != TEXT('-')) { Ch = TEXT('_'); }
		}
		return Name;
	}

	static FString MakeAutomationFolder()
	{
		const FString Root = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("AutomationSaves"));
		const FString Shared = NameFrom(FCommandLine::Get());
		if (!Shared.IsEmpty())
		{
			return FPaths::Combine(Root, Shared);
		}
		const FString Own = FPaths::Combine(Root, FString::Printf(TEXT("run_%u"), FPlatformProcess::GetCurrentProcessId()));
		// Left by runs that were killed, or ended without a word: this one's number used before, or nobody's now.
		TArray<FString> Folders;
		IFileManager::Get().FindFiles(Folders, *FPaths::Combine(Root, TEXT("run_*")), false, true);
		for (const FString& Folder : Folders)
		{
			const uint32 Process = static_cast<uint32>(FCString::Strtoui64(*Folder.RightChop(4), nullptr, 10));
			if (Process == FPlatformProcess::GetCurrentProcessId() || !FPlatformProcess::IsApplicationRunning(Process))
			{
				IFileManager::Get().DeleteDirectory(*FPaths::Combine(Root, Folder), false, true);
			}
		}
		FCoreDelegates::OnExit.AddLambda([Own]() { IFileManager::Get().DeleteDirectory(*Own, false, true); });
		return Own;
	}
}

bool FStorySaveFolder::LooksAutomated(const TCHAR* CommandLine)
{
	const FString Line(CommandLine);
	return Line.Contains(TEXT("Automation RunTest")) || Line.Contains(TEXT("Automation RunAll")) || Line.Contains(TEXT("Automation RunFilter"))
		|| Line.Contains(TEXT("-TestExit=")) || Line.Contains(TEXT("-AutomationSaves="))
		|| FParse::Param(CommandLine, TEXT("unattended")) || FParse::Param(CommandLine, TEXT("buildmachine"));
}

bool FStorySaveFolder::IsAutomated()
{
	using namespace StorySaveFolderPrivate;
	if (!bLatched.load() && (GIsAutomationTesting || IsRunningCommandlet() || LooksAutomated(FCommandLine::Get())))
	{
		bLatched.store(true);
	}
	return bLatched.load();
}

FString FStorySaveFolder::Player()
{
	return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SaveGames"));
}

FString FStorySaveFolder::Get()
{
	if (!IsAutomated())
	{
		return Player();
	}
	static const FString Automation = StorySaveFolderPrivate::MakeAutomationFolder();
	return Automation;
}

bool FStorySaveFolder::MayUse(const FString& Path)
{
	if (!IsAutomated())
	{
		return true;
	}
	FString Full = FPaths::ConvertRelativePathToFull(Path);
	FString Players = FPaths::ConvertRelativePathToFull(Player());
	FPaths::CollapseRelativeDirectories(Full);
	FPaths::CollapseRelativeDirectories(Players);
	return !Full.StartsWith(Players + TEXT("/"), ESearchCase::IgnoreCase) && !Full.Equals(Players, ESearchCase::IgnoreCase);
}

void FStorySaveFolder::Watch()
{
#if WITH_AUTOMATION_TESTS
	static bool bWatching = false;
	if (!bWatching)
	{
		bWatching = true;
		FAutomationTestFramework::Get().OnTestStartEvent.AddLambda([](FAutomationTestBase*) { StorySaveFolderPrivate::bLatched.store(true); });
	}
#endif
}
