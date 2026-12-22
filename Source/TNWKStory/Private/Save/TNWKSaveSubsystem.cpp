// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-03).

#include "Save/TNWKSaveSubsystem.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Misc/App.h"
#include "Misc/Paths.h"
#include "Save/StorySaveFile.h"
#include "Save/StorySaveFolder.h"
#include "WorldState/StoryJournalState.h"
#include "WorldState/TNWKStorySubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogTNWKSave, Log, All);

namespace SaveSubsystemPrivate
{
	static constexpr float PollSeconds = 0.25f;
}

void UTNWKSaveSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UTNWKStorySubsystem>();
	SessionStart = FPlatformTime::Seconds();
	PlaySecondsBase = 0;
	Service.RegisterContributor(&WorldSources);
	FStorySaveFolder::Watch();
	UE_LOG(LogTNWKSave, Log, TEXT("Saves are in %s%s"), *FPaths::ConvertRelativePathToFull(FStorySaveFolder::Get()), FStorySaveFolder::IsAutomated() ? TEXT(" (an automated run)") : TEXT(""));

	// Carry on the rotation from the last session: a missing slot first, else the oldest.
	TArray<FDateTime> Times;
	for (int32 I = 1; I <= AutosaveSlots; ++I)
	{
		Times.Add(FStorySaveFile::SavedAt(GetSlotPath(AutosaveSlot(I))));
	}
	Rotation.Reset(Times);
}

void UTNWKSaveSubsystem::Deinitialize()
{
	Gate.Cancel();
	WritePipe.WaitUntilEmpty();
	if (Ticker.IsValid())
	{
		FTSTicker::RemoveTicker(Ticker);
		Ticker.Reset();
	}
	Service.UnregisterContributor(&WorldSources);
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
	return FPaths::Combine(FStorySaveFolder::Get(), Slot + (bBackup ? TEXT(".tnwksave.bak") : TEXT(".tnwksave")));
}

bool UTNWKSaveSubsystem::DoesSlotExist(const FString& Slot) const
{
	return IsValidSlot(Slot) && FStorySaveFile::Exists(GetSlotPath(Slot));
}

int32 UTNWKSaveSubsystem::AutosaveIndex(const FString& Slot)
{
	for (int32 I = 1; I <= AutosaveSlots; ++I)
	{
		if (Slot == AutosaveSlot(I)) { return I - 1; }
	}
	return INDEX_NONE;
}

int32 UTNWKSaveSubsystem::PlaySecondsNow() const
{
	return PlaySecondsBase + static_cast<int32>(FPlatformTime::Seconds() - SessionStart);
}

const FStoryJournalState* UTNWKSaveSubsystem::FindState(FString& OutError) const
{
	const UTNWKStorySubsystem* Story = GetGameInstance() ? GetGameInstance()->GetSubsystem<UTNWKStorySubsystem>() : nullptr;
	const FStoryJournalState* State = Story ? Story->GetJournalState() : nullptr;
	if (!State)
	{
		OutError = TEXT("story state is unavailable");
	}
	return State;
}

bool UTNWKSaveSubsystem::IsMissionRunning() const
{
	FString Unused;
	const FStoryJournalState* State = FindState(Unused);
	return State && !State->World().State().Active.IsNone();
}

bool UTNWKSaveSubsystem::TakeSnapshot(const FString& Slot, FStorySaveSnapshot& Out, FString& OutError)
{
	if (!IsValidSlot(Slot))
	{
		OutError = FString::Printf(TEXT("'%s' is not a save slot"), *Slot);
		return false;
	}
	const FStoryJournalState* State = FindState(OutError);
	if (!State)
	{
		return false;
	}
	FStorySaveWriteOptions Options;
	Options.Build = FApp::GetBuildVersion();
	Options.PlaySeconds = PlaySecondsNow();
	Out = Service.Snapshot(*State, MoveTemp(Options));
	return true;
}

bool UTNWKSaveSubsystem::SaveToSlot(const FString& Slot, FString& OutError)
{
	FStorySaveSnapshot Snapshot;
	if (!TakeSnapshot(Slot, Snapshot, OutError))
	{
		return false;
	}
	FlushWrites(); // an older write to this slot must not land on top of this one
	Rotation.NoteStarted(AutosaveIndex(Slot), FDateTime::UtcNow());
	const bool bWritten = FStorySaveFile::Write(GetSlotPath(Slot), Snapshot.ToText(), OutError);
	Rotation.NoteFinished(AutosaveIndex(Slot), bWritten);
	if (!bWritten)
	{
		return false;
	}
	UE_LOG(LogTNWKSave, Log, TEXT("Saved %s (%d journal events)"), *Slot, Snapshot.Journal.Num());
	return true;
}

bool UTNWKSaveSubsystem::SaveToSlotAsync(const FString& Slot, FString& OutError)
{
	const double Began = FPlatformTime::Seconds();
	FStorySaveSnapshot Snapshot;
	if (!TakeSnapshot(Slot, Snapshot, OutError))
	{
		return false;
	}
	++WritesInFlight;
	Rotation.NoteStarted(AutosaveIndex(Slot), FDateTime::UtcNow());
	WritePipe.Launch(TEXT("TNWKSaveWrite"),
		[Snapshot = MoveTemp(Snapshot), Slot, Path = GetSlotPath(Slot), Results = Finished]()
		{
			const double WorkBegan = FPlatformTime::Seconds();
			FFinishedWrite Result;
			Result.Slot = Slot;
			Result.bOk = FStorySaveFile::Write(Path, Snapshot.ToText(), Result.Error);
			Result.WorkerMs = (FPlatformTime::Seconds() - WorkBegan) * 1000.0;
			Results->Enqueue(MoveTemp(Result));
		},
		UE::Tasks::ETaskPriority::BackgroundNormal);
	EnsureTicking();
	LastSaveMs = (FPlatformTime::Seconds() - Began) * 1000.0;
	WorstSaveMs = FMath::Max(WorstSaveMs, LastSaveMs);
	UE_LOG(LogTNWKSave, Log, TEXT("Saving %s: %.2f ms of game thread"), *Slot, LastSaveMs);
	return true;
}

bool UTNWKSaveSubsystem::RequestAutosave(EStoryAutosaveReason Reason)
{
	if (!bAutosaveDuringMissions && IsMissionRunning())
	{
		return false;
	}
	Gate.Request(Reason);
	if (Reason != EStoryAutosaveReason::Sleep && Reason != EStoryAutosaveReason::SafePoint)
	{
		ServeAutosave();
	}
	EnsureTicking();
	return true;
}

void UTNWKSaveSubsystem::ServeAutosave()
{
	const double Now = FPlatformTime::Seconds();
	if (!Gate.TryTake(Now))
	{
		return;
	}
	FString Error;
	if (SaveToSlotAsync(AutosaveSlot(Rotation.Next() + 1), Error))
	{
		Gate.NoteSaved(Now);
		++AutosavesStarted;
	}
	else
	{
		UE_LOG(LogTNWKSave, Warning, TEXT("Autosave failed: %s"), *Error);
	}
}

void UTNWKSaveSubsystem::EnsureTicking()
{
	if (!Ticker.IsValid())
	{
		Ticker = FTSTicker::GetCoreTicker().AddTicker(
			FTickerDelegate::CreateUObject(this, &UTNWKSaveSubsystem::TickSaves), SaveSubsystemPrivate::PollSeconds);
	}
}

bool UTNWKSaveSubsystem::TickSaves(float DeltaSeconds)
{
	ReportFinishedWrites();
	if (Gate.IsWaiting() && (bAutosaveDuringMissions || !IsMissionRunning()))
	{
		ServeAutosave();
	}
	if (Gate.IsWaiting() || WritesInFlight > 0)
	{
		return true;
	}
	Ticker.Reset(); // returning false removes it
	return false;
}

void UTNWKSaveSubsystem::ReportFinishedWrites()
{
	FFinishedWrite Result;
	while (Finished->Dequeue(Result))
	{
		--WritesInFlight;
		Rotation.NoteFinished(AutosaveIndex(Result.Slot), Result.bOk);
		if (Result.bOk)
		{
			UE_LOG(LogTNWKSave, Log, TEXT("Saved %s: %.1f ms on a worker"), *Result.Slot, Result.WorkerMs);
		}
		else
		{
			UE_LOG(LogTNWKSave, Error, TEXT("Saving %s failed: %s"), *Result.Slot, *Result.Error);
		}
		OnSaveFinished.Broadcast(Result.Slot, Result.bOk, Result.Error);
	}
}

void UTNWKSaveSubsystem::FlushWrites()
{
	if (WritesInFlight > 0)
	{
		WritePipe.WaitUntilEmpty();
		ReportFinishedWrites();
	}
}

void UTNWKSaveSubsystem::BeginNewGame()
{
	Gate.Cancel();
	Service.ResetCarried();
	WorldSources.Reset();
	PlaySecondsBase = 0;
	SessionStart = FPlatformTime::Seconds();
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
	FlushWrites();
	bool bUsedBackup = false;
	if (!FStorySaveFile::Read(GetSlotPath(Slot, bFromBackup), Text, bUsedBackup))
	{
		R.Error = EStorySaveError::Unreadable;
		R.Message = TEXT("The save file is not valid JSON.");
		return R;
	}
	R = Service.Load(*State, Text, LoadOptions);
	if (R.bOk)
	{
		Gate.Cancel();
		Rotation.NoteLoaded(AutosaveIndex(Slot), FStorySaveFile::SavedAt(GetSlotPath(Slot, bFromBackup)));
		if (bUsedBackup)
		{
			R.Warnings.Add(TEXT("the save was missing, so its backup was loaded"));
		}
		PlaySecondsBase = FMath::Max(0, R.PlaySeconds);
		SessionStart = FPlatformTime::Seconds();
		for (const FString& Warning : R.Warnings)
		{
			UE_LOG(LogTNWKSave, Warning, TEXT("%s: %s"), *Slot, *Warning);
		}
	}
	else
	{
		// A newer game's save is whole, and its player will want it back: only a damaged one is replaced first.
		if (!bFromBackup && R.Error != EStorySaveError::Newer) { Rotation.NoteDamaged(AutosaveIndex(Slot)); }
		UE_LOG(LogTNWKSave, Warning, TEXT("%s%s refused: %s"), *Slot, bFromBackup ? TEXT(" (backup)") : TEXT(""), *R.Message);
	}
	return R;
}

TArray<FStorySaveCandidate> UTNWKSaveSubsystem::GetNewest() const
{
	TArray<FStorySaveCandidate> Out;
	const auto Consider = [&Out](const FString& Slot)
	{
		for (const bool bBackup : { false, true })
		{
			const FDateTime Modified = FStorySaveFile::SavedAt(GetSlotPath(Slot, bBackup));
			if (Modified > FDateTime::MinValue()) { Out.Add({ Slot, bBackup, Modified }); }
		}
	};
	for (int32 I = 1; I <= AutosaveSlots; ++I)
	{
		Consider(AutosaveSlot(I));
	}
	Out.StableSort([](const FStorySaveCandidate& A, const FStorySaveCandidate& B) { return A.Modified > B.Modified; });
	Consider(LastSafeSlot());
	return Out;
}

FStorySaveLoadResult UTNWKSaveSubsystem::LoadNewest(FStorySaveRecovery& OutRecovery)
{
	OutRecovery = FStorySaveRecovery();
	FlushWrites();
	FStorySaveLoadResult First;
	First.Error = EStorySaveError::Unreadable;
	First.Message = TEXT("There is no save to load.");
	for (const FStorySaveCandidate& Candidate : GetNewest())
	{
		FStorySaveLoadResult R = LoadFromSlot(Candidate.Slot, Candidate.bBackup);
		if (R.bOk)
		{
			OutRecovery.Loaded = Candidate;
			return R;
		}
		if (OutRecovery.Refused.Num() == 0) { First = R; }
		OutRecovery.Refused.Add({ Candidate, R.Error, R.Message });
	}
	return First;
}

TArray<FStorySaveCandidate> UTNWKSaveSubsystem::GetFallbacks(const FString& Slot) const
{
	TArray<FStorySaveCandidate> Out;
	auto Consider = [&Out](const FString& Candidate, bool bBackup)
	{
		const FDateTime Modified = FStorySaveFile::SavedAt(GetSlotPath(Candidate, bBackup));
		if (Modified > FDateTime::MinValue())
		{
			Out.Add({ Candidate, bBackup, Modified });
		}
	};
	for (int32 I = 1; I <= AutosaveSlots; ++I)
	{
		if (AutosaveSlot(I) != Slot)
		{
			Consider(AutosaveSlot(I), false);
		}
	}
	Out.Sort([](const FStorySaveCandidate& A, const FStorySaveCandidate& B) { return A.Modified > B.Modified; });
	if (IsValidSlot(Slot))
	{
		const FDateTime Modified = FStorySaveFile::SavedAt(GetSlotPath(Slot, true));
		if (Modified > FDateTime::MinValue())
		{
			Out.Insert(FStorySaveCandidate{ Slot, true, Modified }, 0);
		}
	}
	return Out;
}

bool UTNWKSaveSubsystem::RefreshLastSafe(FString& OutError)
{
	if (IsMissionRunning())
	{
		OutError = TEXT("a mission is running");
		return false;
	}
	if (const ISaveBlocker* Blocker = Gate.FindActiveBlocker())
	{
		OutError = FString::Printf(TEXT("%s is in the way"), *Blocker->GetSaveBlockerName());
		return false;
	}
	return SaveToSlotAsync(LastSafeSlot(), OutError);
}

FStorySaveLoadResult UTNWKSaveSubsystem::LoadLastSafe()
{
	FlushWrites();
	FStorySaveLoadResult R = LoadFromSlot(LastSafeSlot());
	if (R.bOk)
	{
		return R;
	}
	for (const FStorySaveCandidate& Candidate : GetFallbacks(LastSafeSlot()))
	{
		FStorySaveLoadResult Next = LoadFromSlot(Candidate.Slot, Candidate.bBackup);
		if (Next.bOk)
		{
			return Next;
		}
	}
	return R;
}

bool UTNWKSaveSubsystem::Autosave(bool bForce, FString& OutError)
{
	const double Now = FPlatformTime::Seconds();
	if (!bForce && Gate.IsThrottled(Now))
	{
		return true;
	}
	if (!SaveToSlot(AutosaveSlot(Rotation.Next() + 1), OutError))
	{
		return false;
	}
	Gate.NoteSaved(Now);
	return true;
}
