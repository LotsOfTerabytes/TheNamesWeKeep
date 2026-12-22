#pragma once

#include "Subsystems/LocalPlayerSubsystem.h"
#include "TNWKInputBindings.h"
#include "TNWKInputButtons.h"
#include "TNWKInputDeviceTracker.h"
#include "TNWKInputGlyphs.h"
#include "TNWKInputTuning.h"
#include "TNWKInputSubsystem.generated.h"

class APlayerController;
class FTNWKInputPreProcessor;
class UTNWKInputContextSet;

DECLARE_MULTICAST_DELEGATE_OneParam(FTNWKOnInputDeviceChanged, ETNWKInputDevice);
/** Bindings or tuning changed: redraw prompts and the settings screen. */
DECLARE_MULTICAST_DELEGATE(FTNWKOnInputSettingsChanged);

/**
 * The input platform layer for one player (US-ENG-05). The game attaches its player controller, says which
 * context is live, and samples one finished frame of input per tick.
 */
UCLASS()
class TNWKINPUT_API UTNWKInputSubsystem final : public ULocalPlayerSubsystem
{
    GENERATED_BODY()

public:
    static UTNWKInputSubsystem* Get(const APlayerController* PlayerController);

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    /** The controller must use UEnhancedPlayerInput. Safe to call again for a new controller after travel. */
    void Attach(APlayerController* PlayerController);
    void Detach();
    bool IsAttachedTo(const APlayerController* PlayerController) const { return PlayerController && Controller.Get() == PlayerController; }

    /** OnFoot, Riding or Carry. Kept while a menu is open. */
    void SetGameplayContext(ETNWKInputContext NewContext);
    ETNWKInputContext GetGameplayContext() const { return GameplayContext; }

    /** The menu context replaces all gameplay input. A key held as a menu opens or closes does nothing until it comes up. */
    void SetMenuOpen(bool bOpen);
    bool IsMenuOpen() const { return bMenuOpen; }

    /** The same for something that closed without being a menu, such as a choice answered with the Use key. */
    void IgnoreHeldButtons();

    /**
     * One frame of input. Call exactly once per frame, after the engine has processed player input: mouse counts
     * belong to the frame, so a second call would turn the view twice.
     */
    void SampleFrame(float DeltaSeconds, FTNWKInputSnapshot& OutSnapshot);

    /** Switch a toggled button off once the thing it was holding is finished. */
    void ReleaseToggle(ETNWKInputAction Action) { Buttons.ReleaseToggle(Action); }

    const FTNWKInputBindingSet& GetBindings() const { return Bindings; }
    ETNWKRebindResult Rebind(const FTNWKBindingRef& Ref, const FKey& Key, ETNWKConflictPolicy Policy,
        TArray<FTNWKBindingRef>* OutConflicts = nullptr);
    ETNWKRebindResult RebindInGameplay(ETNWKInputAction Action, ETNWKInputFamily Family, int32 Slot, const FKey& Key,
        ETNWKConflictPolicy Policy, TArray<FTNWKBindingRef>* OutConflicts = nullptr);
    ETNWKRebindResult ClearBinding(const FTNWKBindingRef& Ref);
    void ResetBindings(ETNWKInputFamily Family);
    /** The whole layout at once. */
    void SetBindings(const FTNWKInputBindingSet& NewBindings);

    const FTNWKInputTuning& GetTuning() const { return Tuning; }
    /** Takes effect on the next sampled frame. */
    void SetTuning(const FTNWKInputTuning& NewTuning);

    /** Write bindings and tuning to this user's GameUserSettings.ini. Story saves never hold them. */
    bool SaveUserSettings();

    ETNWKInputDevice GetDevice() const { return Devices.GetDevice(); }

    /** What a prompt should show for this action now, in the live context and for the device in use. */
    FTNWKInputGlyph GetGlyph(ETNWKInputAction Action) const;

    /** Fires in the frame the other device is used. */
    FTNWKOnInputDeviceChanged OnDeviceChanged;
    FTNWKOnInputSettingsChanged OnSettingsChanged;

private:
    friend class FTNWKInputPreProcessor;

    void HandleKeyDown(const FKey& Key);
    void HandleKeyUp(const FKey& Key);
    void HandleMouseMove(const FVector2D& Counts);
    void HandleStickAxis(const FKey& Key, float Value);
    void HandleActivationChanged(bool bActive);

    void LoadUserSettings();
    bool IsContextLive(ETNWKInputContext Context) const;
    void ApplyContexts();
    void RebuildMappings();
    bool IsAnyKeyHeld(ETNWKInputAction Action, ETNWKInputFamily Family) const;
    ETNWKRebindResult FinishRebind(ETNWKRebindResult Result);

    UPROPERTY(Transient)
    TObjectPtr<UTNWKInputContextSet> ContextSet;

    TWeakObjectPtr<APlayerController> Controller;
    TSharedPtr<FTNWKInputPreProcessor> PreProcessor;
    FDelegateHandle ActivationHandle;

    FTNWKInputBindingSet Bindings;
    FTNWKInputTuning Tuning;
    FTNWKInputButtonTracker Buttons;
    FTNWKInputDeviceTracker Devices;

    ETNWKInputContext GameplayContext = ETNWKInputContext::OnFoot;
    bool bMenuOpen = false;
    float StillSeconds = 0.0f;

    /** Keys physically down, seen before any menu can swallow them. */
    TArray<FKey> HeldKeys;
};
