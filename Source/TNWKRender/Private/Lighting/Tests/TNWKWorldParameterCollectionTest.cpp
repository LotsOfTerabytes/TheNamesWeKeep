#include "Atmosphere/TNWKAtmosphereAuthority.h"
#include "Atmosphere/TNWKAtmosphereSettings.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Materials/MaterialParameterCollection.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKWorldParameterCollectionTest, "TNWK.Rendering.LaptopGI.WorldParameterCollection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTNWKWorldParameterCollectionTest::RunTest(const FString& Parameters)
{
	const UTNWKAtmosphereSettings* Settings = GetDefault<UTNWKAtmosphereSettings>();
	const UMaterialParameterCollection* Collection = Cast<UMaterialParameterCollection>(
		Settings->WorldParameterCollection.TryLoad());
	if (!TestNotNull(TEXT("Configured MPC_World loads"), Collection))
	{
		return false;
	}

	TestEqual(TEXT("Nine scalar parameters"), Collection->GetScalarParameterNames().Num(), 9);
	TestEqual(TEXT("One vector parameter"), Collection->GetVectorParameterNames().Num(), 1);
	for (int32 Index = 0; Index < TNWKWorldParameterCount; ++Index)
	{
		const ETNWKWorldParameter Parameter = static_cast<ETNWKWorldParameter>(Index);
		const FName Name = TNWKWorldParameters::GetName(Parameter);
		bool bFound = false;
		if (TNWKWorldParameters::IsVector(Parameter))
		{
			const FLinearColor Value = Collection->GetVectorParameterDefaultValue(Name, bFound);
			TestEqual(TEXT("WindDir defaults to +X"), Value, FLinearColor(1.f, 0.f, 0.f, 0.f));
		}
		else
		{
			const float Value = Collection->GetScalarParameterDefaultValue(Name, bFound);
			const float Expected = Parameter == ETNWKWorldParameter::SnowLine ? 320000.f :
				Parameter == ETNWKWorldParameter::Temperature ? 15.f : 0.f;
			TestEqual(FString::Printf(TEXT("%s default"), *Name.ToString()), Value, Expected);
		}
		TestTrue(FString::Printf(TEXT("%s exists with the required type"), *Name.ToString()), bFound);
	}
	return true;
}
#endif
