#pragma once

#include "CoreMinimal.h"
#include "Atmosphere/TNWKAtmosphereTypes.h"

/** An angle in degrees that blends along the shortest arc (sun and moon azimuth, wind direction). */
struct TNWKRENDER_API FTNWKAngle
{
	float Degrees = 0.f;

	FTNWKAngle() = default;
	explicit FTNWKAngle(float InDegrees) : Degrees(InDegrees) {}

	bool operator==(const FTNWKAngle& Other) const { return Degrees == Other.Degrees; }
	bool operator!=(const FTNWKAngle& Other) const { return Degrees != Other.Degrees; }
};

namespace TNWKAtmosphereDefaults
{
	inline FLinearColor White() { return FLinearColor(1.f, 1.f, 1.f, 1.f); }
	inline FLinearColor GroundAlbedo() { return FLinearColor(0.18f, 0.2f, 0.14f, 1.f); }
	inline FLinearColor FoliageHue() { return FLinearColor(0.12f, 0.22f, 0.06f, 1.f); }
	inline FLinearColor GrassColour() { return FLinearColor(0.16f, 0.22f, 0.07f, 1.f); }
}

/**
 * Every value the director outputs, in a fixed order (X-macro: Name, Type, Default).
 *
 * The sun has three strengths. SkySunLux is what the air receives: it lights the sky, and stays up through
 * twilight and under cloud. SunClearLux is that light on open ground under a clear sky. SunIlluminanceLux is what
 * reaches the ground now, after the ridge and the clouds; SunColor is its colour there. MoonDisc is how much of the
 * moon light belongs to a visible moon (0: a soft night key with no moon in the sky). SkyLightShare is the part of
 * the sky light that reaches the place the player is in.
 *
 * The last ten are the `MPC_World` parameters. The order is part of the state hash: append new
 * fields at the end of their group and never reorder (capacity: 64 fields, 20 MPC slots).
 * There is no preset input anywhere in this list (US-REN-01 criterion 3).
 */
#define TNWK_ATMOSPHERE_FIELDS(X) \
	X(ClockMinutes,       float,        720.f) \
	X(SunElevationDeg,    float,        0.f) \
	X(SunAzimuthDeg,      FTNWKAngle,   FTNWKAngle()) \
	X(SunIlluminanceLux,  float,        0.f) \
	X(SunColor,           FLinearColor, TNWKAtmosphereDefaults::White()) \
	X(MoonElevationDeg,   float,        0.f) \
	X(MoonAzimuthDeg,     FTNWKAngle,   FTNWKAngle()) \
	X(MoonIlluminanceLux, float,        0.f) \
	X(AerosolHaze,        float,        1.f) \
	X(CloudCover,         float,        0.f) \
	X(CloudType,          int32,        0) \
	X(FogDensity,         float,        0.01f) \
	X(FogHeightFalloff,   float,        0.2f) \
	X(SkyLightIntensity,  float,        1.f) \
	X(GroundAlbedo,       FLinearColor, TNWKAtmosphereDefaults::GroundAlbedo()) \
	X(FoliageHue,         FLinearColor, TNWKAtmosphereDefaults::FoliageHue()) \
	X(GrassColour,        FLinearColor, TNWKAtmosphereDefaults::GrassColour()) \
	X(ExposureMinEV100,   float,        9.f) \
	X(ExposureMaxEV100,   float,        15.f) \
	X(SeasonLUTWeight,    float,        0.f) \
	X(WeatherLUTWeight,   float,        0.f) \
	X(OverrideWeight,     float,        0.f) \
	X(WeatherState,       int32,        0) \
	X(SeasonIndex,        int32,        0) \
	X(SkySunLux,          float,        0.f) \
	X(SunClearLux,        float,        0.f) \
	X(MoonColor,          FLinearColor, TNWKAtmosphereDefaults::White()) \
	X(MoonDisc,           float,        0.f) \
	X(SkyTint,            FLinearColor, TNWKAtmosphereDefaults::White()) \
	X(SkyLightShare,      float,        1.f) \
	X(Wetness,            float,        0.f) \
	X(SnowAmount,         float,        0.f) \
	X(SnowLine,           float,        3200.f) \
	X(WindDir,            FTNWKAngle,   FTNWKAngle()) \
	X(WindStrength,       float,        0.f) \
	X(Temperature,        float,        15.f) \
	X(FoliageSeason,      float,        0.f) \
	X(AspenGold,          float,        0.f) \
	X(DustAmount,         float,        0.f) \
	X(FireGlow,           float,        0.f)

enum class ETNWKAtmosphereField : uint8
{
#define TNWK_ATMO_ENUM(Name, Type, Default) Name,
	TNWK_ATMOSPHERE_FIELDS(TNWK_ATMO_ENUM)
#undef TNWK_ATMO_ENUM
	Count
};

inline constexpr int32 TNWKAtmosphereFieldCount = static_cast<int32>(ETNWKAtmosphereField::Count);
static_assert(TNWKAtmosphereFieldCount <= 64, "The field mask is 64 bits.");

using FTNWKAtmosphereFieldMask = uint64;

namespace TNWKAtmosphereFields
{
	constexpr FTNWKAtmosphereFieldMask Bit(ETNWKAtmosphereField Field)
	{
		return FTNWKAtmosphereFieldMask(1) << static_cast<uint8>(Field);
	}

	constexpr FTNWKAtmosphereFieldMask All =
		TNWKAtmosphereFieldCount == 64 ? ~FTNWKAtmosphereFieldMask(0) : (FTNWKAtmosphereFieldMask(1) << TNWKAtmosphereFieldCount) - 1;

	/** Sun and moon placement and light (Base, or a look override with a fixed clock). */
	constexpr FTNWKAtmosphereFieldMask Celestial =
		Bit(ETNWKAtmosphereField::SunElevationDeg) | Bit(ETNWKAtmosphereField::SunAzimuthDeg)
		| Bit(ETNWKAtmosphereField::SunIlluminanceLux) | Bit(ETNWKAtmosphereField::SunColor)
		| Bit(ETNWKAtmosphereField::MoonElevationDeg) | Bit(ETNWKAtmosphereField::MoonAzimuthDeg)
		| Bit(ETNWKAtmosphereField::MoonIlluminanceLux) | Bit(ETNWKAtmosphereField::SkySunLux)
		| Bit(ETNWKAtmosphereField::SunClearLux) | Bit(ETNWKAtmosphereField::MoonColor)
		| Bit(ETNWKAtmosphereField::MoonDisc);

	/** What cloud cover alone changes. */
	constexpr FTNWKAtmosphereFieldMask Cloud =
		Bit(ETNWKAtmosphereField::CloudCover) | Bit(ETNWKAtmosphereField::SunIlluminanceLux)
		| Bit(ETNWKAtmosphereField::MoonIlluminanceLux) | Bit(ETNWKAtmosphereField::MoonDisc)
		| Bit(ETNWKAtmosphereField::SkyLightIntensity) | Bit(ETNWKAtmosphereField::SkyTint);

	/** Fields a season profile writes. */
	constexpr FTNWKAtmosphereFieldMask Season =
		Bit(ETNWKAtmosphereField::AerosolHaze) | Bit(ETNWKAtmosphereField::GroundAlbedo)
		| Bit(ETNWKAtmosphereField::FoliageHue) | Bit(ETNWKAtmosphereField::GrassColour)
		| Bit(ETNWKAtmosphereField::SeasonLUTWeight) | Bit(ETNWKAtmosphereField::SeasonIndex)
		| Bit(ETNWKAtmosphereField::SnowLine) | Bit(ETNWKAtmosphereField::FoliageSeason)
		| Bit(ETNWKAtmosphereField::AspenGold);

	/** Fields a weather state writes. */
	constexpr FTNWKAtmosphereFieldMask Weather =
		Cloud | Bit(ETNWKAtmosphereField::CloudType) | Bit(ETNWKAtmosphereField::FogDensity)
		| Bit(ETNWKAtmosphereField::WeatherLUTWeight) | Bit(ETNWKAtmosphereField::WeatherState)
		| Bit(ETNWKAtmosphereField::Wetness) | Bit(ETNWKAtmosphereField::SnowAmount)
		| Bit(ETNWKAtmosphereField::WindDir) | Bit(ETNWKAtmosphereField::WindStrength)
		| Bit(ETNWKAtmosphereField::Temperature) | Bit(ETNWKAtmosphereField::DustAmount);

	constexpr FTNWKAtmosphereFieldMask Exposure =
		Bit(ETNWKAtmosphereField::ExposureMinEV100) | Bit(ETNWKAtmosphereField::ExposureMaxEV100);

	TNWKRENDER_API const TCHAR* GetName(ETNWKAtmosphereField Field);
}

/** OKLab helpers; colour blends in the director interpolate in OKLab (US-REN-01 technical approach). */
namespace TNWKOKLab
{
	TNWKRENDER_API FVector3f FromLinear(const FLinearColor& Linear);
	TNWKRENDER_API FLinearColor ToLinear(const FVector3f& Lab, float Alpha = 1.f);
	TNWKRENDER_API FLinearColor Lerp(const FLinearColor& A, const FLinearColor& B, float Alpha);
	TNWKRENDER_API float Distance(const FLinearColor& A, const FLinearColor& B);
}

/** Field-type operations used by the generated per-field code. */
namespace TNWKAtmosphereValue
{
	inline float Blend(float A, float B, float Alpha) { return FMath::Lerp(A, B, Alpha); }
	inline int32 Blend(int32 A, int32 B, float Alpha) { return Alpha < 0.5f ? A : B; }
	inline FLinearColor Blend(const FLinearColor& A, const FLinearColor& B, float Alpha) { return TNWKOKLab::Lerp(A, B, Alpha); }
	TNWKRENDER_API FTNWKAngle Blend(const FTNWKAngle& A, const FTNWKAngle& B, float Alpha);

	TNWKRENDER_API uint32 Hash(uint32 Seed, float Value);
	TNWKRENDER_API uint32 Hash(uint32 Seed, int32 Value);
	TNWKRENDER_API uint32 Hash(uint32 Seed, const FLinearColor& Value);
	TNWKRENDER_API uint32 Hash(uint32 Seed, const FTNWKAngle& Value);

	TNWKRENDER_API FString ToString(float Value);
	TNWKRENDER_API FString ToString(int32 Value);
	TNWKRENDER_API FString ToString(const FLinearColor& Value);
	TNWKRENDER_API FString ToString(const FTNWKAngle& Value);
}

/** `FTNWKAtmosphereState`: the director's whole output, plain data, copied without allocation. */
struct TNWKRENDER_API FTNWKAtmosphereState
{
#define TNWK_ATMO_MEMBER(Name, Type, Default) Type Name = Default;
	TNWK_ATMOSPHERE_FIELDS(TNWK_ATMO_MEMBER)
#undef TNWK_ATMO_MEMBER

	/** Stable hash over every field in declaration order (FNV-1a; -0 is hashed as +0). */
	uint32 ComputeHash() const;

	/** Copies the fields in Mask from From into To. */
	static void CopyFields(const FTNWKAtmosphereState& From, FTNWKAtmosphereState& To, FTNWKAtmosphereFieldMask Mask);

	/** Out = blend(A, B, Alpha) on the fields in Mask; other fields of Out are untouched. */
	static void BlendFields(const FTNWKAtmosphereState& A, const FTNWKAtmosphereState& B, float Alpha,
		FTNWKAtmosphereFieldMask Mask, FTNWKAtmosphereState& Out);

	/** The fields whose values differ. */
	static FTNWKAtmosphereFieldMask DiffMask(const FTNWKAtmosphereState& A, const FTNWKAtmosphereState& B);

	FString FieldToString(ETNWKAtmosphereField Field) const;
};

/** Which slot supplied each field in the last evaluation (the `tnwk.atmo.stack` view). */
struct TNWKRENDER_API FTNWKAtmosphereProvenance
{
	ETNWKAtmosphereSlot Source[TNWKAtmosphereFieldCount];
	FName LayerName[TNWKAtmosphereFieldCount];

	FTNWKAtmosphereProvenance() { Reset(); }

	void Reset();
	void Record(FTNWKAtmosphereFieldMask Mask, ETNWKAtmosphereSlot Slot, FName Layer);
	ETNWKAtmosphereSlot Get(ETNWKAtmosphereField Field) const { return Source[static_cast<int32>(Field)]; }
};
