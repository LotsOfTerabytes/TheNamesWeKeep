#include "TNWKInputSubsystem.h"

#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedPlayerInput.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "Input/Events.h"
#include "Misc/ConfigCacheIni.h"
#include "TNWKInputActionRegistry.h"
#include "TNWKInputContextSet.h"
#include "TNWKLog.h"

DECLARE_CYCLE_STAT(TEXT("Input layer"), STAT_TNWKInputLayer, STATGROUP_TNWK);

/** Watches every key, button, stick and mouse move before menus see them. It never consumes one. */
class FTNWKInputPreProcessor final : public IInputProcessor
{
public:
    explicit FTNWKInputPreProcessor(UTNWKInputSubsystem* InOwner) : Owner(InOwner) {}

    virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override {}

    virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
    {
        UTNWKInputSubsystem* Input = Owner.Get();
        if (Input && !InKeyEvent.IsRepeat())
        {
            Input->HandleKeyDown(InKeyEvent.GetKey());
        }
        return false;
    }

    virtual bool HandleKeyUpEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
    {
        if (UTNWKInputSubsystem* Input = Owner.Get())
        {
            Input->HandleKeyUp(InKeyEvent.GetKey());
        }
        return false;
    }

    virtual bool HandleAnalogInputEvent(FSlateApplication& SlateApp, const FAnalogInputEvent& InAnalogInputEvent) override
    {
        if (UTNWKInputSubsystem* Input = Owner.Get())
        {
            Input->HandleStickAxis(InAnalogInputEvent.GetKey(), InAnalogInputEvent.GetAnalogValue());
        }
        return false;
    }

    virtual bool HandleMouseMoveEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override
    {
        if (UTNWKInputSubsystem* Input = Owner.Get())
        {
            const FVector2D Counts = MouseEvent.GetCursorDelta();
            Input->HandleMouseMove(Counts);
        }
        return false;
    }

    virtual bool HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override
    {
        if (UTNWKInputSubsystem* Input = Owner.Get())
        {
            Input->HandleKeyDown(MouseEvent.GetEffectingButton());
        }
        return false;
    }

    virtual bool HandleMouseButtonDoubleClickEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override
    {
        return HandleMouseButtonDownEvent(SlateApp, MouseEvent);
    }

    virtual bool HandleMouseButtonUpEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override
    {
        if (UTNWKInputSubsystem* Input = Owner.Get())
        {
            Input->HandleKeyUp(MouseEvent.GetEffectingButton());
        }
        return false;
    }

    virtual const TCHAR* GetDebugName() const override { return TEXT("TNWKInput"); }

private:
    TWeakObjectPtr<UTNWKInputSubsystem> Owner;
};

namespace TNWKInputSubsystemPrivate
{
    /**
     * Enhanced Input quietly adds each mouse key's AxisConfig as modifiers when it builds mappings, and the engine
     * ships that as a sensitivity of 0.07. One count must be one count, so set the mouse axes to plain values for
     * this player, whatever the ini says. Must run before the mappings are built.
     */
    void MakeMouseRaw(UPlayerInput& PlayerInput)
    {
        FInputAxisProperties Plain;
        Plain.DeadZone = 0.0f;
        Plain.Sensitivity = 1.0f;
        Plain.Exponent = 1.0f;
        Plain.bInvert = false;
        for (const FKey& Key : { EKeys::MouseX, EKeys::MouseY, EKeys::Mouse2D, EKeys::MouseWheelAxis })
        {
            PlayerInput.SetAxisProperties(Key, Plain);
        }
    }

    UEnhancedPlayerInput* FindPlayerInput(const APlayerController* PlayerController)
    {
        return PlayerController ? Cast<UEnhancedPlayerInput>(PlayerController->PlayerInput) : nullptr;
    }

    UEnhancedInputLocalPlayerSubsystem* FindEnhancedInput(const APlayerController* PlayerController)
    {
        const ULocalPlayer* Player = PlayerController ? PlayerController->GetLocalPlayer() : nullptr;
        return Player ? Player->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
    }

    /** Held movement and run keys must survive a context change; IgnoreHeldButtons handles the presses that mustn't. */
    FModifyContextOptions KeepHeldKeys()
    {
        FModifyContextOptions Options;
        Options.bIgnoreAllPressedKeysUntilRelease = false;
        return Options;
    }
}

UTNWKInputSubsystem* UTNWKInputSubsystem::Get(const APlayerController* PlayerController)
{
    const ULocalPlayer* Player = PlayerController ? PlayerController->GetLocalPlayer() : nullptr;
    return Player ? Player->GetSubsystem<UTNWKInputSubsystem>() : nullptr;
}

void UTNWKInputSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    HeldKeys.Reserve(16);
    LoadUserSettings();

    if (FSlateApplication::IsInitialized())
    {
        PreProcessor = MakeShared<FTNWKInputPreProcessor>(this);
        FSlateApplication::Get().RegisterInputPreProcessor(PreProcessor);
        ActivationHandle = FSlateApplication::Get().OnApplicationActivationStateChanged().AddUObject(this, &UTNWKInputSubsystem::HandleActivationChanged);
    }
}

void UTNWKInputSubsystem::Deinitialize()
{
    Detach();
    if (FSlateApplication::IsInitialized())
    {
        FSlateApplication::Get().OnApplicationActivationStateChanged().Remove(ActivationHandle);
        if (PreProcessor.IsValid())
        {
            FSlateApplication::Get().UnregisterInputPreProcessor(PreProcessor);
        }
    }
    PreProcessor.Reset();
    OnDeviceChanged.Clear();
    OnSettingsChanged.Clear();
    Super::Deinitialize();
}

void UTNWKInputSubsystem::Attach(APlayerController* PlayerController)
{
    if (Controller.Get() != PlayerController)
    {
        Detach();
    }
    Controller = PlayerController;
    Buttons.Reset();
    StillSeconds = 0.0f;
    if (PlayerController && !TNWKInputSubsystemPrivate::FindPlayerInput(PlayerController))
    {
        UE_LOG(LogTNWKInput, Error, TEXT("%s has no UEnhancedPlayerInput, so it gets no input."), *GetNameSafe(PlayerController));
        return;
    }
    if (!ContextSet)
    {
        ContextSet = NewObject<UTNWKInputContextSet>(this);
        ContextSet->Build(Bindings, Tuning.bSwapSticks);
    }
    ApplyContexts();
}

void UTNWKInputSubsystem::Detach()
{
    if (UEnhancedInputLocalPlayerSubsystem* EnhancedInput = TNWKInputSubsystemPrivate::FindEnhancedInput(Controller.Get()))
    {
        for (int32 Index = 0; Index < TNWKInputContextCount && ContextSet; ++Index)
        {
            EnhancedInput->RemoveMappingContext(ContextSet->GetMappingContext(static_cast<ETNWKInputContext>(Index)));
        }
    }
    Controller.Reset();
    Buttons.Reset();
}

bool UTNWKInputSubsystem::IsContextLive(ETNWKInputContext Context) const
{
    if (bMenuOpen)
    {
        return Context == ETNWKInputContext::Menu;
    }
    return Context == ETNWKInputContext::Shared || Context == GameplayContext;
}

void UTNWKInputSubsystem::SetGameplayContext(ETNWKInputContext NewContext)
{
    if (!ensure(NewContext == ETNWKInputContext::OnFoot || NewContext == ETNWKInputContext::Riding || NewContext == ETNWKInputContext::Carry)
        || GameplayContext == NewContext)
    {
        return;
    }
    GameplayContext = NewContext;
    if (!bMenuOpen)
    {
        ApplyContexts();
    }
}

void UTNWKInputSubsystem::SetMenuOpen(bool bOpen)
{
    if (bMenuOpen != bOpen)
    {
        bMenuOpen = bOpen;
        // Nothing is sampled while a menu pauses the game, so what was held before it says nothing about now.
        Buttons.Reset();
        ApplyContexts();
    }
}

void UTNWKInputSubsystem::ApplyContexts()
{
    const APlayerController* PlayerController = Controller.Get();
    UEnhancedPlayerInput* PlayerInput = TNWKInputSubsystemPrivate::FindPlayerInput(PlayerController);
    UEnhancedInputLocalPlayerSubsystem* EnhancedInput = TNWKInputSubsystemPrivate::FindEnhancedInput(PlayerController);
    if (!PlayerInput || !EnhancedInput || !ContextSet)
    {
        return;
    }

    TNWKInputSubsystemPrivate::MakeMouseRaw(*PlayerInput);
    const FModifyContextOptions Options = TNWKInputSubsystemPrivate::KeepHeldKeys();
    for (int32 Index = 0; Index < TNWKInputContextCount; ++Index)
    {
        const ETNWKInputContext Context = static_cast<ETNWKInputContext>(Index);
        const UInputMappingContext* MappingContext = ContextSet->GetMappingContext(Context);
        const bool bApplied = EnhancedInput->HasMappingContext(MappingContext);
        if (IsContextLive(Context) && !bApplied)
        {
            EnhancedInput->AddMappingContext(MappingContext, 0, Options);
        }
        else if (!IsContextLive(Context) && bApplied)
        {
            EnhancedInput->RemoveMappingContext(MappingContext, Options);
        }
    }
    Buttons.ReleaseAllToggles();
    IgnoreHeldButtons();
}

void UTNWKInputSubsystem::RebuildMappings()
{
    if (!ContextSet)
    {
        return; // Attach builds from the current bindings.
    }
    ContextSet->Build(Bindings, Tuning.bSwapSticks);
    if (UEnhancedInputLocalPlayerSubsystem* EnhancedInput = TNWKInputSubsystemPrivate::FindEnhancedInput(Controller.Get()))
    {
        EnhancedInput->RequestRebuildControlMappings(TNWKInputSubsystemPrivate::KeepHeldKeys());
        IgnoreHeldButtons();
    }
}

bool UTNWKInputSubsystem::IsAnyKeyHeld(ETNWKInputAction Action, ETNWKInputFamily Family) const
{
    const UEnhancedPlayerInput* PlayerInput = TNWKInputSubsystemPrivate::FindPlayerInput(Controller.Get());
    const auto IsHeld = [this, PlayerInput](const FKey& Key) { return Key.IsValid() && (HeldKeys.Contains(Key) || (PlayerInput && PlayerInput->IsPressed(Key))); };
    const TConstArrayView<FTNWKInputBindingRow> Table = FTNWKInputActionRegistry::GetRows();
    for (int32 Row = 0; Row < Table.Num(); ++Row)
    {
        if (Table[Row].Action != Action || !IsContextLive(Table[Row].Context))
        {
            continue;
        }
        for (int32 Slot = 0; Slot < TNWKInputSlotCount; ++Slot)
        {
            const FKey& Key = Bindings.GetRowKey(Row, Family, Slot);
            if (IsHeld(Key))
            {
                return true;
            }
        }
    }
    return IsContextLive(ETNWKInputContext::Shared) && IsHeld(FTNWKInputActionRegistry::GetReservedKey(Action, Family));
}

void UTNWKInputSubsystem::IgnoreHeldButtons()
{
    for (const FTNWKInputBindingRow& Row : FTNWKInputActionRegistry::GetRows())
    {
        const FTNWKInputActionInfo& Info = FTNWKInputActionRegistry::GetInfo(Row.Action);
        if (!IsContextLive(Row.Context) || Info.bAnalog || Info.bContinuous)
        {
            continue;
        }
        for (const ETNWKInputFamily Family : { ETNWKInputFamily::KeyboardMouse, ETNWKInputFamily::Gamepad })
        {
            // A button that was already doing this job keeps doing it: lifting a load with Cross still held.
            if (!Buttons.IsHeld(Row.Action, Family) && IsAnyKeyHeld(Row.Action, Family))
            {
                Buttons.IgnoreUntilReleased(Row.Action, Family);
            }
        }
    }
}

void UTNWKInputSubsystem::SampleFrame(float DeltaSeconds, FTNWKInputSnapshot& OutSnapshot)
{
    SCOPE_CYCLE_COUNTER(STAT_TNWKInputLayer);
    OutSnapshot = FTNWKInputSnapshot();
    const UEnhancedPlayerInput* PlayerInput = TNWKInputSubsystemPrivate::FindPlayerInput(Controller.Get());
    if (!PlayerInput || !ContextSet)
    {
        Buttons.Reset();
        return;
    }

    bool bLive[TNWKInputActionCount] = {};
    for (const FTNWKInputBindingRow& Row : FTNWKInputActionRegistry::GetRows())
    {
        bLive[static_cast<int32>(Row.Action)] |= IsContextLive(Row.Context);
    }
    const auto ReadAxis = [this, PlayerInput, &bLive](ETNWKInputAction Action, ETNWKInputFamily Family)
    {
        return bLive[static_cast<int32>(Action)]
            ? PlayerInput->GetActionValue(ContextSet->GetAction(Action, Family)).Get<FVector2D>() : FVector2D::ZeroVector;
    };

    for (int32 Index = 0; Index < TNWKInputActionCount; ++Index)
    {
        const ETNWKInputAction Action = static_cast<ETNWKInputAction>(Index);
        if (FTNWKInputActionRegistry::GetInfo(Action).bAnalog)
        {
            continue;
        }
        bool bRawDown[TNWKInputFamilyCount] = {};
        bool bWentDown[TNWKInputFamilyCount] = {};
        for (const ETNWKInputFamily Family : { ETNWKInputFamily::KeyboardMouse, ETNWKInputFamily::Gamepad })
        {
            bRawDown[static_cast<int32>(Family)] = bLive[Index] && PlayerInput->GetActionValue(ContextSet->GetAction(Action, Family)).Get<bool>();
        }
        Buttons.Update(Action, bRawDown, Tuning, StillSeconds, bWentDown);
        for (const ETNWKInputFamily Family : { ETNWKInputFamily::KeyboardMouse, ETNWKInputFamily::Gamepad })
        {
            // Asked of the key itself: new mappings can take a frame to arrive and read as released until then.
            if (Buttons.IsIgnored(Action, Family) && !IsAnyKeyHeld(Action, Family))
            {
                Buttons.StopIgnoring(Action, Family);
            }
            // Normally the preprocessor has already said so. This covers input injected by tests.
            if (bWentDown[static_cast<int32>(Family)] && Devices.NoteFamily(Family))
            {
                OnDeviceChanged.Broadcast(Devices.GetDevice());
            }
        }
        OutSnapshot.Buttons[Index] = Buttons.Get(Action);
    }

    const FVector2D Keys = FTNWKInputMath::KeysToMove(
        OutSnapshot.Button(ETNWKInputAction::MoveForward).bDown, OutSnapshot.Button(ETNWKInputAction::MoveBack).bDown,
        OutSnapshot.Button(ETNWKInputAction::MoveLeft).bDown, OutSnapshot.Button(ETNWKInputAction::MoveRight).bDown);
    const FVector2D Stick = FTNWKInputMath::ShapeStick(
        ReadAxis(ETNWKInputAction::Move, ETNWKInputFamily::Gamepad), Tuning.MoveDeadZone, Tuning.FullDeflection, Tuning.MoveExponent);
    OutSnapshot.bMoveFromStick = Keys.IsZero() && !Stick.IsZero();
    OutSnapshot.Move = OutSnapshot.bMoveFromStick ? Stick : Keys;
    StillSeconds = OutSnapshot.Move.IsZero() ? StillSeconds + DeltaSeconds : 0.0f;

    OutSnapshot.LookMouseDegrees = FTNWKInputMath::MouseCountsToDegrees(ReadAxis(ETNWKInputAction::Look, ETNWKInputFamily::KeyboardMouse), Tuning);
    OutSnapshot.LookStickDegrees = FTNWKInputMath::StickToDegrees(ReadAxis(ETNWKInputAction::Look, ETNWKInputFamily::Gamepad), Tuning, DeltaSeconds);
    OutSnapshot.ZoomSteps = static_cast<float>(ReadAxis(ETNWKInputAction::Zoom, ETNWKInputFamily::KeyboardMouse).X);
    OutSnapshot.Device = Devices.GetDevice();
}

ETNWKRebindResult UTNWKInputSubsystem::FinishRebind(ETNWKRebindResult Result)
{
    if (Result == ETNWKRebindResult::Done)
    {
        RebuildMappings();
        OnSettingsChanged.Broadcast();
    }
    return Result;
}

ETNWKRebindResult UTNWKInputSubsystem::Rebind(const FTNWKBindingRef& Ref, const FKey& Key, ETNWKConflictPolicy Policy,
    TArray<FTNWKBindingRef>* OutConflicts)
{
    return FinishRebind(Bindings.Rebind(Ref, Key, Policy, OutConflicts));
}

ETNWKRebindResult UTNWKInputSubsystem::RebindInGameplay(ETNWKInputAction Action, ETNWKInputFamily Family, int32 Slot, const FKey& Key,
    ETNWKConflictPolicy Policy, TArray<FTNWKBindingRef>* OutConflicts)
{
    return FinishRebind(Bindings.RebindInGameplay(Action, Family, Slot, Key, Policy, OutConflicts));
}

ETNWKRebindResult UTNWKInputSubsystem::ClearBinding(const FTNWKBindingRef& Ref)
{
    return FinishRebind(Bindings.Clear(Ref));
}

void UTNWKInputSubsystem::ResetBindings(ETNWKInputFamily Family)
{
    Bindings.ResetFamily(Family);
    FinishRebind(ETNWKRebindResult::Done);
}

void UTNWKInputSubsystem::SetBindings(const FTNWKInputBindingSet& NewBindings)
{
    Bindings = NewBindings;
    FinishRebind(ETNWKRebindResult::Done);
}

void UTNWKInputSubsystem::SetTuning(const FTNWKInputTuning& NewTuning)
{
    const bool bSticksChanged = Tuning.bSwapSticks != NewTuning.bSwapSticks;
    Tuning = NewTuning;
    Tuning.Sanitise();
    if (bSticksChanged)
    {
        RebuildMappings();
    }
    OnSettingsChanged.Broadcast();
}

void UTNWKInputSubsystem::LoadUserSettings()
{
    const FConfigFile* File = GConfig ? GConfig->FindConfigFile(GGameUserSettingsIni) : nullptr;
    if (File)
    {
        Bindings.Read(*File);
        Tuning.Read(*File);
    }
}

bool UTNWKInputSubsystem::SaveUserSettings()
{
    if (!GConfig || !GConfig->FindConfigFile(GGameUserSettingsIni))
    {
        return false;
    }

    // The engine deletes a GameUserSettings.ini that has no version, so give a fresh file one first.
    if (UGameUserSettings* UserSettings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
    {
        FString Version;
        if (!GConfig->GetString(*UserSettings->GetClass()->GetPathName(), TEXT("Version"), Version, GGameUserSettingsIni))
        {
            UserSettings->SaveSettings();
        }
    }

    FConfigFile* File = GConfig->FindConfigFile(GGameUserSettingsIni);
    if (!File)
    {
        return false;
    }
    Bindings.Write(*File);
    Tuning.Write(*File);
    return GConfig->Flush(false, GGameUserSettingsIni);
}

FTNWKInputGlyph UTNWKInputSubsystem::GetGlyph(ETNWKInputAction Action) const
{
    const ETNWKInputFamily Family = Devices.GetFamily();
    for (const ETNWKInputContext Context : { bMenuOpen ? ETNWKInputContext::Menu : GameplayContext, ETNWKInputContext::Shared })
    {
        if (!IsContextLive(Context))
        {
            continue;
        }
        FKey Key = Bindings.GetFirstKey(Context, Action, Family);
        if (Tuning.bSwapSticks && (Key == EKeys::Gamepad_Left2D || Key == EKeys::Gamepad_Right2D))
        {
            Key = Key == EKeys::Gamepad_Left2D ? EKeys::Gamepad_Right2D : EKeys::Gamepad_Left2D;
        }
        if (Key.IsValid())
        {
            return FTNWKInputGlyphs::Find(Key, Tuning.PadGlyphs);
        }
    }
    return FTNWKInputGlyph();
}

void UTNWKInputSubsystem::HandleKeyDown(const FKey& Key)
{
    HeldKeys.AddUnique(Key);
    if (Devices.NoteKey(Key))
    {
        OnDeviceChanged.Broadcast(Devices.GetDevice());
    }
}

void UTNWKInputSubsystem::HandleKeyUp(const FKey& Key)
{
    HeldKeys.RemoveSingleSwap(Key, EAllowShrinking::No);
}

void UTNWKInputSubsystem::HandleMouseMove(const FVector2D& Counts)
{
    if (Devices.NoteMouseMove(Counts, FPlatformTime::Seconds()))
    {
        OnDeviceChanged.Broadcast(Devices.GetDevice());
    }
}

void UTNWKInputSubsystem::HandleStickAxis(const FKey& Key, float Value)
{
    if (Devices.NoteStickAxis(Key, Value, FMath::Max(Tuning.MoveDeadZone, Tuning.LookDeadZone)))
    {
        OnDeviceChanged.Broadcast(Devices.GetDevice());
    }
}

void UTNWKInputSubsystem::HandleActivationChanged(bool bActive)
{
    if (!bActive)
    {
        // Key-up events don't reach a window in the background.
        HeldKeys.Reset();
        Buttons.ReleaseAllToggles();
    }
}
