#include "TNWKFirstLaunchBenchmarkCamera.h"

#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "TNWKBenchmarkHardware.h"
#include "TNWKLog.h"
#include "TNWKPresetSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogTNWKBenchmark, Log, All);
DECLARE_CYCLE_STAT(TEXT("First-launch benchmark"), STAT_TNWKFirstLaunchBenchmark, STATGROUP_TNWK);

namespace
{
    constexpr double PassSeconds = 20.0;
    constexpr double FrameHistoryWarmupSeconds = 0.5;
    constexpr int32 MinimumGpuFrames = 30;

    void LogPassSetup(const TCHAR* Name, UGameInstance* Game)
    {
        FVector2D ViewportSize = FVector2D::ZeroVector;
        if (UGameViewportClient* Viewport = Game->GetGameViewportClient())
        {
            Viewport->GetViewportSize(ViewportSize);
        }
        const auto ConsoleValue = [](const TCHAR* VariableName)
        {
            const IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(VariableName);
            return Variable ? Variable->GetFloat() : -1.0f;
        };
        UE_LOG(LogTNWKBenchmark, Display,
            TEXT("Pass %s setup: viewport=%.0fx%.0f screen_percentage=%.3f max_fps=%.1f aa_method=%.0f dynamic_res_mode=%.0f memory_pool_mib=%.0f"),
            Name, ViewportSize.X, ViewportSize.Y, ConsoleValue(TEXT("r.ScreenPercentage")), ConsoleValue(TEXT("t.MaxFPS")),
            ConsoleValue(TEXT("r.AntiAliasingMethod")), ConsoleValue(TEXT("r.DynamicRes.OperationMode")),
            ConsoleValue(TEXT("r.Streaming.PoolSize")));
    }

    bool LogPass(const TCHAR* Name, const FTNWKBenchmarkResult& Pass)
    {
        double MedianMs = 0.0;
        double P95Ms = 0.0;
        const bool bValid = Pass.GpuFrameTimesMs.Num() >= MinimumGpuFrames &&
            Pass.ComputePercentiles(MedianMs, P95Ms);
        UE_LOG(LogTNWKBenchmark, Display, TEXT("Pass %s: samples=%d median_ms=%.3f p95_ms=%.3f valid=%d"),
            Name, Pass.GpuFrameTimesMs.Num(), MedianMs, P95Ms, bValid);
        return bValid;
    }
}

ATNWKFirstLaunchBenchmarkCamera::ATNWKFirstLaunchBenchmarkCamera()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
}

void ATNWKFirstLaunchBenchmarkCamera::BeginPlay()
{
    Super::BeginPlay();
    if (UGameInstance* Game = GetGameInstance())
    {
        Presets = Game->GetSubsystem<UTNWKPresetSubsystem>();
    }
    SetActorTickEnabled(Presets && Presets->IsFirstLaunchBenchmarkActive());
}

bool ATNWKFirstLaunchBenchmarkCamera::StartPass(ETNWKPreset Preset, double Now)
{
    if (!Presets->ApplyBenchmarkPass(Preset))
    {
        return false;
    }

    SetActorLocation(StartLocation);
    StartSeconds = Now;
    bLoggedSetup = false;
    ReadGpuFrames(nullptr);
    return true;
}

void ATNWKFirstLaunchBenchmarkCamera::ReadGpuFrames(FTNWKBenchmarkResult* Result)
{
    uint64 Cycles = 0;
    while (GpuFrameCursor.PopFrameCycles(Cycles) != FRHIGPUFrameTimeHistory::EResult::Empty)
    {
        if (Result && Cycles > 0)
        {
            Result->GpuFrameTimesMs.Add(FPlatformTime::ToMilliseconds64(Cycles));
        }
    }
}

void ATNWKFirstLaunchBenchmarkCamera::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    SCOPE_CYCLE_COUNTER(STAT_TNWKFirstLaunchBenchmark);
    if (!Presets->IsFirstLaunchBenchmarkActive())
    {
        SetActorTickEnabled(false);
        return;
    }

    const double Now = FPlatformTime::Seconds();
    if (!bStarted)
    {
        APlayerController* Controller = GetWorld()->GetFirstPlayerController();
        if (!Controller)
        {
            return;
        }

        StartLocation = GetActorLocation();
        Hardware = ReadBenchmarkHardware();
        UE_LOG(LogTNWKBenchmark, Display,
            TEXT("Adapter %04x: dedicated_bytes=%llu shared_bytes=%llu system_bytes=%llu dot4=%d high=%d"),
            Hardware.VendorId, Hardware.DedicatedVideoBytes, Hardware.SharedVideoBytes,
            Hardware.SystemMemoryBytes, Hardware.bSupportsDP4a, Hardware.AllowsHigh());
        Controller->SetViewTarget(this);
        bStarted = StartPass(ETNWKPreset::Laptop, Now);
        if (!bStarted)
        {
            FinishBenchmark();
        }
        return;
    }

    const double Elapsed = Now - StartSeconds;
    const double Position = FMath::Clamp(Elapsed / PassSeconds, 0.0, 1.0);
    SetActorLocation(StartLocation + GetActorRotation().RotateVector(TravelOffset) * Position);
    FTNWKBenchmarkResult& Pass = bHighPass ? HighPass : LaptopPass;
    const bool bWarm = Elapsed >= FrameHistoryWarmupSeconds;
    if (bWarm && !bLoggedSetup)
    {
        LogPassSetup(bHighPass ? TEXT("High") : TEXT("Laptop"), GetGameInstance());
        bLoggedSetup = true;
    }
    ReadGpuFrames(bWarm ? &Pass : nullptr);
    if (Elapsed < PassSeconds)
    {
        return;
    }

    if (!bHighPass && Hardware.AllowsHigh() && Presets->HasTimeForBenchmarkPass(PassSeconds))
    {
        bHighPass = StartPass(ETNWKPreset::High, Now);
        if (bHighPass)
        {
            return;
        }
    }

    FinishBenchmark();
}

void ATNWKFirstLaunchBenchmarkCamera::FinishBenchmark()
{
    SetActorTickEnabled(false);
    TOptional<FTNWKPresetPick> Pick;
    if (LogPass(TEXT("Laptop"), LaptopPass))
    {
        const bool bValidHigh = bHighPass && LogPass(TEXT("High"), HighPass);
        Pick = FTNWKPresetPicker::Choose(Hardware, LaptopPass, bValidHigh ? &HighPass : nullptr,
            Presets->GetBenchmarkTuning());
    }
    Presets->FinishFirstLaunchBenchmark(Pick);
}
