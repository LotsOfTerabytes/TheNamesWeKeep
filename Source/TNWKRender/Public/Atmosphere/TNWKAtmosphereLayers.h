#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Atmosphere/TNWKAtmosphereState.h"
#include "Atmosphere/TNWKAtmosphereTypes.h"
#include "TNWKAtmosphereLayers.generated.h"

/** Everything the stack reads in one evaluation. Built on the stack each frame; holds pointers only. */
struct TNWKRENDER_API FTNWKAtmosphereInputs
{
	/** Game minutes since midnight, already constrained by the clock's lock. */
	float ClockMinutes = 720.f;
	FTNWKAtmosphereDate StoryDate;
	float LatitudeDeg = 40.f;

	/** Date-derived season weights (sum 1) and the values of every profile. */
	float SeasonWeights[TNWKSeasonProfileCount] = {};
	const FTNWKSeasonValues* SeasonValues[TNWKSeasonProfileCount] = {};

	/** Set by `SetSeasonProfile` (US-WLD-05): replaces the date weights as a cut. */
	const FTNWKSeasonValues* ExplicitSeason = nullptr;
	ETNWKSeasonProfileId ExplicitSeasonId = ETNWKSeasonProfileId::Spring;

	/** Free-roam weather (source, push or debug). */
	FTNWKWeatherInput Weather;
	FTNWKSurfaceAccumulation Surface;
	float FireGlow = 0.f;

	ETNWKAtmosphereLocation Location = ETNWKAtmosphereLocation::Valley;

	const FTNWKMissionLockSpec* MissionLock = nullptr;
	const FTNWKLookOverrideRequest* LookOverride = nullptr;
	float LookOverrideWeight = 0.f;
};

/** What a layer sees while it evaluates. */
struct FTNWKAtmosphereLayerContext
{
	const FTNWKAtmosphereInputs& Inputs;
	/** The state straight after the Base slot (the unweathered sun, for weather-type layers). */
	const FTNWKAtmosphereState& Base;
	/** The composed state of every slot below this one. */
	const FTNWKAtmosphereState& Below;
};

/**
 * One slot of the precedence stack. A layer may read anything but its output is merged only on the
 * fields GetDeclaredFields returns; the stack enforces that, so a layer cannot reach outside its slot.
 */
UCLASS(Abstract)
class TNWKRENDER_API UTNWKAtmosphereLayer : public UObject
{
	GENERATED_BODY()

public:
	virtual ETNWKAtmosphereSlot GetSlot() const { return ETNWKAtmosphereSlot::Base; }
	virtual FName GetLayerName() const { return GetClass()->GetFName(); }

	/** Fields this layer writes for these inputs; 0 means the layer is inactive this frame. */
	virtual FTNWKAtmosphereFieldMask GetDeclaredFields(const FTNWKAtmosphereInputs& Inputs) const { return 0; }

	/** Out starts as a copy of Context.Below. */
	virtual void Evaluate(const FTNWKAtmosphereLayerContext& Context, FTNWKAtmosphereState& Out) const {}
};

/**
 * Base: the sun, moon and clock. `TEMP_BaseLayer` (D-CH-16) until US-REN-02's solar model lands: a
 * textbook declination and hour-angle approximation at 40 deg N, good to about a degree, with simple
 * air-mass extinction for illuminance. Writes every field so each has a source.
 */
UCLASS()
class TNWKRENDER_API UTNWKAtmosphereBaseLayer : public UTNWKAtmosphereLayer
{
	GENERATED_BODY()

public:
	virtual ETNWKAtmosphereSlot GetSlot() const override { return ETNWKAtmosphereSlot::Base; }
	virtual FName GetLayerName() const override;
	virtual FTNWKAtmosphereFieldMask GetDeclaredFields(const FTNWKAtmosphereInputs& Inputs) const override;
	virtual void Evaluate(const FTNWKAtmosphereLayerContext& Context, FTNWKAtmosphereState& Out) const override;
};

UCLASS()
class TNWKRENDER_API UTNWKAtmosphereSeasonLayer : public UTNWKAtmosphereLayer
{
	GENERATED_BODY()

public:
	virtual ETNWKAtmosphereSlot GetSlot() const override { return ETNWKAtmosphereSlot::SeasonProfile; }
	virtual FTNWKAtmosphereFieldMask GetDeclaredFields(const FTNWKAtmosphereInputs& Inputs) const override;
	virtual void Evaluate(const FTNWKAtmosphereLayerContext& Context, FTNWKAtmosphereState& Out) const override;
};

UCLASS()
class TNWKRENDER_API UTNWKAtmosphereWeatherLayer : public UTNWKAtmosphereLayer
{
	GENERATED_BODY()

public:
	virtual ETNWKAtmosphereSlot GetSlot() const override { return ETNWKAtmosphereSlot::Weather; }
	virtual FTNWKAtmosphereFieldMask GetDeclaredFields(const FTNWKAtmosphereInputs& Inputs) const override;
	virtual void Evaluate(const FTNWKAtmosphereLayerContext& Context, FTNWKAtmosphereState& Out) const override;
};

/** Location volume: exposure clamps per location type (US-REN-02 owns the final `UTNWKExposureProfile`). */
UCLASS()
class TNWKRENDER_API UTNWKAtmosphereLocationLayer : public UTNWKAtmosphereLayer
{
	GENERATED_BODY()

public:
	virtual ETNWKAtmosphereSlot GetSlot() const override { return ETNWKAtmosphereSlot::LocationVolume; }
	virtual FTNWKAtmosphereFieldMask GetDeclaredFields(const FTNWKAtmosphereInputs& Inputs) const override;
	virtual void Evaluate(const FTNWKAtmosphereLayerContext& Context, FTNWKAtmosphereState& Out) const override;
};

UCLASS()
class TNWKRENDER_API UTNWKAtmosphereMissionLockLayer : public UTNWKAtmosphereLayer
{
	GENERATED_BODY()

public:
	virtual ETNWKAtmosphereSlot GetSlot() const override { return ETNWKAtmosphereSlot::MissionLock; }
	virtual FTNWKAtmosphereFieldMask GetDeclaredFields(const FTNWKAtmosphereInputs& Inputs) const override;
	virtual void Evaluate(const FTNWKAtmosphereLayerContext& Context, FTNWKAtmosphereState& Out) const override;
};

/** The top slot. Only a request the registry approved for the current mission ever reaches it. */
UCLASS()
class TNWKRENDER_API UTNWKAtmosphereLookOverrideLayer : public UTNWKAtmosphereLayer
{
	GENERATED_BODY()

public:
	virtual ETNWKAtmosphereSlot GetSlot() const override { return ETNWKAtmosphereSlot::LookOverride; }
	virtual FTNWKAtmosphereFieldMask GetDeclaredFields(const FTNWKAtmosphereInputs& Inputs) const override;
	virtual void Evaluate(const FTNWKAtmosphereLayerContext& Context, FTNWKAtmosphereState& Out) const override;
};

/** The ordered stack. Holds up to 12 layers (capacity headroom); evaluation allocates nothing. */
UCLASS()
class TNWKRENDER_API UTNWKAtmosphereStack : public UObject
{
	GENERATED_BODY()

public:
	static constexpr int32 MaxLayers = 12;

	/** Creates the six standard layers in slot order. */
	void InitialiseDefaultLayers();

	/** Inserts after any layer of the same or a lower slot. Refuses null, duplicates and a 13th layer. */
	bool AddLayer(UTNWKAtmosphereLayer* Layer);

	int32 GetNumLayers() const { return Layers.Num(); }
	const UTNWKAtmosphereLayer* GetLayer(int32 Index) const { return Layers.IsValidIndex(Index) ? Layers[Index].Get() : nullptr; }

	void Evaluate(const FTNWKAtmosphereInputs& Inputs, FTNWKAtmosphereState& OutState, FTNWKAtmosphereProvenance& OutProvenance) const;

	/** The merge rule: copies only Declared fields from LayerOut into State and records their source. */
	static void MergeLayer(const FTNWKAtmosphereState& LayerOut, FTNWKAtmosphereFieldMask Declared,
		ETNWKAtmosphereSlot Slot, FName LayerName, FTNWKAtmosphereState& State, FTNWKAtmosphereProvenance& Provenance);

private:
	UPROPERTY()
	TArray<TObjectPtr<UTNWKAtmosphereLayer>> Layers;
};

namespace TNWKAtmosphere
{
	/** `TEMP_BaseLayer` sun position: elevation above the horizon and azimuth clockwise from north, degrees. */
	TNWKRENDER_API void ComputeTempSunPosition(const FTNWKAtmosphereDate& Date, float ClockMinutes, float LatitudeDeg,
		float& OutElevationDeg, float& OutAzimuthDeg);

	/** Clear-sky direct sun at the ground for an elevation, lux. */
	TNWKRENDER_API float ComputeClearSkySunLux(float ElevationDeg);

	/** Writes sun, moon and clock fields for a time and date (shared by Base and a fixed-clock override). */
	TNWKRENDER_API void EvaluateCelestial(const FTNWKAtmosphereDate& Date, float ClockMinutes, float LatitudeDeg, FTNWKAtmosphereState& Out);

	/** Writes the weather fields from a weather input on top of the unweathered Base sun and sky light. */
	TNWKRENDER_API void ApplyWeather(const FTNWKWeatherInput& Weather, const FTNWKSurfaceAccumulation& Surface,
		const FTNWKAtmosphereState& Base, FTNWKAtmosphereState& Out);

	/** Writes the season fields from one profile's values at weight 1. */
	TNWKRENDER_API void ApplySeason(const FTNWKSeasonValues& Values, ETNWKSeasonProfileId Season, FTNWKAtmosphereState& Out);

	/** Light the ground throws back up (cd/m2), for the lower half of the sky light: the laptop has no GI to supply it. */
	TNWKRENDER_API FLinearColor ComputeGroundBounce(const FTNWKAtmosphereState& State);
	/** Extra exposure, in stops, from low sun into night. */
	TNWKRENDER_API float ComputeNightLift(float SunElevationDeg);

	/** Exterior exposure clamp (EV100) blended by sun elevation: day 9 to 15, night -3 to 5 (US-REN-02 starting values). */
	TNWKRENDER_API void ComputeExteriorExposure(float SunElevationDeg, float& OutMinEV100, float& OutMaxEV100);

	/** Cloud cover at or above this zeroes direct sun ("full overcast"). */
	inline constexpr float FullOvercast = 0.98f;
}
