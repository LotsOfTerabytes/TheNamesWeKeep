// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-03).
// FStorySaveFile: one save on disk and its backup. A write goes to <file>.tmp and is flushed to the drive, the old
// save becomes <file>.bak, then the new one is renamed into place. Killed at any point, either the save or its
// backup is whole, and Read finds it. Any thread; callers keep writes to one path in order.
// An automated run is refused a player's saves here, whatever path it asks for (FStorySaveFolder).

#pragma once

#include "CoreMinimal.h"
#include "Misc/DateTime.h"

struct TNWKSTORY_API FStorySaveFile
{
	static FString BackupPath(const FString& Path) { return Path + TEXT(".bak"); }

	/** Writes UTF-8 without a byte-order mark. On failure the previous save is still there. */
	static bool Write(const FString& Path, const FString& Text, FString& OutError);

	/**
	 * Reads a save. If the file itself is missing but its backup is there (a write was cut off between the two
	 * renames), reads the backup and says so. Does not judge the contents.
	 */
	static bool Read(const FString& Path, FString& OutText, bool& bOutFromBackup);

	/** The save or its backup is on disk. */
	static bool Exists(const FString& Path);

	/**
	 * When this one save was made, UTC, or FDateTime::MinValue() if it is not there. Its own savedAt, from the first few
	 * hundred bytes, because file times here are whole seconds and two saves can be closer than that; the file's time if
	 * it can't be read. Not checked: a damaged file may say anything, and is refused when it is loaded.
	 */
	static FDateTime SavedAt(const FString& Path);
};
