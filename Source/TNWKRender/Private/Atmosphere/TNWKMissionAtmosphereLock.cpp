#include "Atmosphere/TNWKMissionAtmosphereLock.h"

FString UTNWKMissionAtmosphereLock::MakeAssetName(FName MissionId)
{
	return FString::Printf(TEXT("MAL_%s"), *MissionId.ToString());
}

namespace
{
	constexpr int32 HM(int32 Hours, int32 Minutes) { return Hours * 60 + Minutes; }

	FTNWKMissionLockSpec MakeLock(const TCHAR* Mission, ETNWKAtmosphereClockMode Mode, int32 Start, int32 End,
		ETNWKAtmosphereWeather Weather, const TCHAR* Notes)
	{
		FTNWKMissionLockSpec Spec;
		Spec.MissionId = FName(Mission);
		Spec.ClockMode = Mode;
		Spec.ClockStartMinutes = Start;
		Spec.ClockEndMinutes = End;
		Spec.bLockWeather = true;
		Spec.Weather = Weather;
		Spec.Notes = Notes;
		return Spec;
	}

	TArray<FTNWKMissionLockSpec> BuildReferenceLocks()
	{
		using EMode = ETNWKAtmosphereClockMode;
		using EWeather = ETNWKAtmosphereWeather;
		TArray<FTNWKMissionLockSpec> Locks;
		Locks.Reserve(14);

		FTNWKMissionLockSpec P01 = MakeLock(TEXT("P01"), EMode::Scripted, HM(16, 30), HM(20, 30), EWeather::Clear,
			TEXT("Spring profile; supper under lamps. Curve TC_P01_Supper when authored."));
		P01.bLockSeasonProfile = true;
		P01.SeasonProfile = ETNWKSeasonProfileId::Spring;
		Locks.Add(P01);

		FTNWKMissionLockSpec P02 = MakeLock(TEXT("P02"), EMode::Range, HM(11, 0), HM(14, 0), EWeather::Overcast,
			TEXT("Road: bright overcast. The memory uses LO_Memory1891."));
		P02.bOverrideCloudCover = true;
		P02.CloudCover = 0.75f; // Starting value: bright overcast keeps some direct sun.
		Locks.Add(P02);

		FTNWKMissionLockSpec C1_01 = MakeLock(TEXT("C1_01"), EMode::Range, HM(11, 30), HM(13, 0), EWeather::Clear,
			TEXT("Clear, dust: DustAmount high on the pass."));
		C1_01.bOverrideDustAmount = true;
		C1_01.DustAmount = 0.8f; // Starting value.
		Locks.Add(C1_01);

		FTNWKMissionLockSpec C2_02 = MakeLock(TEXT("C2_02"), EMode::Fixed, HM(12, 0), HM(12, 0), EWeather::Overcast,
			TEXT("Flat overcast: deliberately shadowless."));
		C2_02.bOverrideCloudCover = true;
		C2_02.CloudCover = 1.f;
		C2_02.bNoDirectSun = true;
		Locks.Add(C2_02);

		Locks.Add(MakeLock(TEXT("C2_03"), EMode::Scripted, HM(18, 0), HM(23, 0), EWeather::Clear,
			TEXT("Golden hour, then lamplit night.")));

		Locks.Add(MakeLock(TEXT("C2_05"), EMode::Scripted, HM(19, 30), HM(22, 0), EWeather::Clear,
			TEXT("One lamp; window darkens.")));

		FTNWKMissionLockSpec C3_03 = MakeLock(TEXT("C3_03"), EMode::Range, HM(13, 0), HM(19, 30), EWeather::HazyDust,
			TEXT("Haze, then clear. Ambush at sunset."));
		C3_03.bThenWeather = true;
		C3_03.ThenWeather = EWeather::Clear;
		C3_03.ThenAtClockMinutes = HM(17, 0); // Starting value: clear well before the sunset ambush.
		Locks.Add(C3_03);

		Locks.Add(MakeLock(TEXT("C4_02"), EMode::Range, HM(5, 30), HM(7, 0), EWeather::Mist,
			TEXT("Dawn on steel.")));

		Locks.Add(MakeLock(TEXT("C4_03"), EMode::Range, HM(15, 0), HM(17, 0), EWeather::Thunderstorm,
			TEXT("Thunderstorm breaking. Lightning governed by the Flash Governor.")));

		FTNWKMissionLockSpec C4_04 = MakeLock(TEXT("C4_04"), EMode::Range, HM(18, 0), HM(19, 30), EWeather::Rain,
			TEXT("Rain, full overcast. No direct sun at all. Grief comes from weather and clock, never an override."));
		C4_04.bOverrideCloudCover = true;
		C4_04.CloudCover = 1.f;
		C4_04.bNoDirectSun = true;
		Locks.Add(C4_04);

		FTNWKMissionLockSpec C5_02 = MakeLock(TEXT("C5_02"), EMode::Range, HM(10, 0), HM(15, 0), EWeather::LightSnow,
			TEXT("First snow. Winter profile from this mission on."));
		C5_02.bLockSeasonProfile = true;
		C5_02.SeasonProfile = ETNWKSeasonProfileId::Winter;
		Locks.Add(C5_02);

		FTNWKMissionLockSpec C5_04 = MakeLock(TEXT("C5_04"), EMode::Range, HM(22, 0), HM(2, 0), EWeather::LightSnow,
			TEXT("Light snow, calm. Fire is the only warm light; blue snow against fire comes from weather and clock."));
		C5_04.bOverrideWindStrength = true;
		C5_04.WindStrength = 0.05f;
		Locks.Add(C5_04);

		Locks.Add(MakeLock(TEXT("C5_05"), EMode::Range, HM(5, 0), HM(6, 30), EWeather::Clear,
			TEXT("Clear, ash fall (particles share the snow system). Pre-dawn blue.")));

		Locks.Add(MakeLock(TEXT("E04"), EMode::Scripted, HM(19, 30), HM(21, 30), EWeather::Clear,
			TEXT("Mirrors P01's composition.")));

		return Locks;
	}
}

TConstArrayView<FTNWKMissionLockSpec> TNWKAtmosphere::GetReferenceLockSpecs()
{
	static const TArray<FTNWKMissionLockSpec> Locks = BuildReferenceLocks();
	return Locks;
}

const FTNWKMissionLockSpec* TNWKAtmosphere::FindReferenceLockSpec(FName MissionId)
{
	for (const FTNWKMissionLockSpec& Spec : GetReferenceLockSpecs())
	{
		if (Spec.MissionId == MissionId)
		{
			return &Spec;
		}
	}
	return nullptr;
}
