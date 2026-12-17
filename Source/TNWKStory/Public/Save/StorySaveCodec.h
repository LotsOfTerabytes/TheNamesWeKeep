// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-03, save format 1, D-WS-06).
// FStorySaveCodec: the port of world-state/src/save.js. A save is the journal plus a physical snapshot,
// versioned and checksummed (sha256 of the canonical JSON of every other field). Loading never trusts anything
// derived: the summary is ignored, facts, bands, layers and variants are recomputed from the journal.

#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "Save/StorySaveTypes.h"
#include "Templates/Function.h"
#include "WorldState/StoryJournal.h"

class FStoryContent;
class FStoryWorld;

enum class EStorySaveError : uint8
{
	None,
	Unreadable, // not JSON
	Format,     // not a save for this game, or no version
	Checksum,   // damaged
	Newer,      // made by a newer build (format or event version)
	Migration,  // no migration step from this format
	Schema      // structurally invalid (no journal)
};

/** One shipped migration: upgrades the whole file by one format version (save.js MIGRATIONS). */
struct TNWKSTORY_API FStorySaveMigration
{
	int32 From = 0;
	int32 To = 0;
	TFunction<void(const TSharedRef<FJsonObject>& Save)> Run;
};

/** One event type's data upgrade (save.js UPCASTERS). */
struct TNWKSTORY_API FStoryEventUpcaster
{
	FString Type;
	int32 From = 0;
	int32 To = 0;
	TFunction<void(const TSharedRef<FJsonObject>& Data)> Run;
};

struct TNWKSTORY_API FStorySaveWriteOptions
{
	/** Build label; Node writes "reference". */
	FString Build = TEXT("reference");
	/** ISO 8601 UTC, for example 2026-12-09T12:00:00.000Z. Empty means now. Informational only. */
	FString SavedAt;
	/** Real seconds played, for the load menu; negative leaves it out. */
	int32 PlaySeconds = -1;
	/** Fields an earlier load could not read, carried forward (save.js `ext`). Omitted when empty. */
	TSharedPtr<FJsonObject> Ext;
};

struct TNWKSTORY_API FStorySaveLoadOptions
{
	int32 CurrentVersion = 1;
	TArray<FStorySaveMigration> Migrations;
	TArray<FStoryEventUpcaster> Upcasters;
	bool bAllowChecksumMismatch = false;
};

struct TNWKSTORY_API FStorySaveLoadResult
{
	bool bOk = false;
	EStorySaveError Error = EStorySaveError::None;
	/** Plain words for the player (Node's messages). */
	FString Message;

	/** The projected world, built from the journal and the current content. */
	TSharedPtr<FStoryWorld> World;
	FStorySavePhysical Physical;
	TSharedRef<FJsonObject> Ext = MakeShared<FJsonObject>();
	FString ContentVersion;
	int32 PlaySeconds = -1;
	TArray<FString> Warnings;
};

class TNWKSTORY_API FStorySaveCodec
{
public:
	static constexpr int32 CurrentVersion = 1;
	static const TCHAR* Format() { return TEXT("tnwk.save"); }

	/** save.js:makeSave, as UTF-8-ready JSON text with two-space indentation and a trailing newline. */
	static FString Write(const FStoryWorld& World, const FStorySavePhysical& Physical, const FStorySaveWriteOptions& Options);

	/** The same save as a JSON object, checksum included. */
	static TSharedRef<FJsonObject> Build(const FStoryWorld& World, const FStorySavePhysical& Physical, const FStorySaveWriteOptions& Options);

	/** save.js:loadSave. */
	static FStorySaveLoadResult Load(const TSharedRef<const FStoryContent>& Content, const FString& Text,
		const FStorySaveLoadOptions& Options = FStorySaveLoadOptions());

	/** save.js:checksumOf: "sha256:" + hex of the canonical JSON of every field except `checksum`. */
	static FString ChecksumOf(const FJsonObject& Save);

	/** Recomputes and sets `checksum` (tests and tools reseal edited saves with this). */
	static void Reseal(const TSharedRef<FJsonObject>& Save);

	/** A save object back to file text. */
	static FString ToText(const TSharedRef<FJsonObject>& Save);
};
