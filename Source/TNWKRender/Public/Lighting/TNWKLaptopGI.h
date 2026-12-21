#pragma once

#include "CoreMinimal.h"

struct FTNWKAtmosphereState;

enum class ETNWKGICandidate : uint8
{
	IrradianceFields,
	LumenLite,
	DFAOSSAO
};

enum class ETNWKGIShaderPath : uint8
{
	Unknown,
	D3D12SM5,
	D3D12SM6
};

enum class ETNWKGIStatus : uint8
{
	Unmeasured,
	Unsupported,
	Alias,
	Active
};

/** Observations from the running renderer. A preset or a CVar request is insufficient. */
struct FTNWKGIObservation
{
	ETNWKGIShaderPath ShaderPath = ETNWKGIShaderPath::Unknown;
	TOptional<bool> LumenSupported;
	TOptional<bool> MeshDistanceFieldsSupported;
	TOptional<ETNWKGICandidate> ActiveCandidate;
	bool bCookedMeshFieldsObserved = false;
	bool bSameLumenPassesObserved = false;
};

struct FTNWKGICandidateStatus
{
	ETNWKGICandidate Requested;
	ETNWKGIStatus Status;
	TOptional<ETNWKGICandidate> Effective;
	const TCHAR* Reason;
};

struct FTNWKGIBudgetSample
{
	double GIAOP95Ms = -1.0;
	double GIMemoryGB = -1.0;
};

enum class ETNWKGIBudgetResult : uint8
{
	Ineligible,
	Unmeasured,
	Invalid,
	OverBudget,
	WithinBudget
};

/** Light direction uses the direction toward the source. UE light rays travel in the opposite direction. */
struct FTNWKSunBounce
{
	FVector TowardLight = FVector::ZeroVector;
	FLinearColor Tint = FLinearColor::White;
	float IlluminanceLux = 0.f;
};

namespace TNWKLaptopGI
{
	inline constexpr double MaxGIAOP95Ms = 4.25;
	inline constexpr double MaxGIMemoryGB = 0.34;

	TNWKRENDER_API FTNWKGICandidateStatus Classify(ETNWKGICandidate Candidate, const FTNWKGIObservation& Observation);
	TNWKRENDER_API ETNWKGIBudgetResult Evaluate(const FTNWKGICandidateStatus& Candidate, const TOptional<FTNWKGIBudgetSample>& Sample);

	/** Empty output leaves the unshadowed fill off. The fraction is authored independently of presets. */
	TNWKRENDER_API TOptional<FTNWKSunBounce> ComputeSunBounce(const FTNWKAtmosphereState& Atmosphere,
		float BounceFraction, bool bLumenBounceActive);
}
