// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-03).
// TNWK.Save.Autosave, TNWK.Save.File, TNWK.Save.Snapshot and TNWK.Save.WorldSources: when an autosave may happen,
// how a file survives an interrupted write, what a worker may write while play goes on, and the clock, weather and
// surface records as their owners come and go.

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Save/StoryAutosave.h"
#include "Save/StorySaveFile.h"
#include "Save/StorySaveService.h"
#include "Save/StoryWorldSources.h"
#include "Tasks/Task.h"
#include "WorldState/StoryContent.h"
#include "WorldState/StoryContentLoader.h"
#include "WorldState/StoryJournalState.h"
#include "WorldState/StoryWorld.h"

namespace StoryAutosaveTestPrivate
{
	constexpr EAutomationTestFlags AutosaveTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

	class FTestBlocker final : public ISaveBlocker
	{
	public:
		bool bBlocked = false;
		virtual FString GetSaveBlockerName() const override { return TEXT("combat"); }
		virtual bool IsSaveBlocked() const override { return bBlocked; }
	};

	/** One object answering for the clock and the ground, as the Atmosphere Director's adapter may. */
	class FTestSky final : public IStoryClockSource, public IStorySurfaceSource
	{
	public:
		FStoryClockRecord Clock;
		FStorySurfaceRecord Surface;
		int32 Restores = 0;

		virtual void CaptureForSave(FStoryClockRecord& Out) const override { Out = Clock; }
		virtual void RestoreFromSave(const FStoryClockRecord& Record) override { Clock = Record; ++Restores; }
		virtual void CaptureForSave(FStorySurfaceRecord& Out) const override { Out = Surface; }
		virtual void RestoreFromSave(const FStorySurfaceRecord& Record) override { Surface = Record; ++Restores; }
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKAutosaveGateTest, "TNWK.Save.Autosave", StoryAutosaveTestPrivate::AutosaveTestFlags)

bool FTNWKAutosaveGateTest::RunTest(const FString& Parameters)
{
	using namespace StoryAutosaveTestPrivate;
	FStoryAutosaveGate Gate(60.0);
	FTestBlocker Combat;
	Gate.AddBlocker(&Combat);
	TestFalse(TEXT("nothing asked, nothing saved"), Gate.TryTake(0.0));

	Combat.bBlocked = true;
	Gate.Request(EStoryAutosaveReason::Checkpoint);
	TestFalse(TEXT("not in a fight"), Gate.TryTake(1.0));
	TestTrue(TEXT("still waiting"), Gate.IsWaiting());
	Combat.bBlocked = false;
	TestTrue(TEXT("once it is over"), Gate.TryTake(2.0));
	Gate.NoteSaved(2.0);
	TestFalse(TEXT("only once"), Gate.TryTake(3.0));

	Gate.Request(EStoryAutosaveReason::SafePoint);
	TestFalse(TEXT("too soon after the last"), Gate.TryTake(30.0));
	TestTrue(TEXT("a minute later"), Gate.TryTake(62.0));
	Gate.NoteSaved(62.0);

	Gate.Request(EStoryAutosaveReason::Sleep);
	Gate.Request(EStoryAutosaveReason::MissionComplete);
	Combat.bBlocked = true;
	TestFalse(TEXT("a finished mission still waits for safety"), Gate.TryTake(63.0));
	Combat.bBlocked = false;
	TestTrue(TEXT("but not for the minute"), Gate.TryTake(64.0));
	TestFalse(TEXT("two requests, one save"), Gate.IsWaiting());

	Gate.Request(EStoryAutosaveReason::ChapterCard);
	Gate.Cancel();
	TestFalse(TEXT("a load cancels it"), Gate.TryTake(1000.0));
	Gate.RemoveBlocker(&Combat);
	Combat.bBlocked = true;
	TestTrue(TEXT("an unregistered blocker is not asked"), Gate.FindActiveBlocker() == nullptr);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKSaveFileTest, "TNWK.Save.File", StoryAutosaveTestPrivate::AutosaveTestFlags)

bool FTNWKSaveFileTest::RunTest(const FString& Parameters)
{
	const FString Dir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Automation"), TEXT("StorySaveFile"));
	const FString Path = FPaths::Combine(Dir, TEXT("test.tnwksave"));
	IFileManager& Files = IFileManager::Get();
	Files.DeleteDirectory(*Dir, false, true);

	FString Text;
	FString Error;
	bool bFromBackup = false;
	TestFalse(TEXT("nothing there yet"), FStorySaveFile::Exists(Path) || FStorySaveFile::Read(Path, Text, bFromBackup));
	TestTrue(TEXT("first write"), FStorySaveFile::Write(Path, TEXT("one \u2014 \u00e9"), Error));
	TestTrue(TEXT("reads back, accents and all"), FStorySaveFile::Read(Path, Text, bFromBackup) && Text == TEXT("one \u2014 \u00e9") && !bFromBackup);
	TestTrue(TEXT("second write"), FStorySaveFile::Write(Path, TEXT("two"), Error));
	TestTrue(TEXT("the old save is the backup"), FFileHelper::LoadFileToString(Text, *FStorySaveFile::BackupPath(Path)) && Text == TEXT("one \u2014 \u00e9"));
	TestFalse(TEXT("no temporary left"), Files.FileExists(*(Path + TEXT(".tmp"))));

	// Killed while writing the new file: the save is untouched.
	FFileHelper::SaveStringToFile(TEXT("thr"), *(Path + TEXT(".tmp")));
	TestTrue(TEXT("a cut-off write changes nothing"), FStorySaveFile::Read(Path, Text, bFromBackup) && Text == TEXT("two") && !bFromBackup);

	// Killed between the two renames: the save has become the backup and nothing has taken its place.
	Files.Move(*FStorySaveFile::BackupPath(Path), *Path, true, true);
	TestTrue(TEXT("still on disk"), FStorySaveFile::Exists(Path));
	TestTrue(TEXT("the backup is found"), FStorySaveFile::Read(Path, Text, bFromBackup) && Text == TEXT("two") && bFromBackup);
	TestTrue(TEXT("and the next write recovers"), FStorySaveFile::Write(Path, TEXT("three"), Error)
		&& FStorySaveFile::Read(Path, Text, bFromBackup) && Text == TEXT("three") && !bFromBackup);

	// Which of two saves is newer comes from the saves themselves: file times are whole seconds.
	const auto Save = [](const TCHAR* When) { return FString::Printf(TEXT("{\n  \"format\": \"x\",\n  \"build\": \"reference\",\n  \"savedAt\": \"%s\",\n  \"summary\": {}\n}\n"), When); };
	FStorySaveFile::Write(Path, Save(TEXT("2026-12-22T14:26:26.221Z")), Error);
	const FDateTime First = FStorySaveFile::SavedAt(Path);
	FStorySaveFile::Write(Path, Save(TEXT("2026-12-22T14:26:26.231Z")), Error);
	TestTrue(TEXT("ten milliseconds apart"), FStorySaveFile::SavedAt(Path) - First == FTimespan::FromMilliseconds(10));
	TestTrue(TEXT("the backup keeps its own"), FStorySaveFile::SavedAt(FStorySaveFile::BackupPath(Path)) == First);
	FFileHelper::SaveStringToFile(TEXT("{ \"savedAt\": \"20"), *Path);
	TestTrue(TEXT("a cut-off file has the time it was written"), FDateTime::UtcNow() - FStorySaveFile::SavedAt(Path) < FTimespan::FromMinutes(1));
	TestTrue(TEXT("no file, no time"), FStorySaveFile::SavedAt(Path + TEXT(".gone")) == FDateTime::MinValue());

	Files.DeleteDirectory(*Dir, false, true);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKSaveSnapshotTest, "TNWK.Save.Snapshot", StoryAutosaveTestPrivate::AutosaveTestFlags)

bool FTNWKSaveSnapshotTest::RunTest(const FString& Parameters)
{
	const TSharedRef<FStoryContent> Content = MakeShared<FStoryContent>();
	TArray<FString> Errors;
	if (!TestTrue(TEXT("content loads"), FStoryContentLoader::LoadFromDirectory(FStoryContentLoader::DefaultDataDir(), *Content, Errors)))
	{
		return false;
	}
	FStoryJournalState State(Content);
	State.Mutate([](FStoryWorld& World) { World.StartMission(FName(TEXT("P01"))); });
	FStorySaveService Service;
	FStorySaveWriteOptions Options;
	Options.SavedAt = TEXT("2026-12-21T00:00:00.000Z");
	const FString Direct = Service.Save(State, Options);
	const FStorySaveSnapshot Snapshot = Service.Snapshot(State, Options);

	// Play goes on while the worker writes; the save is of the moment it was asked for.
	UE::Tasks::TTask<FString> Writing = UE::Tasks::Launch(TEXT("TNWKSaveSnapshotTest"), [&Snapshot]() { return Snapshot.ToText(); });
	State.Mutate([](FStoryWorld& World) { World.EnterZone(FName(TEXT("mercy"))); });
	TestTrue(TEXT("a worker writes the same bytes"), Writing.GetResult().Equals(Direct, ESearchCase::CaseSensitive));
	TestFalse(TEXT("later events are not in it"), Service.Save(State, Options).Equals(Direct, ESearchCase::CaseSensitive));
	const FStorySaveLoadResult Back = Service.Load(State, Snapshot.ToText());
	TestTrue(FString::Printf(TEXT("and it loads: %s"), *Back.Message), Back.bOk);
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKSaveWorldSourcesTest, "TNWK.Save.WorldSources", StoryAutosaveTestPrivate::AutosaveTestFlags)

bool FTNWKSaveWorldSourcesTest::RunTest(const FString& Parameters)
{
	using namespace StoryAutosaveTestPrivate;
	auto MinuteIn = [](const FStorySavePhysical& Physical)
	{
		FStoryClockRecord Record;
		const TSharedPtr<FJsonObject> Entity = Physical.Entities.ReadEntity(FStoryClockRecord::Key());
		return Entity.IsValid() && FStoryClockRecord::FromJson(*Entity, Record) ? Record.Minute : -1;
	};

	FTestSky Sky;
	Sky.Clock.Minute = 18 * 60 + 40;
	Sky.Surface.Wetness = 0.7;
	FStoryWorldSources Sources;
	FStorySavePhysical Empty;
	Sources.SaveTo(Empty);
	TestEqual(TEXT("nobody has answered: no records"), Empty.Entities.Num(), 0);

	Sources.SetClockSource(&Sky);
	Sources.SetSurfaceSource(&Sky);
	TestEqual(TEXT("a first source is not given anything"), Sky.Restores, 0);
	FStorySavePhysical Saved;
	Sources.SaveTo(Saved);
	TestEqual(TEXT("the clock to the minute"), MinuteIn(Saved), 18 * 60 + 40);
	TestEqual(TEXT("no weather source, no weather"), Saved.Entities.Num(), 2);

	// Loaded before the map's own sky exists: held, saved unchanged, and handed over once.
	FStoryWorldSources Later;
	Later.LoadFrom(Saved);
	FStorySavePhysical Between;
	Later.SaveTo(Between);
	TestEqual(TEXT("a save in between keeps the loaded clock"), MinuteIn(Between), 18 * 60 + 40);
	FTestSky NewSky;
	Later.SetClockSource(&NewSky);
	Later.SetSurfaceSource(&NewSky);
	TestTrue(TEXT("the late sky gets both records"), NewSky.Restores == 2 && NewSky.Clock.Minute == 18 * 60 + 40 && NewSky.Surface.Wetness == 0.7);

	// The map goes away with its sky; the hour it left at is what a save holds, not the loaded one.
	NewSky.Clock.Minute = 22 * 60;
	Later.SetClockSource(nullptr);
	NewSky.Clock.Minute = 0;
	FStorySavePhysical Travelling;
	Later.SaveTo(Travelling);
	TestEqual(TEXT("the last answer is kept"), MinuteIn(Travelling), 22 * 60);
	FTestSky Third;
	Later.SetClockSource(&Third);
	TestEqual(TEXT("a new map's sky keeps its own hour"), Third.Restores, 0);

	// Loading with a source bound restores it at once; a new game forgets.
	Later.LoadFrom(Saved);
	TestTrue(TEXT("restored in place"), Third.Restores == 1 && Third.Clock.Minute == 18 * 60 + 40);
	Later.SetClockSource(nullptr);
	Later.Reset();
	TestFalse(TEXT("a new game holds nothing"), Later.GetClock().IsSet());
	return !HasAnyErrors();
}

#endif // WITH_DEV_AUTOMATION_TESTS
