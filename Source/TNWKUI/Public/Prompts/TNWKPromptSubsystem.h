// The Names We Keep: unofficial fan concept. Prompts on the play screen (US-UI-01): up to three plain verbs, bottom right,
// each with the symbol of whatever the player last touched.
//
//   Prompts->SetKeys(ETNWKPromptRole::Primary, EKeys::Gamepad_FaceButton_Bottom, EKeys::E);   // once, and after a remap
//   Prompts->SetPrompts({ Entry, ... });                                                      // every frame; empty clears

#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "Prompts/TNWKPromptTypes.h"
#include "TNWKGameInstanceSubsystem.h"
#include "TNWKPromptSubsystem.generated.h"

class SWidget;
class UGameViewportClient;
struct FTNWKCoverVisuals;
enum class ETNWKTextSize : uint8;

DECLARE_MULTICAST_DELEGATE_OneParam(FTNWKOnSymbolSetChanged, bool /*bController*/);

UCLASS()
class TNWKUI_API UTNWKPromptSubsystem final : public UTNWKGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    /** With the objective line, under the cover screens. */
    static constexpr int32 PromptZOrder = 500;
    static constexpr float FadeSeconds = 0.16f;
    static constexpr float NoticeSeconds = 4.0f;

    /** One row on screen: it outlives its prompt by the length of the fade. */
    struct FRow
    {
        FTNWKPromptEntry Entry;
        float Opacity = 0.0f;
        bool bWanted = false;
    };

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    /** What can be done now. Call every frame; at most three show, ordered by role. */
    void SetPrompts(TConstArrayView<FTNWKPromptEntry> InPrompts);
    void ClearPrompts() { SetPrompts({}); }
    /** C5_05's walk and C6_05's visit allow one role; the execution transition shows nothing. */
    void SetMode(ETNWKHudMode InMode, ETNWKPromptRole InAllowed = ETNWKPromptRole::Primary);
    /** The keys bound to a role, from the live bindings. */
    void SetKeys(ETNWKPromptRole PromptRole, const FKey& Pad, const FKey& Keyboard);
    const FKey& GetKey(ETNWKPromptRole PromptRole, bool bPad) const;

    /** One plain line, top right, for four seconds: a place reached, a paper picked up. A new one replaces the old. */
    void Notify(const FText& Line);

    /** Which symbols are showing. Any key, click or button switches; the mouse alone needs 50 px of travel. */
    bool IsUsingController() const { return Switch.IsController(); }
    FTNWKOnSymbolSetChanged OnSymbolSetChanged;

    void SetTextSize(ETNWKTextSize Size);
    void SetWideMargin(bool bWide);

    // Read by the widget.
    const FRow& GetRow(int32 Index) const { return Rows[Index]; }
    const FText& GetNotice() const { return Notice; }
    float GetNoticeOpacity() const;
    void AdvanceFades(float DeltaSeconds);

private:
    friend class FTNWKDeviceWatcher;
    void DeviceChanged();
    void EnsureWidget();
    void RemoveWidget();

    FRow Rows[TNWKPrompts::MaxVisible];
    TArray<FTNWKPromptEntry> Wanted;
    FKey PadKeys[static_cast<int32>(ETNWKPromptRole::Count)];
    FKey KeyboardKeys[static_cast<int32>(ETNWKPromptRole::Count)];
    ETNWKHudMode Mode = ETNWKHudMode::Normal;
    ETNWKPromptRole Allowed = ETNWKPromptRole::Primary;
    FTNWKSymbolSwitch Switch;
    FText Notice;
    float NoticeAge = 1000.0f;

    TSharedPtr<FTNWKCoverVisuals> Visuals;
    TSharedPtr<SWidget> Widget;
    TWeakObjectPtr<UGameViewportClient> Viewport;
    TSharedPtr<class FTNWKDeviceWatcher> Watcher;
};
