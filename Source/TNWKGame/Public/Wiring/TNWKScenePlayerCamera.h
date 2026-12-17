#pragma once

#include "CoreMinimal.h"
#include "Player/TNWKPlayerTypes.h"

class ATNWKPlayerController;
class UWorld;

/**
 * Lets scenes take and hand back the player camera (US-CIN-01/02 over the player pawn and camera contract).
 * The scene director has no camera port, so the wiring calls this from its OnSceneStarted and OnSceneEnded events:
 *  - Take: player control releases the same frame (ReleaseControlToScene). The scene's Level Sequence camera cuts
 *    set the view target. GetTakenView records the gameplay camera's GetLiveView at that moment for
 *    US-CIN-02's handoff blend.
 *  - Hand back: the last rendered scene frame (the camera manager's cached view) becomes the gameplay camera's
 *    starting view through ResumeControlFromScene, then ResetToView eases to gameplay framing with no jump
 *    (P01 test T7).
 */
class FTNWKScenePlayerCamera
{
public:
    explicit FTNWKScenePlayerCamera(UWorld* InWorld);

    void TakeCamera(FName SceneId);
    void HandBackCamera(FName SceneId);

    bool IsTaken() const { return bTaken; }
    const FTNWKCameraView& GetTakenView() const { return TakenView; }

    /** Seconds the gameplay camera takes to ease from the scene's last view to its own framing. */
    float BlendBackSeconds = 0.8f;

private:
    ATNWKPlayerController* FindController() const;

    TWeakObjectPtr<UWorld> World;
    FTNWKCameraView TakenView;
    bool bTaken = false;
};
