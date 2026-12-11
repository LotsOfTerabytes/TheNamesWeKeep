#pragma once

// The narrow save interface between horses and the save system.
//
// The save schema (world-state/schema/save.schema.json) reserves `physical.entities` for
// physical state: an object keyed by `^[a-z0-9_.]+$` ids whose values are objects, never
// read by story conditions. Horses write one entity per named horse, keyed by HorseId.
//
// narrative-systems (US-NAR-03) implements this over the save it builds and loads; the
// horse registry is pushed to and pulled from it at save and load time, so the registry
// never holds a pointer into the save system. FTNWKHorseMemoryEntityStore is the
// reference implementation used by tests.

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"

class TNWKHORSES_API ITNWKHorseEntityStore
{
public:
    virtual ~ITNWKHorseEntityStore() = default;

    /** Every entity id in the snapshot, horse or not. */
    virtual void GetEntityIds(TArray<FString>& OutEntityIds) const = 0;

    /** The entity object, or null when absent. */
    virtual TSharedPtr<FJsonObject> ReadEntity(const FString& EntityId) const = 0;

    /** Replaces the entity object. */
    virtual void WriteEntity(const FString& EntityId, const TSharedRef<FJsonObject>& Entity) = 0;
};

/** In-memory `physical.entities`, serialisable to and from JSON text. */
class TNWKHORSES_API FTNWKHorseMemoryEntityStore : public ITNWKHorseEntityStore
{
public:
    virtual void GetEntityIds(TArray<FString>& OutEntityIds) const override;
    virtual TSharedPtr<FJsonObject> ReadEntity(const FString& EntityId) const override;
    virtual void WriteEntity(const FString& EntityId, const TSharedRef<FJsonObject>& Entity) override;

    int32 Num() const { return Entities.Num(); }
    void Reset() { Entities.Reset(); }

    /** The whole `physical.entities` object as condensed JSON text, keys sorted. */
    FString ToJsonString() const;

    /** Replaces the contents from JSON text. Returns false and leaves the store empty on malformed input. */
    bool FromJsonString(const FString& Text);

private:
    TMap<FString, TSharedRef<FJsonObject>> Entities;
};
