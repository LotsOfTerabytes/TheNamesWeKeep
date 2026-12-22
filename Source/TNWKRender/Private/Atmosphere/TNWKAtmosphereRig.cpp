#include "Atmosphere/TNWKAtmosphereRig.h"

#include "Atmosphere/TNWKSolarModel.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

ATNWKAtmosphereRig::ATNWKAtmosphereRig()
{
	PrimaryActorTick.bCanEverTick = false;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	SetRootComponent(Root);

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(Root);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetUsingAbsoluteRotation(true);
	Sun->SetAtmosphereSunLight(true);
	Sun->SetAtmosphereSunLightIndex(0);
	Sun->SetForwardShadingPriority(1); // Fog and water take the sun while both are up.
	Sun->SetCastShadows(true);

	// The moon never casts shadows on the laptop's cascade budget (US-REN-03 owns cascades).
	Moon = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Moon"));
	Moon->SetupAttachment(Root);
	Moon->SetMobility(EComponentMobility::Movable);
	Moon->SetUsingAbsoluteRotation(true);
	Moon->SetAtmosphereSunLight(true);
	Moon->SetAtmosphereSunLightIndex(1);
	Moon->SetForwardShadingPriority(0);
	Moon->SetCastShadows(false);

	SkyAtmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("SkyAtmosphere"));
	SkyAtmosphere->SetupAttachment(Root);
	SkyAtmosphere->TransmittanceMinLightElevationAngle = TNWKSolarLight::MinGroundColourElevationDeg;

	// Visible only when the director routes clouds to it (preset choice) and a cloud material exists.
	VolumetricCloud = CreateDefaultSubobject<UVolumetricCloudComponent>(TEXT("VolumetricCloud"));
	VolumetricCloud->SetupAttachment(Root);
	VolumetricCloud->SetVisibility(false);

	HeightFog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("HeightFog"));
	HeightFog->SetupAttachment(Root);

	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(Root);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->bRealTimeCapture = true;

	PostProcess = CreateDefaultSubobject<UPostProcessComponent>(TEXT("PostProcess"));
	PostProcess->SetupAttachment(Root);
	PostProcess->bUnbound = true;
	PostProcess->Priority = 1000.f;
	PostProcess->BlendWeight = 1.f;

	// 20 km across the sky, behind every hill and far inside the far plane. The sphere is 50 cm in radius.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Dome(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	CloudSheet = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CloudSheet"));
	CloudSheet->SetupAttachment(Root);
	CloudSheet->SetMobility(EComponentMobility::Movable);
	CloudSheet->SetStaticMesh(Dome.Object);
	CloudSheet->SetRelativeScale3D(FVector(40000.0));
	CloudSheet->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CloudSheet->SetGenerateOverlapEvents(false);
	CloudSheet->SetCastShadow(false);
	CloudSheet->SetReceivesDecals(false);
	CloudSheet->bAffectDistanceFieldLighting = false;
	CloudSheet->TranslucencySortPriority = -1000;
	CloudSheet->SetVisibility(false);
}
