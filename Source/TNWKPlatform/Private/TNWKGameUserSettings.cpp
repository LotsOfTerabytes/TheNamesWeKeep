#include "TNWKGameUserSettings.h"

#include "HAL/FileManager.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/DefaultValueHelper.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"

#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif

namespace
{
    constexpr int32 PresetSettingsVersion = 2;
    constexpr const TCHAR* PresetSection = TEXT("TNWK.PresetSettings");

    FString GetPresetSettingsPath()
    {
        if (GGameUserSettingsIni.IsEmpty())
        {
            return {};
        }
        // UE 5.8 stores the name of this known config in GGameUserSettingsIni.
        return FPaths::ConvertRelativePathToFull(FConfigCacheIni::GetDestIniFilename(
            *GGameUserSettingsIni, nullptr, *FPaths::GeneratedConfigDir()));
    }

    bool ReadPreset(const FConfigFile& File, const TCHAR* Key, ETNWKPreset& OutPreset)
    {
        FString Text;
        int32 Value = INDEX_NONE;
        if (!File.GetString(PresetSection, Key, Text) || !FDefaultValueHelper::ParseInt(*Text, Value) ||
            Value < static_cast<int32>(ETNWKPreset::Lowest) || Value > static_cast<int32>(ETNWKPreset::High))
        {
            return false;
        }

        OutPreset = static_cast<ETNWKPreset>(Value);
        return true;
    }
}

bool FTNWKPresetPreferences::NeedsBenchmark(const FString& CurrentHardwareKey) const
{
    return HardwareKey.IsEmpty() || CurrentHardwareKey.IsEmpty() || HardwareKey != CurrentHardwareKey;
}

FTNWKPresetPreferences FTNWKPresetPreferences::Read(const FConfigFile& File)
{
    FTNWKPresetPreferences Result;
    FString VersionText;
    int32 Version = 0;
    if (!File.GetString(PresetSection, TEXT("Version"), VersionText) ||
        !FDefaultValueHelper::ParseInt(*VersionText, Version) || Version < 1 || Version > PresetSettingsVersion)
    {
        return Result;
    }

    const bool bHasChoice = ReadPreset(File, TEXT("ChosenPreset"), Result.ChosenPreset);
    FString Chosen;
    if (!bHasChoice || !File.GetString(PresetSection, TEXT("PlayerChosePreset"), Chosen) ||
        (Chosen != TEXT("True") && Chosen != TEXT("False")))
    {
        return {};
    }
    Result.bPlayerChosePreset = Chosen == TEXT("True");

    if (Version == 1)
    {
        Result.RecommendedPreset = Result.ChosenPreset;
        return Result;
    }

    if (ReadPreset(File, TEXT("RecommendedPreset"), Result.RecommendedPreset))
    {
        File.GetString(PresetSection, TEXT("HardwareKey"), Result.HardwareKey);
    }
    FString Upscaler;
    if (File.GetString(PresetSection, TEXT("RecommendedUpscaler"), Upscaler) && Upscaler == TEXT("XeSS"))
    {
        Result.RecommendedUpscaler = ETNWKUpscaler::XeSS;
    }
    return Result;
}

void FTNWKPresetPreferences::Write(FConfigFile& File) const
{
    File.SetString(PresetSection, TEXT("Version"), *LexToString(PresetSettingsVersion));
    File.SetString(PresetSection, TEXT("ChosenPreset"), *LexToString(static_cast<int32>(ChosenPreset)));
    File.SetString(PresetSection, TEXT("RecommendedPreset"), *LexToString(static_cast<int32>(RecommendedPreset)));
    File.SetString(PresetSection, TEXT("PlayerChosePreset"), bPlayerChosePreset ? TEXT("True") : TEXT("False"));
    File.SetString(PresetSection, TEXT("RecommendedUpscaler"),
        RecommendedUpscaler == ETNWKUpscaler::XeSS ? TEXT("XeSS") : TEXT("TSR"));
    File.SetString(PresetSection, TEXT("HardwareKey"), *HardwareKey);
}

void UTNWKGameUserSettings::LoadSettings(bool bForceReload)
{
    Super::LoadSettings(bForceReload);
    FConfigFile File;
    const FString Path = GetPresetSettingsPath();
    if (!Path.IsEmpty())
    {
        File.Read(Path);
    }
    Preferences = FTNWKPresetPreferences::Read(File);
}

bool UTNWKGameUserSettings::WritePresetFile(FConfigFile& File, const FString& Path)
{
    if (Path.IsEmpty() || !IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true))
    {
        return false;
    }

    FString Text;
    File.WriteToString(Text, Path);
    const FString TempPath = Path + TEXT(".") + FGuid::NewGuid().ToString(EGuidFormats::Digits) + TEXT(".tmp");
    if (!FFileHelper::SaveStringToFile(Text, *TempPath))
    {
        IFileManager::Get().Delete(*TempPath, false, false, true);
        return false;
    }

#if PLATFORM_WINDOWS
    if (MoveFileExW(*TempPath, *Path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0)
    {
        return true;
    }
#endif
    IFileManager::Get().Delete(*TempPath, false, false, true);
    return false;
}

bool UTNWKGameUserSettings::StorePresetPreferences(const FTNWKPresetPreferences& Updated)
{
    const FString Path = GetPresetSettingsPath();
    if (Path.IsEmpty())
    {
        return false;
    }

    FConfigFile File;
    if (IFileManager::Get().FileExists(*Path))
    {
        File.Read(Path);
    }

    // Give a fresh file the engine version as well as the independent preset schema version.
    // The engine may otherwise delete a custom-section-only file during settings validation.
    UpdateVersion();
    const FString EngineSection = GetClass()->GetPathName();
    File.SetString(*EngineSection, TEXT("Version"), *LexToString(Version));
    Updated.Write(File);
    if (!WritePresetFile(File, Path))
    {
        return false;
    }

    // Keep future engine settings writes from replacing our section with stale cached values.
    if (GConfig)
    {
        if (FConfigFile* CachedFile = GConfig->FindConfigFile(GGameUserSettingsIni))
        {
            CachedFile->SetString(*EngineSection, TEXT("Version"), *LexToString(Version));
            Updated.Write(*CachedFile);
        }
    }
    Preferences = Updated;
    return true;
}
