#pragma once

#include "Commandlets/Commandlet.h"
#include "TNWKProofMapCommandlet.generated.h"

/**
 * Generates the grey-box proof-of-concept map and its assets (The Names We Keep, unofficial fan concept):
 *
 *   UnrealEditor-Cmd TheNamesWeKeep.uproject -run=TNWKProofMap
 *
 * Writes only under /Game/Maps/Proof and /Game/Rendering/Atmosphere:
 *   - /Game/Maps/Proof/L_ProofMercy: World Partition map, flat ground with collision, a player start, GameMode
 *     Override TNWKProofGameMode, a placed TNWKHorse and an interactable table. No sun, sky, fog or exposure of
 *     its own: the Atmosphere Director spawns the only rig.
 *   - /Game/Maps/Proof/DataLayers/L_Mercy_*: one runtime Data Layer per L_Mercy_* row of the span-layer catalogue,
 *     each holding engine-shape grey boxes and a text label naming the layer.
 *   - /Game/Maps/Proof/DA_SpanLayerCatalogue: all catalogue rows (from world-state/fixtures/layers-golden.json),
 *     the L_Mercy_* rows pointing at those Data Layers.
 *   - /Game/Rendering/Atmosphere/MPC_World: the nine scalars and the WindDir vector US-REN-01 writes.
 *
 * Idempotent: the map and its external actors are deleted and rebuilt; the assets are replaced in place, keeping
 * their identity (and MPC parameter IDs) so references survive.
 */
UCLASS()
class UTNWKProofMapCommandlet final : public UCommandlet
{
    GENERATED_BODY()

public:
    UTNWKProofMapCommandlet();

    virtual int32 Main(const FString& Params) override;
};
