// The Names We Keep: unofficial fan concept. Opens the settings screen and holds the player's settings (US-UI-05).
//
//   FrontEnd->OnSettingsChanged.AddUObject(this, &ThisClass::ApplySettings);   // camera, input, sound, picture
//   ApplySettings(FrontEnd->GetSettings());                                    // once at the start
//   FrontEnd->SetBindings(MyBindingList);                                      // optional: turns on "Keys and buttons"
//   FrontEnd->OpenSettings(ETNWKSettingsPage::Controls, FSimpleDelegate::CreateLambda([]() { back to the pause menu }));

#pragma once

#include "CoreMinimal.h"
#include "FrontEnd/TNWKPlayerSettings.h"
#include "TNWKGameInstanceSubsystem.h"
#include "TNWKFrontEndSubsystem.generated.h"

class FTNWKRemapModel;
class FTNWKScreenHost;
class ITNWKBindingList;
struct FTNWKCoverVisuals;

DECLARE_MULTICAST_DELEGATE_OneParam(FTNWKOnPlayerSettingsChanged, const FTNWKPlayerSettings&);

UCLASS()
class TNWKUI_API UTNWKFrontEndSubsystem final : public UTNWKGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    static constexpr int32 SettingsZOrder = 1110;

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    const FTNWKPlayerSettings& GetSettings() const;
    /** Cleans, applies and announces. The file is written when the screen closes, or now with bSave. */
    void SetSettings(const FTNWKPlayerSettings& Settings, bool bSave = true);
    /** Fires at once on every change, while the screen is still open. Subtitles, covers, prompts and paper are already done. */
    FTNWKOnPlayerSettingsChanged OnSettingsChanged;

    /** The live bindings. Without them the page of keys and buttons is left out. */
    void SetBindings(const TSharedPtr<ITNWKBindingList>& InBindings);
    /** The rows something answers to in this game; the screen leaves the others out. None: every row (tests). */
    void SetRowsInUse(TConstArrayView<const TCHAR*> Ids);

    /** Closes any settings screen already open. The caller pauses play. */
    void OpenSettings(ETNWKSettingsPage Page, FSimpleDelegate OnClosed);
    void Close();
    /** Takes the screen away without a word to whoever opened it: the level is going. */
    void Dismiss();
    bool IsOpen() const;
    /** Call every frame while open, paused or not. */
    void KeepFocus() const;

private:
    /** The parts of the interface that live in this module. */
    void ApplyToInterface() const;

    TSharedPtr<FTNWKCoverVisuals> Visuals;
    TSharedPtr<FTNWKScreenHost> Host;
    TSharedPtr<FTNWKRemapModel> Remap;
    FSimpleDelegate Closed;
    TSet<FName> RowsInUse;
    bool bHasBindings = false;
    bool bUnsaved = false;
};
