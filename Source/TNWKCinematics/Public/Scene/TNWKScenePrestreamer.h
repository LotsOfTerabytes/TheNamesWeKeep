// The Names We Keep - unofficial fan concept. Cinematics department (US-CIN-01, CIN-05).

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Engine/StreamableManager.h"
#include "Scene/TNWKSceneInterfaces.h"
#include "TNWKScenePrestreamer.generated.h"

class UTNWKSceneAsset;

/**
 * Loads a scene before its trigger so its first 2 s hold the frame budget (CIN-05): the Level Sequence, the listed
 * animation, face and prop assets (async, never blocking), and streaming sources at each camera position through
 * world-streaming. At most two scene sets are resident (US-CIN-01 memory budget: 64 MB each, 128 MB in all);
 * arming a third evicts the oldest one that is not playing.
 *
 * Not yet here (see the US-CIN-01 report): the scene's pipeline-state cache entries and texture view hints, which
 * wait on engine-platform's precache API and world-streaming's adapter.
 */
UCLASS()
class TNWKCINEMATICS_API UTNWKScenePrestreamer : public UObject
{
    GENERATED_BODY()

public:
    static constexpr int32 MaxResidentScenes = 2;

    void SetStreamingHints(TSharedPtr<ITNWKSceneStreamingHints> InHints) { StreamingHints = MoveTemp(InHints); }

    /** Start loading a scene. Calling again for a resident scene refreshes its age. */
    void Begin(const UTNWKSceneAsset& Scene);

    /** True when every asset is loaded and world-streaming reports the camera cells resident (or no adapter is set). */
    bool IsComplete(FName SceneId) const;

    bool IsResident(FName SceneId) const;

    /** The scene's sequence and assets stay loaded while it plays; Pin stops eviction. */
    void Pin(FName SceneId, bool bPinned);

    /** Drop a scene's loads and streaming sources. */
    void Release(FName SceneId);
    void ReleaseAll();

    /** Load the sequence synchronously as a last resort after the prestream wait ran out. Hitches; logged. */
    UObject* LoadSequenceNow(const UTNWKSceneAsset& Scene);

    virtual void BeginDestroy() override;

private:
    struct FResidentScene
    {
        FName SceneId;
        TSharedPtr<FStreamableHandle> Handle;
        uint64 ArmedOrder = 0;
        bool bPinned = false;
        bool bHasSources = false;
    };

    FResidentScene* Find(FName SceneId);
    const FResidentScene* Find(FName SceneId) const;
    void EvictIfNeeded();

    TArray<FResidentScene> Resident;
    TSharedPtr<ITNWKSceneStreamingHints> StreamingHints;
    FStreamableManager Streamable;
    uint64 NextOrder = 1;
};
