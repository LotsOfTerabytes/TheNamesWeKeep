#pragma once

#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "TNWKMercyPreviewGameMode.generated.h"

UCLASS()
class ATNWKMercyPreviewGameMode final : public AGameModeBase
{
    GENERATED_BODY()

public:
    ATNWKMercyPreviewGameMode();
#if !UE_BUILD_SHIPPING
    virtual void BeginPlay() override;
    void RequestBeat(bool bLater);
    const FString& GetBeatCaption() const { return BeatCaption; }

private:
    bool ApplyBeat(bool bLater);
    void FinishSwitch(bool bLater);

    FString BeatCaption;
    bool bSwitching = false;
    FTimerHandle SwitchTimer;
#endif
};

UCLASS()
class ATNWKMercyPreviewController final : public APlayerController
{
    GENERATED_BODY()

#if !UE_BUILD_SHIPPING
public:
    virtual void SetupInputComponent() override;
    bool IsPickerOpen() const { return bPickerOpen; }
    void PickP01();
    void PickC404();

private:
    void TogglePicker();
    void Pick(bool bLater);
    bool bPickerOpen = false;
#endif
};

UCLASS()
class ATNWKMercyPreviewHUD final : public AHUD
{
    GENERATED_BODY()

#if !UE_BUILD_SHIPPING
public:
    virtual void DrawHUD() override;
    virtual void NotifyHitBoxClick(FName BoxName) override;
#endif
};
