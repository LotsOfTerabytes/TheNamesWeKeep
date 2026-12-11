#include "Atmosphere/TNWKAtmosphereState.h"

namespace
{
	constexpr uint32 FnvOffset = 2166136261u;
	constexpr uint32 FnvPrime = 16777619u;

	uint32 HashBytes(uint32 Seed, uint32 Word)
	{
		uint32 Hash = Seed;
		for (int32 Byte = 0; Byte < 4; ++Byte)
		{
			Hash ^= (Word >> (Byte * 8)) & 0xFFu;
			Hash *= FnvPrime;
		}
		return Hash;
	}

	float CubeRoot(float Value)
	{
		return FMath::Sign(Value) * FMath::Pow(FMath::Abs(Value), 1.f / 3.f);
	}
}

const TCHAR* TNWKAtmosphereFields::GetName(ETNWKAtmosphereField Field)
{
	switch (Field)
	{
#define TNWK_ATMO_NAME(Name, Type, Default) case ETNWKAtmosphereField::Name: return TEXT(#Name);
		TNWK_ATMOSPHERE_FIELDS(TNWK_ATMO_NAME)
#undef TNWK_ATMO_NAME
	default:
		return TEXT("Unknown");
	}
}

FVector3f TNWKOKLab::FromLinear(const FLinearColor& C)
{
	const float L = 0.4122214708f * C.R + 0.5363325363f * C.G + 0.0514459929f * C.B;
	const float M = 0.2119034982f * C.R + 0.6806995451f * C.G + 0.1073969566f * C.B;
	const float S = 0.0883024619f * C.R + 0.2817188376f * C.G + 0.6299787005f * C.B;
	const float L_ = CubeRoot(L);
	const float M_ = CubeRoot(M);
	const float S_ = CubeRoot(S);
	return FVector3f(
		0.2104542553f * L_ + 0.7936177850f * M_ - 0.0040720468f * S_,
		1.9779984951f * L_ - 2.4285922050f * M_ + 0.4505937099f * S_,
		0.0259040371f * L_ + 0.7827717662f * M_ - 0.8086757660f * S_);
}

FLinearColor TNWKOKLab::ToLinear(const FVector3f& Lab, float Alpha)
{
	const float L_ = Lab.X + 0.3963377774f * Lab.Y + 0.2158037573f * Lab.Z;
	const float M_ = Lab.X - 0.1055613458f * Lab.Y - 0.0638541728f * Lab.Z;
	const float S_ = Lab.X - 0.0894841775f * Lab.Y - 1.2914855480f * Lab.Z;
	const float L = L_ * L_ * L_;
	const float M = M_ * M_ * M_;
	const float S = S_ * S_ * S_;
	return FLinearColor(
		4.0767416621f * L - 3.3077115913f * M + 0.2309699292f * S,
		-1.2684380046f * L + 2.6097574011f * M - 0.3413193965f * S,
		-0.0041960863f * L - 0.7034186147f * M + 1.7076147010f * S,
		Alpha);
}

FLinearColor TNWKOKLab::Lerp(const FLinearColor& A, const FLinearColor& B, float Alpha)
{
	if (Alpha <= 0.f) { return A; }
	if (Alpha >= 1.f) { return B; }
	const FVector3f LabA = FromLinear(A);
	const FVector3f LabB = FromLinear(B);
	return ToLinear(LabA + (LabB - LabA) * Alpha, FMath::Lerp(A.A, B.A, Alpha));
}

float TNWKOKLab::Distance(const FLinearColor& A, const FLinearColor& B)
{
	return (FromLinear(A) - FromLinear(B)).Size();
}

FTNWKAngle TNWKAtmosphereValue::Blend(const FTNWKAngle& A, const FTNWKAngle& B, float Alpha)
{
	if (Alpha <= 0.f) { return A; }
	if (Alpha >= 1.f) { return B; }
	const float Delta = FMath::FindDeltaAngleDegrees(A.Degrees, B.Degrees);
	return FTNWKAngle(FMath::Fmod(A.Degrees + Delta * Alpha + 360.f, 360.f));
}

uint32 TNWKAtmosphereValue::Hash(uint32 Seed, float Value)
{
	const float Normalised = Value == 0.f ? 0.f : Value;
	uint32 Bits = 0;
	FMemory::Memcpy(&Bits, &Normalised, sizeof(Bits));
	return HashBytes(Seed, Bits);
}

uint32 TNWKAtmosphereValue::Hash(uint32 Seed, int32 Value)
{
	return HashBytes(Seed, static_cast<uint32>(Value));
}

uint32 TNWKAtmosphereValue::Hash(uint32 Seed, const FLinearColor& Value)
{
	uint32 H = Hash(Seed, Value.R);
	H = Hash(H, Value.G);
	H = Hash(H, Value.B);
	return Hash(H, Value.A);
}

uint32 TNWKAtmosphereValue::Hash(uint32 Seed, const FTNWKAngle& Value)
{
	return Hash(Seed, Value.Degrees);
}

FString TNWKAtmosphereValue::ToString(float Value) { return FString::Printf(TEXT("%.4g"), Value); }
FString TNWKAtmosphereValue::ToString(int32 Value) { return FString::Printf(TEXT("%d"), Value); }
FString TNWKAtmosphereValue::ToString(const FLinearColor& Value)
{
	return FString::Printf(TEXT("(%.3f, %.3f, %.3f)"), Value.R, Value.G, Value.B);
}
FString TNWKAtmosphereValue::ToString(const FTNWKAngle& Value) { return FString::Printf(TEXT("%.2f deg"), Value.Degrees); }

uint32 FTNWKAtmosphereState::ComputeHash() const
{
	uint32 H = FnvOffset;
#define TNWK_ATMO_HASH(Name, Type, Default) H = TNWKAtmosphereValue::Hash(H, Name);
	TNWK_ATMOSPHERE_FIELDS(TNWK_ATMO_HASH)
#undef TNWK_ATMO_HASH
	return H;
}

void FTNWKAtmosphereState::CopyFields(const FTNWKAtmosphereState& From, FTNWKAtmosphereState& To, FTNWKAtmosphereFieldMask Mask)
{
#define TNWK_ATMO_COPY(Name, Type, Default) \
	if (Mask & TNWKAtmosphereFields::Bit(ETNWKAtmosphereField::Name)) { To.Name = From.Name; }
	TNWK_ATMOSPHERE_FIELDS(TNWK_ATMO_COPY)
#undef TNWK_ATMO_COPY
}

void FTNWKAtmosphereState::BlendFields(const FTNWKAtmosphereState& A, const FTNWKAtmosphereState& B, float Alpha,
	FTNWKAtmosphereFieldMask Mask, FTNWKAtmosphereState& Out)
{
	const float Clamped = FMath::Clamp(Alpha, 0.f, 1.f);
#define TNWK_ATMO_BLEND(Name, Type, Default) \
	if (Mask & TNWKAtmosphereFields::Bit(ETNWKAtmosphereField::Name)) { Out.Name = TNWKAtmosphereValue::Blend(A.Name, B.Name, Clamped); }
	TNWK_ATMOSPHERE_FIELDS(TNWK_ATMO_BLEND)
#undef TNWK_ATMO_BLEND
}

FTNWKAtmosphereFieldMask FTNWKAtmosphereState::DiffMask(const FTNWKAtmosphereState& A, const FTNWKAtmosphereState& B)
{
	FTNWKAtmosphereFieldMask Mask = 0;
#define TNWK_ATMO_DIFF(Name, Type, Default) \
	if (!(A.Name == B.Name)) { Mask |= TNWKAtmosphereFields::Bit(ETNWKAtmosphereField::Name); }
	TNWK_ATMOSPHERE_FIELDS(TNWK_ATMO_DIFF)
#undef TNWK_ATMO_DIFF
	return Mask;
}

FString FTNWKAtmosphereState::FieldToString(ETNWKAtmosphereField Field) const
{
	switch (Field)
	{
#define TNWK_ATMO_STRING(Name, Type, Default) case ETNWKAtmosphereField::Name: return TNWKAtmosphereValue::ToString(Name);
		TNWK_ATMOSPHERE_FIELDS(TNWK_ATMO_STRING)
#undef TNWK_ATMO_STRING
	default:
		return FString();
	}
}

void FTNWKAtmosphereProvenance::Reset()
{
	for (int32 Index = 0; Index < TNWKAtmosphereFieldCount; ++Index)
	{
		Source[Index] = ETNWKAtmosphereSlot::Count;
		LayerName[Index] = NAME_None;
	}
}

void FTNWKAtmosphereProvenance::Record(FTNWKAtmosphereFieldMask Mask, ETNWKAtmosphereSlot Slot, FName Layer)
{
	for (int32 Index = 0; Index < TNWKAtmosphereFieldCount; ++Index)
	{
		if (Mask & (FTNWKAtmosphereFieldMask(1) << Index))
		{
			Source[Index] = Slot;
			LayerName[Index] = Layer;
		}
	}
}
