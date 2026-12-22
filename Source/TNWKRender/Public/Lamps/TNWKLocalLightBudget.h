#pragma once

#include "CoreMinimal.h"

enum class ETNWKPreset : uint8;

/** How many local lights a preset draws at once. */
struct TNWKRENDER_API FTNWKLightLimits
{
	int32 Shadowed = 0;
	int32 Total = 0;

	/** Lowest 2 of 24, Laptop 4 of 48, High 12 of 120. */
	static FTNWKLightLimits For(ETNWKPreset Preset);
};

/** One local light asking to be drawn. The last three are kept by the caller between calls. */
struct TNWKRENDER_API FTNWKLightRequest
{
	/** Reach over distance: about how much of the picture it lights. */
	float ScreenSize = 0.f;
	bool bFire = false;
	bool bHero = false;
	bool bWantsShadow = false;

	bool bDrawn = false;
	bool bShadowed = false;
	double ShadowChangedAt = -1.0e9;
};

/**
 * Shares the local lights out (US-REN-02): fire first, then lamps a mission marks as hero, then the largest on
 * screen. A light keeps or loses its shadow at most once in half a second, and one that is drawn is favoured a
 * little over a newcomer, so two lamps of a size never trade places. No allocation after the first call.
 */
class TNWKRENDER_API FTNWKLocalLightBudget
{
public:
	static constexpr double ShadowHoldSeconds = 0.5;

	void Share(TArrayView<FTNWKLightRequest*> Requests, const FTNWKLightLimits& Limits, double Now);

private:
	TArray<int32> Order;
};
