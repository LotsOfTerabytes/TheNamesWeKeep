#include "Atmosphere/TNWKAtmosphereAuthority.h"
#include "Atmosphere/TNWKAtmosphereState.h"
#include "Grading/TNWKGrade.h"
#include "Grading/TNWKLookOverride.h"
#include "LookCam/TNWKColourScript.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#define TNWK_GRADE_TEST_FLAGS (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

namespace TNWKGradeTest
{
	FTNWKGradeInputs Yard(ETNWKAtmosphereWeather Weather, float SunElevation)
	{
		FTNWKGradeInputs Inputs;
		Inputs.SunElevationDeg = SunElevation;
		Inputs.SeasonWeights[static_cast<int32>(ETNWKSeasonProfileId::Spring)] = 1.f;
		Inputs.Weather = Weather;
		return Inputs;
	}

	/** Every cell of the 32^3 lookup, as bits. */
	uint32 HashLookup(const FTNWKGradeValues& Grade)
	{
		constexpr int32 Size = 32;
		uint32 Hash = 0;
		for (int32 Cell = 0; Cell < Size * Size * Size; ++Cell)
		{
			const FLinearColor In((Cell % Size) / 31.f, (Cell / Size % Size) / 31.f, (Cell / (Size * Size)) / 31.f, 1.f);
			const FLinearColor Out = Grade.Apply(In);
			Hash = FCrc::MemCrc32(&Out, sizeof(Out), Hash);
		}
		return Hash;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKGradePresetInvarianceTest, "TNWK.Render.Grade.PresetInvariance", TNWK_GRADE_TEST_FLAGS)

bool FTNWKGradePresetInvarianceTest::RunTest(const FString& Parameters)
{
	// FTNWKGradeInputs has no preset, so the same inputs must give the same lookup to the bit, once for each preset.
	uint32 First = 0;
	for (int32 Pass = 0; Pass < 3; ++Pass)
	{
		FTNWKGradeInputs Inputs = TNWKGradeTest::Yard(ETNWKAtmosphereWeather::Rain, 3.f);
		Inputs.Tile = TNWKColourScript::Find(TEXT("P01"));
		FTNWKGradeBlender Blender;
		Blender.Update(Inputs, 0.f, true);
		const uint32 Hash = TNWKGradeTest::HashLookup(Blender.Get());
		First = Pass == 0 ? Hash : First;
		TestEqual(TEXT("The lookup is the same to the bit"), Hash, First);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKGradeBlendTest, "TNWK.Render.Grade.BlendMonotonic", TNWK_GRADE_TEST_FLAGS)

bool FTNWKGradeBlendTest::RunTest(const FString& Parameters)
{
	// Clear to Rain over thirty game minutes, looked at every game minute (two real seconds, sixty frames).
	FTNWKGradeBlender Blender;
	Blender.Update(TNWKGradeTest::Yard(ETNWKAtmosphereWeather::Clear, 40.f), 0.f, true);
	TestEqual(TEXT("A cut arrives settled"), Blender.GetWeatherWeight(ETNWKAtmosphereWeather::Clear), 1.f);
	const FTNWKGradeInputs Rain = TNWKGradeTest::Yard(ETNWKAtmosphereWeather::Rain, 40.f);
	float Before = 0.f;
	float LargestStep = 0.f;
	bool bRising = true;
	for (int32 Minute = 0; Minute < 32; ++Minute)
	{
		for (int32 Frame = 0; Frame < 60; ++Frame)
		{
			Blender.Update(Rain, 1.f / 30.f, false);
		}
		const float Weight = Blender.GetWeatherWeight(ETNWKAtmosphereWeather::Rain);
		bRising &= Weight >= Before;
		LargestStep = FMath::Max(LargestStep, Weight - Before);
		Before = Weight;
	}
	TestTrue(TEXT("Rain only ever gains"), bRising);
	TestTrue(TEXT("No step is larger than a twentieth"), LargestStep <= 0.05f);
	TestEqual(TEXT("Rain ends in full"), Before, 1.f, 1.e-4f);
	TestEqual(TEXT("Clear is gone"), Blender.GetWeatherWeight(ETNWKAtmosphereWeather::Clear), 0.f, 1.e-4f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKGradeTasteTest, "TNWK.Render.Grade.StaysTasteful", TNWK_GRADE_TEST_FLAGS)

bool FTNWKGradeTasteTest::RunTest(const FString& Parameters)
{
	// Across every hour, weather and mission: the grade tints and never relights, and no grey becomes a colour.
	float WorstLight = 0.f;
	float WorstNight = 0.f;
	float WorstGrey = 0.f;
	for (float Sun = -30.f; Sun <= 70.f; Sun += 5.f)
	{
		for (int32 Weather = 0; Weather < TNWKAtmosphereWeatherCount; ++Weather)
		{
			for (const FTNWKColourScriptTile& Tile : TNWKColourScript::GetTiles())
			{
				FTNWKGradeInputs Inputs = TNWKGradeTest::Yard(static_cast<ETNWKAtmosphereWeather>(Weather), Sun);
				Inputs.Tile = &Tile;
				FTNWKGradeBlender Blender;
				Blender.Update(Inputs, 0.f, true);
				for (const float Level : { 0.02f, 0.18f, 0.8f })
				{
					const FLinearColor Out = Blender.Get().Apply(FLinearColor(Level, Level, Level, 1.f));
					const FVector3f Lab = TNWKOKLab::FromLinear(Out);
					const float Change = Out.GetLuminance() / Level - 1.f;
					WorstLight = FMath::Max(WorstLight, FMath::Abs(Change));
					WorstNight = Sun < 0.f && Level < 0.5f ? FMath::Max(WorstNight, -Change) : WorstNight;
					WorstGrey = FMath::Max(WorstGrey, FMath::Sqrt(Lab.Y * Lab.Y + Lab.Z * Lab.Z));
				}
			}
		}
	}
	TestTrue(*FString::Printf(TEXT("Brightness is left to exposure (worst %.3f)"), WorstLight), WorstLight < 0.12f);
	TestTrue(*FString::Printf(TEXT("No grade darkens the night (worst %.3f)"), WorstNight), WorstNight < 0.03f);
	TestTrue(*FString::Printf(TEXT("Greys stay nearly grey (worst chroma %.3f)"), WorstGrey), WorstGrey < 0.05f);

	const FTNWKGradeValues Neutral;
	for (const TCHAR* Mission : { TEXT("C4_04"), TEXT("C5_04") })
	{
		TestTrue(*FString::Printf(TEXT("%s takes nothing from its tile"), Mission), TNWKGrades::GetMission(*TNWKColourScript::Find(Mission)).Equals(Neutral));
	}
	for (const FTNWKColourScriptTile& Tile : TNWKColourScript::GetTiles())
	{
		if (Tile.bFire)
		{
			TestTrue(TEXT("No grade takes ember from a fire"), TNWKGrades::GetMission(Tile).HighlightTint.Equals(Neutral.HighlightTint, 1.e-4f));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKOverrideRefusalTest, "TNWK.Render.Override.Refusal", TNWK_GRADE_TEST_FLAGS)

bool FTNWKOverrideRefusalTest::RunTest(const FString& Parameters)
{
	const FName Memory = FTNWKLookOverrideRegistry::Memory1891();
	TestTrue(TEXT("Allowed in P02"), TNWKLookOverrides::ValidateUse(Memory, TEXT("P02")).IsEmpty());
	TestTrue(TEXT("Allowed in C2_01"), TNWKLookOverrides::ValidateUse(Memory, TEXT("C2_01")).IsEmpty());
	for (const TCHAR* Mission : { TEXT("C4_04"), TEXT("C5_04"), TEXT("P01"), TEXT("E04") })
	{
		TestFalse(*FString::Printf(TEXT("Refused in %s"), Mission), TNWKLookOverrides::ValidateUse(Memory, Mission).IsEmpty());
	}
	TestNull(TEXT("There is no other override"), TNWKLookOverrides::Find(TEXT("LO_Grief")));

	// The built-in values are interim: everything passes but the sign-off they are waiting for.
	FTNWKLookOverrideEntry Entry = TNWKLookOverrides::Memory1891();
	TArray<FString> Problems;
	TNWKLookOverrides::Validate(Entry, Problems);
	TestEqual(TEXT("Waiting for an approver and a date, and nothing else"), Problems.Num(), 2);
	TestTrue(TEXT("It fixes clock, weather, season and exposure"),
		Entry.Request.bFixClock && Entry.Request.bFixWeather && Entry.Request.bFixSeasonProfile && Entry.Request.bFixExposure);

	Entry.Approver = TEXT("Test");
	Entry.ApprovedOn = TEXT("2026-12-21");
	Problems.Reset();
	TNWKLookOverrides::Validate(Entry, Problems);
	TestEqual(TEXT("A signed entry passes"), Problems.Num(), 0);
	Entry.AllowedMissions.Add(TEXT("C4_04"));
	TNWKLookOverrides::Validate(Entry, Problems);
	TestEqual(TEXT("A mission off the list fails"), Problems.Num(), 1);

	Entry = TNWKLookOverrides::Memory1891();
	Entry.Approver = TEXT("Test");
	Entry.ApprovedOn = TEXT("2026-12-21");
	Entry.Grade.ShadowTint = FLinearColor(1.3f, 0.95f, 0.6f);
	Problems.Reset();
	TNWKLookOverrides::Validate(Entry, Problems);
	TestEqual(TEXT("Sepia fails"), Problems.Num(), 1);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
