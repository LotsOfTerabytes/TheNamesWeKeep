#include "Lighting/TNWKLaptopGI.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Atmosphere/TNWKAtmosphereState.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKLaptopGIEvaluationTest, "TNWK.Rendering.LaptopGI.Evaluation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTNWKLaptopGIEvaluationTest::RunTest(const FString& Parameters)
{
	using namespace TNWKLaptopGI;
	using ECandidate = ETNWKGICandidate;
	using EStatus = ETNWKGIStatus;
	using EBudget = ETNWKGIBudgetResult;
	const FTNWKGIBudgetSample AtLimit{MaxGIAOP95Ms, MaxGIMemoryGB};

	FTNWKGIObservation Renderer;
	Renderer.ShaderPath = ETNWKGIShaderPath::D3D12SM5;
	for (const ECandidate Candidate : {ECandidate::IrradianceFields, ECandidate::LumenLite})
	{
		const FTNWKGICandidateStatus Row = Classify(Candidate, Renderer);
		TestTrue(TEXT("Windows SM5 Lumen is unsupported"), Row.Status == EStatus::Unsupported);
		TestTrue(TEXT("An unsupported path is ineligible even with a numeric sample"), Evaluate(Row, AtLimit) == EBudget::Ineligible);
	}
	Renderer.ActiveCandidate = ECandidate::DFAOSSAO;
	TestTrue(TEXT("DFAO needs cooked mesh-field evidence"),
		Classify(ECandidate::DFAOSSAO, Renderer).Status == EStatus::Unmeasured);
	Renderer.bCookedMeshFieldsObserved = true;
	const FTNWKGICandidateStatus ActualDFAO = Classify(ECandidate::DFAOSSAO, Renderer);
	TestTrue(TEXT("Observed fallback can be evaluated"), ActualDFAO.Status == EStatus::Active);
	TestTrue(TEXT("Inclusive budget limits"), Evaluate(ActualDFAO, AtLimit) == EBudget::WithinBudget);
	TestTrue(TEXT("Time overshoot"), Evaluate(ActualDFAO, FTNWKGIBudgetSample{4.26, MaxGIMemoryGB}) == EBudget::OverBudget);
	TestTrue(TEXT("Memory overshoot"), Evaluate(ActualDFAO, FTNWKGIBudgetSample{MaxGIAOP95Ms, 0.35}) == EBudget::OverBudget);
	TestTrue(TEXT("Unmeasured timings"), Evaluate(ActualDFAO, {}) == EBudget::Unmeasured);
	TestTrue(TEXT("Zeroed timings are invalid"), Evaluate(ActualDFAO, FTNWKGIBudgetSample{0.0, 0.0}) == EBudget::Invalid);

	Renderer.ShaderPath = ETNWKGIShaderPath::D3D12SM6;
	Renderer.LumenSupported = true;
	Renderer.ActiveCandidate = ECandidate::IrradianceFields;
	Renderer.bSameLumenPassesObserved = true;
	const FTNWKGICandidateStatus Alias = Classify(ECandidate::LumenLite, Renderer);
	TestTrue(TEXT("Observed equivalent passes are an alias"), Alias.Status == EStatus::Alias);
	TestTrue(TEXT("The alias names the observed technique"), Alias.Effective.IsSet() &&
		Alias.Effective.GetValue() == ECandidate::IrradianceFields);
	TestTrue(TEXT("Alias cannot yield a second passing row"), Evaluate(Alias, AtLimit) == EBudget::Ineligible);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKSunBounceEvaluationTest, "TNWK.Rendering.LaptopGI.SunBounce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTNWKSunBounceEvaluationTest::RunTest(const FString& Parameters)
{
	using TNWKLaptopGI::ComputeSunBounce;
	FTNWKAtmosphereState State;
	State.SunAzimuthDeg = FTNWKAngle(90.f);
	State.SunElevationDeg = 50.f;
	State.SunIlluminanceLux = 1000.f;
	State.GroundAlbedo = FLinearColor(0.2f, 0.2f, 0.2f);

	const TOptional<FTNWKSunBounce> Fill = ComputeSunBounce(State, 0.1f, false);
	if (!TestTrue(TEXT("Daylight on a non-Lumen path yields fill"), Fill.IsSet()))
	{
		return false;
	}
	TestTrue(TEXT("Fill points toward a source at the opposite azimuth and 30 degree elevation"),
		Fill->TowardLight.Equals(FVector(0.0, -FMath::Sqrt(0.75), 0.5), 1.e-4));
	TestTrue(TEXT("Illuminance includes the fraction and albedo once"), FMath::IsNearlyEqual(Fill->IlluminanceLux, 20.f, 0.01f));
	TestTrue(TEXT("Neutral ground leaves a neutral fill"), Fill->Tint.Equals(FLinearColor::White, 1.e-4f));
	TestFalse(TEXT("Active Lumen supplies its own bounce"), ComputeSunBounce(State, 0.1f, true).IsSet());

	State.GroundAlbedo = FLinearColor(0.1f, 0.25f, 0.05f);
	const TOptional<FTNWKSunBounce> GreenFill = ComputeSunBounce(State, 0.1f, false);
	TestTrue(TEXT("Ground albedo changes the seasonal fill tint"), GreenFill.IsSet() && GreenFill->Tint.G > GreenFill->Tint.R);
	State.SunElevationDeg = -1.f;
	TestFalse(TEXT("A below-horizon sun cannot produce fill"), ComputeSunBounce(State, 0.1f, false).IsSet());
	State.SunElevationDeg = 30.f;
	State.SunIlluminanceLux = 0.f;
	TestFalse(TEXT("An authored sunless lock cannot produce fill"), ComputeSunBounce(State, 0.1f, false).IsSet());
	return true;
}
#endif
