#pragma once

#include "TNWKGameInstanceSubsystem.h"
#include "Containers/Ticker.h"
#include "Templates/PimplPtr.h"
#include "TNWKPresetPicker.h"
#include "TNWKPresetSubsystem.generated.h"

class ATNWKFirstLaunchBenchmarkCamera;
class FTNWKFramePacer;
class UTNWKGameUserSettings;
class UTNWKPresetDefinition;

DECLARE_MULTICAST_DELEGATE_ThreeParams(FTNWKOnPresetChanged, ETNWKPreset, ETNWKPreset, ETNWKPresetChangeReason);
DECLARE_MULTICAST_DELEGATE_TwoParams(FTNWKOnPresetOffered, ETNWKPreset, ETNWKPresetChangeReason);

enum class ETNWKPresetSurface : uint8
{
    Gameplay,
    FrontEnd,
    Pause
};

enum class ETNWKPresetRequestResult : uint8
{
    Applied,
    Deferred,
    Unsupported,
    InvalidDefinition
};

UCLASS()
class TNWKPLATFORM_API UTNWKPresetSubsystem final : public UTNWKGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    UTNWKPresetSubsystem();
    virtual ~UTNWKPresetSubsystem() override;

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    UFUNCTION(BlueprintPure, Category = "TNWK|Platform")
    ETNWKPreset GetCurrentPreset() const { return CurrentPreset; }

    ETNWKPresetRequestResult RequestPreset(ETNWKPreset Preset, ETNWKPresetChangeReason Reason);
    void SetApplySurface(ETNWKPresetSurface Surface);
    static bool RegisterPresetSection(FName Department, const TSet<FName>& AllowList);
    static bool ValidateDefinition(const UTNWKPresetDefinition& Definition, FString& Error);

    bool NeedsFirstLaunchBenchmark() const;
    /** The startup flow calls this from the front end after shader preparation completes. */
    bool StartFirstLaunchBenchmark();

    FTNWKOnPresetChanged OnPresetChanged;
    FTNWKOnPresetOffered OnPresetOffered;

private:
    friend class ATNWKFirstLaunchBenchmarkCamera;
    friend class FTNWKPresetLookInvarianceTest;
    struct FPendingPreset
    {
        ETNWKPreset Preset;
        ETNWKPresetChangeReason Reason;
    };

    bool IsSupported(ETNWKPreset Preset) const;
    bool ApplyPreset(ETNWKPreset Preset, ETNWKPresetChangeReason Reason, bool bStartup, bool bMeasureOnly = false);
    void RecordBenchmarkRecommendation(const FTNWKPresetPick& Pick);
    void OnBenchmarkCommandLineWorldLoaded(UWorld* World);
    bool IsFirstLaunchBenchmarkActive() const { return BenchmarkReturnMap.IsSet(); }
    bool ApplyBenchmarkPass(ETNWKPreset Preset);
    bool HasTimeForBenchmarkPass(double Seconds) const;
    FTNWKPresetPickerTuning GetBenchmarkTuning() const;
    void FinishFirstLaunchBenchmark(const TOptional<FTNWKPresetPick>& Pick, bool bReturnToStartupMap = true);
    void OnPowerSourceUpdated(ETNWKPowerSource Previous, ETNWKPowerSource Current);

    UPROPERTY(Transient)
    TArray<TObjectPtr<UTNWKPresetDefinition>> Definitions;

    UPROPERTY(Transient)
    TObjectPtr<UTNWKGameUserSettings> UserSettings;

    TPimplPtr<FTNWKFramePacer> FramePacer;
    FDelegateHandle PowerSubscription;
    FString HardwareKey;
    TSet<FName> ActiveDepartmentVariables;
    TSet<FName> RestartOnlyVariables;
    TSet<FName> StartupDepartmentVariables;
    FDelegateHandle BenchmarkStartupSubscription;
    FDelegateHandle BenchmarkTravelFailure;
    FTSTicker::FDelegateHandle BenchmarkTimeout;
    TOptional<FString> BenchmarkReturnMap;
    double BenchmarkStartSeconds = 0.0;
    bool bBenchmarkAttempted = false;
    TOptional<FPendingPreset> PendingPreset;
    TOptional<ETNWKPreset> BeforeBatteryPreset;
    ETNWKPresetSurface ApplySurface = ETNWKPresetSurface::Gameplay;
    ETNWKPreset CurrentPreset = ETNWKPreset::Laptop;
};
