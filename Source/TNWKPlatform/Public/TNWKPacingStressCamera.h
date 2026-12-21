#pragma once

#include "Camera/CameraActor.h"
#include "Templates/PimplPtr.h"
#include "TNWKPacingStressCamera.generated.h"

class UMaterialInterface;
class UMaterialInstanceDynamic;
struct FTNWKPacingStressRun;

/** Opt-in diagnostic renderer for the Development-only FT_PacingStress fixture. */
UCLASS()
class TNWKPLATFORM_API ATNWKPacingStressCamera final : public ACameraActor
{
    GENERATED_BODY()

public:
    ATNWKPacingStressCamera();
    virtual ~ATNWKPacingStressCamera() override;
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    UPROPERTY(EditAnywhere, Category = "Pacing Stress")
    TObjectPtr<UMaterialInterface> StressMaterial;

private:
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> WorkloadMaterial;

#if UE_BUILD_DEVELOPMENT
    void SetPhase(int32 PhaseIndex, double NowSeconds);
    void FinishCapture(bool bDurationElapsed, const TCHAR* Reason);
    TPimplPtr<FTNWKPacingStressRun> Run;
#endif
};
