#include "TNWKPlatformSubsystem.h"

#include "Async/Async.h"
#include "RHIGlobals.h"

#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogTNWKPlatform, Log, All);

ETNWKPowerSource UTNWKPlatformSubsystem::ReadPowerSource()
{
#if PLATFORM_WINDOWS
    SYSTEM_POWER_STATUS Status{};
    if (GetSystemPowerStatus(&Status))
    {
        if (Status.ACLineStatus == 1)
        {
            return ETNWKPowerSource::Mains;
        }
        if (Status.ACLineStatus == 0)
        {
            return ETNWKPowerSource::Battery;
        }
    }
#endif
    return ETNWKPowerSource::Unknown;
}

void UTNWKPlatformSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    PowerSource = ReadPowerSource();

    if (!GRHIAdapterInternalDriverVersion.IsEmpty())
    {
        DriverVersion = GRHIAdapterInternalDriverVersion;
    }
    else if (!GRHIAdapterUserDriverVersion.IsEmpty())
    {
        DriverVersion = GRHIAdapterUserDriverVersion;
    }

    PowerPoll = FTSTicker::GetCoreTicker().AddTicker(
        FTickerDelegate::CreateUObject(this, &UTNWKPlatformSubsystem::QueuePowerSample), 2.0f);
    UE_LOG(LogTNWKPlatform, Display, TEXT("Startup platform state: power=%s, thermal=%s, driver=%s, input=%s"),
        *UEnum::GetValueAsString(PowerSource), *UEnum::GetValueAsString(ThermalState),
        *DriverVersion, *UEnum::GetValueAsString(InputDevice));
}

void UTNWKPlatformSubsystem::Deinitialize()
{
    FTSTicker::RemoveTicker(PowerPoll);
    PowerPoll.Reset();
    OnPowerSourceChanged.Clear();
    Super::Deinitialize();
}

bool UTNWKPlatformSubsystem::QueuePowerSample(float Elapsed)
{
    if (!bSampling)
    {
        bSampling = true;
        const TWeakObjectPtr<UTNWKPlatformSubsystem> WeakThis(this);
        Async(EAsyncExecution::ThreadPool, [WeakThis]()
        {
            const ETNWKPowerSource Sample = ReadPowerSource();
            AsyncTask(ENamedThreads::GameThread, [WeakThis, Sample]()
            {
                if (UTNWKPlatformSubsystem* Platform = WeakThis.Get(); Platform && Platform->PowerPoll.IsValid())
                {
                    Platform->ApplyPowerSample(Sample);
                }
            });
        });
    }
    return true;
}

void UTNWKPlatformSubsystem::ApplyPowerSample(ETNWKPowerSource Sample)
{
    bSampling = false;
    if (PowerSource != Sample)
    {
        const ETNWKPowerSource Previous = PowerSource;
        PowerSource = Sample;
        OnPowerSourceChanged.Broadcast(Previous, PowerSource);
    }
}
