#pragma once

#include "Components/ActorComponent.h"
#include "TNWKSunBounceFill.generated.h"

class UDirectionalLightComponent;
struct FTNWKAtmosphereState;

/** Owns the single unshadowed directional fill used by a non-Lumen lighting path. */
UCLASS()
class TNWKRENDER_API UTNWKSunBounceFill : public UActorComponent
{
	GENERATED_BODY()

public:
	/** The caller provides the resolved sun and whether the active renderer path supplies bounce. */
	void Apply(const FTNWKAtmosphereState& Atmosphere, float BounceFraction, bool bLumenBounceActive);
	bool IsFillVisible() const;

protected:
	virtual void OnUnregister() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UDirectionalLightComponent> Light;
};
