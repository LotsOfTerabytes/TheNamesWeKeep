// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-03, save format 1, D-WS-06).
// The physical half of a save (save.schema.json `physical`): the player object and `entities`, one JSON object
// per key matching ^[a-z0-9_.]+$. Story state is never here: it is the journal. Layers and variants are never
// saved: they are derived on load (CLAUDE.md, "Layers are derived, never saved").
//
// Other departments plug in with ISaveContributor. Reserved keys (US-NAR-03 scope):
//   world.clock    FStoryClockRecord    day count and game minute       (owner: whoever runs the clock)
//   world.weather  FStoryWeatherRecord  state, transition and seed      (US-WLD-06)
//   world.surface  FStorySurfaceRecord  Wetness and SnowAmount          (US-WLD-06)
//   horse.<name>   horse records                                        (US-HOR-01, through its entity store)
//   prop.<id>      carried or moved props
// The player's zone, position, rotation and mount go in the player object.

#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"

/**
 * `physical.entities`. The read and write calls match US-HOR-01's ITNWKHorseEntityStore, so its registry's
 * SaveTo/LoadFrom can run over this through a one-line adapter in the wiring module.
 */
class TNWKSTORY_API FStorySaveEntities
{
public:
	/** The entity, or null. Callers must not modify the returned object; write a new one instead. */
	TSharedPtr<FJsonObject> ReadEntity(const FString& EntityId) const;

	/** Adds or replaces an entity. False, and nothing written, for a key outside ^[a-z0-9_.]+$ or a derived key. */
	bool WriteEntity(const FString& EntityId, const TSharedRef<FJsonObject>& Entity);

	bool RemoveEntity(const FString& EntityId);
	bool HasEntity(const FString& EntityId) const { return Entities.Contains(EntityId); }
	int32 Num() const { return Entities.Num(); }

	/** Keys sorted, so iteration is stable across builds. */
	TArray<FString> GetKeys() const;

	/** ^[a-z0-9_.]+$ and not a derived-state prefix (layer., variant., fact., band.), which saves must never hold. */
	static bool IsValidKey(const FString& EntityId);

	/** The `entities` object. */
	TSharedRef<FJsonObject> ToJson() const;

	/** Replaces everything from an `entities` object; skips bad keys and non-object values with a warning each. */
	void FromJson(const FJsonObject& Object, TArray<FString>* OutWarnings = nullptr);

private:
	TMap<FString, TSharedRef<FJsonObject>> Entities;
};

/** `physical`: the player object and the entities. */
struct TNWKSTORY_API FStorySavePhysical
{
	/** Must hold "zone"; may hold position, rotation, mount and anything else (save.schema.json allows it). */
	TSharedRef<FJsonObject> Player = MakeShared<FJsonObject>();
	FStorySaveEntities Entities;

	FName GetPlayerZone() const;
	void SetPlayerZone(FName Zone);

	/** A deep copy, so later writes to one never show in the other. */
	FStorySavePhysical Clone() const;
};

/**
 * One department's slice of physical state. Register with UTNWKSaveSubsystem (or FStorySaveService).
 * SaveTo runs on the game thread while a save is made; LoadFrom runs after the journal is projected and before
 * streaming, so contributors can read IStoryState while restoring. Write only your own keys.
 */
class TNWKSTORY_API ISaveContributor
{
public:
	virtual ~ISaveContributor() = default;

	/** For logs and errors, for example "horses". */
	virtual FString GetSaveContributorName() const = 0;

	virtual void SaveTo(FStorySavePhysical& Physical) = 0;
	virtual void LoadFrom(const FStorySavePhysical& Physical) = 0;
};

/** world.clock: the story clock to the game minute. Each record carries "v" so its layout can change later. */
struct TNWKSTORY_API FStoryClockRecord
{
	static const TCHAR* Key() { return TEXT("world.clock"); }
	static constexpr int32 Version = 1;

	/** Whole game days since the story started (the story date itself comes from the journal). */
	int32 DayCount = 0;
	/** Minute of the game day, 0 to 1439. */
	int32 Minute = 0;

	TSharedRef<FJsonObject> ToJson() const;
	static bool FromJson(const FJsonObject& Object, FStoryClockRecord& Out);
};

/** world.weather: the weather state machine (US-WLD-06). */
struct TNWKSTORY_API FStoryWeatherRecord
{
	static const TCHAR* Key() { return TEXT("world.weather"); }
	static constexpr int32 Version = 1;

	FName State;
	/** The state being blended toward, None when steady, and how far the blend has gone (0 to 1). */
	FName TransitionTo;
	double TransitionAlpha = 0.0;
	int32 Seed = 0;

	TSharedRef<FJsonObject> ToJson() const;
	static bool FromJson(const FJsonObject& Object, FStoryWeatherRecord& Out);
};

/** world.surface: accumulation that outlives the weather (US-WLD-06's Wetness and SnowAmount, 0 to 1). */
struct TNWKSTORY_API FStorySurfaceRecord
{
	static const TCHAR* Key() { return TEXT("world.surface"); }
	static constexpr int32 Version = 1;

	double Wetness = 0.0;
	double SnowAmount = 0.0;

	TSharedRef<FJsonObject> ToJson() const;
	static bool FromJson(const FJsonObject& Object, FStorySurfaceRecord& Out);
};
