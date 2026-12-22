// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-03).
// FStorySaveFolder: which folder this process keeps its saves in. A player's saves are in <saved>/SaveGames. An
// automated run (tests, captures, builds) has a folder of its own under <saved>/AutomationSaves, and FStorySaveFile
// refuses the player's folder to it: no test can read, write or delete a save a player can use, whatever slot it names.
//
// A process is automated if its command line says so (automation commands, -TestExit, -unattended, a commandlet) or as
// soon as any automation test starts in it, and it stays automated until it ends: a test run typed into the console of
// a game being played can't leave test state in the player's slots afterwards.
//
// Each automated process starts with an empty folder and removes it when it ends, so runs side by side never meet.
// -AutomationSaves=<name> shares one instead, for tests that carry a save from one process to the next.

#pragma once

#include "CoreMinimal.h"

struct TNWKSTORY_API FStorySaveFolder
{
	/** Where saves are, for this process. No trailing slash. */
	static FString Get();

	static bool IsAutomated();

	/** <saved>/SaveGames. Packaged Windows builds may put <saved> under the user's local app data. */
	static FString Player();

	/** What the command line alone says. */
	static bool LooksAutomated(const TCHAR* CommandLine);

	/** False for a player's saves in an automated process. FStorySaveFile asks before every read, write or look. */
	static bool MayUse(const FString& Path);

	/** Listens for automation tests starting. UTNWKSaveSubsystem calls it; harmless to call again. */
	static void Watch();
};
