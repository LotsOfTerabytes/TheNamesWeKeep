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
	/**
	 * An object's fields in insertion order, keyed by FString. Since UE 5.8 FJsonObject::Values is keyed by
	 * UE::FSharedString, which does not convert to FString; going through here keeps callers free of either type.
	 */
	static TArray<TPair<FString, TSharedPtr<FJsonValue>>> Pairs(const TSharedPtr<FJsonObject>& Object);

	/** save.js:canonical: JSON.stringify with object keys sorted (ordinal), no whitespace. */
	static FString Canonical(const TSharedPtr<FJsonValue>& Value);
	static FString Canonical(const TSharedPtr<FJsonObject>& Object);

	/** JSON.stringify(value, null, 2): two-space indentation, keys in insertion order, a file's layout. */
	static FString Pretty(const TSharedPtr<FJsonValue>& Value);

	/** JS String(number): shortest round-trip digits in ECMAScript layout ("412.5", "1e+21", "null" for NaN). */
	static FString JsNumber(double Value);

	/** JSON.stringify of one string, quotes included. */
	static FString QuoteString(const FString& In);

	static TSharedPtr<FJsonValue> ValueToJson(const FStoryCoreValue& Value);
	static bool JsonToValue(const TSharedPtr<FJsonValue>& Json, FStoryCoreValue& Out);

	/** One journal event as world.js writes it: { seq, type, v, date, data }. */
	static TSharedPtr<FJsonObject> EventToJson(const FStoryEvent& Event);

	/** Reads one event; unknown types become Unknown events (the projection warns and skips them). */
	static bool EventFromJson(const TSharedPtr<FJsonObject>& Json, FStoryEvent& Out, FString& OutError);

	/** save.js:applyAliases on data.mission, data.source and data.flag, with Node's warnings. */
	static void ApplyAliases(TArray<FStoryEvent>& Events, const TMap<FName, FName>& MissionAliases, const TMap<FName, FName>& FlagAliases, TArray<FString>& OutWarnings);

	/**
	 * Reads a save file's journal for projection only: renumbers seq from 1 and applies aliases. The parity test
	 * uses it; full loading (checksum, migrations, upcasters, physical) is FStorySaveCodec::Load.
	 */
	static bool JournalFromSaveText(const FString& SaveText, const TMap<FName, FName>& MissionAliases, const TMap<FName, FName>& FlagAliases,
		TArray<FStoryEvent>& OutEvents, TArray<FString>& OutWarnings, FString& OutError);
};
