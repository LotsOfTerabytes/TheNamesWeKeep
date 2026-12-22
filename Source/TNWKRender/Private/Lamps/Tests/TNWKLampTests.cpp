#include "Atmosphere/TNWKSolarModel.h"
#include "Lamps/TNWKLampPreset.h"
#include "Lamps/TNWKLocalLightBudget.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "TNWKPresetSubsystem.h"

#define TNWK_LAMP_TEST_FLAGS (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKLampLibraryTest, "TNWK.Render.Lamps.Library", TNWK_LAMP_TEST_FLAGS)

bool FTNWKLampLibraryTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("Ember is ember"), TNWKLamps::IsEmber(FLinearColor::FromSRGBColor(FColor(0xF0, 0x70, 0x2A))));
	for (int32 Index = 0; Index < static_cast<int32>(ETNWKLampKind::Count); ++Index)
	{
		const ETNWKLampKind Kind = static_cast<ETNWKLampKind>(Index);
		if (TNWKLamps::IsFire(Kind))
		{
			continue;
		}
		const FTNWKLampValues& Values = TNWKLamps::GetValues(Kind);
		TestFalse(*FString::Printf(TEXT("Lamp %d is not in the ember range"), Index), TNWKLamps::IsEmber(Values.Colour));
		TestTrue(*FString::Printf(TEXT("Lamp %d is warm"), Index), Values.Colour.R > Values.Colour.G && Values.Colour.G > Values.Colour.B);
	}
	TestTrue(TEXT("The stove and the fire belong to the Fire System"), TNWKLamps::IsFire(ETNWKLampKind::StoveGlow) && TNWKLamps::IsFire(ETNWKLampKind::FireSource));

	// A flame never crosses its middle more than three times a second (1.5 full wavers).
	int32 Crossings = 0;
	float Previous = TNWKLamps::GetFlame(0.05f, 0.0, 0.3f);
	for (int32 Step = 1; Step <= 1000; ++Step)
	{
		const float Flame = TNWKLamps::GetFlame(0.05f, Step * 0.01, 0.3f);
		Crossings += (Flame > 1.f) != (Previous > 1.f) ? 1 : 0;
		Previous = Flame;
		if (FMath::Abs(Flame - 1.f) > 0.0501f)
		{
			AddError(TEXT("The flame leaves its band"));
			break;
		}
	}
	TestTrue(TEXT("The flame wavers slowly"), Crossings <= 30);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKLampHoursTest, "TNWK.Render.Lamps.Hours", TNWK_LAMP_TEST_FLAGS)

bool FTNWKLampHoursTest::RunTest(const FString& Parameters)
{
	const FTNWKAtmosphereDate Day(1903, 4, 18);
	const auto Burning = [&Day](ETNWKLampHours Hours, int32 Hour, int32 Minute, float Seed)
	{
		const float Clock = Hour * 60.f + Minute;
		return TNWKLamps::IsBurning(Hours, Clock, static_cast<float>(FTNWKSolarModel::GetSun(Day, Clock, 40.0).ElevationDeg), 0.f, Seed);
	};
	for (const float Seed : { 0.f, 0.5f, 1.f })
	{
		TestFalse(TEXT("Out at half past four"), Burning(ETNWKLampHours::DuskToDawn, 16, 30, Seed));
		TestTrue(TEXT("Lit at half past six"), Burning(ETNWKLampHours::DuskToDawn, 18, 30, Seed));
		TestTrue(TEXT("The path stays lit at two"), Burning(ETNWKLampHours::DuskToDawn, 2, 0, Seed));
		TestTrue(TEXT("Windows lit at half past ten"), Burning(ETNWKLampHours::Evenings, 22, 30, Seed));
		TestFalse(TEXT("Windows dark at two"), Burning(ETNWKLampHours::Evenings, 2, 0, Seed));
		TestFalse(TEXT("Out in the morning"), Burning(ETNWKLampHours::DuskToDawn, 7, 0, Seed));
	}

	// Neighbours do not strike their matches together.
	const auto FirstLit = [&Burning](float Seed)
	{
		for (int32 Minute = 0; Minute < 180; ++Minute)
		{
			if (Burning(ETNWKLampHours::DuskToDawn, 17, Minute, Seed)) { return Minute; }
		}
		return 180;
	};
	const int32 Spread = FirstLit(0.f) - FirstLit(1.f);
	TestTrue(TEXT("Lighting-up spreads over some ten to twenty minutes"), Spread >= 10 && Spread <= 25);

	TestTrue(TEXT("Night opens the eye: outdoor lamps burn low"), TNWKLamps::GetEyeMatch(false, -20.f) < 0.3f);
	TestEqual(TEXT("By day a lamp is itself"), TNWKLamps::GetEyeMatch(false, 10.f), 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKLampBudgetTest, "TNWK.Render.Lamps.Budget", TNWK_LAMP_TEST_FLAGS)

bool FTNWKLampBudgetTest::RunTest(const FString& Parameters)
{
	// Twice the laptop's cap, every one wanting a shadow, with two fires and a hero too small to win on size.
	TArray<FTNWKLightRequest> Lights;
	Lights.SetNum(96);
	TArray<FTNWKLightRequest*> Requests;
	for (int32 Index = 0; Index < Lights.Num(); ++Index)
	{
		Lights[Index].ScreenSize = 1.f + Index * 0.1f;
		Lights[Index].bWantsShadow = true;
		Requests.Add(&Lights[Index]);
	}
	Lights[0].bFire = Lights[1].bFire = true;
	Lights[2].bHero = true;

	FTNWKLocalLightBudget Budget;
	const FTNWKLightLimits Laptop = FTNWKLightLimits::For(ETNWKPreset::Laptop);
	const auto Count = [&Lights](bool FTNWKLightRequest::* Flag)
	{
		int32 Total = 0;
		for (const FTNWKLightRequest& Light : Lights) { Total += Light.*Flag ? 1 : 0; }
		return Total;
	};
	Budget.Share(Requests, Laptop, 0.0);
	TestEqual(TEXT("48 lights on the laptop"), Count(&FTNWKLightRequest::bDrawn), 48);
	TestEqual(TEXT("Four shadows on the laptop"), Count(&FTNWKLightRequest::bShadowed), 4);
	TestTrue(TEXT("Fire and the hero come first"), Lights[0].bShadowed && Lights[1].bShadowed && Lights[2].bShadowed);
	TestTrue(TEXT("Then the largest"), Lights[95].bShadowed);

	// A bigger lamp arrives at once: the slot changes hands only after half a second, and the cap holds throughout.
	Lights[50].ScreenSize = 50.f;
	Budget.Share(Requests, Laptop, 0.1);
	TestTrue(TEXT("A shadow just given is held"), Lights[95].bShadowed && !Lights[50].bShadowed);
	Budget.Share(Requests, Laptop, 0.7);
	TestTrue(TEXT("Then it goes to the larger lamp"), !Lights[95].bShadowed && Lights[50].bShadowed);
	TestEqual(TEXT("Still four"), Count(&FTNWKLightRequest::bShadowed), 4);

	// Two lamps of nearly one size do not trade places.
	Lights[95].ScreenSize = 52.f;
	Budget.Share(Requests, Laptop, 2.0);
	TestTrue(TEXT("Nearly the same size keeps its place"), Lights[50].bShadowed && !Lights[95].bShadowed);

	Budget.Share(Requests, FTNWKLightLimits::For(ETNWKPreset::Lowest), 4.0);
	TestEqual(TEXT("24 on Lowest"), Count(&FTNWKLightRequest::bDrawn), 24);
	TestEqual(TEXT("Two shadows on Lowest"), Count(&FTNWKLightRequest::bShadowed), 2);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
