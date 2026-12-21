#pragma once

#include "GameFramework/Actor.h"
#include "TNWKFixedSunBounceRig.generated.h"

class ADirectionalLight;
class UTNWKSunBounceFill;

/** Drives the fallback from the fixed scene sun on the Windows SM5 M0 benchmark path. */
UCLASS()
class TNWKRENDER_API ATNWKFixedSunBounceRig : public AActor
{
	GENERATED_BODY()

public:
	ATNWKFixedSunBounceRig();

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY(EditInstanceOnly, Category = "Benchmark")
	TObjectPtr<ADirectionalLight> BenchmarkSun;

	UPROPERTY(EditInstanceOnly, Category = "Benchmark")
	FLinearColor GroundAlbedo = FLinearColor(0.24f, 0.18f, 0.13f);

	UPROPERTY(EditInstanceOnly, Category = "Benchmark", meta = (ClampMin = "0", ClampMax = "1"))
	float BounceFraction = 0.1f;

	UPROPERTY()
	TObjectPtr<UTNWKSunBounceFill> Fill;

#if UE_BUILD_DEVELOPMENT
	FRotator ProbeInitialSunRotation;
	double ProbeStartSeconds = 0.0;
	bool bProbeMoving = false;
	bool bProbeProfileRequested = false;
#endif
};
