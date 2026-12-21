#pragma once

#include "GameFramework/GameUserSettings.h"
#include "TNWKPresetPicker.h"
#include "TNWKGameUserSettings.generated.h"

class FConfigFile;

struct TNWKPLATFORM_API FTNWKPresetPreferences
{
    ETNWKPreset ChosenPreset = ETNWKPreset::Laptop;
    ETNWKPreset RecommendedPreset = ETNWKPreset::Laptop;
    ETNWKUpscaler RecommendedUpscaler = ETNWKUpscaler::TSR;
    FString HardwareKey;
    bool bPlayerChosePreset = false;

    bool NeedsBenchmark(const FString& CurrentHardwareKey) const;
    static FTNWKPresetPreferences Read(const FConfigFile& File);
    void Write(FConfigFile& File) const;
};

UCLASS()
class TNWKPLATFORM_API UTNWKGameUserSettings final : public UGameUserSettings
{
    GENERATED_BODY()

public:
    virtual void LoadSettings(bool bForceReload = false) override;

    const FTNWKPresetPreferences& GetPresetPreferences() const { return Preferences; }
    bool StorePresetPreferences(const FTNWKPresetPreferences& Updated);

private:
    friend class FTNWKSettingsMigrationTest;
    static bool WritePresetFile(FConfigFile& File, const FString& Path);

    FTNWKPresetPreferences Preferences;
};
