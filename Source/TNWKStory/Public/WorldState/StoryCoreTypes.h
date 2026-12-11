// The Names We Keep: unofficial fan concept. World-state core (US-NAR-02).
// Shared plain types for the C++ port of world-state/src. Depends on Core only.
// Names avoid US-NAR-01's interface types (FStoryValue, FStoryDate, EStoryBand, FStoryBeat, FStoryView),
// which wrap these behind IStoryState.

#pragma once

#include "CoreMinimal.h"

/** A fact or flag value: rules.js treats these as JS values compared with ===. */
enum class EStoryCoreValueType : uint8
{
	None,    // undefined: no value
	Bool,
	Number,
	String,
	List     // multi choices such as c5_02.cargo; elements are strings
};

/**
 * Tagged value matching the JSON values world-state uses for facts, flags and freeze results.
 * Equality is JS strict equality: same type and same value; strings compare case-sensitively;
 * two lists are never equal (=== on arrays compares identity).
 */
struct TNWKSTORY_API FStoryCoreValue
{
	EStoryCoreValueType Type = EStoryCoreValueType::None;
	bool bBool = false;
	double Number = 0.0;
	FString String;
	TArray<FString> List;

	static FStoryCoreValue MakeBool(bool bIn);
	static FStoryCoreValue MakeNumber(double In);
	static FStoryCoreValue MakeString(const FString& In);
	static FStoryCoreValue MakeList(const TArray<FString>& In);

	bool IsSet() const { return Type != EStoryCoreValueType::None; }
	bool IsList() const { return Type == EStoryCoreValueType::List; }

	/** JS `a === b`. */
	bool StrictEquals(const FStoryCoreValue& Other) const;

	/** JS `Array.isArray(v) ? v.includes(x) : v === x`, as rules.js:evalCond uses for flag `eq`. */
	bool EqualsOrContains(const FStoryCoreValue& Needle) const;

	/** JS `String(v)`: "true", "3", "a,b". Used by freeze points' flag tables (rules.js:evalFreeze). */
	FString ToJsString() const;
};

enum class EStoryMissionStatus : uint8
{
	Locked,
	Available,
	Active,
	Complete,
	Expired
};

enum class EStoryCoreBand : uint8
{
	Low,
	Mid,
	High
};

enum class EStoryFreeRoam : uint8
{
	Open,
	Mercy,
	Closed
};

namespace StoryCoreNames
{
	TNWKSTORY_API const TCHAR* MissionStatusName(EStoryMissionStatus Status);
	TNWKSTORY_API bool ParseMissionStatus(const FString& In, EStoryMissionStatus& Out);
	TNWKSTORY_API const TCHAR* BandName(EStoryCoreBand Band);
	TNWKSTORY_API bool ParseBand(const FString& In, EStoryCoreBand& Out);
	TNWKSTORY_API const TCHAR* FreeRoamName(EStoryFreeRoam FreeRoam);
	TNWKSTORY_API bool ParseFreeRoam(const FString& In, EStoryFreeRoam& Out);
}

/**
 * Story dates as whole day numbers (dates.js). Day 1 is 0001-01-01 in the proleptic Gregorian calendar,
 * so 0 means "no date" and numeric order equals Node's ISO string order for every four-digit year.
 */
struct TNWKSTORY_API FStoryDay
{
	static constexpr int32 None = 0;

	/** dates.js:NEVER, 9999-12-31. */
	static int32 Never();

	/** Parses YYYY-MM-DD. Returns None for anything dates.js:isDate would reject. */
	static int32 Parse(const FString& Iso);

	/** Formats as YYYY-MM-DD, as Node does. */
	static FString Format(int32 Day);

	static int32 FromCivil(int32 Year, int32 Month, int32 DayOfMonth);
	static void ToCivil(int32 Day, int32& OutYear, int32& OutMonth, int32& OutDayOfMonth);

	/** dates.js:month, 1 to 12. */
	static int32 Month(int32 Day);

	static int32 Later(int32 A, int32 B) { return A > B ? A : B; }
	static int32 Earlier(int32 A, int32 B) { return A < B ? A : B; }
};
