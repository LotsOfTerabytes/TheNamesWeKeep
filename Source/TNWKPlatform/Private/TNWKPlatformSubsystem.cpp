#include "TNWKPlatformSubsystem.h"

#include "Async/Async.h"
#include "RHIGlobals.h"
#include "TNWKIntelDriverPolicy.h"

#if UE_BUILD_DEBUG || UE_BUILD_DEVELOPMENT || UE_BUILD_TEST
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#endif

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

    CheckDriverPolicy();

    PowerPoll = FTSTicker::GetCoreTicker().AddTicker(
        FTickerDelegate::CreateUObject(this, &UTNWKPlatformSubsystem::QueuePowerSample), 2.0f);
    UE_LOG(LogTNWKPlatform, Display, TEXT("Startup platform state: power=%s, thermal=%s, driver=%s, input=%s"),
        *UEnum::GetValueAsString(PowerSource), *UEnum::GetValueAsString(ThermalState),
        *DriverVersion, *UEnum::GetValueAsString(InputDevice));
}

void UTNWKPlatformSubsystem::CheckDriverPolicy()
{
    FString CheckedVersion = DriverVersion;
    uint32 CheckedVendor = GRHIVendorId;

#if UE_BUILD_DEBUG || UE_BUILD_DEVELOPMENT || UE_BUILD_TEST
    FString SimulatedVersion;
    if (FParse::Value(FCommandLine::Get(), TEXT("tnwkfakedriver="), SimulatedVersion))
    {
        // The fake applies only to the compatibility check. Telemetry and adapter identity stay real.
        CheckedVersion = MoveTemp(SimulatedVersion);
        CheckedVendor = FTNWKIntelDriverPolicy::IntelVendorId;
        UE_LOG(LogTNWKPlatform, Display, TEXT("Checking simulated Intel driver %s."), *CheckedVersion);
    }
#endif

    const ETNWKIntelDriverStatus Status = FTNWKIntelDriverPolicy::Evaluate(CheckedVendor, CheckedVersion);
    bDriverBelowMinimum = Status == ETNWKIntelDriverStatus::BelowMinimum;
    DriverWarning = FText::GetEmpty();
    if (!FTNWKIntelDriverPolicy::ShouldWarn(Status))
    {
        return;
    }

    const FText Reported = FText::FromString(CheckedVersion);
    const FText Minimum = FText::FromString(FTNWKIntelDriverPolicy::MinimumVersion.ToString());
    switch (Status)
    {
    case ETNWKIntelDriverStatus::BelowMinimum:
        DriverWarning = FText::Format(
            NSLOCTEXT("TNWK.Platform", "IntelDriverBelowMinimum",
                "Intel graphics driver {0} is below the supported minimum. Install version {1} or newer."),
            Reported, Minimum);
        break;
    case ETNWKIntelDriverStatus::KnownBad:
        DriverWarning = FText::Format(
            NSLOCTEXT("TNWK.Platform", "KnownBadIntelDriver",
                "Intel graphics driver {0} has known issues. Install a supported version at or above {1}."),
            Reported, Minimum);
        break;
    case ETNWKIntelDriverStatus::UnrecognizedVersion:
        DriverWarning = FText::Format(
            NSLOCTEXT("TNWK.Platform", "UnknownIntelDriver",
                "The Intel graphics driver version could not be checked. Install version {0} or newer."),
            Minimum);
        break;
    default:
        return;
    }
    UE_LOG(LogTNWKPlatform, Warning, TEXT("%s"), *DriverWarning.ToString());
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
