#pragma once

#include "CoreMinimal.h"

struct FTNWKAtmosphereState;

/** The light on the painted cloud sheet, in cd/m2, and how bright its stars are. The sheet makes no light of its own but starlight. */
struct TNWKRENDER_API FTNWKCloudLook
{
	/** The side the sun or moon reaches. */
	FLinearColor Lit = FLinearColor::Black;
	/** The underside, lit by the sky alone. */
	FLinearColor Shade = FLinearColor::Black;
	float StarGlow = 0.f;

	static FTNWKCloudLook Compute(const FTNWKAtmosphereState& State);
};
