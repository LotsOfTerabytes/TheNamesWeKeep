#pragma once

#include "GameFramework/Actor.h"
#include "TNWKAtmosphereRig.generated.h"

class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UPostProcessComponent;
class UStaticMeshComponent;
class USkyAtmosphereComponent;
class USkyLightComponent;
class UVolumetricCloudComponent;

/**
 * The only sun, moon, sky, cloud, fog, sky light and unbound post-process volume in a game world.
 * Every value on these components is written by UTNWKAtmosphereDirector; nothing else may set them
 * (`REN.SoleAuthority`). Place one in a map, or let the director spawn a transient one. It never ticks.
 */
UCLASS(NotBlueprintable, HideCategories = (Rendering, Physics, Collision, Input, LOD, Cooking))
class TNWKRENDER_API ATNWKAtmosphereRig : public AActor
{
	GENERATED_BODY()

public:
	ATNWKAtmosphereRig();

	UDirectionalLightComponent* GetSun() const { return Sun; }
	UDirectionalLightComponent* GetMoon() const { return Moon; }
	USkyAtmosphereComponent* GetSkyAtmosphere() const { return SkyAtmosphere; }
	UVolumetricCloudComponent* GetVolumetricCloud() const { return VolumetricCloud; }
	UExponentialHeightFogComponent* GetHeightFog() const { return HeightFog; }
	USkyLightComponent* GetSkyLight() const { return SkyLight; }
	UPostProcessComponent* GetPostProcess() const { return PostProcess; }
	/** A dome of painted cloud and stars; hidden until the director gives it its material. */
	UStaticMeshComponent* GetCloudSheet() const { return CloudSheet; }

private:
	UPROPERTY(VisibleAnywhere, Category = "Atmosphere")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "Atmosphere")
	TObjectPtr<UDirectionalLightComponent> Sun;

	UPROPERTY(VisibleAnywhere, Category = "Atmosphere")
	TObjectPtr<UDirectionalLightComponent> Moon;

	UPROPERTY(VisibleAnywhere, Category = "Atmosphere")
	TObjectPtr<USkyAtmosphereComponent> SkyAtmosphere;

	UPROPERTY(VisibleAnywhere, Category = "Atmosphere")
	TObjectPtr<UVolumetricCloudComponent> VolumetricCloud;

	UPROPERTY(VisibleAnywhere, Category = "Atmosphere")
	TObjectPtr<UExponentialHeightFogComponent> HeightFog;

	UPROPERTY(VisibleAnywhere, Category = "Atmosphere")
	TObjectPtr<USkyLightComponent> SkyLight;

	UPROPERTY(VisibleAnywhere, Category = "Atmosphere")
	TObjectPtr<UPostProcessComponent> PostProcess;

	UPROPERTY(VisibleAnywhere, Category = "Atmosphere")
	TObjectPtr<UStaticMeshComponent> CloudSheet;
};
