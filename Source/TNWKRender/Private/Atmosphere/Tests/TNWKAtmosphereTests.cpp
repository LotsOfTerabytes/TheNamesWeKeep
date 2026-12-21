#include "Atmosphere/TNWKAtmosphereAuthority.h"
#include "Atmosphere/TNWKAtmosphereClock.h"
#include "Atmosphere/TNWKAtmosphereLayers.h"
#include "Atmosphere/TNWKAtmosphereState.h"
#include "Atmosphere/TNWKMissionAtmosphereLock.h"
#include "Atmosphere/TNWKSeasonCalendar.h"
#include "Atmosphere/TNWKSeasonProfile.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "UObject/StrongObjectPtr.h"

#define TNWK_ATMO_TEST_FLAGS (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

namespace TNWKAtmosphereTest
{
	/** Season values for every profile plus inputs that point at them. */
	struct FFixture
	{
		FTNWKSeasonValues Seasons[TNWKSeasonProfileCount];
		FTNWKSeasonCalendar Calendar;
		FTNWKAtmosphereInputs Inputs;
		TStrongObjectPtr<UTNWKAtmosphereStack> Stack;

		FFixture()
			: Stack(NewObject<UTNWKAtmosphereStack>())
		{
			Stack->InitialiseDefaultLayers();
			for (int32 Index = 0; Index < TNWKSeasonProfileCount; ++Index)
			{
				Seasons[Index] = FTNWKSeasonValues::MakeDefault(static_cast<ETNWKSeasonProfileId>(Index));
				Inputs.SeasonValues[Index] = &Seasons[Index];
			}
			SetDate(FTNWKAtmosphereDate(1903, 4, 18));
			Inputs.Weather = FTNWKWeatherInput::MakeDefault(ETNWKAtmosphereWeather::Clear);
		}

		void SetDate(const FTNWKAtmosphereDate& Date)
		{
			Inputs.StoryDate = Date;
			Calendar.ComputeWeights(Date, Inputs.SeasonWeights);
		}

		void Evaluate(FTNWKAtmosphereState& OutState, FTNWKAtmosphereProvenance& OutProvenance) const
		{
			Stack->Evaluate(Inputs, OutState, OutProvenance);
		}
	};

	const FTNWKMissionLockSpec& Lock(const TCHAR* Mission)
	{
		const FTNWKMissionLockSpec* Spec = TNWKAtmosphere::FindReferenceLockSpec(FName(Mission));
		check(Spec);
		return *Spec;
	}

	void Scribble(float& Value) { Value += 1.f; }
	void Scribble(int32& Value) { Value += 1; }
	void Scribble(FLinearColor& Value) { Value.R += 0.5f; }
	void Scribble(FTNWKAngle& Value) { Value.Degrees += 10.f; }

	/** Fake `MPC_World` for the guard test. */
	class FFakeSink final : public ITNWKWorldParameterSink
	{
	public:
		FLinearColor Values[TNWKWorldParameterCount];
		bool Present[TNWKWorldParameterCount];
		int32 Writes = 0;

		FFakeSink()
		{
			for (int32 Index = 0; Index < TNWKWorldParameterCount; ++Index)
			{
				Values[Index] = FLinearColor(0.f, 0.f, 0.f, 0.f);
				Present[Index] = true;
			}
		}

		virtual bool HasParameter(ETNWKWorldParameter Parameter) const override { return Present[static_cast<int32>(Parameter)]; }
		virtual bool Read(ETNWKWorldParameter Parameter, FLinearColor& OutValue) const override
		{
			OutValue = Values[static_cast<int32>(Parameter)];
			return true;
		}
		virtual void Write(ETNWKWorldParameter Parameter, const FLinearColor& Value) override
		{
			Values[static_cast<int32>(Parameter)] = Value;
			++Writes;
		}
	};
}

// ---------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKAtmosphereClockRateTest, "TNWK.Render.Atmosphere.ClockRate", TNWK_ATMO_TEST_FLAGS)

bool FTNWKAtmosphereClockRateTest::RunTest(const FString& Parameters)
{
	using namespace TNWKAtmosphereTest;

	// 48 real minutes is one game day, within one 30 fps frame.
	{
		FTNWKAtmosphereClock Clock;
		Clock.SetMinutes(0.0);
		const double Frame = 1.0 / 30.0;
		const int32 Frames = 48 * 60 * 30;
		for (int32 Step = 0; Step < Frames; ++Step)
		{
			Clock.Advance(Frame);
		}
		const double FrameMinutes = Clock.GetRate() * Frame;
		TestTrue(TEXT("Rate is 0.5 game minutes per real second"), FMath::IsNearlyEqual(Clock.GetRate(), 0.5, 1.e-9));
		TestTrue(TEXT("48 real minutes advance 24 game hours within one frame"),
			FMath::Abs(Clock.GetTotalAdvancedMinutes() - 1440.0) <= FrameMinutes + 1.e-6);
		const double Wrapped = Clock.GetMinutes();
		TestTrue(TEXT("The clock wraps back to midnight"), Wrapped <= FrameMinutes + 1.e-6 || Wrapped >= 1440.0 - FrameMinutes - 1.e-6);
	}

	// 2 real minutes per game hour.
	{
		FTNWKAtmosphereClock Clock;
		Clock.SetMinutes(600.0);
		Clock.Advance(120.0);
		TestEqual(TEXT("Two real minutes is one game hour"), Clock.GetMinutes(), 660.0, 1.e-6);
	}

	// Range lock (C4_04, 18:00 to 19:30): jumps inside, runs, holds at the end.
	{
		FTNWKAtmosphereClock Clock;
		Clock.SetMinutes(600.0);
		Clock.ApplyLock(Lock(TEXT("C4_04")), nullptr);
		TestEqual(TEXT("C4_04 lock jumps to 18:00 behind the fade"), Clock.GetMinutes(), 1080.0, 1.e-6);
		bool bStayedInside = true;
		for (int32 Step = 0; Step < 3 * 60; ++Step)
		{
			Clock.Advance(60.0);
			bStayedInside &= Clock.GetMinutes() >= 1080.0 - 1.e-6 && Clock.GetMinutes() <= 1170.0 + 1.e-6;
		}
		TestTrue(TEXT("C4_04 clock stays within 18:00 to 19:30"), bStayedInside);
		TestEqual(TEXT("C4_04 clock holds at 19:30"), Clock.GetMinutes(), 1170.0, 1.e-6);
		Clock.SetMinutes(600.0);
		TestEqual(TEXT("A jump outside the range is clamped to its start"), Clock.GetMinutes(), 1080.0, 1.e-6);

		Clock.ReleaseLock();
		Clock.Advance(120.0);
		TestTrue(TEXT("Released clock runs free from the clamped start"), Clock.GetMinutes() > 1080.0 + 1.e-6);
	}

	// Range across midnight (C5_04, 22:00 to 02:00).
	{
		FTNWKAtmosphereClock Clock;
		Clock.SetMinutes(1300.0);
		Clock.ApplyLock(Lock(TEXT("C5_04")), nullptr);
		TestEqual(TEXT("C5_04 lock starts at 22:00"), Clock.GetMinutes(), 1320.0, 1.e-6);
		bool bInside = true;
		for (int32 Step = 0; Step < 600; ++Step)
		{
			Clock.Advance(30.0);
			bInside &= Clock.IsInsideLock(Clock.GetMinutes());
		}
		TestTrue(TEXT("C5_04 clock stays inside 22:00 to 02:00"), bInside);
		TestEqual(TEXT("C5_04 clock holds at 02:00"), Clock.GetMinutes(), 120.0, 1.e-6);
	}

	// Fixed (C2_02, 12:00).
	{
		FTNWKAtmosphereClock Clock;
		Clock.SetMinutes(300.0);
		Clock.ApplyLock(Lock(TEXT("C2_02")), nullptr);
		Clock.Advance(600.0);
		TestEqual(TEXT("C2_02 clock is held at noon"), Clock.GetMinutes(), 720.0, 1.e-6);
	}

	// Scripted without a curve (P01, 16:30 to 20:30): default rate, then hold.
	{
		FTNWKAtmosphereClock Clock;
		Clock.ApplyLock(Lock(TEXT("P01")), nullptr);
		TestEqual(TEXT("P01 starts at 16:30"), Clock.GetMinutes(), 990.0, 1.e-6);
		Clock.Advance(240.0);
		TestEqual(TEXT("P01 at 18:30 after four real minutes"), Clock.GetMinutes(), 1110.0, 1.e-6);
		Clock.Advance(240.0);
		TestEqual(TEXT("P01 reaches 20:30"), Clock.GetMinutes(), 1230.0, 1.e-6);
		Clock.Advance(600.0);
		TestEqual(TEXT("P01 holds at 20:30"), Clock.GetMinutes(), 1230.0, 1.e-6);
	}
	return true;
}

// ---------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKAtmosphereMissionLockTest, "TNWK.Render.Atmosphere.MissionLock", TNWK_ATMO_TEST_FLAGS)

bool FTNWKAtmosphereMissionLockTest::RunTest(const FString& Parameters)
{
	using namespace TNWKAtmosphereTest;

	// The fourteen rows of the lock table, by the bible's IDs.
	const TCHAR* Expected[] = { TEXT("P01"), TEXT("P02"), TEXT("C1_01"), TEXT("C2_02"), TEXT("C2_03"), TEXT("C2_05"), TEXT("C3_03"),
		TEXT("C4_02"), TEXT("C4_03"), TEXT("C4_04"), TEXT("C5_02"), TEXT("C5_04"), TEXT("C5_05"), TEXT("E04") };
	TestEqual(TEXT("Fourteen reference locks"), TNWKAtmosphere::GetReferenceLockSpecs().Num(), 14);
	for (const TCHAR* Mission : Expected)
	{
		TestNotNull(*FString::Printf(TEXT("Reference lock for %s"), Mission), TNWKAtmosphere::FindReferenceLockSpec(FName(Mission)));
	}

	// C4_04 lock from a data asset, with free-roam weather asking for Clear.
	TStrongObjectPtr<UTNWKMissionAtmosphereLock> Asset(NewObject<UTNWKMissionAtmosphereLock>());
	Asset->Lock = Lock(TEXT("C4_04"));
	TestEqual(TEXT("Lock asset name"), UTNWKMissionAtmosphereLock::MakeAssetName(Asset->Lock.MissionId), FString(TEXT("MAL_C4_04")));

	FFixture Fixture;
	Fixture.SetDate(FTNWKAtmosphereDate(1903, 9, 10));
	Fixture.Inputs.Weather = FTNWKWeatherInput::MakeDefault(ETNWKAtmosphereWeather::Clear);
	Fixture.Inputs.MissionLock = &Asset->Lock;

	FTNWKAtmosphereClock Clock;
	Clock.SetMinutes(900.0);
	Clock.ApplyLock(Asset->Lock, nullptr);

	FTNWKAtmosphereState State;
	FTNWKAtmosphereProvenance Provenance;
	bool bAlwaysRain = true;
	bool bNoSun = true;
	bool bClockInside = true;
	for (int32 Step = 0; Step < 120; ++Step)
	{
		Clock.Advance(90.0);
		Fixture.Inputs.ClockMinutes = static_cast<float>(Clock.GetMinutes());
		Fixture.Evaluate(State, Provenance);
		bAlwaysRain &= State.WeatherState == static_cast<int32>(ETNWKAtmosphereWeather::Rain) && State.CloudCover >= 1.f;
		bNoSun &= State.SunIlluminanceLux == 0.f;
		bClockInside &= State.ClockMinutes >= 1080.f && State.ClockMinutes <= 1170.f;
	}
	TestTrue(TEXT("C4_04 lock wins over free-roam Clear: Rain under full overcast"), bAlwaysRain);
	TestTrue(TEXT("C4_04 direct sun at the ground is 0 lux in every frame"), bNoSun);
	TestTrue(TEXT("C4_04 clock stays within 18:00 to 19:30"), bClockInside);
	TestEqual(TEXT("Weather state comes from the mission lock"), Provenance.Get(ETNWKAtmosphereField::WeatherState), ETNWKAtmosphereSlot::MissionLock);
	TestEqual(TEXT("Sun illuminance comes from the mission lock"), Provenance.Get(ETNWKAtmosphereField::SunIlluminanceLux), ETNWKAtmosphereSlot::MissionLock);
	TestEqual(TEXT("No look override in C4_04"), State.OverrideWeight, 0.f);

	// Release: free-roam weather returns.
	Fixture.Inputs.MissionLock = nullptr;
	Clock.ReleaseLock();
	Fixture.Inputs.ClockMinutes = 720.f;
	Fixture.Evaluate(State, Provenance);
	TestEqual(TEXT("Released: weather is free-roam Clear"), State.WeatherState, static_cast<int32>(ETNWKAtmosphereWeather::Clear));
	TestEqual(TEXT("Released: weather comes from the Weather slot"), Provenance.Get(ETNWKAtmosphereField::WeatherState), ETNWKAtmosphereSlot::Weather);
	TestTrue(TEXT("Released: the noon sun is back"), State.SunIlluminanceLux > 10000.f);

	// C3_03: haze, then clear.
	const FTNWKMissionLockSpec& C3_03 = Lock(TEXT("C3_03"));
	TestEqual(TEXT("C3_03 hazy early"), C3_03.GetWeatherAt(800.f), ETNWKAtmosphereWeather::HazyDust);
	TestEqual(TEXT("C3_03 clear by sunset"), C3_03.GetWeatherAt(1160.f), ETNWKAtmosphereWeather::Clear);
	return true;
}

// ---------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKAtmosphereSeasonBlendTest, "TNWK.Render.Atmosphere.SeasonBlend", TNWK_ATMO_TEST_FLAGS)

bool FTNWKAtmosphereSeasonBlendTest::RunTest(const FString& Parameters)
{
	using namespace TNWKAtmosphereTest;
	FTNWKSeasonCalendar Calendar;
	float Weights[TNWKSeasonProfileCount];

	auto Weight = [&Weights](ETNWKSeasonProfileId Season) { return Weights[static_cast<int32>(Season)]; };
	auto Sum = [&Weights]() { float Total = 0.f; for (float W : Weights) { Total += W; } return Total; };

	struct FCase { FTNWKAtmosphereDate Date; ETNWKSeasonProfileId Season; const TCHAR* Why; };
	const FCase Cases[] = {
		{ FTNWKAtmosphereDate(1903, 4, 18), ETNWKSeasonProfileId::Spring, TEXT("Prologue start date is spring") },
		{ FTNWKAtmosphereDate(1903, 7, 15), ETNWKSeasonProfileId::Summer, TEXT("Chapter 3 is summer") },
		{ FTNWKAtmosphereDate(1903, 10, 15), ETNWKSeasonProfileId::Autumn, TEXT("C5_01 October is autumn") },
		{ FTNWKAtmosphereDate(1903, 11, 15), ETNWKSeasonProfileId::Winter, TEXT("November 1903 is winter (first snow)") },
		{ FTNWKAtmosphereDate(1904, 1, 20), ETNWKSeasonProfileId::Winter, TEXT("Chapter 6 January is winter") },
		{ FTNWKAtmosphereDate(1910, 8, 20), ETNWKSeasonProfileId::LateSummer1910, TEXT("Epilogue August 1910 is late summer 1910") },
	};
	for (const FCase& Case : Cases)
	{
		TestTrue(TEXT("Valid date"), Calendar.ComputeWeights(Case.Date, Weights));
		TestEqual(Case.Why, Weight(Case.Season), 1.f, 1.e-6f);
	}

	// A boundary date mixes the two seasons by days in the window: 25 May to 8 June is 7 spring, 8 summer.
	Calendar.ComputeWeights(FTNWKAtmosphereDate(1903, 6, 1), Weights);
	TestEqual(TEXT("Boundary: spring share"), Weight(ETNWKSeasonProfileId::Spring), 7.f / 15.f, 1.e-5f);
	TestEqual(TEXT("Boundary: summer share"), Weight(ETNWKSeasonProfileId::Summer), 8.f / 15.f, 1.e-5f);
	TestEqual(TEXT("Weights sum to one"), Sum(), 1.f, 1.e-5f);

	// Window 0 gives a cut.
	FTNWKSeasonCalendar Cut;
	Cut.BlendHalfWindowDays = 0;
	Cut.ComputeWeights(FTNWKAtmosphereDate(1903, 5, 31), Weights);
	TestEqual(TEXT("Cut: 31 May is spring"), Weight(ETNWKSeasonProfileId::Spring), 1.f);
	Cut.ComputeWeights(FTNWKAtmosphereDate(1903, 6, 1), Weights);
	TestEqual(TEXT("Cut: 1 June is summer"), Weight(ETNWKSeasonProfileId::Summer), 1.f);

	// The season layer blends profile values by those weights.
	FFixture Fixture;
	Fixture.SetDate(FTNWKAtmosphereDate(1903, 6, 1));
	FTNWKAtmosphereState State;
	FTNWKAtmosphereProvenance Provenance;
	Fixture.Evaluate(State, Provenance);
	const FTNWKSeasonValues& Spring = Fixture.Seasons[static_cast<int32>(ETNWKSeasonProfileId::Spring)];
	const FTNWKSeasonValues& Summer = Fixture.Seasons[static_cast<int32>(ETNWKSeasonProfileId::Summer)];
	const float ExpectedFoliage = (7.f * Spring.FoliageSeason + 8.f * Summer.FoliageSeason) / 15.f;
	TestEqual(TEXT("FoliageSeason is the weighted blend"), State.FoliageSeason, ExpectedFoliage, 1.e-4f);
	const float LightnessSpring = TNWKOKLab::FromLinear(Spring.GroundAlbedo).X;
	const float LightnessSummer = TNWKOKLab::FromLinear(Summer.GroundAlbedo).X;
	const float Lightness = TNWKOKLab::FromLinear(State.GroundAlbedo).X;
	TestTrue(TEXT("Ground albedo blends between the two profiles in OKLab"),
		Lightness >= FMath::Min(LightnessSpring, LightnessSummer) - 1.e-4f && Lightness <= FMath::Max(LightnessSpring, LightnessSummer) + 1.e-4f);
	TestEqual(TEXT("Dominant season is summer"), State.SeasonIndex, static_cast<int32>(ETNWKSeasonProfileId::Summer));
	TestEqual(TEXT("Season fields come from the season slot"), Provenance.Get(ETNWKAtmosphereField::FoliageSeason), ETNWKAtmosphereSlot::SeasonProfile);
	return true;
}

// ---------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKAtmospherePrecedenceTest, "TNWK.Render.Atmosphere.Precedence", TNWK_ATMO_TEST_FLAGS)

bool FTNWKAtmospherePrecedenceTest::RunTest(const FString& Parameters)
{
	using namespace TNWKAtmosphereTest;
	namespace AF = TNWKAtmosphereFields;

	// 1. The merge rule: a layer that writes every field changes only the field it declares.
	{
		const FTNWKAtmosphereState Below;
		FTNWKAtmosphereState Scribbled;
#define TNWK_ATMO_SCRIBBLE(Name, Type, Default) Scribble(Scribbled.Name);
		TNWK_ATMOSPHERE_FIELDS(TNWK_ATMO_SCRIBBLE)
#undef TNWK_ATMO_SCRIBBLE
		TestEqual(TEXT("The scribbled state differs in every field"), FTNWKAtmosphereState::DiffMask(Below, Scribbled), AF::All);

		bool bOnlyDeclared = true;
		for (int32 Index = 0; Index < TNWKAtmosphereFieldCount; ++Index)
		{
			const ETNWKAtmosphereField Field = static_cast<ETNWKAtmosphereField>(Index);
			for (int32 Slot = 0; Slot < TNWKAtmosphereSlotCount; ++Slot)
			{
				FTNWKAtmosphereState Result = Below;
				FTNWKAtmosphereProvenance Provenance;
				UTNWKAtmosphereStack::MergeLayer(Scribbled, AF::Bit(Field), static_cast<ETNWKAtmosphereSlot>(Slot), NAME_None, Result, Provenance);
				bOnlyDeclared &= FTNWKAtmosphereState::DiffMask(Below, Result) == AF::Bit(Field);
				bOnlyDeclared &= Provenance.Get(Field) == static_cast<ETNWKAtmosphereSlot>(Slot);
			}
		}
		TestTrue(TEXT("Each of the six slots overrides only the fields it declares"), bOnlyDeclared);
	}

	// 2. All six slots active; every field's source is the highest active layer declaring it.
	FFixture Fixture;
	Fixture.SetDate(FTNWKAtmosphereDate(1903, 4, 20));
	Fixture.Inputs.ClockMinutes = 750.f;
	Fixture.Inputs.FireGlow = 0.3f;
	Fixture.Inputs.Weather = FTNWKWeatherInput::MakeDefault(ETNWKAtmosphereWeather::FairCumulus);
	Fixture.Inputs.Location = ETNWKAtmosphereLocation::MercyInterior;

	FTNWKMissionLockSpec RangeAndDust;
	RangeAndDust.MissionId = TEXT("P02");
	RangeAndDust.ClockMode = ETNWKAtmosphereClockMode::Range;
	RangeAndDust.ClockStartMinutes = 660;
	RangeAndDust.ClockEndMinutes = 840;
	RangeAndDust.bOverrideDustAmount = true;
	RangeAndDust.DustAmount = 0.5f;
	Fixture.Inputs.MissionLock = &RangeAndDust;

	FTNWKLookOverrideRequest Memory;
	Memory.OverrideName = FTNWKLookOverrideRegistry::Memory1891();
	Memory.bFixClock = true;
	Memory.FixedClockMinutes = 23 * 60;
	Memory.FixedDate = FTNWKAtmosphereDate(1891, 1, 15);
	Fixture.Inputs.LookOverride = &Memory;
	Fixture.Inputs.LookOverrideWeight = 1.f;

	FTNWKAtmosphereState State;
	FTNWKAtmosphereProvenance Provenance;
	Fixture.Evaluate(State, Provenance);

	bool bHighestWins = true;
	for (int32 Index = 0; Index < TNWKAtmosphereFieldCount; ++Index)
	{
		ETNWKAtmosphereSlot ExpectedSlot = ETNWKAtmosphereSlot::Count;
		for (int32 LayerIndex = 0; LayerIndex < Fixture.Stack->GetNumLayers(); ++LayerIndex)
		{
			const UTNWKAtmosphereLayer* Layer = Fixture.Stack->GetLayer(LayerIndex);
			if (Layer->GetDeclaredFields(Fixture.Inputs) & (FTNWKAtmosphereFieldMask(1) << Index))
			{
				ExpectedSlot = Layer->GetSlot();
			}
		}
		bHighestWins &= Provenance.Source[Index] == ExpectedSlot;
	}
	TestTrue(TEXT("Every field names the highest active layer that declares it"), bHighestWins);
	TestEqual(TEXT("Base supplies fire glow"), Provenance.Get(ETNWKAtmosphereField::FireGlow), ETNWKAtmosphereSlot::Base);
	TestEqual(TEXT("Season supplies foliage hue"), Provenance.Get(ETNWKAtmosphereField::FoliageHue), ETNWKAtmosphereSlot::SeasonProfile);
	TestEqual(TEXT("Weather supplies cloud cover"), Provenance.Get(ETNWKAtmosphereField::CloudCover), ETNWKAtmosphereSlot::Weather);
	TestEqual(TEXT("Location supplies exposure"), Provenance.Get(ETNWKAtmosphereField::ExposureMinEV100), ETNWKAtmosphereSlot::LocationVolume);
	TestEqual(TEXT("Mission lock supplies dust"), Provenance.Get(ETNWKAtmosphereField::DustAmount), ETNWKAtmosphereSlot::MissionLock);
	TestEqual(TEXT("Look override supplies the sun"), Provenance.Get(ETNWKAtmosphereField::SunElevationDeg), ETNWKAtmosphereSlot::LookOverride);
	TestEqual(TEXT("Interior lamplit exposure"), State.ExposureMaxEV100, 8.f);
	TestTrue(TEXT("The fixed 1891 night has the sun below the horizon"), State.SunElevationDeg < 0.f);

	// 3. P01 lock with the spring profile; then C4_04 with the late-summer profile set by the Season Controller.
	FFixture P01;
	P01.SetDate(FTNWKAtmosphereDate(1903, 4, 18));
	P01.Inputs.MissionLock = &Lock(TEXT("P01"));
	P01.Inputs.ClockMinutes = 990.f;
	P01.Inputs.Weather = FTNWKWeatherInput::MakeDefault(ETNWKAtmosphereWeather::Overcast);
	P01.Evaluate(State, Provenance);
	TestEqual(TEXT("P01: clock from the lock"), Provenance.Get(ETNWKAtmosphereField::ClockMinutes), ETNWKAtmosphereSlot::MissionLock);
	TestEqual(TEXT("P01: season from the lock"), Provenance.Get(ETNWKAtmosphereField::SeasonIndex), ETNWKAtmosphereSlot::MissionLock);
	TestEqual(TEXT("P01: spring"), State.SeasonIndex, static_cast<int32>(ETNWKSeasonProfileId::Spring));
	TestEqual(TEXT("P01: clear despite free-roam overcast"), State.WeatherState, static_cast<int32>(ETNWKAtmosphereWeather::Clear));
	TestEqual(TEXT("P01: sun position from Base"), Provenance.Get(ETNWKAtmosphereField::SunElevationDeg), ETNWKAtmosphereSlot::Base);

	FFixture C4_04;
	C4_04.SetDate(FTNWKAtmosphereDate(1903, 9, 10));
	C4_04.Inputs.MissionLock = &Lock(TEXT("C4_04"));
	C4_04.Inputs.ClockMinutes = 1100.f;
	C4_04.Inputs.ExplicitSeason = &C4_04.Seasons[static_cast<int32>(ETNWKSeasonProfileId::LateSummer1910)];
	C4_04.Inputs.ExplicitSeasonId = ETNWKSeasonProfileId::LateSummer1910;
	C4_04.Evaluate(State, Provenance);
	TestEqual(TEXT("C4_04: season from the season slot"), Provenance.Get(ETNWKAtmosphereField::SeasonIndex), ETNWKAtmosphereSlot::SeasonProfile);
	TestEqual(TEXT("C4_04: weather from the lock"), Provenance.Get(ETNWKAtmosphereField::WeatherState), ETNWKAtmosphereSlot::MissionLock);
	TestEqual(TEXT("C4_04: override slot empty"), State.OverrideWeight, 0.f);
	return true;
}

// ---------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKAtmosphereSingleWriterTest, "TNWK.Render.Atmosphere.SingleWriter", TNWK_ATMO_TEST_FLAGS)

bool FTNWKAtmosphereSingleWriterTest::RunTest(const FString& Parameters)
{
	TStrongObjectPtr<UTNWKSeasonProfile> Domain(NewObject<UTNWKSeasonProfile>());
	TStrongObjectPtr<UTNWKSeasonProfile> Director(NewObject<UTNWKSeasonProfile>());
	TStrongObjectPtr<UTNWKSeasonProfile> Intruder(NewObject<UTNWKSeasonProfile>());

	TestTrue(TEXT("The director claims the world"), FTNWKAtmosphereWriterRegistry::ClaimSoleWriter(Domain.Get(), Director.Get()));
	TestTrue(TEXT("Claiming again is harmless"), FTNWKAtmosphereWriterRegistry::ClaimSoleWriter(Domain.Get(), Director.Get()));
	{
		TNWKAtmosphereAuthority::FScopedQuietViolations Quiet;
		const int32 Before = TNWKAtmosphereAuthority::GetViolationCount();
		TestFalse(TEXT("A second writer is rejected"), FTNWKAtmosphereWriterRegistry::ClaimSoleWriter(Domain.Get(), Intruder.Get()));
		TestEqual(TEXT("The rejection is reported"), TNWKAtmosphereAuthority::GetViolationCount(), Before + 1);
	}
	TestTrue(TEXT("The director still holds it"), FTNWKAtmosphereWriterRegistry::IsSoleWriter(Domain.Get(), Director.Get()));
	TestFalse(TEXT("The intruder does not"), FTNWKAtmosphereWriterRegistry::IsSoleWriter(Domain.Get(), Intruder.Get()));
	FTNWKAtmosphereWriterRegistry::ReleaseWriter(Domain.Get(), Director.Get());
	TestNull(TEXT("Released"), FTNWKAtmosphereWriterRegistry::GetWriter(Domain.Get()));

	// The override registry: LO_Memory1891 in P02 and C2_01 only; nothing else at all.
	const FName Memory = FTNWKLookOverrideRegistry::Memory1891();
	TestTrue(TEXT("LO_Memory1891 approved in P02"), FTNWKLookOverrideRegistry::IsApproved(Memory, TEXT("P02")));
	TestTrue(TEXT("LO_Memory1891 approved in C2_01"), FTNWKLookOverrideRegistry::IsApproved(Memory, TEXT("C2_01")));
	TestFalse(TEXT("LO_Memory1891 refused in C4_04"), FTNWKLookOverrideRegistry::IsApproved(Memory, TEXT("C4_04")));
	TestFalse(TEXT("LO_Memory1891 refused in C5_04"), FTNWKLookOverrideRegistry::IsApproved(Memory, TEXT("C5_04")));
	TestFalse(TEXT("LO_Memory1891 refused between missions"), FTNWKLookOverrideRegistry::IsApproved(Memory, NAME_None));
	TestFalse(TEXT("An unregistered override is not registered"), FTNWKLookOverrideRegistry::IsRegistered(TEXT("LO_Grief")));
	TestFalse(TEXT("An unregistered override is refused even in P02"), FTNWKLookOverrideRegistry::IsApproved(TEXT("LO_Grief"), TEXT("P02")));
	TestEqual(TEXT("LO_Memory1891 lists exactly two missions"), FTNWKLookOverrideRegistry::GetApprovedMissions(Memory).Num(), 2);
	return true;
}

// ---------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKAtmosphereMPCWriteGuardTest, "TNWK.Render.Atmosphere.MPCWriteGuard", TNWK_ATMO_TEST_FLAGS)

bool FTNWKAtmosphereMPCWriteGuardTest::RunTest(const FString& Parameters)
{
	using namespace TNWKAtmosphereTest;
	TStrongObjectPtr<UTNWKSeasonProfile> Domain(NewObject<UTNWKSeasonProfile>());
	FFakeSink Sink;
	Sink.Present[static_cast<int32>(ETNWKWorldParameter::DustAmount)] = false;

	FLinearColor Values[TNWKWorldParameterCount];
	for (int32 Index = 0; Index < TNWKWorldParameterCount; ++Index)
	{
		Values[Index] = FLinearColor(0.1f * (Index + 1), 0.f, 0.f, 0.f);
	}

	FTNWKWorldParameterWriter Writer;
	TestEqual(TEXT("First write finds no foreign writes"), Writer.Write(Sink, Values, Domain.Get()), 0);
	TestEqual(TEXT("Wetness written"), Sink.Values[static_cast<int32>(ETNWKWorldParameter::Wetness)].R, Values[0].R);
	TestEqual(TEXT("A missing parameter is skipped"), Sink.Values[static_cast<int32>(ETNWKWorldParameter::DustAmount)].R, 0.f);

	const int32 WritesBefore = Sink.Writes;
	Writer.Write(Sink, Values, Domain.Get());
	TestEqual(TEXT("Unchanged values are not rewritten"), Sink.Writes, WritesBefore);

	Values[static_cast<int32>(ETNWKWorldParameter::FireGlow)].R = 0.75f;
	Writer.Write(Sink, Values, Domain.Get());
	TestEqual(TEXT("A changed value is written in the same frame"), Sink.Values[static_cast<int32>(ETNWKWorldParameter::FireGlow)].R, 0.75f);

	{
		TNWKAtmosphereAuthority::FScopedQuietViolations Quiet;
		Sink.Values[static_cast<int32>(ETNWKWorldParameter::Wetness)].R = 0.9f; // Someone else writes MPC_World.
		TestEqual(TEXT("The foreign write is found"), Writer.Write(Sink, Values, Domain.Get()), 1);
	}
	TestEqual(TEXT("The director's value is re-asserted"), Sink.Values[static_cast<int32>(ETNWKWorldParameter::Wetness)].R, Values[0].R);
	TestEqual(TEXT("Foreign writes are counted"), Writer.GetForeignWriteCount(), 1);
	return true;
}

// ---------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKAtmospherePresetInvarianceTest, "TNWK.Render.Atmosphere.PresetInvariance", TNWK_ATMO_TEST_FLAGS)

bool FTNWKAtmospherePresetInvarianceTest::RunTest(const FString& Parameters)
{
	using namespace TNWKAtmosphereTest;
	// FTNWKAtmosphereInputs has no preset field, so presets cannot reach the state. This proves the
	// evaluation is deterministic with no hidden state: each lock evaluated three times, interleaved with
	// the others (one pass per preset), gives the same hash. The packaged check is US-REN-01 criterion 3.
	TArray<uint32> FirstPass;
	for (int32 Pass = 0; Pass < 3; ++Pass)
	{
		int32 Row = 0;
		for (const FTNWKMissionLockSpec& Spec : TNWKAtmosphere::GetReferenceLockSpecs())
		{
			FFixture Fixture;
			Fixture.Inputs.MissionLock = &Spec;
			Fixture.Inputs.ClockMinutes = static_cast<float>(Spec.ClockStartMinutes);
			FTNWKAtmosphereState State;
			FTNWKAtmosphereProvenance Provenance;
			Fixture.Evaluate(State, Provenance);
			const uint32 Hash = State.ComputeHash();
			if (Pass == 0)
			{
				FirstPass.Add(Hash);
			}
			else
			{
				TestEqual(*FString::Printf(TEXT("%s hash is stable"), *Spec.MissionId.ToString()), Hash, FirstPass[Row]);
			}
			++Row;
		}
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
