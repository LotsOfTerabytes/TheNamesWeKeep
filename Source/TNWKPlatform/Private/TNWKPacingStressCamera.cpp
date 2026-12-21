#include "TNWKPacingStressCamera.h"

#if UE_BUILD_DEVELOPMENT

#include "Camera/CameraComponent.h"
#include "DynamicRHI.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformProperties.h"
#include "GPUProfiler.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "MaterialDomain.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/EngineVersion.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "RHIGlobals.h"
#include "TNWKPlatformSubsystem.h"
#include "TNWKPresetSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogTNWKPacingStress, Log, All);

namespace
{
    constexpr int32 FullDurationSeconds = 600;
    constexpr double PhaseSeconds = 10.0;
    constexpr double TransitionSeconds = 0.5;
    constexpr int32 MaximumSamples = 40000;
    const FName WorkloadParameter(TEXT("WorkloadSteps"));

    enum class ESampleStatus : uint8
    {
        Settled,
        Transition,
        Disjoint,
        Invalid
    };

    struct FFrameSample
    {
        double PollTime;
        int32 Phase;
        double GPUTimeMs;
        ESampleStatus Status;
    };

    const TCHAR* ToString(ESampleStatus Status)
    {
        switch (Status)
        {
        case ESampleStatus::Settled: return TEXT("settled");
        case ESampleStatus::Transition: return TEXT("transition");
        case ESampleStatus::Disjoint: return TEXT("disjoint");
        default: return TEXT("invalid");
        }
    }

    bool ParsePositiveInteger(const FString& Value, int32 Limit, int32& Output)
    {
        if (Value.IsEmpty() || Value.Len() > 3)
        {
            return false;
        }
        for (TCHAR Character : Value)
        {
            if (Character < TEXT('0') || Character > TEXT('9'))
            {
                return false;
            }
        }
        Output = FCString::Atoi(*Value);
        return Output >= 1 && Output <= Limit;
    }

    bool ReadArguments(const TCHAR* CommandLine, int32& Duration, TStaticArray<int32, 3>& Steps)
    {
        FString Value;
        if (FParse::Value(CommandLine, TEXT("tnwkpacingstressseconds="), Value) &&
            !ParsePositiveInteger(Value, FullDurationSeconds, Duration))
        {
            return false;
        }
        if (!FParse::Value(CommandLine, TEXT("tnwkpacingsteps="), Value, /* bShouldStopOnSeparator */ false))
        {
            return true;
        }

        TArray<FString> Fields;
        Value.ParseIntoArray(Fields, TEXT(","), false);
        return Fields.Num() == 3 && ParsePositiveInteger(Fields[0], 256, Steps[0]) &&
            ParsePositiveInteger(Fields[1], 256, Steps[1]) && ParsePositiveInteger(Fields[2], 256, Steps[2]) &&
            Steps[0] < Steps[1] && Steps[1] < Steps[2];
    }

    float ConsoleValue(const TCHAR* Name)
    {
        const IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name);
        return Variable ? Variable->GetFloat() : -1.0f;
    }

    bool ReadLaptopProfile(UGameInstance& Game, FVector2D& OutViewportSize)
    {
        if (UGameViewportClient* Viewport = Game.GetGameViewportClient())
        {
            Viewport->GetViewportSize(OutViewportSize);
        }
        const UTNWKPresetSubsystem* Presets = Game.GetSubsystem<UTNWKPresetSubsystem>();
        return Presets && Presets->GetCurrentPreset() == ETNWKPreset::Laptop &&
            OutViewportSize == FVector2D(1920.0, 1080.0) &&
            FMath::IsNearlyEqual(ConsoleValue(TEXT("r.ScreenPercentage")), 100.0f * 1280.0f / 1920.0f, 0.01f) &&
            ConsoleValue(TEXT("t.MaxFPS")) == 30.0f && ConsoleValue(TEXT("r.DynamicRes.OperationMode")) == 0.0f;
    }
}

struct FTNWKPacingStressRun
{
    FRHIGPUFrameTimeHistory::FState Cursor;
    TArray<FFrameSample> Samples;
    TStaticArray<int32, 3> Steps{16, 64, 128};
    FGuid Id = FGuid::NewGuid();
    double InitDeadline = 0.0;
    double StartTime = 0.0;
    double PhaseStartTime = 0.0;
    int32 Duration = FullDurationSeconds;
    int32 Phase = INDEX_NONE;
    int32 DisjointEvents = 0;
    int32 InvalidSamples = 0;
    int32 MissingPolls = 0;
    int32 OverflowSamples = 0;
    int32 SkippedPhases = 0;
};

#endif

ATNWKPacingStressCamera::ATNWKPacingStressCamera()
{
    PrimaryActorTick.bCanEverTick = UE_BUILD_DEVELOPMENT;
    PrimaryActorTick.bStartWithTickEnabled = false;
}

ATNWKPacingStressCamera::~ATNWKPacingStressCamera() = default;

void ATNWKPacingStressCamera::BeginPlay()
{
    Super::BeginPlay();

#if UE_BUILD_DEVELOPMENT
    const TCHAR* CommandLine = FCommandLine::Get();
    if (!FParse::Param(CommandLine, TEXT("tnwkpacingstress")))
    {
        return;
    }
    if (GetWorld()->GetMapName() != TEXT("FT_PacingStress") ||
        FParse::Param(CommandLine, TEXT("tnwkfirstlaunchbenchmark")) ||
        FParse::Param(CommandLine, TEXT("tnwkrecordpso")) || FParse::Param(CommandLine, TEXT("logpso")) ||
        FParse::Param(CommandLine, TEXT("RenderOffscreen")) ||
        !FPlatformProperties::RequiresCookedData() || GIsEditor || !FApp::CanEverRender() || !GDynamicRHI ||
        GUsingNullRHI || GDynamicRHI->GetInterfaceType() != ERHIInterfaceType::D3D12 ||
        GMaxRHIShaderPlatform != SP_PCD3D_SM5)
    {
        UE_LOG(LogTNWKPacingStress, Warning,
            TEXT("state=rejected reason=requires_cooked_D3D12_SM5_fixture_without_benchmark_or_recording"));
        return;
    }

    Run = MakePimpl<FTNWKPacingStressRun>();
    float DefaultSteps = 0.0f;
    if (!ReadArguments(CommandLine, Run->Duration, Run->Steps) || !StressMaterial ||
        !StressMaterial->GetMaterial() || StressMaterial->GetMaterial()->MaterialDomain != MD_PostProcess ||
        !StressMaterial->GetScalarParameterValue(FHashedMaterialParameterInfo(WorkloadParameter), DefaultSteps))
    {
        UE_LOG(LogTNWKPacingStress, Warning, TEXT("state=rejected reason=invalid_duration_steps_or_workload_material"));
        Run.Reset();
        return;
    }
    Run->InitDeadline = FPlatformTime::Seconds() + 5.0;
    SetActorTickEnabled(true);
#endif
}

void ATNWKPacingStressCamera::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

#if UE_BUILD_DEVELOPMENT
    if (!Run)
    {
        return;
    }

    const double Now = FPlatformTime::Seconds();
    UGameInstance* Game = GetGameInstance();
    APlayerController* Controller = GetWorld()->GetFirstPlayerController();
    if (Run->Phase == INDEX_NONE)
    {
        FVector2D ViewportSize = FVector2D::ZeroVector;
        if (!Game || !Controller || !ReadLaptopProfile(*Game, ViewportSize))
        {
            if (Now < Run->InitDeadline)
            {
                return;
            }
            UE_LOG(LogTNWKPacingStress, Warning,
                TEXT("state=rejected reason=requires_active_Laptop_1080p_720p_30fps viewport=%.0fx%.0f cap=%.3f screen_pct=%.3f"),
                ViewportSize.X, ViewportSize.Y, ConsoleValue(TEXT("t.MaxFPS")), ConsoleValue(TEXT("r.ScreenPercentage")));
            FinishCapture(false, TEXT("no_laptop_profile"));
            return;
        }

        WorkloadMaterial = UMaterialInstanceDynamic::Create(StressMaterial, this);
        if (!WorkloadMaterial)
        {
            FinishCapture(false, TEXT("no_workload_material"));
            return;
        }
        GetCameraComponent()->PostProcessBlendWeight = 1.0f;
        GetCameraComponent()->AddOrUpdateBlendable(WorkloadMaterial.Get(), 1.0f);
        Controller->SetViewTarget(this);
        Run->Samples.Reserve(Run->Duration * 32);
        uint64 Cycles = 0;
        while (Run->Cursor.PopFrameCycles(Cycles) != FRHIGPUFrameTimeHistory::EResult::Empty)
        {
            // Discard history captured before applying the initial fixture phase.
        }

        const UTNWKPlatformSubsystem* Platform = Game->GetSubsystem<UTNWKPlatformSubsystem>();
        Run->StartTime = FPlatformTime::Seconds();
        UE_LOG(LogTNWKPacingStress, Display,
            TEXT("state=started run=%s mode=%s planned_seconds=%d start_monotonic_s=%.9f start_qpc_cycles=%llu preset=Laptop viewport=1920x1080 screen_pct=%.3f aa_method=%.0f upscaler=unverified cap=%.3f vsync=%.0f sync_interval=%.0f rhi=D3D12 shader_platform=PCD3D_SM5 power=%s driver=%s build=\"%s\" engine=\"%s\""),
            *Run->Id.ToString(EGuidFormats::Digits), Run->Duration == FullDurationSeconds ? TEXT("full_diagnostic") : TEXT("short_smoke"),
            Run->Duration, Run->StartTime, FPlatformTime::Cycles64(), ConsoleValue(TEXT("r.ScreenPercentage")),
            ConsoleValue(TEXT("r.AntiAliasingMethod")), ConsoleValue(TEXT("t.MaxFPS")), ConsoleValue(TEXT("r.VSync")),
            ConsoleValue(TEXT("rhi.SyncInterval")),
            Platform ? *UEnum::GetValueAsString(Platform->GetPowerSource()) : TEXT("Unknown"),
            Platform ? *Platform->GetDriverVersion() : TEXT("Unknown"), FApp::GetBuildVersion(),
            *FEngineVersion::Current().ToString());
        SetPhase(0, Run->StartTime);
        return;
    }

    const double Elapsed = Now - Run->StartTime;
    const int32 NextPhase = FMath::FloorToInt(Elapsed / PhaseSeconds);
    const bool bDurationElapsed = Elapsed >= Run->Duration;
    const bool bSwitchDue = NextPhase != Run->Phase;
    const bool bTransition = bSwitchDue || Now - Run->PhaseStartTime < TransitionSeconds || bDurationElapsed;
    uint64 Cycles = 0;
    bool bSeenFrame = false;
    for (int32 Read = 0; Read < 64; ++Read)
    {
        const FRHIGPUFrameTimeHistory::EResult Result = Run->Cursor.PopFrameCycles(Cycles);
        if (Result == FRHIGPUFrameTimeHistory::EResult::Empty)
        {
            break;
        }
        bSeenFrame = true;
        const double GPUTimeMs = FPlatformTime::ToMilliseconds64(Cycles);
        const bool bInvalid = Cycles == 0 || !FMath::IsFinite(GPUTimeMs) || GPUTimeMs <= 0.0;
        const bool bDisjoint = Result == FRHIGPUFrameTimeHistory::EResult::Disjoint;
        Run->InvalidSamples += bInvalid ? 1 : 0;
        Run->DisjointEvents += bDisjoint ? 1 : 0;
        const ESampleStatus Status = bInvalid ? ESampleStatus::Invalid : bDisjoint ? ESampleStatus::Disjoint :
            bTransition ? ESampleStatus::Transition : ESampleStatus::Settled;
        if (Run->Samples.Num() < MaximumSamples)
        {
            Run->Samples.Add({Now, Run->Phase, GPUTimeMs, Status});
        }
        else
        {
            ++Run->OverflowSamples;
        }
    }
    Run->MissingPolls += bSeenFrame ? 0 : 1;

    if (!Controller || Controller->GetViewTarget() != this)
    {
        FinishCapture(false, TEXT("camera_changed"));
    }
    else if (bDurationElapsed)
    {
        FinishCapture(true, TEXT("duration_elapsed"));
    }
    else if (bSwitchDue)
    {
        FVector2D ViewportSize = FVector2D::ZeroVector;
        if (!Game || !ReadLaptopProfile(*Game, ViewportSize))
        {
            FinishCapture(false, TEXT("laptop_profile_changed"));
            return;
        }
        Run->SkippedPhases += NextPhase - Run->Phase - 1;
        SetPhase(NextPhase, Now);
    }
#endif
}

void ATNWKPacingStressCamera::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
#if UE_BUILD_DEVELOPMENT
    if (Run)
    {
        FinishCapture(false, TEXT("world_end_play"));
    }
#endif
    Super::EndPlay(EndPlayReason);
}

#if UE_BUILD_DEVELOPMENT

void ATNWKPacingStressCamera::SetPhase(int32 PhaseIndex, double NowSeconds)
{
    Run->Phase = PhaseIndex;
    Run->PhaseStartTime = NowSeconds;
    const int32 Steps = Run->Steps[PhaseIndex % Run->Steps.Num()];
    WorkloadMaterial->SetScalarParameterValue(WorkloadParameter, static_cast<float>(Steps));
    UE_LOG(LogTNWKPacingStress, Display,
        TEXT("state=phase run=%s phase=%d steps=%d planned_monotonic_s=%.9f applied_monotonic_s=%.9f applied_qpc_cycles=%llu"),
        *Run->Id.ToString(EGuidFormats::Digits), PhaseIndex, Steps, Run->StartTime + PhaseIndex * PhaseSeconds,
        NowSeconds, FPlatformTime::Cycles64());
}

void ATNWKPacingStressCamera::FinishCapture(bool bDurationElapsed, const TCHAR* Reason)
{
    SetActorTickEnabled(false);
    if (WorkloadMaterial)
    {
        GetCameraComponent()->RemoveBlendable(WorkloadMaterial.Get());
        WorkloadMaterial = nullptr;
    }

    const FString RunId = Run->Id.ToString(EGuidFormats::Digits);
    FString Filename;
    bool bSaved = false;
    if (!Run->Samples.IsEmpty())
    {
        FString Csv = TEXT("poll_monotonic_seconds,phase,workload_steps,gpu_ms,sample_status\n");
        Csv.Reserve(Run->Samples.Num() * 52);
        TStaticArray<TArray<double>, 3> Bands;
        TArray<TStaticArray<int32, 4>> PhaseCounts;
        PhaseCounts.SetNumZeroed(Run->Phase + 1);
        for (const FFrameSample& Sample : Run->Samples)
        {
            const int32 Band = Sample.Phase % Run->Steps.Num();
            ++PhaseCounts[Sample.Phase][static_cast<uint8>(Sample.Status)];
            Csv += FString::Printf(TEXT("%.9f,%d,%d,%.6f,%s\n"),
                Sample.PollTime, Sample.Phase, Run->Steps[Band], Sample.GPUTimeMs, ToString(Sample.Status));
            if (Sample.Status == ESampleStatus::Settled)
            {
                Bands[Band].Add(Sample.GPUTimeMs);
            }
        }
        Filename = FPaths::ProjectSavedDir() / TEXT("Profiling/TNWK/PacingStress") / (RunId + TEXT(".csv"));
        bSaved = IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true) &&
            FFileHelper::SaveStringToFile(Csv, *Filename);
        for (int32 Band = 0; Band < Bands.Num(); ++Band)
        {
            TArray<double>& Times = Bands[Band];
            Times.Sort();
            const int32 Count = Times.Num();
            const double Median = Count > 0 ? (Times[(Count - 1) / 2] + Times[Count / 2]) * 0.5 : 0.0;
            const double P95 = Count > 0 ? Times[FMath::CeilToInt(Count * 0.95) - 1] : 0.0;
            UE_LOG(LogTNWKPacingStress, Display,
                TEXT("state=band_summary run=%s band=%d steps=%d settled_samples=%d median_gpu_ms=%.3f p95_gpu_ms=%.3f"),
                *RunId, Band, Run->Steps[Band], Count, Median, P95);
        }
    }
    UE_LOG(LogTNWKPacingStress, Display,
        TEXT("state=finished run=%s reason=%s full_duration=%d elapsed_requested_duration=%d samples=%d disjoint_events=%d loss_count=unknown_if_disjoint invalid_samples=%d polls_without_samples=%d overflow_samples=%d skipped_phases=%d csv_saved=%d csv=\"%s\""),
        *RunId, Reason, Run->Duration == FullDurationSeconds, bDurationElapsed, Run->Samples.Num(),
        Run->DisjointEvents, Run->InvalidSamples, Run->MissingPolls, Run->OverflowSamples, Run->SkippedPhases,
        bSaved, *Filename);
    Run.Reset();
}

#endif
