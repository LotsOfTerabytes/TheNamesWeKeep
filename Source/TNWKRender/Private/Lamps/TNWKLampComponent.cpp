#include "Lamps/TNWKLampComponent.h"

#include "Components/MeshComponent.h"
#include "Engine/World.h"
#include "Lamps/TNWKLampSubsystem.h"
#include "Materials/MaterialInstanceDynamic.h"

UTNWKLampComponent::UTNWKLampComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetMobility(EComponentMobility::Movable);
	IntensityUnits = ELightUnits::Candelas;
	Intensity = 0.f;
	CastShadows = false;
}

void UTNWKLampComponent::SetGlass(UMeshComponent* Glass)
{
	GlassMaterial = Glass ? Cast<UMaterialInstanceDynamic>(Glass->GetMaterial(0)) : nullptr;
	if (Glass && !GlassMaterial)
	{
		GlassMaterial = Glass->CreateDynamicMaterialInstance(0);
	}
	ShownGlow = -1.f;
}

void UTNWKLampComponent::ApplyPreset()
{
	const FTNWKLampValues& Values = GetValues();
	SetIntensityUnits(ELightUnits::Candelas);
	SetLightColor(Values.Colour);
	SetAttenuationRadius(Values.Radius);
	SetSourceRadius(Values.SourceRadius);
	SetSpecularScale(Values.SpecularScale);
	// A lamp's pool of light is a few pixels across from here; its glass still shows.
	SetMaxDrawDistance(Values.Radius * 8.f);
	SetMaxDistanceFadeRange(Values.Radius * 2.f);
	Request.bHero = bHero;
	Request.bWantsShadow = bWantsShadow;
}

void UTNWKLampComponent::BeginPlay()
{
	Super::BeginPlay();
	UWorld* World = GetWorld();
	if (UTNWKLampSubsystem* Lamps = World ? World->GetSubsystem<UTNWKLampSubsystem>() : nullptr)
	{
		Lamps->Register(this);
	}
}

void UTNWKLampComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UWorld* World = GetWorld();
	if (UTNWKLampSubsystem* Lamps = World ? World->GetSubsystem<UTNWKLampSubsystem>() : nullptr)
	{
		Lamps->Unregister(this);
	}
	Super::EndPlay(EndPlayReason);
}
