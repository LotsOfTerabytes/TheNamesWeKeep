#pragma once

#include "CoreMinimal.h"
#include "Lamps/TNWKLampPreset.h"
#include "Lamps/TNWKLocalLightBudget.h"
#include "Subsystems/WorldSubsystem.h"
#include "TNWKLampSubsystem.generated.h"

class UMeshComponent;
class UPointLightComponent;
class UTNWKAtmosphereDirector;
class UTNWKLampComponent;

/** What a lamp made in code may choose. */
struct TNWKRENDER_API FTNWKLampOptions
{
	bool bIndoors = false;
	bool bHero = false;
	bool bWantsShadow = false;
	/** Glows with the lamp through its material's `Glow` parameter. */
	UMeshComponent* Glass = nullptr;
};

/** A light the Fire System owns, counted here so fire and lamps share the preset's few shadows. */
USTRUCT()
struct FTNWKFireLight
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TWeakObjectPtr<UPointLightComponent> Light;

	FTNWKLightRequest Request;
};

/**
 * Every lamp in the world (US-REN-02): lights them at dusk and puts them out by the clock, each a little apart from
 * its neighbours, fits them to the exposure, and shares the preset's local lights between them and the fires.
 *
 *     World->GetSubsystem<UTNWKLampSubsystem>()->AddLamp(PostActor, ETNWKLampKind::BarnLantern, FVector(0, 0, 200));
 */
UCLASS()
class TNWKRENDER_API UTNWKLampSubsystem final : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Hangs a lamp on an actor. Null, with a warning, for a kind that is fire. */
	UTNWKLampComponent* AddLamp(AActor* Owner, ETNWKLampKind Kind, const FVector& RelativeLocation, const FTNWKLampOptions& Options = FTNWKLampOptions());

	/** The Fire System reports each light it makes; only its shadow is ever switched from here. */
	void AddFireLight(UPointLightComponent* Light, bool bWantsShadow);

	/** Lamps and fires being drawn, and how many of them cast shadows. */
	void CountLights(int32& OutDrawn, int32& OutShadowed) const;

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	friend class UTNWKLampComponent;
	void Register(UTNWKLampComponent* Lamp);
	void Unregister(UTNWKLampComponent* Lamp);

	/** Ten times a second: who burns, and who is drawn. */
	void Decide(const UTNWKAtmosphereDirector& Sky, const FVector& Eye);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTNWKLampComponent>> Lamps;

	UPROPERTY(Transient)
	TArray<FTNWKFireLight> Fires;

	TArray<FTNWKLightRequest*> Requests;
	FTNWKLocalLightBudget Budget;
	double Seconds = 0.0;
	double NextDecision = 0.0;
	int32 SeenCut = -1;
};
