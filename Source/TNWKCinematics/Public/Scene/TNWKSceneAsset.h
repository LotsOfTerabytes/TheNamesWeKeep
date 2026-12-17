// The Names We Keep - unofficial fan concept. Cinematics department (US-CIN-01).

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Scene/TNWKSceneTypes.h"
#include "TNWKSceneAsset.generated.h"

class ULevelSequence;

/**
 * One story scene (`SC_P01_Supper` first). Played in engine, in real time, on the live gameplay characters with the
 * current world state (D-CH-07). Named UTNWKSceneDefinition in US-CIN-01's scope; this is that asset.
 *
 * The scene lists every outcome key and object ID it reads; the director snapshots exactly those at scene start, and
 * variant rules may read only listed keys (validated). Lighting is not set here: practical lamps come from the lamp
 * library and the Atmosphere Director, and the only approved override is a registry request for `LO_Memory1891`.
 */
UCLASS(BlueprintType)
class TNWKCINEMATICS_API UTNWKSceneAsset : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    /** Primary asset type for scene assets. */
    static const FPrimaryAssetType PrimaryAssetType;

    /** `SC_<MissionId>_<Name>`, for example `SC_P01_Supper`. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene")
    FName SceneId;

    /** The bible's mission ID exactly: `P01`, `C2_05`, `E04`. Empty for test scenes. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene")
    FName MissionId;

    /** The Level Sequence. Cast are possessables overridden by binding tag; spawnables only for scene-only props. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene")
    TSoftObjectPtr<ULevelSequence> Sequence;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene|Cast")
    TArray<FTNWKSceneCastSlot> CastSlots;

    /** Outcome and flag keys the scene reads (snapshot); for example `c1_02.wagon_lent`, `c6_05.visit_tone`. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene|Story")
    TArray<FName> ReadsOutcomeKeys;

    /** World object IDs from `world-state/data/objects.json` the scene reads; for example `mercy.yard.wagon_2`. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene|Story")
    TArray<FName> ReadsObjectIds;

    /** Variant performance rules, tried in order (CIN-04). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene|Story")
    TArray<FTNWKSceneVariantRule> VariantRules;

    /** Variant used when no rule matches. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene|Story")
    FName DefaultVariant = TEXT("Default");

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene|Streaming")
    FTNWKScenePrestreamHints Prestream;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene|Dialogue")
    TArray<FTNWKSceneConversationCue> Conversations;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene|Dialogue")
    TArray<FTNWKSceneLineGate> LineGates;

    /** Spans the score stays silent; published to audio through the Scene API. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene|Dialogue")
    TArray<FTNWKMusicSilenceWindow> MusicSilence;

    /** Choices and playable verbs; never skipped. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene|Playback")
    TArray<FTNWKSceneInteractiveSpan> InteractiveSpans;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene|Playback")
    ETNWKSceneCoverPolicy CoverPolicy = ETNWKSceneCoverPolicy::None;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene|Playback")
    ETNWKSceneEndBehaviour EndBehaviour = ETNWKSceneEndBehaviour::ReleaseToPlay;

    /** Seamless moment (CIN-02): P01 supper, C5_05, C6_05, E04. Handoff timing is US-CIN-02's controller. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene|Playback")
    bool bSeamless = false;

    /** Non-interactive spans may be skipped once the scene has been seen to its end on this profile (CIN-07). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene|Playback")
    bool bSkippableWhenSeen = true;

    /** Seed for seeded simulation in the scene (PHY-10). Zero derives a stable seed from SceneId. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene|Playback")
    int32 PhysicsSeed = 0;

    /** Seed actually used: PhysicsSeed, or a stable hash of SceneId. Same on every run and every machine. */
    int32 GetEffectiveSeed() const;

    /** Data rules a scene must meet; appends one message per failure. Run by IsDataValid and by the tests. */
    bool ValidateScene(TArray<FString>& OutErrors) const;

    //~ UObject / UPrimaryDataAsset
    virtual FPrimaryAssetId GetPrimaryAssetId() const override;
#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
