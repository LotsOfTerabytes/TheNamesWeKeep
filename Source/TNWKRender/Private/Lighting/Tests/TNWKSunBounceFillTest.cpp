#include "Lighting/TNWKSunBounceFill.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Atmosphere/TNWKAtmosphereState.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKSunBounceFillTest, "TNWK.Rendering.LaptopGI.SunBounceComponent",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FTNWKSunBounceFillTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("TNWKSunBounceFillTestWorld"));
	AActor* Owner = World->SpawnActor<AActor>();
	UTNWKSunBounceFill* Fill = NewObject<UTNWKSunBounceFill>(Owner);
	Fill->RegisterComponent();

	FTNWKAtmosphereState Atmosphere;
	Atmosphere.SunElevationDeg = 45.f;
	Atmosphere.SunIlluminanceLux = 10000.f;
	Atmosphere.GroundAlbedo = FLinearColor(0.5f, 0.5f, 0.5f);

	Fill->Apply(Atmosphere, 0.1f, true);
	TestNull(TEXT("Lumen creates no auxiliary light"), Owner->FindComponentByClass<UDirectionalLightComponent>());

	Fill->Apply(Atmosphere, 0.1f, false);
	UDirectionalLightComponent* Light = Owner->FindComponentByClass<UDirectionalLightComponent>();
	if (TestNotNull(TEXT("Fallback creates a directional light"), Light))
	{
		TestTrue(TEXT("Daylight fill is registered and visible"), Light->IsRegistered() && Light->IsVisible());
		TestFalse(TEXT("Fill casts no shadows"), static_cast<bool>(Light->CastShadows));
		TestTrue(TEXT("Fill rays oppose the incoming sun direction at a downward angle"),
			Light->GetDirection().Equals(FVector(0.8660254, 0.0, -0.5), UE_KINDA_SMALL_NUMBER));
		TestEqual(TEXT("Directional illuminance includes the ground albedo"), Light->Intensity, 500.f, 0.001f);

		Atmosphere.SunIlluminanceLux = 0.f;
		Fill->Apply(Atmosphere, 0.1f, false);
		TestFalse(TEXT("Sunless mission lock hides the light"), Light->IsVisible());

		Atmosphere.SunIlluminanceLux = 5000.f;
		Fill->Apply(Atmosphere, 0.1f, false);
		TestTrue(TEXT("Daylight returns with the existing light"), Light->IsVisible());
		TestEqual(TEXT("The existing light is updated"), Light->Intensity, 250.f, 0.001f);

		TInlineComponentArray<UDirectionalLightComponent*> Lights(Owner);
		TestEqual(TEXT("Only one fill is allocated"), Lights.Num(), 1);
	}

	Fill->UnregisterComponent();
	TestNull(TEXT("Unregister removes the owned light"), Owner->FindComponentByClass<UDirectionalLightComponent>());
	World->DestroyWorld(false);
	return true;
}
#endif
