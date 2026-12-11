#pragma once

#include "TNWKGameInstanceSubsystem.h"
#include "TNWKPlatformTypes.h"
#include "TNWKPlatformSubsystem.generated.h"

/** Read-only startup snapshot. Polling and input-device tracking have separate owners in the backlog. */
UCLASS()
class TNWKPLATFORM_API UTNWKPlatformSubsystem final : public UTNWKGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    UFUNCTION(BlueprintPure, Category = "TNWK|Platform")
    ETNWKPowerSource GetPowerSource() const { return PowerSource; }

    UFUNCTION(BlueprintPure, Category = "TNWK|Platform")
    ETNWKThermalState GetThermalState() const { return ThermalState; }

    UFUNCTION(BlueprintPure, Category = "TNWK|Platform")
    FString GetDriverVersion() const { return DriverVersion; }

    UFUNCTION(BlueprintPure, Category = "TNWK|Platform")
    ETNWKInputDevice GetInputDevice() const { return InputDevice; }

private:
    ETNWKPowerSource PowerSource = ETNWKPowerSource::Unknown;
    ETNWKThermalState ThermalState = ETNWKThermalState::Unknown;
    ETNWKInputDevice InputDevice = ETNWKInputDevice::Unknown;
    FString DriverVersion = TEXT("Unknown");
};
