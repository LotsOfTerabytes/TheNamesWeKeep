#include "TNWKFramePacer.h"

#include "DynamicRHI.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "Misc/CoreDelegates.h"
#include "RHIGlobals.h"

#if PLATFORM_WINDOWS
#include "Framework/Application/SlateApplication.h"
#include "GenericPlatform/GenericWindow.h"
#include "Widgets/SWindow.h"
#include "Windows/WindowsHWrapper.h"
#endif

DEFINE_LOG_CATEGORY_STATIC(LogTNWKFramePacing, Log, All);

namespace
{
    constexpr const TCHAR* VSyncVariable = TEXT("r.VSync");
    constexpr const TCHAR* SyncIntervalVariable = TEXT("rhi.SyncInterval");
    constexpr const TCHAR* FrameCapVariable = TEXT("t.MaxFPS");

    bool CanApplyPacing()
    {
#if PLATFORM_WINDOWS
        return !GIsEditor && FApp::CanEverRender() && GDynamicRHI && !GUsingNullRHI &&
            GDynamicRHI->GetInterfaceType() == ERHIInterfaceType::D3D12;
#else
        return false;
#endif
    }

#if PLATFORM_WINDOWS
    FTNWKDisplayRefreshRate ReadDisplayRefresh(HMONITOR Monitor)
    {
        MONITORINFOEXW MonitorInfo{};
        MonitorInfo.cbSize = sizeof(MonitorInfo);
        if (!Monitor || !GetMonitorInfoW(Monitor, reinterpret_cast<MONITORINFO*>(&MonitorInfo)))
        {
            return {};
        }

        constexpr UINT32 QueryFlags = QDC_ONLY_ACTIVE_PATHS;
        for (int32 Attempt = 0; Attempt < 3; ++Attempt)
        {
            UINT32 PathCount = 0;
            UINT32 ModeCount = 0;
            if (GetDisplayConfigBufferSizes(QueryFlags, &PathCount, &ModeCount) != ERROR_SUCCESS ||
                PathCount == 0 || ModeCount == 0)
            {
                return {};
            }

            TArray<DISPLAYCONFIG_PATH_INFO> Paths;
            TArray<DISPLAYCONFIG_MODE_INFO> Modes;
            Paths.SetNumUninitialized(PathCount);
            Modes.SetNumUninitialized(ModeCount);
            const LONG Result = QueryDisplayConfig(QueryFlags, &PathCount, Paths.GetData(), &ModeCount, Modes.GetData(), nullptr);
            if (Result == ERROR_INSUFFICIENT_BUFFER)
            {
                // Windows may change the topology between the two calls.
                continue;
            }
            if (Result != ERROR_SUCCESS)
            {
                return {};
            }

            FTNWKDisplayRefreshRate Refresh;
            for (UINT32 Index = 0; Index < PathCount; ++Index)
            {
                const DISPLAYCONFIG_PATH_INFO& Path = Paths[Index];
                DISPLAYCONFIG_SOURCE_DEVICE_NAME Source{};
                Source.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME;
                Source.header.size = sizeof(Source);
                Source.header.adapterId = Path.sourceInfo.adapterId;
                Source.header.id = Path.sourceInfo.id;
                if (DisplayConfigGetDeviceInfo(&Source.header) != ERROR_SUCCESS ||
                    FCString::Stricmp(Source.viewGdiDeviceName, MonitorInfo.szDevice) != 0)
                {
                    continue;
                }

                const DISPLAYCONFIG_RATIONAL Rate = Path.targetInfo.refreshRate;
                if (Rate.Numerator == 0 || Rate.Denominator == 0 ||
                    (Refresh.Numerator != 0 &&
                    uint64(Refresh.Numerator) * Rate.Denominator != uint64(Rate.Numerator) * Refresh.Denominator))
                {
                    // A cloned source can report different timings for its targets.
                    return {};
                }
                Refresh = {Rate.Numerator, Rate.Denominator};
            }
            return Refresh;
        }
        return {};
    }
#endif
}

FTNWKFramePacer::FTNWKFramePacer(UGameInstance* InGame, UGameUserSettings* InSettings)
    : Game(InGame), Settings(InSettings)
{
    if (CanApplyPacing())
    {
        ViewportSubscription = UGameViewportClient::OnViewportCreated().AddRaw(this, &FTNWKFramePacer::QueueRefresh);
        ReactivationSubscription = FCoreDelegates::ApplicationHasReactivatedDelegate.AddRaw(this, &FTNWKFramePacer::QueueRefresh);
    }
}

FTNWKFramePacer::~FTNWKFramePacer()
{
    UGameViewportClient::OnViewportCreated().Remove(ViewportSubscription);
    FCoreDelegates::ApplicationHasReactivatedDelegate.Remove(ReactivationSubscription);
    FTSTicker::RemoveTicker(RefreshTicker);

#if PLATFORM_WINDOWS
    if (const TSharedPtr<FWindowsApplication> Application = WindowsApplication.Pin())
    {
        Application->RemoveMessageHandler(*this);
    }
#endif

    if (bApplied)
    {
        for (const TCHAR* Name : {VSyncVariable, SyncIntervalVariable, FrameCapVariable})
        {
            if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name))
            {
                Variable->Unset(ECVF_SetByGameOverride);
            }
        }
    }
}

bool FTNWKFramePacer::Apply(int32 InTargetFramesPerSecond, bool bInBenchmark)
{
    check(IsInGameThread());
    if (!bInBenchmark)
    {
        TargetFramesPerSecond = InTargetFramesPerSecond;
    }
    bBenchmark = bInBenchmark;
    return Refresh();
}

void FTNWKFramePacer::RestorePlayPacing()
{
    if (bBenchmark)
    {
        bBenchmark = false;
        Refresh();
    }
}

void FTNWKFramePacer::QueueRefresh()
{
    if (!RefreshTicker.IsValid())
    {
        RefreshTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([this](float)
        {
            RefreshTicker.Reset();
            Refresh();
            return false;
        }));
    }
}

#if PLATFORM_WINDOWS
HWND FTNWKFramePacer::GetViewportWindow() const
{
    const UGameInstance* Instance = Game.Get();
    const UGameViewportClient* Viewport = Instance ? Instance->GetGameViewportClient() : nullptr;
    const TSharedPtr<SWindow> Window = Viewport ? Viewport->GetWindow() : nullptr;
    const TSharedPtr<FGenericWindow> NativeWindow = Window ? Window->GetNativeWindow() : nullptr;
    return NativeWindow ? static_cast<HWND>(NativeWindow->GetOSWindowHandle()) : nullptr;
}

bool FTNWKFramePacer::ProcessMessage(HWND Window, uint32 Message, WPARAM WParam, LPARAM LParam, int32& OutResult)
{
    if (Message == WM_DISPLAYCHANGE || Message == WM_SETTINGCHANGE)
    {
        QueueRefresh();
    }
    else if (Message == WM_WINDOWPOSCHANGED && Window == GetViewportWindow() &&
        MonitorFromWindow(Window, MONITOR_DEFAULTTONULL) != Display)
    {
        QueueRefresh();
    }
    return false;
}
#endif

bool FTNWKFramePacer::Refresh()
{
    check(IsInGameThread());
    if (!CanApplyPacing() || TargetFramesPerSecond <= 0)
    {
        return false;
    }

    bool bHasWindow = false;
#if PLATFORM_WINDOWS
    if (HWND Window = GetViewportWindow(); Window && IsWindow(Window))
    {
        bHasWindow = true;
        Display = MonitorFromWindow(Window, MONITOR_DEFAULTTONULL);
        if (!WindowsApplication.IsValid() && FSlateApplication::IsInitialized())
        {
            const TSharedPtr<FWindowsApplication> Application =
                StaticCastSharedPtr<FWindowsApplication>(FSlateApplication::Get().GetPlatformApplication());
            if (Application)
            {
                Application->AddMessageHandler(*this);
                WindowsApplication = Application;
            }
        }
    }
    else
    {
        Display = nullptr;
    }
    if (!bBenchmark)
    {
        RefreshRate = ReadDisplayRefresh(Display);
    }
#endif

    IConsoleManager& Console = IConsoleManager::Get();
    IConsoleVariable* VSync = Console.FindConsoleVariable(VSyncVariable);
    IConsoleVariable* Interval = Console.FindConsoleVariable(SyncIntervalVariable);
    IConsoleVariable* Cap = Console.FindConsoleVariable(FrameCapVariable);
    if (!VSync || !Interval || !Cap)
    {
        UE_LOG(LogTNWKFramePacing, Warning, TEXT("No pacing applied because an engine pacing variable is unavailable."));
        return false;
    }

    const FTNWKFramePacingDecision Decision = FTNWKFramePacingPolicy::Choose(RefreshRate, TargetFramesPerSecond);
    const bool bDisplaySync = !bBenchmark && Decision.Method == ETNWKFramePacingMethod::DisplaySync;
    const int32 RequestedVSync = !bBenchmark && bHasWindow ? 1 : 0;
    const int32 RequestedInterval = bDisplaySync ? Decision.PresentInterval : RequestedVSync;
    const float RequestedCap = bBenchmark ? 0.0f : static_cast<float>(Decision.TargetFramesPerSecond);
    VSync->Set(RequestedVSync, ECVF_SetByGameOverride);
    Interval->Set(RequestedInterval, ECVF_SetByGameOverride);
    Cap->Set(RequestedCap, ECVF_SetByGameOverride);
    bApplied = true;

    const int32 EffectiveVSync = VSync->GetInt();
    const int32 EffectiveInterval = Interval->GetInt();
    const float EffectiveCap = Cap->GetFloat();
    const bool bMatches = EffectiveVSync == RequestedVSync && EffectiveInterval == RequestedInterval &&
        EffectiveCap == RequestedCap;
    if (!bBenchmark)
    {
        if (UGameUserSettings* UserSettings = Settings.Get())
        {
            UserSettings->SetVSyncEnabled(EffectiveVSync != 0);
            UserSettings->SetFrameRateLimit(EffectiveCap);
        }
    }

    const double SyncCadence = bDisplaySync && bMatches ?
        static_cast<double>(RefreshRate.Numerator) / RefreshRate.Denominator / EffectiveInterval : 0.0;
    UE_LOG(LogTNWKFramePacing, Display,
        TEXT("mode=%s applied=%d refresh=%u/%u nominal_fps=%d target_seconds=%.9f sync_cadence_fps=%.3f vsync=%d/%d sync=%d/%d cap=%.3f/%.3f (requested/effective)"),
        bBenchmark ? TEXT("benchmark_uncapped") : (bDisplaySync ? TEXT("display_sync") : TEXT("frame_time_limiter")),
        bMatches, RefreshRate.Numerator, RefreshRate.Denominator, TargetFramesPerSecond,
        bBenchmark ? 0.0 : Decision.FrameIntervalSeconds, SyncCadence,
        RequestedVSync, EffectiveVSync, RequestedInterval, EffectiveInterval, RequestedCap, EffectiveCap);
    if (!bMatches)
    {
        UE_LOG(LogTNWKFramePacing, Warning, TEXT("An engine pacing override changed the requested settings."));
    }
    if (!bBenchmark && !bDisplaySync)
    {
        UE_LOG(LogTNWKFramePacing, Display,
            TEXT("Limiter fallback does not guarantee evenly spaced display presents. VSync is requested only when a viewport window exists."));
    }
    return bMatches;
}
