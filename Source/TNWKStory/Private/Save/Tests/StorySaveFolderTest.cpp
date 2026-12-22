// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-03).
// TNWK.Save.Isolation: an automated run can't read, write or see a player's saves. TNWK.Save.Rotation: which autosave the
// next one replaces.

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "Save/StoryAutosave.h"
#include "Save/StorySaveFile.h"
#include "Save/StorySaveFolder.h"
#include "Save/TNWKSaveSubsystem.h"

namespace StorySaveFolderTestPrivate
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter;

	/** Names, sizes and times in the player's folder. Nothing in it is opened. */
	TArray<FString> PlayersFolder()
	{
		TArray<FString> Out;
		IFileManager::Get().IterateDirectoryStat(*FStorySaveFolder::Player(), [&Out](const TCHAR* Name, const FFileStatData& Stat)
		{
			Out.Add(FString::Printf(TEXT("%s %lld %s"), Name, Stat.FileSize, *Stat.ModificationTime.ToIso8601()));
			return true;
		});
		Out.Sort();
		return Out;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKSaveIsolationTest, "TNWK.Save.Isolation", StorySaveFolderTestPrivate::Flags)

bool FTNWKSaveIsolationTest::RunTest(const FString& Parameters)
{
	using namespace StorySaveFolderTestPrivate;
	const TArray<FString> Before = PlayersFolder();

	// Which command lines are automated.
	for (const TCHAR* Player : { TEXT(""), TEXT("TheNamesWeKeep"), TEXT("/Game/Maps/Proof/L_ProofMercy -windowed -resx=1280"), TEXT("Project.uproject -game -log") })
	{
		TestFalse(FString::Printf(TEXT("a player: '%s'"), Player), FStorySaveFolder::LooksAutomated(Player));
	}
	for (const TCHAR* Automated : { TEXT("X.uproject -game -ExecCmds=\"t.MaxFPS 200,Automation RunTests TNWK.Game.Opening;Quit\""), TEXT("-TestExit=\"Automation Test Queue Empty\""),
		TEXT("X -unattended"), TEXT("X -AutomationSaves=shared") })
	{
		TestTrue(FString::Printf(TEXT("automated: '%s'"), Automated), FStorySaveFolder::LooksAutomated(Automated));
	}

	// This run is one, and every slot there is has its file outside the player's folder.
	TestTrue(TEXT("this run is automated"), FStorySaveFolder::IsAutomated());
	TArray<FString> Slots = { UTNWKSaveSubsystem::QuickSlot(), UTNWKSaveSubsystem::LastSafeSlot() };
	for (int32 I = 1; I <= UTNWKSaveSubsystem::ManualSlots; ++I) { Slots.Add(UTNWKSaveSubsystem::ManualSlot(I)); }
	for (int32 I = 1; I <= UTNWKSaveSubsystem::AutosaveSlots; ++I) { Slots.Add(UTNWKSaveSubsystem::AutosaveSlot(I)); }
	const FString Players = FPaths::ConvertRelativePathToFull(FStorySaveFolder::Player());
	for (const FString& Slot : Slots)
	{
		for (const bool bBackup : { false, true })
		{
			const FString Path = UTNWKSaveSubsystem::GetSlotPath(Slot, bBackup);
			TestFalse(FString::Printf(TEXT("%s is not a player's file"), *Path), FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(Path), Players));
			TestTrue(FString::Printf(TEXT("%s may be used"), *Path), FStorySaveFolder::MayUse(Path));
			TestFalse(FString::Printf(TEXT("%s of a player is refused"), *Slot), FStorySaveFolder::MayUse(FPaths::Combine(FStorySaveFolder::Player(), FPaths::GetCleanFilename(Path))));
		}
	}

	// Asked for by its full path, the player's folder is still refused. The name is no slot's, in case this ever fails.
	const FString Probe = FPaths::Combine(FStorySaveFolder::Player(), TEXT("isolation_probe.tnwksave"));
	FString Text;
	FString Error;
	bool bFromBackup = false;
	TestFalse(TEXT("no writing there"), FStorySaveFile::Write(Probe, TEXT("probe"), Error));
	TestFalse(TEXT("said why"), Error.IsEmpty());
	TestFalse(TEXT("nothing was written"), IFileManager::Get().FileExists(*Probe) || IFileManager::Get().FileExists(*(Probe + TEXT(".tmp"))));
	TestFalse(TEXT("no reading there"), FStorySaveFile::Read(Probe, Text, bFromBackup));
	for (const FString& Slot : Slots)
	{
		const FString Theirs = FPaths::Combine(FStorySaveFolder::Player(), Slot + TEXT(".tnwksave"));
		TestFalse(FString::Printf(TEXT("a player's %s can't be seen"), *Slot), FStorySaveFile::Exists(Theirs));
		TestTrue(TEXT("nor its time"), FStorySaveFile::SavedAt(Theirs) == FDateTime::MinValue());
	}
	TestFalse(TEXT("nor by a roundabout path"), FStorySaveFolder::MayUse(FPaths::Combine(FStorySaveFolder::Get(), TEXT("../../SaveGames/auto_1.tnwksave"))));

	TestEqual(TEXT("the player's folder is exactly as it was"), FString::Join(PlayersFolder(), TEXT("; ")), FString::Join(Before, TEXT("; ")));
	return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKSaveRotationTest, "TNWK.Save.Rotation", StorySaveFolderTestPrivate::Flags)

bool FTNWKSaveRotationTest::RunTest(const FString& Parameters)
{
	const FDateTime None = FDateTime::MinValue();
	const FDateTime Day(2026, 12, 22);
	const auto At = [Day](int32 Minutes) { return Day + FTimespan::FromMinutes(Minutes); };
	const auto Save = [](FStoryAutosaveRotation& Turn, const FDateTime& When)
	{
		const int32 Slot = Turn.Next();
		Turn.NoteStarted(Slot, When);
		Turn.NoteFinished(Slot, true);
		return Slot;
	};

	// The first build's one save, auto_1: two new ones exist before it is replaced.
	FStoryAutosaveRotation Turn;
	Turn.Reset({ At(0), None, None });
	TestEqual(TEXT("beside the old save"), Save(Turn, At(1)), 1);
	TestEqual(TEXT("and again"), Save(Turn, At(2)), 2);
	TestEqual(TEXT("then the oldest"), Save(Turn, At(3)), 0);
	TestEqual(TEXT("and round"), Save(Turn, At(4)), 1);

	Turn.Reset({ None, None, None });
	TestEqual(TEXT("an empty folder starts at the first"), Turn.Next(), 0);

	// The newest is damaged: it goes first, and the one that did load is kept.
	Turn.Reset({ At(5), At(9), At(7) });
	Turn.NoteDamaged(1);
	Turn.NoteLoaded(2, At(7));
	TestEqual(TEXT("the damaged one is replaced"), Turn.Next(), 1);
	// Only one is good, and it is the oldest: it is never the next, whatever happens to the others.
	Turn.Reset({ At(5), At(9), At(7) });
	Turn.NoteDamaged(1);
	Turn.NoteDamaged(2);
	Turn.NoteLoaded(0, At(5));
	for (int32 I = 0; I < 4; ++I)
	{
		const int32 Slot = Turn.Next();
		TestTrue(TEXT("the one good save is left alone"), Slot != 0);
		Turn.NoteStarted(Slot, At(20 + I));
		Turn.NoteFinished(Slot, false); // The disk is full, say.
	}
	// Two writes in flight never land on each other or on the good one.
	Turn.Reset({ At(1), At(2), At(3) });
	const int32 First = Turn.Next();
	Turn.NoteStarted(First, At(10));
	const int32 Second = Turn.Next();
	TestTrue(TEXT("three different files"), First == 0 && Second == 1);
	Turn.NoteLoaded(INDEX_NONE, At(12));
	TestEqual(TEXT("a save outside the rotation changes nothing"), Turn.Next(), 1);
	return !HasAnyErrors();
}

#endif // WITH_DEV_AUTOMATION_TESTS
