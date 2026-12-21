#include "TNWKPresetSubsystem.h"

#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "RHIGlobals.h"
#include "TNWKBenchmarkHardware.h"
#include "TNWKFramePacer.h"
#include "TNWKGameUserSettings.h"
#include "TNWKPlatformSubsystem.h"
#include "TNWKPresetCatalog.h"
#include "TNWKPresetPicker.h"

DEFINE_LOG_CATEGORY_STATIC(LogTNWKPresets, Log, All);

namespace
{
    constexpr double BenchmarkLimitSeconds = 45.0;

    TMap<FName, TSet<FName>>& PresetAllowLists()
    {
        static TMap<FName, TSet<FName>> Lists;
        return Lists;
    }

    void SetPresetVariable(const TCHAR* Name, const TCHAR* Value)
    {
        if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name))
        {
            Variable->Set(Value, ECVF_SetByGameOverride);
        }
    }

    void UnsetPresetVariable(FName Name)
    {
        if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(*Name.ToString()))
        {
            Variable->Unset(ECVF_SetByGameOverride);
        }
    }
}

UTNWKPresetSubsystem::UTNWKPresetSubsystem() = default;
UTNWKPresetSubsystem::~UTNWKPresetSubsystem() = default;

void UTNWKPresetSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    UTNWKPlatformSubsystem* Platform = Collection.InitializeDependency<UTNWKPlatformSubsystem>();
    if (Platform)
    {
        PowerSubscription = Platform->OnPowerSourceChanged.AddUObject(this, &UTNWKPresetSubsystem::OnPowerSourceUpdated);
        if (!GRHIAdapterName.IsEmpty() && Platform->GetDriverVersion() != TEXT("Unknown"))
        {
            HardwareKey = FString::Printf(TEXT("%04x:%04x:%08x:%s:%s"), GRHIVendorId, GRHIDeviceId,
                GRHIDeviceRevision, *GRHIAdapterName, *Platform->GetDriverVersion());
        }
    }

    const UTNWKPresetCatalog* Catalog = GetDefault<UTNWKPresetCatalog>();
    for (const TSoftObjectPtr<UTNWKPresetDefinition>& Asset : Catalog->Definitions)
    {
        if (UTNWKPresetDefinition* Loaded = Asset.LoadSynchronous())
        {
            Definitions.Add(Loaded);
        }
    }

    for (const FTNWKPresetTemplate& Template : Catalog->Templates)
    {
        if (Definitions.ContainsByPredicate([&Template](const UTNWKPresetDefinition* Definition)
            { return Definition->Preset == Template.Preset; }))
        {
            continue;
        }
        UTNWKPresetDefinition* Fallback = NewObject<UTNWKPresetDefinition>(this);
        Fallback->Preset = Template.Preset;
        Fallback->OutputResolution = Template.OutputResolution;
        Fallback->InternalResolution = Template.InternalResolution;
        Fallback->UpscalerMode = Template.UpscalerMode;
        Fallback->TargetFramesPerSecond = Template.TargetFramesPerSecond;
        Fallback->TexturePoolMiB = Template.TexturePoolMiB;
        Fallback->Scalability = Template.Scalability;
        Definitions.Add(Fallback);
    }

    for (const UTNWKPresetDefinition* Definition : Definitions)
    {
        for (const FTNWKPresetSection& Section : Definition->DepartmentSections)
        {
            for (const FTNWKPresetCVar& Override : Section.ConsoleVariables)
            {
                if (Override.bRequiresRestart)
                {
                    RestartOnlyVariables.Add(Override.Name);
                }
            }
        }
    }

    if (!GIsEditor && GEngine)
    {
        UserSettings = Cast<UTNWKGameUserSettings>(GEngine->GetGameUserSettings());
    }

    if (UserSettings)
    {
        FramePacer = MakePimpl<FTNWKFramePacer>(GetGameInstance(), UserSettings);
        const FTNWKPresetPreferences& Preferences = UserSettings->GetPresetPreferences();
        const ETNWKPreset Saved = Preferences.bPlayerChosePreset ? Preferences.ChosenPreset : Preferences.RecommendedPreset;
        ApplyPreset(IsSupported(Saved) ? Saved : ETNWKPreset::Laptop, ETNWKPresetChangeReason::Restore, true);
        if (FParse::Param(FCommandLine::Get(), TEXT("TNWKFirstLaunchBenchmark")))
        {
            BenchmarkStartupSubscription = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(
                this, &UTNWKPresetSubsystem::OnBenchmarkCommandLineWorldLoaded);
        }
    }
}

void UTNWKPresetSubsystem::Deinitialize()
{
    if (UTNWKPlatformSubsystem* Platform = GetGameInstance()->GetSubsystem<UTNWKPlatformSubsystem>())
    {
        Platform->OnPowerSourceChanged.Remove(PowerSubscription);
    }

    for (const FName Name : ActiveDepartmentVariables)
    {
        UnsetPresetVariable(Name);
    }
    for (const FName Name : StartupDepartmentVariables)
    {
        UnsetPresetVariable(Name);
    }
    ActiveDepartmentVariables.Reset();
    StartupDepartmentVariables.Reset();

    if (FramePacer)
    {
        FramePacer->RestorePlayPacing();
        FramePacer.Reset();
    }
    if (GEngine)
    {
        GEngine->OnTravelFailure().Remove(BenchmarkTravelFailure);
    }
    if (UserSettings)
    {
        for (const TCHAR* Name : {TEXT("r.ScreenPercentage"), TEXT("sg.ViewDistanceQuality"),
            TEXT("sg.AntiAliasingQuality"), TEXT("sg.TextureQuality"), TEXT("r.Streaming.PoolSize")})
        {
            UnsetPresetVariable(FName(Name));
        }
    }
    FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(BenchmarkStartupSubscription);
    FTSTicker::RemoveTicker(BenchmarkTimeout);
    OnPresetChanged.Clear();
    OnPresetOffered.Clear();
    Super::Deinitialize();
}

bool UTNWKPresetSubsystem::RegisterPresetSection(FName Department, const TSet<FName>& AllowList)
{
    check(IsInGameThread());
    if (Department.IsNone() || PresetAllowLists().Contains(Department))
    {
        return false;
    }

    for (FName Variable : AllowList)
    {
        if (UTNWKPresetDefinition::IsProtectedConsoleVariable(Variable))
        {
            UE_LOG(LogTNWKPresets, Warning, TEXT("Preset section %s cannot control protected variable %s"),
                *Department.ToString(), *Variable.ToString());
            return false;
        }
    }
    PresetAllowLists().Add(Department, AllowList);
    return true;
}

bool UTNWKPresetSubsystem::ValidateDefinition(const UTNWKPresetDefinition& Definition, FString& Error)
{
    const FIntPoint Output = Definition.OutputResolution;
    const FIntPoint Internal = Definition.InternalResolution;
    const auto ValidQuality = [](int32 Level) { return Level >= 0 && Level <= 3; };
    if (Output.X <= 0 || Output.Y <= 0 || Internal.X <= 0 || Internal.Y <= 0 ||
        Internal.X > Output.X || Internal.Y > Output.Y ||
        static_cast<int64>(Internal.X) * Output.Y != static_cast<int64>(Internal.Y) * Output.X ||
        Definition.TargetFramesPerSecond <= 0 || Definition.TexturePoolMiB <= 0 ||
        !ValidQuality(Definition.Scalability.ViewDistance) || !ValidQuality(Definition.Scalability.AntiAliasing) ||
        !ValidQuality(Definition.Scalability.Texture))
    {
        Error = FString::Printf(TEXT("Preset %s has invalid dimensions, frame target, texture pool, or quality level."),
            *Definition.GetName());
        return false;
    }

    TSet<FName> Seen;
    for (const FTNWKPresetSection& Section : Definition.DepartmentSections)
    {
        const TSet<FName>* AllowList = PresetAllowLists().Find(Section.Department);
        for (const FTNWKPresetCVar& Override : Section.ConsoleVariables)
        {
            if (!AllowList || !AllowList->Contains(Override.Name) || Seen.Contains(Override.Name) ||
                UTNWKPresetDefinition::IsProtectedConsoleVariable(Override.Name))
            {
                Error = FString::Printf(TEXT("Preset %s, department %s, variable %s. Remove the protected or duplicate override, or register the quality variable with its owner."),
                    *Definition.GetName(), *Section.Department.ToString(), *Override.Name.ToString());
                return false;
            }
            Seen.Add(Override.Name);
        }
    }
    return true;
}

bool UTNWKPresetSubsystem::IsSupported(ETNWKPreset Preset) const
{
    if (Preset != ETNWKPreset::High)
    {
        return Preset == ETNWKPreset::Lowest || Preset == ETNWKPreset::Laptop;
    }

    return ReadBenchmarkHardware().AllowsHigh();
}

ETNWKPresetRequestResult UTNWKPresetSubsystem::RequestPreset(ETNWKPreset Preset, ETNWKPresetChangeReason Reason)
{
    check(IsInGameThread());
    if (!IsSupported(Preset))
    {
        return ETNWKPresetRequestResult::Unsupported;
    }
    if (ApplySurface == ETNWKPresetSurface::Gameplay || IsFirstLaunchBenchmarkActive())
    {
        PendingPreset = FPendingPreset{Preset, Reason};
        return ETNWKPresetRequestResult::Deferred;
    }
    return ApplyPreset(Preset, Reason, false) ?
        ETNWKPresetRequestResult::Applied : ETNWKPresetRequestResult::InvalidDefinition;
}

void UTNWKPresetSubsystem::SetApplySurface(ETNWKPresetSurface Surface)
{
    check(IsInGameThread());
    ApplySurface = Surface;
    if (Surface != ETNWKPresetSurface::Gameplay && !IsFirstLaunchBenchmarkActive() && PendingPreset.IsSet())
    {
        const FPendingPreset Request = PendingPreset.GetValue();
        PendingPreset.Reset();
        RequestPreset(Request.Preset, Request.Reason);
    }
}

bool UTNWKPresetSubsystem::ApplyPreset(
    ETNWKPreset Preset, ETNWKPresetChangeReason Reason, bool bStartup, bool bMeasureOnly)
{
    const TObjectPtr<UTNWKPresetDefinition>* Found = Definitions.FindByPredicate(
        [Preset](const UTNWKPresetDefinition* Definition) { return Definition->Preset == Preset; });
    FString Error;
    if (!Found || !ValidateDefinition(**Found, Error))
    {
        UE_LOG(LogTNWKPresets, Warning, TEXT("Could not apply preset %s. %s"),
            *UEnum::GetValueAsString(Preset), Found ? *Error : TEXT("The catalog is missing a definition."));
        return false;
    }
    const UTNWKPresetDefinition& Definition = **Found;

    // Resolution and the neutral screen percentage are valid with the built-in TSR fallback.
    if (UserSettings && FApp::CanEverRender() && GDynamicRHI && !GUsingNullRHI)
    {
        UserSettings->SetScreenResolution(Definition.OutputResolution);
        UGameUserSettings::RequestResolutionChange(
            Definition.OutputResolution.X, Definition.OutputResolution.Y, UserSettings->GetFullscreenMode(), false);
    }
    const float ScreenPercentage = 100.0f * Definition.InternalResolution.X / Definition.OutputResolution.X;
    SetPresetVariable(TEXT("r.ScreenPercentage"), *LexToString(ScreenPercentage));
    const bool bBenchmarkPass = bMeasureOnly && Reason == ETNWKPresetChangeReason::Benchmark;
    const bool bPacingApplied = FramePacer && FramePacer->Apply(Definition.TargetFramesPerSecond, bBenchmarkPass);
    if (bBenchmarkPass && !bPacingApplied)
    {
        return false;
    }

    // Global illumination and post-process scalability groups can change authored intensity and grade.
    SetPresetVariable(TEXT("sg.ViewDistanceQuality"), *LexToString(Definition.Scalability.ViewDistance));
    SetPresetVariable(TEXT("sg.AntiAliasingQuality"), *LexToString(Definition.Scalability.AntiAliasing));
    // Allow the texture group to update its baseline pool, then apply the project pool last.
    UnsetPresetVariable(TEXT("r.Streaming.PoolSize"));
    SetPresetVariable(TEXT("sg.TextureQuality"), *LexToString(Definition.Scalability.Texture));

    TSet<FName> NextActive;
    for (const FTNWKPresetSection& Section : Definition.DepartmentSections)
    {
        for (const FTNWKPresetCVar& Override : Section.ConsoleVariables)
        {
            if (!RestartOnlyVariables.Contains(Override.Name))
            {
                NextActive.Add(Override.Name);
            }
        }
    }

    for (const FName Variable : ActiveDepartmentVariables)
    {
        if (!NextActive.Contains(Variable))
        {
            UnsetPresetVariable(Variable);
        }
    }

    for (const FTNWKPresetSection& Section : Definition.DepartmentSections)
    {
        for (const FTNWKPresetCVar& Override : Section.ConsoleVariables)
        {
            if (RestartOnlyVariables.Contains(Override.Name))
            {
                if (!bStartup)
                {
                    continue;
                }
                StartupDepartmentVariables.Add(Override.Name);
            }
            SetPresetVariable(*Override.Name.ToString(), *Override.Value);
        }
    }

    ActiveDepartmentVariables = MoveTemp(NextActive);
    SetPresetVariable(TEXT("r.Streaming.PoolSize"), *LexToString(Definition.TexturePoolMiB));
    if (bMeasureOnly)
    {
        return true;
    }
    const ETNWKPreset Previous = CurrentPreset;
    CurrentPreset = Preset;
    if (UserSettings && Reason == ETNWKPresetChangeReason::Player)
    {
        FTNWKPresetPreferences Updated = UserSettings->GetPresetPreferences();
        Updated.ChosenPreset = Preset;
        Updated.bPlayerChosePreset = true;
        if (!UserSettings->StorePresetPreferences(Updated))
        {
            UE_LOG(LogTNWKPresets, Warning, TEXT("Preset applied for this run, but the user settings could not be saved."));
        }
    }
    if (Previous != Preset)
    {
        OnPresetChanged.Broadcast(Previous, Preset, Reason);
    }
    return true;
}

bool UTNWKPresetSubsystem::NeedsFirstLaunchBenchmark() const
{
    return UserSettings && !HardwareKey.IsEmpty() && UserSettings->GetPresetPreferences().NeedsBenchmark(HardwareKey);
}

void UTNWKPresetSubsystem::RecordBenchmarkRecommendation(const FTNWKPresetPick& Pick)
{
    check(IsInGameThread());
    const ETNWKPreset Preset = Pick.Preset;
    if (!NeedsFirstLaunchBenchmark() || !IsSupported(Preset))
    {
        return;
    }

    FTNWKPresetPreferences Updated = UserSettings->GetPresetPreferences();
    Updated.RecommendedPreset = Preset;
    Updated.RecommendedUpscaler = Pick.PreferredUpscaler;
    Updated.HardwareKey = HardwareKey;
    if (!UserSettings->StorePresetPreferences(Updated))
    {
        UE_LOG(LogTNWKPresets, Warning, TEXT("The first-launch benchmark result could not be saved."));
    }

    if (Updated.bPlayerChosePreset)
    {
        OnPresetOffered.Broadcast(Preset, ETNWKPresetChangeReason::Benchmark);
    }
    else
    {
        RequestPreset(Preset, ETNWKPresetChangeReason::Benchmark);
    }
}

bool UTNWKPresetSubsystem::StartFirstLaunchBenchmark()
{
    check(IsInGameThread());
    UWorld* World = GetWorld();
    if (!World || ApplySurface != ETNWKPresetSurface::FrontEnd || !NeedsFirstLaunchBenchmark() ||
        bBenchmarkAttempted || !FApp::CanEverRender() || !GDynamicRHI || GUsingNullRHI)
    {
        return false;
    }

    const TSoftObjectPtr<UWorld>& Asset = GetDefault<UTNWKPresetCatalog>()->FirstLaunchBenchmarkMap;
    const FString BenchmarkMap = Asset.ToSoftObjectPath().GetLongPackageName();
    const FString ReturnMap = World->GetPackage()->GetName();
    if (BenchmarkMap.IsEmpty() || BenchmarkMap == ReturnMap || !FPackageName::DoesPackageExist(BenchmarkMap))
    {
        UE_LOG(LogTNWKPresets, Warning, TEXT("The first-launch benchmark map is unavailable."));
        return false;
    }

    bBenchmarkAttempted = true;
    BenchmarkReturnMap = ReturnMap;
    BenchmarkStartSeconds = FPlatformTime::Seconds();
    BenchmarkTravelFailure = GEngine->OnTravelFailure().AddWeakLambda(this,
        [this](UWorld* FailedWorld, ETravelFailure::Type, const FString& Error)
        {
            if (!FailedWorld || FailedWorld->GetGameInstance() == GetGameInstance())
            {
                UE_LOG(LogTNWKPresets, Warning, TEXT("First-launch benchmark travel failed. %s"), *Error);
                FinishFirstLaunchBenchmark({}, false);
            }
        });
    BenchmarkTimeout = FTSTicker::GetCoreTicker().AddTicker(
        FTickerDelegate::CreateWeakLambda(this, [this](float)
        {
            BenchmarkTimeout.Reset();
            FinishFirstLaunchBenchmark({});
            return false;
        }), BenchmarkLimitSeconds);
    UE_LOG(LogTNWKPresets, Display, TEXT("Starting first-launch benchmark in %s"), *BenchmarkMap);
    UGameplayStatics::OpenLevelBySoftObjectPtr(World, Asset);
    return true;
}

void UTNWKPresetSubsystem::OnBenchmarkCommandLineWorldLoaded(UWorld* World)
{
    if (World && World->GetGameInstance() == GetGameInstance())
    {
        FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(BenchmarkStartupSubscription);
        SetApplySurface(ETNWKPresetSurface::FrontEnd);
        StartFirstLaunchBenchmark();
    }
}

bool UTNWKPresetSubsystem::ApplyBenchmarkPass(ETNWKPreset Preset)
{
    return IsFirstLaunchBenchmarkActive() && IsSupported(Preset) &&
        ApplyPreset(Preset, ETNWKPresetChangeReason::Benchmark, false, true);
}

bool UTNWKPresetSubsystem::HasTimeForBenchmarkPass(double Seconds) const
{
    return FPlatformTime::Seconds() - BenchmarkStartSeconds + Seconds < BenchmarkLimitSeconds;
}

FTNWKPresetPickerTuning UTNWKPresetSubsystem::GetBenchmarkTuning() const
{
    if (const UTNWKPresetPickerTuningAsset* Tuning = GetDefault<UTNWKPresetCatalog>()->PickerTuning.LoadSynchronous())
    {
        return Tuning->ToTuning();
    }
    return {};
}

void UTNWKPresetSubsystem::FinishFirstLaunchBenchmark(const TOptional<FTNWKPresetPick>& Pick, bool bReturnToStartupMap)
{
    if (!IsFirstLaunchBenchmarkActive())
    {
        return;
    }

    const FString ReturnMap = BenchmarkReturnMap.GetValue();
    BenchmarkReturnMap.Reset();
    FTSTicker::RemoveTicker(BenchmarkTimeout);
    BenchmarkTimeout.Reset();
    GEngine->OnTravelFailure().Remove(BenchmarkTravelFailure);
    BenchmarkTravelFailure.Reset();
    if (!ApplyPreset(CurrentPreset, ETNWKPresetChangeReason::Restore, false, true) && FramePacer)
    {
        FramePacer->RestorePlayPacing();
    }
    const double Elapsed = FPlatformTime::Seconds() - BenchmarkStartSeconds;
    if (Pick.IsSet() && Elapsed <= BenchmarkLimitSeconds)
    {
        RecordBenchmarkRecommendation(Pick.GetValue());
        UE_LOG(LogTNWKPresets, Display, TEXT("First-launch benchmark finished in %.3f s: preset=%s upscaler=%s"),
            Elapsed, *UEnum::GetValueAsString(Pick->Preset),
            Pick->PreferredUpscaler == ETNWKUpscaler::XeSS ? TEXT("XeSS") : TEXT("TSR"));
    }
    else
    {
        UE_LOG(LogTNWKPresets, Warning, TEXT("First-launch benchmark ended without a valid measurement after %.3f s."), Elapsed);
    }

    SetApplySurface(ApplySurface);
    if (UWorld* World = GetWorld(); bReturnToStartupMap && World && World->GetPackage()->GetName() != ReturnMap)
    {
        UGameplayStatics::OpenLevel(World, FName(*ReturnMap));
    }
}

void UTNWKPresetSubsystem::OnPowerSourceUpdated(ETNWKPowerSource Previous, ETNWKPowerSource Current)
{
    if (Current == ETNWKPowerSource::Battery && CurrentPreset == ETNWKPreset::Laptop)
    {
        BeforeBatteryPreset = CurrentPreset;
        OnPresetOffered.Broadcast(ETNWKPreset::Lowest, ETNWKPresetChangeReason::Battery);
    }
    else if (Current == ETNWKPowerSource::Mains && BeforeBatteryPreset.IsSet())
    {
        if (PendingPreset.IsSet() && PendingPreset->Reason == ETNWKPresetChangeReason::Battery)
        {
            PendingPreset.Reset();
        }

        const ETNWKPreset Restore = BeforeBatteryPreset.GetValue();
        BeforeBatteryPreset.Reset();
        if (CurrentPreset != Restore)
        {
            OnPresetOffered.Broadcast(Restore, ETNWKPresetChangeReason::Restore);
        }
    }
}
