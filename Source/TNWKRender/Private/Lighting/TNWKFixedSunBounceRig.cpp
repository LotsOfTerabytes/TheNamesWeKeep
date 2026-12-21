#include "Lighting/TNWKFixedSunBounceRig.h"

#include "Atmosphere/TNWKAtmosphereState.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Lighting/TNWKSunBounceFill.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TNWKPresetSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogTNWKFixedSunBounce, Log, All);

ATNWKFixedSunBounceRig::ATNWKFixedSunBounceRig()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	Fill = CreateDefaultSubobject<UTNWKSunBounceFill>(TEXT("SunBounceFill"));
}

void ATNWKFixedSunBounceRig::BeginPlay()
{
	Super::BeginPlay();

	if (GetWorld()->GetFeatureLevel() != ERHIFeatureLevel::SM5)
	{
		UE_LOG(LogTNWKFixedSunBounce, Display, TEXT("state=skipped reason=requires_sm5"));
		return;
	}
	UDirectionalLightComponent* Sun = IsValid(BenchmarkSun) ?
		Cast<UDirectionalLightComponent>(BenchmarkSun->GetLightComponent()) : nullptr;
	if (!IsValid(Sun))
	{
		UE_LOG(LogTNWKFixedSunBounce, Warning, TEXT("state=skipped reason=missing_benchmark_sun"));
		return;
	}

	const UGameInstance* Game = GetGameInstance();
	const UTNWKPresetSubsystem* Presets = Game ? Game->GetSubsystem<UTNWKPresetSubsystem>() : nullptr;
	const int32 Cascades = Presets && Presets->GetCurrentPreset() == ETNWKPreset::Lowest ? 2 : 3;
	Sun->SetDynamicShadowCascades(Cascades);
	Sun->SetDynamicShadowDistanceMovableLight(14000.f);
	Sun->SetCascadeDistributionExponent(3.f);

	FTNWKAtmosphereState Atmosphere;
	const FRotator TowardSun = (-Sun->GetDirection()).Rotation();
	Atmosphere.SunElevationDeg = TowardSun.Pitch;
	Atmosphere.SunAzimuthDeg = FTNWKAngle(TowardSun.Yaw);
	Atmosphere.SunIlluminanceLux = Sun->IsVisible() ? Sun->Intensity : 0.f;
	Atmosphere.GroundAlbedo = GroundAlbedo;

	float AppliedFraction = BounceFraction;
#if UE_BUILD_DEVELOPMENT
	if (FParse::Param(FCommandLine::Get(), TEXT("TNWKDisableFixedSunBounce")))
	{
		AppliedFraction = 0.f;
	}
#endif
	Fill->Apply(Atmosphere, AppliedFraction, false);
	UE_LOG(LogTNWKFixedSunBounce, Display, TEXT("state=applied fill_visible=%d sun_elevation=%.3f sun_azimuth=%.3f sun_lux=%.3f fraction=%.3f"),
		Fill->IsFillVisible(), Atmosphere.SunElevationDeg, Atmosphere.SunAzimuthDeg.Degrees, Atmosphere.SunIlluminanceLux, AppliedFraction);

#if UE_BUILD_DEVELOPMENT
	if (FParse::Param(FCommandLine::Get(), TEXT("TNWKProbeCascadeCache")))
	{
		const IConsoleVariable* Cache = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Shadow.CSMCaching"));
		ProbeInitialSunRotation = BenchmarkSun->GetActorRotation();
		ProbeStartSeconds = FPlatformTime::Seconds();
		bProbeMoving = FParse::Param(FCommandLine::Get(), TEXT("TNWKRotateProbeSun"));
		SetActorTickEnabled(true);
		UE_LOG(LogTNWKFixedSunBounce, Display, TEXT("state=cascade_probe_started cache=%d moving=%d cascades=%d distance_cm=14000"),
			Cache ? Cache->GetInt() : -1, bProbeMoving, Cascades);
	}
#endif
}

void ATNWKFixedSunBounceRig::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
#if UE_BUILD_DEVELOPMENT
	const double Elapsed = FPlatformTime::Seconds() - ProbeStartSeconds;
	// One revolution per 48 real minutes, matching the day length for this cache probe.
	constexpr double SunDegreesPerSecond = 360.0 / (48.0 * 60.0);
	const double SunTravel = bProbeMoving ? SunDegreesPerSecond * Elapsed : 0.0;
	if (bProbeMoving && IsValid(BenchmarkSun))
	{
		FRotator Rotation = ProbeInitialSunRotation;
		Rotation.Yaw += SunTravel;
		BenchmarkSun->SetActorRotation(Rotation);
	}
	if (!bProbeProfileRequested && Elapsed >= 3.0)
	{
		bProbeProfileRequested = true;
		const IConsoleVariable* Cache = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Shadow.CSMCaching"));
		UE_LOG(LogTNWKFixedSunBounce, Display, TEXT("state=cascade_probe_profile elapsed=%.3f sun_travel_deg=%.4f cache=%d"),
			Elapsed, SunTravel, Cache ? Cache->GetInt() : -1);
		GEngine->Exec(GetWorld(), TEXT("ProfileGPU"));
	}
	// Leave two seconds for the render thread's capture, then stop advancing the diagnostic sun.
	if (Elapsed >= 5.0)
	{
		SetActorTickEnabled(false);
	}
#endif
}
