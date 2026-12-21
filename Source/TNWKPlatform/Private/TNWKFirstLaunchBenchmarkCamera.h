#pragma once

#include "Camera/CameraActor.h"
#include "GPUProfiler.h"
#include "TNWKPresetPicker.h"
#include "TNWKFirstLaunchBenchmarkCamera.generated.h"

class UTNWKPresetSubsystem;

/** Placed in L_Bench_FirstLaunch. Its tick runs only during a requested first-launch measurement. */
UCLASS()
class TNWKPLATFORM_API ATNWKFirstLaunchBenchmarkCamera final : public ACameraActor
{
    GENERATED_BODY()

public:
    ATNWKFirstLaunchBenchmarkCamera();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

private:
    void ReadGpuFrames(FTNWKBenchmarkResult* Result);
    bool StartPass(ETNWKPreset Preset, double Now);
    void FinishBenchmark();

    UPROPERTY(EditAnywhere, Category = "Benchmark", meta = (MakeEditWidget = "true"))
    FVector TravelOffset = FVector(15000.0, 0.0, 0.0);

    UPROPERTY(Transient)
    TObjectPtr<UTNWKPresetSubsystem> Presets;

    FRHIGPUFrameTimeHistory::FState GpuFrameCursor;
    FTNWKBenchmarkHardware Hardware;
    FTNWKBenchmarkResult LaptopPass;
    FTNWKBenchmarkResult HighPass;
    FVector StartLocation;
    double StartSeconds = 0.0;
    bool bLoggedSetup = false;
    bool bStarted = false;
    bool bHighPass = false;
};
