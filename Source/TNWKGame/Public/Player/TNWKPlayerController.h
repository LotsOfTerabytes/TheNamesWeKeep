#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "UObject/ScriptInterface.h"
#include "Player/TNWKPlayerInputSource.h"
#include "Player/TNWKPlayerTypes.h"
#include "TNWKPlayerController.generated.h"

class ATNWKPlayerCharacter;

/**
 * The player's controller (US-GPL-07). Each frame it samples one input frame from its ITNWKPlayerInputSource
 * (US-ENG-05's adapter unless a test puts in its own), applies look to the gameplay camera in the same frame, and hands
 * movement intent to the character. It never moves the capsule itself.
 *
 * Scene hand-off (US-CIN-02): ReleaseControlToScene stops input the same frame; ResumeControlFromScene puts the
 * player camera back on the scene's final view with no jump and eases to gameplay framing.
 */
UCLASS()
class TNWKGAME_API ATNWKPlayerController : public APlayerController
{
    GENERATED_BODY()

public:
    ATNWKPlayerController(const FObjectInitializer& ObjectInitializer);

    virtual void ReceivedPlayer() override;
    virtual void PlayerTick(float DeltaTime) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    /** Replace the input source (US-ENG-05's adapter). The object must implement ITNWKPlayerInputSource. */
    void SetInputSource(UObject* Source);

    UFUNCTION(BlueprintCallable, Category = "TNWK|Player")
    void ReleaseControlToScene();

    UFUNCTION(BlueprintCallable, Category = "TNWK|Player")
    void ResumeControlFromScene(const FTNWKCameraView& FinalSceneView, float BlendBackSeconds = 0.8f);

    UFUNCTION(BlueprintPure, Category = "TNWK|Player")
    bool HasGameplayControl() const { return !bSceneHasControl; }

    const FTNWKPlayerInputFrame& GetLastInputFrame() const { return Frame; }

    /** Slows the stick near a body while aiming (UTNWKCombatComponent::GetLookScale). It never pulls; the mouse is left alone. */
    void SetStickLookScale(float Scale) { StickLookScale = FMath::Clamp(Scale, 0.2f, 1.0f); }

    ATNWKPlayerCharacter* GetPlayerCharacter() const;

private:
    void EnsureInputSource();

    UPROPERTY(Transient)
    TObjectPtr<UObject> InputSourceObject;

    ITNWKPlayerInputSource* InputSource = nullptr;
    FTNWKPlayerInputFrame Frame;
    float StickLookScale = 1.0f;
    bool bSceneHasControl = false;
    bool bBound = false;
};
