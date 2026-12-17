// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-03).

#include "Save/TNWKSaveSubsystem.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "WorldState/TNWKStorySubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogTNWKSave, Log, All);

void UTNWKSaveSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UTNWKStorySubsystem>();
	SessionStart = FPlatformTime::Seconds();
	PlaySecondsBase = 0;
}

void UTNWKSaveSubsystem::Deinitialize()
{
	Super::Deinitialize();
}

UTNWKSaveSubsystem* UTNWKSaveSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = (WorldContext && GEngine) ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UGameInstance* Instance = World ? World->GetGameInstance() : nullptr;
	return Instance ? Instance->GetSubsystem<UTNWKSaveSubsystem>() : nullptr;
}

FString UTNWKSaveSubsystem::ManualSlot(int32 Index)
{
	return FString::Printf(TEXT("manual_%02d"), FMath::Clamp(Index, 1, ManualSlots));
}

FString UTNWKSaveSubsystem::AutosaveSlot(int32 Index)
{
	return FString::Printf(TEXT("auto_%d"), FMath::Clamp(Index, 1, AutosaveSlots));
}

bool UTNWKSaveSubsystem::IsValidSlot(const FString& Slot)
{
	if (Slot == QuickSlot() || Slot == LastSafeSlot())
	{
		return true;
	}
	for (int32 I = 1; I <= ManualSlots; ++I)
	{
		if (Slot == ManualSlot(I)) { return true; }
	}
	for (int32 I = 1; I <= AutosaveSlots; ++I)
	{
		if (Slot == AutosaveSlot(I)) { return true; }
	}
	return false;
}

FString UTNWKSaveSubsystem::GetSlotPath(const FString& Slot, bool bBackup)
{
	// Packaged Windows builds put ProjectSavedDir under the user's local app data.
	return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SaveGames"), Slot + (bBackup ? TEXT(".tnwksave.bak") : TEXT(".tnwksave")));
}

bool UTNWKSaveSubsystem::DoesSlotExist(const FString& Slot) const
{
	return IsValidSlot(Slot) && IFileManager::Get().FileExists(*GetSlotPath(Slot));
}

int32 UTNWKSaveSubsystem::PlaySecondsNow() const
{
	return PlaySecondsBase + static_cast<int32>(FPlatformTime::Seconds() - SessionStart);
}

bool UTNWKSaveSubsystem::SaveToSlot(const FString& Slot, FString& OutError)
{
	if (!IsValidSlot(Slot))
	{
		OutError = FString::Printf(TEXT("'%s' is not a save slot"), *Slot);
		return false;
	}
	const UTNWKStorySubsystem* Story = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTNWKStorySubsystem>() : nullptr;
	const FStoryJournalState* State = Story ? Story->GetJournalState() : nullptr;
	if (!State)
	{
		OutError = TEXT("story state is unavailable");
		return false;
	}
	FStorySaveWriteOptions Options;
	Options.Build = FApp::GetBuildVersion();
	Options.PlaySeconds = PlaySecondsNow();
	const FString Text = Service.Save(*State, Options);

	// Write the new file beside the old one, keep the old one as the backup, then swap.
	const FString Final = GetSlotPath(Slot);
	const FString Temp = Final + TEXT(".tmp");
	IFileManager& Files = IFileManager::Get();
	Files.MakeDirectory(*FPaths::GetPath(Final), true);
	if (!FFileHelper::SaveStringToFile(Text, *Temp, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		OutError = FString::Printf(TEXT("could not write %s"), *Temp);
		return false;
	}
	if (Files.FileExists(*Final) && !Files.Move(*GetSlotPath(Slot, true), *Final, true, true))
	{
		UE_LOG(LogTNWKSave, Warning, TEXT("Could not keep a backup of %s"), *Final);
	}
	if (!Files.Move(*Final, *Temp, true, true))
	{
		OutError = FString::Printf(TEXT("could not move %s into place"), *Temp);
		return false;
	}
	UE_LOG(LogTNWKSave, Log, TEXT("Saved %s (%d journal events)"), *Slot, State->World().Journal().Num());
	return true;
}

FStorySaveLoadResult UTNWKSaveSubsystem::LoadFromSlot(const FString& Slot, bool bFromBackup)
{
	FStorySaveLoadResult R;
	FString Text;
	const UTNWKStorySubsystem* Story = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTNWKStorySubsystem>() : nullptr;
	FStoryJournalState* State = Story ? Story->GetJournalState() : nullptr;
	if (!IsValidSlot(Slot) || !State)
	{
		R.Error = EStorySaveError::Format;
		R.Message = TEXT("This is not a save file for this game.");
		return R;
	}
	if (!FFileHelper::LoadFileToString(Text, *GetSlotPath(Slot, bFromBackup)))
	{
		R.Error = EStorySaveError::Unreadable;
		R.Message = TEXT("The save file is not valid JSON.");
		return R;
	}
	R = Service.Load(*State, Text, LoadOptions);
	if (R.bOk)
	{
		PlaySecondsBase = FMath::Max(0, R.PlaySeconds);
		SessionStart = FPlatformTime::Seconds();
		for (const FString& Warning : R.Warnings)
		{
			UE_LOG(LogTNWKSave, Warning, TEXT("%s: %s"), *Slot, *Warning);
		}
	}
	else
	{
		UE_LOG(LogTNWKSave, Warning, TEXT("%s%s refused: %s"), *Slot, bFromBackup ? TEXT(" (backup)") : TEXT(""), *R.Message);
	}
	return R;
}

bool UTNWKSaveSubsystem::Autosave(bool bForce, FString& OutError)
{
	const double Now = FPlatformTime::Seconds();
	if (!bForce && Now - LastAutosaveTime < AutosaveThrottleSeconds)
	{
		return true;
	}
	const FString Slot = AutosaveSlot(NextAutosave);
	if (!SaveToSlot(Slot, OutError))
	{
		return false;
	}
	LastAutosaveTime = Now;
	NextAutosave = NextAutosave % AutosaveSlots + 1;
	return true;
}
