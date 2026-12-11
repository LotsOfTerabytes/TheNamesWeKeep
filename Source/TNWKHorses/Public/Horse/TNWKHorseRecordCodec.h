#pragma once

// Converts a horse record to and from its `physical.entities` object.
//
// Shape (version 1):
// {
//   "kind": "horse", "v": 1,
//   "owner": "nell", "nameKey": "", "horseKind": "Saddle",
//   "coat": { "base": "Chestnut", "shade": "" },
//   "markings": { "face": "Star", "fl": "None", "fr": "Sock", "hl": "None", "hr": "None" },
//   "tack": [ { "slot": "Saddlebags", "piece": "tack.saddlebags.paper_cut", "items": ["item.nell_papers"] } ],
//   "condition": { "bond": 0.62, "health": 1, "stamina": 0.8 },
//   "whereabouts": { "zone": "mercy", "place": "mercy.livery", "stabled": true, "position": [x, y, z], "yaw": 90 }
// }
// Enums are saved by enumerator name, so enumerators are never renamed. A newer "v" is
// refused; missing optional fields keep their defaults so later versions can migrate.

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "Horse/TNWKHorseTypes.h"

struct TNWKHORSES_API FTNWKHorseRecordCodec
{
    static constexpr int32 FormatVersion = 1;

    /** The entity's "kind" value, which separates horses from other physical entities. */
    static const TCHAR* EntityKind;

    static TSharedRef<FJsonObject> ToJson(const FTNWKHorseRecord& Record);

    /**
     * Reads a record. HorseId comes from the entity key, not the object. Returns false with
     * a reason when the object is not a horse, is a newer version, or has an invalid field.
     */
    static bool FromJson(FName HorseId, const FJsonObject& Object, FTNWKHorseRecord& OutRecord, FString& OutError);

    /** True when the object says it is a horse entity. */
    static bool IsHorseEntity(const FJsonObject& Object);
};
