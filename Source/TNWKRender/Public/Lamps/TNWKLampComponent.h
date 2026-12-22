#pragma once

#include "CoreMinimal.h"
#include "Components/PointLightComponent.h"
#include "Lamps/TNWKLampPreset.h"
#include "Lamps/TNWKLocalLightBudget.h"
#include "TNWKLampComponent.generated.h"

class UMaterialInstanceDynamic;
class UMeshComponent;

/**
 * The only local light allowed in content besides the Fire System's (lint `REN.LampPreset`). It takes its light from
 * the library and its hours from the clock; UTNWKLampSubsystem runs it. Never set its intensity or colour by hand.
 */
UCLASS(ClassGroup = (TNWK), meta = (BlueprintSpawnableComponent))
class TNWKRENDER_API UTNWKLampComponent : public UPointLightComponent
{
	GENERATED_BODY()

public:
	UTNWKLampComponent(const FObjectInitializer& ObjectInitializer);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lamp")
	ETNWKLampKind Kind = ETNWKLampKind::BarnLantern;

	/** Tuned values over the library's; usually empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lamp")
	TObjectPtr<UTNWKLampPreset> Preset;

	/** In a room the player sees by lamplight, rather than outside under the night sky. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lamp")
	bool bIndoors = false;

	/** The lamp a scene is lit by: keeps its place, and its shadow, ahead of others. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lamp")
	bool bHero = false;

	/** Asks for one of the few shadows; off, because the laptop can afford four in all. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lamp")
	bool bWantsShadow = false;

	/** Auto keeps the lamp's hours. */
	UFUNCTION(BlueprintCallable, Category = "Lamp")
	void SetSwitch(ETNWKLampSwitch InSwitch) { Switch = InSwitch; }

	/** The glass or pane that glows with the lamp, through its material's scalar parameter `Glow`. */
	UFUNCTION(BlueprintCallable, Category = "Lamp")
	void SetGlass(UMeshComponent* Glass);

	const FTNWKLampValues& GetValues() const { return Preset ? Preset->Values : TNWKLamps::GetValues(Kind); }

	/** 0 out, 1 burning. */
	float GetLevel() const { return FMath::Max(Level, 0.f); }

	/** Takes size, colour and reach from the library. Called for you. */
	void ApplyPreset();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	friend class UTNWKLampSubsystem;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> GlassMaterial;

	UPROPERTY(EditAnywhere, Category = "Lamp")
	ETNWKLampSwitch Switch = ETNWKLampSwitch::Auto;

	FTNWKLightRequest Request;
	float Seed = 0.5f;
	float Level = 0.f;
	float ShownGlow = -1.f;
	bool bBurning = false;
};
