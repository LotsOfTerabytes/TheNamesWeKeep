// The Names We Keep: unofficial fan concept. Original work.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "TNWKInteractionSettings.generated.h"

class UTNWKVerbTable;

/**
 * Project settings for interactables (Project Settings > Game > TNWK Interaction).
 * Points at DA_VerbTable so the runtime, the editor's save check and content lint all read
 * one verb vocabulary. Hold limits are design rules (DESIGN.md), not settings.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "TNWK Interaction"))
class TNWKANIMATION_API UTNWKInteractionSettings : public UDeveloperSettings
{
    GENERATED_BODY()

public:
    UTNWKInteractionSettings();

    /** DA_VerbTable. */
    UPROPERTY(Config, EditAnywhere, Category = "Verbs")
    TSoftObjectPtr<UTNWKVerbTable> VerbTable;

    /** Default search radius for FindNearby when a caller passes zero, cm. */
    UPROPERTY(Config, EditAnywhere, Category = "Queries", meta = (ClampMin = "10.0", Units = "Centimeters"))
    float DefaultFindRadiusCm = 300.0f;

    /** Loads (once) and returns the configured verb table, or null when none is set. */
    static UTNWKVerbTable* LoadVerbTable();
};
