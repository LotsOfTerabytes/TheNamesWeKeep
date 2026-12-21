#include "Lighting/TNWKLaptopGI.h"

#include "Atmosphere/TNWKAtmosphereState.h"

FTNWKGICandidateStatus TNWKLaptopGI::Classify(ETNWKGICandidate Candidate, const FTNWKGIObservation& Observation)
{
	if (Candidate == ETNWKGICandidate::DFAOSSAO)
	{
		if (Observation.MeshDistanceFieldsSupported.IsSet() && !Observation.MeshDistanceFieldsSupported.GetValue())
		{
			return {Candidate, ETNWKGIStatus::Unsupported, {}, TEXT("The renderer does not support mesh distance fields.")};
		}
		if (!Observation.bCookedMeshFieldsObserved)
		{
			return {Candidate, ETNWKGIStatus::Unmeasured, {}, TEXT("Cooked mesh distance field evidence is missing.")};
		}
	}
	else
	{
		if (Observation.ShaderPath == ETNWKGIShaderPath::D3D12SM5 ||
			(Observation.LumenSupported.IsSet() && !Observation.LumenSupported.GetValue()))
		{
			return {Candidate, ETNWKGIStatus::Unsupported, {}, TEXT("Windows D3D12 Lumen requires a supported SM6 path.")};
		}
		if (Candidate == ETNWKGICandidate::LumenLite && Observation.bSameLumenPassesObserved &&
			Observation.ActiveCandidate.IsSet() && Observation.ActiveCandidate.GetValue() == ETNWKGICandidate::IrradianceFields)
		{
			return {Candidate, ETNWKGIStatus::Alias, ETNWKGICandidate::IrradianceFields,
				TEXT("Renderer evidence matches the Irradiance Fields pass signature.")};
		}
	}

	if (!Observation.ActiveCandidate.IsSet() || Observation.ActiveCandidate.GetValue() != Candidate)
	{
		return {Candidate, ETNWKGIStatus::Unmeasured, {}, TEXT("The requested passes have not been observed in the renderer.")};
	}
	return {Candidate, ETNWKGIStatus::Active, Candidate, TEXT("Requested passes observed in the renderer.")};
}

ETNWKGIBudgetResult TNWKLaptopGI::Evaluate(const FTNWKGICandidateStatus& Candidate,
	const TOptional<FTNWKGIBudgetSample>& Sample)
{
	if (Candidate.Status == ETNWKGIStatus::Unsupported || Candidate.Status == ETNWKGIStatus::Alias)
	{
		return ETNWKGIBudgetResult::Ineligible;
	}
	if (Candidate.Status == ETNWKGIStatus::Unmeasured || !Sample.IsSet())
	{
		return ETNWKGIBudgetResult::Unmeasured;
	}
	if (!FMath::IsFinite(Sample->GIAOP95Ms) || !FMath::IsFinite(Sample->GIMemoryGB) ||
		Sample->GIAOP95Ms <= 0.0 || Sample->GIMemoryGB <= 0.0)
	{
		return ETNWKGIBudgetResult::Invalid;
	}
	return Sample->GIAOP95Ms <= MaxGIAOP95Ms && Sample->GIMemoryGB <= MaxGIMemoryGB
		? ETNWKGIBudgetResult::WithinBudget
		: ETNWKGIBudgetResult::OverBudget;
}

TOptional<FTNWKSunBounce> TNWKLaptopGI::ComputeSunBounce(const FTNWKAtmosphereState& Atmosphere,
	float BounceFraction, bool bLumenBounceActive)
{
	const FLinearColor& Albedo = Atmosphere.GroundAlbedo;
	if (bLumenBounceActive || !FMath::IsFinite(Atmosphere.SunIlluminanceLux) || Atmosphere.SunIlluminanceLux <= 0.f ||
		!FMath::IsFinite(Atmosphere.SunElevationDeg) || Atmosphere.SunElevationDeg <= 0.f ||
		!FMath::IsFinite(Atmosphere.SunAzimuthDeg.Degrees) ||
		!FMath::IsFinite(BounceFraction) || BounceFraction <= 0.f || BounceFraction > 1.f ||
		!FMath::IsFinite(Albedo.R) || !FMath::IsFinite(Albedo.G) || !FMath::IsFinite(Albedo.B))
	{
		return {};
	}

	const FLinearColor Reflectance(FMath::Clamp(Albedo.R, 0.f, 1.f), FMath::Clamp(Albedo.G, 0.f, 1.f),
		FMath::Clamp(Albedo.B, 0.f, 1.f), 1.f);
	const float Intensity = Atmosphere.SunIlluminanceLux * BounceFraction * Reflectance.GetLuminance();
	if (Intensity <= 0.f)
	{
		return {};
	}

	constexpr float FillElevationDegrees = 30.f;
	const float OppositeAzimuth = FMath::UnwindDegrees(Atmosphere.SunAzimuthDeg.Degrees) + 180.f;
	const float Peak = FMath::Max3(Reflectance.R, Reflectance.G, Reflectance.B);
	// Intensity already accounts for the albedo magnitude. Keep only its relative tint.
	const FLinearColor Tint(Reflectance.R / Peak, Reflectance.G / Peak, Reflectance.B / Peak, 1.f);
	return FTNWKSunBounce{FRotator(FillElevationDegrees, OppositeAzimuth, 0.f).Vector(), Tint, Intensity};
}
