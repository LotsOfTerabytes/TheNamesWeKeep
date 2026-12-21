#pragma once

#include "Containers/Ticker.h"
#include "TNWKGameInstanceSubsystem.h"
#include "TNWKPlatformTypes.h"
#include "TNWKPlatformSubsystem.generated.h"

DECLARE_MULTICAST_DELEGATE_TwoParams(FTNWKOnPowerSourceChanged, ETNWKPowerSource, ETNWKPowerSource);

UCLASS()
class TNWKPLATFORM_API UTNWKPlatformSubsystem final : public UTNWKGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    UFUNCTION(BlueprintPure, Category = "TNWK|Platform")
    ETNWKPowerSource GetPowerSource() const { return PowerSource; }

    UFUNCTION(BlueprintPure, Category = "TNWK|Platform")
    ETNWKThermalState GetThermalState() const { return ThermalState; }

    UFUNCTION(BlueprintPure, Category = "TNWK|Platform")
    FString GetDriverVersion() const { return DriverVersion; }

    UFUNCTION(BlueprintPure, Category = "TNWK|Platform")
    bool IsDriverBelowMinimum() const { return bDriverBelowMinimum; }

    UFUNCTION(BlueprintPure, Category = "TNWK|Platform")
    FText GetDriverWarning() const { return DriverWarning; }

    UFUNCTION(BlueprintPure, Category = "TNWK|Platform")
    ETNWKInputDevice GetInputDevice() const { return InputDevice; }

    FTNWKOnPowerSourceChanged OnPowerSourceChanged;

private:
    static ETNWKPowerSource ReadPowerSource();
    void CheckDriverPolicy();
    bool QueuePowerSample(float Elapsed);
    void ApplyPowerSample(ETNWKPowerSource Sample);

    FTSTicker::FDelegateHandle PowerPoll;
    bool bSampling = false;
    ETNWKPowerSource PowerSource = ETNWKPowerSource::Unknown;
    ETNWKThermalState ThermalState = ETNWKThermalState::Unknown;
    ETNWKInputDevice InputDevice = ETNWKInputDevice::Unknown;
    FString DriverVersion = TEXT("Unknown");
    FText DriverWarning;
    bool bDriverBelowMinimum = false;
};
