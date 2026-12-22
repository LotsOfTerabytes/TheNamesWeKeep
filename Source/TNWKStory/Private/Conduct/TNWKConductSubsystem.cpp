// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-05).

#include "Conduct/TNWKConductSubsystem.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Save/TNWKSaveSubsystem.h"
#include "WorldState/StoryJournalState.h"
#include "WorldState/TNWKStorySubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogTNWKConductSubsystem, Log, All);

void UTNWKConductSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UTNWKStorySubsystem* StorySubsystem = Collection.InitializeDependency<UTNWKStorySubsystem>();
	UTNWKSaveSubsystem* SaveSubsystem = Collection.InitializeDependency<UTNWKSaveSubsystem>();
	FStoryJournalState* State = StorySubsystem ? StorySubsystem->GetJournalState() : nullptr;
	if (!State)
	{
		return; // the story subsystem has already said why
	}
	Story = StorySubsystem;
	Saves = SaveSubsystem;
	Service = MakeUnique<FStoryConductService>(*State);
	if (SaveSubsystem)
	{
		SaveSubsystem->RegisterContributor(Service.Get());
	}
	// A required mission's start plays acknowledgements and always moves the beat, so this catches one started by a
	// caller that does not know this service. The mission runtime syncs it after every write as well.
	BeatHandle = State->OnBeatChanged().AddWeakLambda(this, [this](const FStoryBeat&)
	{
		if (Service.IsValid())
		{
			Service->SyncJournal();
		}
	});
}

void UTNWKConductSubsystem::Deinitialize()
{
	if (Service.IsValid())
	{
		if (UTNWKSaveSubsystem* SaveSubsystem = Saves.Get())
		{
			SaveSubsystem->UnregisterContributor(Service.Get());
		}
		// Null once the story subsystem has shut down, and then its events are gone with it.
		const UTNWKStorySubsystem* StorySubsystem = Story.Get();
		if (FStoryJournalState* State = StorySubsystem ? StorySubsystem->GetJournalState() : nullptr)
		{
			State->OnBeatChanged().Remove(BeatHandle);
		}
		Service.Reset();
	}
	Super::Deinitialize();
}

UTNWKConductSubsystem* UTNWKConductSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = (WorldContext && GEngine) ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UGameInstance* Instance = World ? World->GetGameInstance() : nullptr;
	return Instance ? Instance->GetSubsystem<UTNWKConductSubsystem>() : nullptr;
}

FStoryConductService* UTNWKConductSubsystem::GetService(const UObject* WorldContext)
{
	const UTNWKConductSubsystem* Conduct = Get(WorldContext);
	return Conduct ? Conduct->GetConduct() : nullptr;
}

FStorySaveLoadResult UTNWKConductSubsystem::ReturnToLastSafe()
{
	if (UTNWKSaveSubsystem* SaveSubsystem = Saves.Get())
	{
		return SaveSubsystem->LoadLastSafe();
	}
	FStorySaveLoadResult R;
	R.Error = EStorySaveError::Unreadable;
	R.Message = TEXT("Saves are unavailable.");
	return R;
}

// ---- console commands (Development and Test only) ----

#if !UE_BUILD_SHIPPING

namespace ConductSubsystemConsole
{
	static FStoryConductService* FindConduct(UWorld* World)
	{
		FStoryConductService* Conduct = World ? UTNWKConductSubsystem::GetService(World) : nullptr;
		if (!Conduct)
		{
			UE_LOG(LogTNWKConductSubsystem, Warning, TEXT("No game with story state is running."));
		}
		return Conduct;
	}

	static void LogConduct(const TArray<FString>& Args, UWorld* World)
	{
		if (const FStoryConductService* Conduct = FindConduct(World))
		{
			TArray<FString> Lines;
			Conduct->DebugDump().ParseIntoArrayLines(Lines);
			for (const FString& Line : Lines)
			{
				UE_LOG(LogTNWKConductSubsystem, Display, TEXT("%s"), *Line);
			}
		}
	}

	static void RecordAct(const TArray<FString>& Args, UWorld* World)
	{
		FStoryConductService* Conduct = FindConduct(World);
		if (!Conduct)
		{
			return;
		}
		if (Args.Num() < 3)
		{
			UE_LOG(LogTNWKConductSubsystem, Display, TEXT("Usage: tnwk.Conduct.Record <act> <class or person> <zone> [none|description|named] [witness,witness]"));
			return;
		}
		FStoryConductInput Input;
		Input.Act = FName(*Args[0]);
		// A name the content knows is a person; anything else is a class.
		const FName Victim(*Args[1]);
		const UTNWKStorySubsystem* StorySubsystem = UTNWKStorySubsystem::Get(World);
		const FStoryJournalState* State = StorySubsystem ? StorySubsystem->GetJournalState() : nullptr;
		if (State && State->World().Content().FindPerson(Victim)) { Input.VictimId = Victim; } else { Input.VictimClass = Victim; }
		Input.Zone = FName(*Args[2]);
		Input.Identified = Args.Num() > 3 ? FName(*Args[3]) : NAME_None;
		if (Args.Num() > 4)
		{
			TArray<FString> Names;
			Args[4].ParseIntoArray(Names, TEXT(","), true);
			for (const FString& Name : Names)
			{
				Input.Witnesses.Add(FName(*Name));
			}
		}
		const FStoryConductResult Result = Conduct->RecordConduct(Input);
		switch (Result.Outcome)
		{
		case EStoryConductOutcome::Recorded:
			UE_LOG(LogTNWKConductSubsystem, Display, TEXT("Recorded %s"), *Result.ConductId.ToString());
			break;
		case EStoryConductOutcome::ProtectedHarmed:
			UE_LOG(LogTNWKConductSubsystem, Display, TEXT("Protected: nothing recorded, restart from %s"), *Result.Restart.ToString());
			break;
		case EStoryConductOutcome::Refused:
		default:
			UE_LOG(LogTNWKConductSubsystem, Warning, TEXT("Refused: %s"), *Result.Message);
			break;
		}
	}

	static void Arrive(const TArray<FString>& Args, UWorld* World)
	{
		FStoryConductService* Conduct = FindConduct(World);
		if (Conduct && Args.Num() == 1)
		{
			const FStoryCallResult Result = Conduct->EnterZone(FName(*Args[0]));
			UE_LOG(LogTNWKConductSubsystem, Display, TEXT("%s"), Result.bOk
				? *FString::Printf(TEXT("Arrived in %s; %d acknowledgement(s) played"), *Args[0], Result.Reactions.Num()) : *Result.Error);
		}
	}

	static FAutoConsoleCommandWithWorldAndArgs LogCommand(TEXT("tnwk.Conduct.Log"),
		TEXT("Log every recorded act, who saw it and who still has to answer it"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&LogConduct));
	static FAutoConsoleCommandWithWorldAndArgs RecordCommand(TEXT("tnwk.Conduct.Record"),
		TEXT("Record an act: tnwk.Conduct.Record <act> <class or person> <zone> [none|description|named] [witness,witness]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&RecordAct));
	static FAutoConsoleCommandWithWorldAndArgs ArriveCommand(TEXT("tnwk.Conduct.Arrive"),
		TEXT("Arrive in a zone, playing what is owed there: tnwk.Conduct.Arrive mercy"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Arrive));
}

#endif // !UE_BUILD_SHIPPING
