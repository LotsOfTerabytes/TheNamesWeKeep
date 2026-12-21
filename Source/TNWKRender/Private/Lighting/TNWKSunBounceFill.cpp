#include "Lighting/TNWKSunBounceFill.h"

#include "Components/DirectionalLightComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Lighting/TNWKLaptopGI.h"

void UTNWKSunBounceFill::Apply(const FTNWKAtmosphereState& Atmosphere, float BounceFraction, bool bLumenBounceActive)
{
	const UWorld* World = GetWorld();
	if (!IsRegistered() || !World || !World->IsGameWorld())
	{
		return;
	}

	const TOptional<FTNWKSunBounce> Bounce = TNWKLaptopGI::ComputeSunBounce(Atmosphere, BounceFraction, bLumenBounceActive);
	if (!Bounce)
	{
		if (Light)
		{
			Light->SetVisibility(false);
		}
		return;
	}

	const bool bNewLight = !Light;
	if (bNewLight)
	{
		Light = NewObject<UDirectionalLightComponent>(GetOwner(), NAME_None, RF_Transient);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetCastShadows(false);
		Light->SetAtmosphereSunLight(false);
		Light->SetAffectReflection(false);
		Light->SetAffectGlobalIllumination(false);
		Light->SetVolumetricScatteringIntensity(0.f);
		Light->SetSpecularScale(0.f);
	}

	Light->SetWorldRotation((-Bounce->TowardLight).Rotation());
	Light->SetLightColor(Bounce->Tint);
	Light->SetIntensity(Bounce->IlluminanceLux);
	Light->SetVisibility(true);
	if (bNewLight)
	{
		Light->RegisterComponent();
	}
}

bool UTNWKSunBounceFill::IsFillVisible() const
{
	return IsValid(Light) && Light->IsRegistered() && Light->IsVisible();
}

void UTNWKSunBounceFill::OnUnregister()
{
	if (IsValid(Light))
	{
		Light->DestroyComponent();
	}
	Light = nullptr;
	Super::OnUnregister();
}
