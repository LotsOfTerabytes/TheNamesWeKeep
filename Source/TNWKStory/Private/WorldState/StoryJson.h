// The Names We Keep: unofficial fan concept. World-state core (US-NAR-02).
// JSON bridge for journal events and the canonical writer of save.js:canonical. Private to TNWKStory:
// US-NAR-03's save system builds on it (and may move it to Public when saves land).

#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "WorldState/StoryCoreTypes.h"
#include "WorldState/StoryJournal.h"

struct FStoryJson
{
	/** save.js:canonical: JSON.stringify with object keys sorted (ordinal), no whitespace. */
	static FString Canonical(const TSharedPtr<FJsonValue>& Value);
	static FString Canonical(const TSharedPtr<FJsonObject>& Object);

	/** JSON.stringify of one string, quotes included. */
	static FString QuoteString(const FString& In);

	static TSharedPtr<FJsonValue> ValueToJson(const FStoryCoreValue& Value);
	static bool JsonToValue(const TSharedPtr<FJsonValue>& Json, FStoryCoreValue& Out);

	/** One journal event as world.js writes it: { seq, type, v, date, data }. */
	static TSharedPtr<FJsonObject> EventToJson(const FStoryEvent& Event);

	/** Reads one event; unknown types become Unknown events (the projection warns and skips them). */
	static bool EventFromJson(const TSharedPtr<FJsonObject>& Json, FStoryEvent& Out, FString& OutError);

	/**
	 * Reads a save file's journal for projection: renumbers seq from 1 and applies mission and flag aliases
	 * (save.js:loadSave and applyAliases). Checksums, migrations and the physical snapshot are US-NAR-03's.
	 */
	static bool JournalFromSaveText(const FString& SaveText, const TMap<FName, FName>& MissionAliases, const TMap<FName, FName>& FlagAliases,
		TArray<FStoryEvent>& OutEvents, TArray<FString>& OutWarnings, FString& OutError);
};
