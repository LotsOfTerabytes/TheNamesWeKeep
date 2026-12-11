// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-01 / US-NAR-02).

#include "WorldState/TNWKStorySubsystem.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "WorldState/StoryContent.h"
#include "WorldState/StoryContentLoader.h"

#if !UE_BUILD_SHIPPING
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SWindow.h"
#include "WorldState/Debug/SStoryBeatPicker.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogTNWKStory, Log, All);

void UTNWKStorySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	LoadErrors.Reset();
	const TSharedRef<FStoryContent> Loaded = MakeShared<FStoryContent>();
	const FString DataDir = FStoryContentLoader::DefaultDataDir();
	if (!FStoryContentLoader::LoadFromDirectory(DataDir, *Loaded, LoadErrors))
	{
		for (const FString& Error : LoadErrors)
		{
			UE_LOG(LogTNWKStory, Error, TEXT("World-state content: %s"), *Error);
		}
		UE_LOG(LogTNWKStory, Error, TEXT("Story state is unavailable: world-state content in %s did not load."), *DataDir);
		return;
	}
	Content = Loaded;
	State = MakeUnique<FStoryJournalState>(Loaded);
	UE_LOG(LogTNWKStory, Log, TEXT("World-state content %s loaded: %d missions, %d facts, %d objects."),
		*Loaded->Version, Loaded->Missions.Num(), Loaded->Facts.Num(), Loaded->Objects.Num());
}

void UTNWKStorySubsystem::Deinitialize()
{
	State.Reset();
	Content.Reset();
	Super::Deinitialize();
}

UTNWKStorySubsystem* UTNWKStorySubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = (WorldContext && GEngine) ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UGameInstance* Instance = World ? World->GetGameInstance() : nullptr;
	return Instance ? Instance->GetSubsystem<UTNWKStorySubsystem>() : nullptr;
}

bool UTNWKStorySubsystem::GetStoryDateCivil(int32& OutYear, int32& OutMonth, int32& OutDay) const
{
	if (!State.IsValid())
	{
		return false;
	}
	FStoryDay::ToCivil(State->StoryDate(), OutYear, OutMonth, OutDay);
	return true;
}

FName UTNWKStorySubsystem::GetRunningMissionId() const
{
	if (!State.IsValid())
	{
		return NAME_None;
	}
	const FStoryBeat Beat = State->CurrentBeat();
	return Beat.Phase == EStoryBeatPhase::Running ? Beat.Mission : NAME_None;
}

#if !UE_BUILD_SHIPPING

bool UTNWKStorySubsystem::DebugSetBeat(FName Mission, EStoryBeatPhase Phase, FString& OutError)
{
	if (!State.IsValid())
	{
		OutError = TEXT("story state is unavailable; see the log for content errors");
		return false;
	}
	return State->DebugSetBeat(Mission, Phase, DebugProfile, DebugChoiceOverrides, OutError);
}

bool UTNWKStorySubsystem::DebugParseChoice(FName Flag, const FString& Text, FStoryCoreValue& OutValue, FString& OutError) const
{
	const FStoryFlagDef* Def = Content.IsValid() ? Content->FindFlag(Flag) : nullptr;
	if (!Def || Def->Kind != EStoryFlagKind::Choice)
	{
		OutError = FString::Printf(TEXT("'%s' is not a player choice; outcomes come from play, so pick the profile that reaches them"), *Flag.ToString());
		return false;
	}
	if (Def->bMulti)
	{
		TArray<FString> Items;
		Text.ParseIntoArray(Items, TEXT(","), true);
		OutValue = FStoryCoreValue::MakeList(Items);
	}
	else if (Text == TEXT("true") || Text == TEXT("false"))
	{
		OutValue = FStoryCoreValue::MakeBool(Text == TEXT("true"));
	}
	else if (Text.IsNumeric())
	{
		OutValue = FStoryCoreValue::MakeNumber(FCString::Atod(*Text));
	}
	else
	{
		OutValue = FStoryCoreValue::MakeString(Text);
	}
	if (!Def->bMulti && !Def->Options.ContainsByPredicate([&OutValue](const FStoryCoreValue& O) { return O.StrictEquals(OutValue); }))
	{
		TArray<FString> Options;
		for (const FStoryCoreValue& O : Def->Options) { Options.Add(O.ToJsString()); }
		OutError = FString::Printf(TEXT("'%s' is not an option for '%s' (%s)"), *Text, *Flag.ToString(), *FString::Join(Options, TEXT(", ")));
		return false;
	}
	return true;
}

FString UTNWKStorySubsystem::DebugDump() const
{
	if (!State.IsValid())
	{
		return FString::Printf(TEXT("Story state unavailable:\n%s"), *FString::Join(LoadErrors, TEXT("\n")));
	}
	const FStoryWorld& W = State->World();
	TArray<FString> Lines;
	Lines.Add(FString::Printf(TEXT("Beat %s (ordinal %d), %s, chapter %s, season %s, protagonist %s, free roam %s, profile %s"),
		*State->CurrentBeat().ToString(), State->CurrentBeat().Ordinal, *FStoryDay::Format(W.Date()), *W.Chapter().ToString(),
		*W.Season().ToString(), *W.Protagonist().ToString(), StoryCoreNames::FreeRoamName(W.State().FreeRoam), *DebugProfile));
	for (const TPair<FName, FStoryCoreValue>& F : W.Facts())
	{
		Lines.Add(FString::Printf(TEXT("fact %s = %s"), *F.Key.ToString(), *F.Value.ToJsString()));
	}
	for (const TPair<FName, FStoryCoreValue>& F : W.State().Flags)
	{
		Lines.Add(FString::Printf(TEXT("outcome %s = %s"), *F.Key.ToString(), *F.Value.ToJsString()));
	}
	for (const FStoryObjectDef& O : Content->Objects)
	{
		const FStoryVariantDef* V = W.Resolve(O.Id);
		Lines.Add(FString::Printf(TEXT("object %s = %s (%s)"), *O.Id.ToString(), V ? *V->Id.ToString() : TEXT("none"), V ? *V->Asset : TEXT("")));
	}
	Lines.Add(FString::Printf(TEXT("journal %d events, pending acknowledgements %d"), W.Journal().Num(), W.PendingAcks().Num()));
	return FString::Join(Lines, TEXT("\n"));
}

void UTNWKStorySubsystem::DebugOpenBeatPicker()
{
	if (!FSlateApplication::IsInitialized() || !State.IsValid())
	{
		UE_LOG(LogTNWKStory, Warning, TEXT("The beat picker needs Slate and loaded story content."));
		return;
	}
	const TSharedRef<SWindow> Window = SNew(SWindow)
		.Title(FText::FromString(TEXT("Story beat picker (development only)")))
		.ClientSize(FVector2D(520.0, 760.0))
		.SupportsMaximize(false)
		[
			SNew(SStoryBeatPicker).Subsystem(this)
		];
	FSlateApplication::Get().AddWindow(Window);
}

// ---- console commands (Development and Test only) ----

namespace StorySubsystemConsole
{
	static UTNWKStorySubsystem* Find(UWorld* World)
	{
		UTNWKStorySubsystem* Story = World ? UTNWKStorySubsystem::Get(World) : nullptr;
		if (!Story)
		{
			UE_LOG(LogTNWKStory, Warning, TEXT("No game instance with a story subsystem is running."));
		}
		return Story;
	}

	static void Beat(const TArray<FString>& Args, UWorld* World)
	{
		UTNWKStorySubsystem* Story = Find(World);
		if (!Story)
		{
			return;
		}
		if (Args.Num() == 0)
		{
			UE_LOG(LogTNWKStory, Display, TEXT("Usage: tnwk.Story.Beat NewGame | <Mission> [Running|After] [profile]. Current: %s"),
				Story->IsReady() ? *Story->GetStoryState()->CurrentBeat().ToString() : TEXT("unavailable"));
			return;
		}
		EStoryBeatPhase Phase = EStoryBeatPhase::After;
		FName Mission;
		if (Args[0].Equals(TEXT("NewGame"), ESearchCase::IgnoreCase))
		{
			Phase = EStoryBeatPhase::NewGame;
		}
		else
		{
			Mission = FName(*Args[0].ToUpper());
			if (Args.Num() > 1 && Args[1].Equals(TEXT("Running"), ESearchCase::IgnoreCase)) { Phase = EStoryBeatPhase::Running; }
		}
		if (Args.Num() > 2)
		{
			Story->DebugProfile = Args[2].ToLower();
		}
		FString Error;
		if (Story->DebugSetBeat(Mission, Phase, Error))
		{
			UE_LOG(LogTNWKStory, Display, TEXT("Beat is now %s (%s profile)"), *Story->GetStoryState()->CurrentBeat().ToString(), *Story->DebugProfile);
		}
		else
		{
			UE_LOG(LogTNWKStory, Warning, TEXT("Beat refused: %s"), *Error);
		}
	}

	static void Profile(const TArray<FString>& Args, UWorld* World)
	{
		UTNWKStorySubsystem* Story = Find(World);
		if (!Story)
		{
			return;
		}
		if (Args.Num() == 1)
		{
			const FString Name = Args[0].ToLower();
			if (Name == TEXT("generous") || Name == TEXT("middling") || Name == TEXT("careless"))
			{
				Story->DebugProfile = Name;
			}
			else
			{
				UE_LOG(LogTNWKStory, Warning, TEXT("Profiles: generous, middling, careless"));
			}
		}
		UE_LOG(LogTNWKStory, Display, TEXT("Profile: %s. tnwk.Story.Beat replays it to a beat."), *Story->DebugProfile);
	}

	static void Outcome(const TArray<FString>& Args, UWorld* World)
	{
		UTNWKStorySubsystem* Story = Find(World);
		if (!Story || !Story->IsReady())
		{
			return;
		}
		if (Args.Num() == 0)
		{
			UE_LOG(LogTNWKStory, Display, TEXT("Usage: tnwk.Story.Outcome <flag> [choice value | clear]"));
			return;
		}
		const FName Flag(*Args[0].ToLower());
		if (Args.Num() == 1)
		{
			const TOptional<FStoryCoreValue> V = Story->GetStoryState()->Outcome(Flag);
			UE_LOG(LogTNWKStory, Display, TEXT("%s = %s"), *Flag.ToString(), V.IsSet() ? *V->ToJsString() : TEXT("(not recorded)"));
			return;
		}
		if (Args[1].Equals(TEXT("clear"), ESearchCase::IgnoreCase))
		{
			Story->DebugChoiceOverrides.Remove(Flag);
		}
		else
		{
			FStoryCoreValue Value;
			FString Error;
			if (!Story->DebugParseChoice(Flag, Args[1], Value, Error))
			{
				UE_LOG(LogTNWKStory, Warning, TEXT("Refused: %s"), *Error);
				return;
			}
			Story->DebugChoiceOverrides.Add(Flag, Value);
		}
		// Replay to the current beat with the new override.
		const FStoryBeat Now = Story->GetStoryState()->CurrentBeat();
		FString Error;
		if (!Story->DebugSetBeat(Now.Mission, Now.Phase, Error))
		{
			UE_LOG(LogTNWKStory, Warning, TEXT("Replay refused: %s"), *Error);
		}
	}

	static void Dump(const TArray<FString>& Args, UWorld* World)
	{
		if (UTNWKStorySubsystem* Story = Find(World))
		{
			TArray<FString> Lines;
			Story->DebugDump().ParseIntoArrayLines(Lines);
			for (const FString& Line : Lines)
			{
				UE_LOG(LogTNWKStory, Display, TEXT("%s"), *Line);
			}
		}
	}

	static void Picker(const TArray<FString>& Args, UWorld* World)
	{
		if (UTNWKStorySubsystem* Story = Find(World))
		{
			Story->DebugOpenBeatPicker();
		}
	}

	static FAutoConsoleCommandWithWorldAndArgs BeatCommand(TEXT("tnwk.Story.Beat"),
		TEXT("Replay the debug profile to a beat: tnwk.Story.Beat NewGame | <Mission> [Running|After] [profile]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Beat));
	static FAutoConsoleCommandWithWorldAndArgs ProfileCommand(TEXT("tnwk.Story.Profile"),
		TEXT("Show or set the debug profile: generous, middling or careless"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Profile));
	static FAutoConsoleCommandWithWorldAndArgs OutcomeCommand(TEXT("tnwk.Story.Outcome"),
		TEXT("Show an outcome, or override a player choice and replay: tnwk.Story.Outcome <flag> [value | clear]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Outcome));
	static FAutoConsoleCommandWithWorldAndArgs DumpCommand(TEXT("tnwk.Story.Dump"),
		TEXT("Log the beat, date, facts, outcomes and every world object's variant"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Dump));
	static FAutoConsoleCommandWithWorldAndArgs PickerCommand(TEXT("tnwk.Story.Picker"),
		TEXT("Open the story beat picker window"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Picker));
}

#endif // !UE_BUILD_SHIPPING
