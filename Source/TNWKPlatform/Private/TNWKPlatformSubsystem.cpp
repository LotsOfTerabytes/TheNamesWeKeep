#include "TNWKPlatformSubsystem.h"

#include "RHIGlobals.h"

#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogTNWKPlatform, Log, All);

void UTNWKPlatformSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

#if PLATFORM_WINDOWS
    SYSTEM_POWER_STATUS Status{};
    if (GetSystemPowerStatus(&Status))
    {
        if (Status.ACLineStatus == 1)
        {
            PowerSource = ETNWKPowerSource::Mains;
        }
        else if (Status.ACLineStatus == 0)
        {
            PowerSource = ETNWKPowerSource::Battery;
        }
    }
#endif

    if (!GRHIAdapterInternalDriverVersion.IsEmpty())
    {
        DriverVersion = GRHIAdapterInternalDriverVersion;
    }
    else if (!GRHIAdapterUserDriverVersion.IsEmpty())
    {
        DriverVersion = GRHIAdapterUserDriverVersion;
    }

    UE_LOG(LogTNWKPlatform, Display, TEXT("Startup platform state: power=%s, thermal=%s, driver=%s, input=%s"),
        *UEnum::GetValueAsString(PowerSource), *UEnum::GetValueAsString(ThermalState),
        *DriverVersion, *UEnum::GetValueAsString(InputDevice));
}
