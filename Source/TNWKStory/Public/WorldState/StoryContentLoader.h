// The Names We Keep: unofficial fan concept. World-state core (US-NAR-02).
// Reads world-state/data/*.json into FStoryContent with FJsonSerializer. This is the harness and
// development loader; US-TLS-01's data-asset importer replaces it in game, filling the same model.
// It does not run the Node validator's campaign checks: content must pass `node world-state/tools/validate.js` first.

#pragma once

#include "CoreMinimal.h"

class FStoryContent;
struct FTNWKConditionTree;

class TNWKSTORY_API FStoryContentLoader
{
public:
	/** The eleven data files, without the .json extension, in content.js:FILES order. */
	static const TArray<FString>& FileNames();

	/** Loads and indexes every file in DataDir (normally <project>/world-state/data). */
	static bool LoadFromDirectory(const FString& DataDir, FStoryContent& Out, TArray<FString>& OutErrors);

	/** Loads and indexes from file texts keyed by file name ("world", "missions" ...). */
	static bool LoadFromStrings(const TMap<FString, FString>& FileTexts, FStoryContent& Out, TArray<FString>& OutErrors);

	/** Compiles one condition written as JSON (common.schema.json#/$defs/condition) into a flat tree. */
	static bool ParseCondition(const FString& Json, FTNWKConditionTree& Out, FString& OutError);

	/** <project>/world-state/data. */
	static FString DefaultDataDir();
};
