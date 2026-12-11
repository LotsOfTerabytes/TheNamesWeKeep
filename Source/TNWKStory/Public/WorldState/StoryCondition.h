// The Names We Keep: unofficial fan concept. World-state core (US-NAR-02).
// The flat condition tree US-TLS-01 names FTNWKConditionNode. A condition from
// world-state/schema/common.schema.json#/$defs/condition becomes an array of nodes with child indices;
// node 0 is the root and an empty array means "always true" (rules.js:evalCond(undefined)).
//
// Every field is a plain type a USTRUCT can mirror one to one (uint8 enums, FName, int32, double, bool,
// TArray<int32>, TArray<FString>), so the importer can fill it directly or through a reflected copy.
// Conditions are read-only tests: nothing here can set anything.

#pragma once

#include "CoreMinimal.h"
#include "WorldState/StoryCoreTypes.h"

/** The condition kinds in common.schema.json, in rules.js:evalCond's test order. */
enum class ETNWKConditionOp : uint8
{
	True,        // empty condition
	All,         // { all: [...] }
	Any,         // { any: [...] }
	Not,         // { not: {...} }       (one child)
	Knows,       // { knows, fact }      Subject = knower, Object = fact
	Fact,        // { fact, eq? }        Subject = fact
	Flag,        // { flag, eq? | in? }  Subject = flag
	Mission,     // { mission, is? | in? } Subject = mission id
	Band,        // { band, person?, is? | atLeast? } Subject = track id ("fund" allowed), Object = person
	Value,       // { value, lt?, gte? } Subject = value name
	Protagonist, // { protagonist }      Subject = amos | nell
	Date         // { date: { from?, before? } }
};

/** Which comparison a leaf carries. */
enum class ETNWKConditionTest : uint8
{
	Exists,  // no comparison key: fact known, flag set, mission complete, any band, value always passes
	Eq,      // fact or flag `eq`: Operands[0]
	In,      // flag `in`: Operands; mission `in`: StatusMask
	Is,      // mission `is`: StatusMask (one bit); band `is`: BandIndex
	AtLeast  // band `atLeast`: BandIndex
};

struct TNWKSTORY_API FTNWKConditionNode
{
	ETNWKConditionOp Op = ETNWKConditionOp::True;
	ETNWKConditionTest Test = ETNWKConditionTest::Exists;

	/** All / Any / Not: indices of child nodes in the same tree. */
	TArray<int32> Children;

	/** Fact, flag, mission, track, value name, knower or protagonist. */
	FName Subject;

	/** Knows: the fact. Band: the person (trust only). */
	FName Object;

	/** Fact/flag `eq` (one operand) or flag `in` (any number). */
	TArray<FStoryCoreValue> Operands;

	/** Mission `is`/`in`: bit (1 << EStoryMissionStatus). */
	uint8 StatusMask = 0;

	/** Band `is`/`atLeast`: EStoryCoreBand as an index. */
	uint8 BandIndex = 0;

	/** Value bounds: `lt` and `gte`. */
	bool bHasLt = false;
	bool bHasGte = false;
	double Lt = 0.0;
	double Gte = 0.0;

	/** Date bounds as FStoryDay numbers; FStoryDay::None means absent. */
	int32 DateFrom = FStoryDay::None;
	int32 DateBefore = FStoryDay::None;
};

/** One condition. Node 0 is the root; no nodes means always true. */
struct TNWKSTORY_API FTNWKConditionTree
{
	TArray<FTNWKConditionNode> Nodes;

	bool IsAlways() const { return Nodes.Num() == 0; }

	/** Appends a node and returns its index. The first node added is the root. */
	int32 Add(const FTNWKConditionNode& Node) { return Nodes.Add(Node); }

	/** Structural check: child indices in range and pointing forward, Not has one child. */
	bool IsWellFormed(FString* OutError = nullptr) const;
};
