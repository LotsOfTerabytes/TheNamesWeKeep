#include "Atmosphere/TNWKAtmosphereDirector.h"
#include "Atmosphere/TNWKAtmosphereLog.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Misc/OutputDeviceRedirector.h"

#if !UE_BUILD_SHIPPING

namespace
{
	UTNWKAtmosphereDirector* FindDirector(UWorld* World)
	{
		UTNWKAtmosphereDirector* Director = World ? World->GetSubsystem<UTNWKAtmosphereDirector>() : nullptr;
		if (!Director)
		{
			UE_LOG(LogTNWKAtmosphere, Warning, TEXT("No Atmosphere Director in this world (game and PIE worlds only)."));
		}
		return Director;
	}

	bool IsAuto(const TArray<FString>& Args)
	{
		return Args.Num() == 0 || Args[0].Equals(TEXT("auto"), ESearchCase::IgnoreCase);
	}

	void SetTime(const TArray<FString>& Args, UWorld* World)
	{
		UTNWKAtmosphereDirector* Director = FindDirector(World);
		float Minutes = 0.f;
		if (!Director || Args.Num() == 0 || !TNWKAtmosphere::ParseClock(Args[0], Minutes))
		{
			UE_LOG(LogTNWKAtmosphere, Display, TEXT("Usage: tnwk.atmo.time HH:MM (or game minutes). A mission lock clamps it into its range."));
			return;
		}
		Director->SetClockMinutes(Minutes);
		UE_LOG(LogTNWKAtmosphere, Display, TEXT("Clock set to %s."), *TNWKAtmosphere::FormatClock(Director->GetClockMinutes()));
	}

	void SetDate(const TArray<FString>& Args, UWorld* World)
	{
		UTNWKAtmosphereDirector* Director = FindDirector(World);
		if (!Director)
		{
			return;
		}
		if (IsAuto(Args))
		{
			Director->SetDebugDate(TOptional<FTNWKAtmosphereDate>());
			UE_LOG(LogTNWKAtmosphere, Display, TEXT("Story date from the story state again."));
			return;
		}
		FTNWKAtmosphereDate Date;
		if (!FTNWKAtmosphereDate::Parse(Args[0], Date))
		{
			UE_LOG(LogTNWKAtmosphere, Display, TEXT("Usage: tnwk.atmo.date YYYY-MM-DD | auto"));
			return;
		}
		Director->SetDebugDate(Date);
	}

	void SetSeason(const TArray<FString>& Args, UWorld* World)
	{
		UTNWKAtmosphereDirector* Director = FindDirector(World);
		if (!Director)
		{
			return;
		}
		if (IsAuto(Args))
		{
			Director->SetDebugSeason(TOptional<ETNWKSeasonProfileId>());
			UE_LOG(LogTNWKAtmosphere, Display, TEXT("Season from the story date again."));
			return;
		}
		ETNWKSeasonProfileId Season;
		if (!TNWKAtmosphere::ParseSeason(Args[0], Season))
		{
			UE_LOG(LogTNWKAtmosphere, Display, TEXT("Usage: tnwk.atmo.season Spring|Summer|Autumn|Winter|LateSummer1910|auto"));
			return;
		}
		Director->SetDebugSeason(Season);
	}

	void SetWeather(const TArray<FString>& Args, UWorld* World)
	{
		UTNWKAtmosphereDirector* Director = FindDirector(World);
		if (!Director)
		{
			return;
		}
		if (IsAuto(Args))
		{
			Director->SetDebugWeather(TOptional<ETNWKAtmosphereWeather>());
			UE_LOG(LogTNWKAtmosphere, Display, TEXT("Weather from the weather source again."));
			return;
		}
		ETNWKAtmosphereWeather Weather;
		if (!TNWKAtmosphere::ParseWeather(Args[0], Weather))
		{
			UE_LOG(LogTNWKAtmosphere, Display, TEXT("Usage: tnwk.atmo.weather Clear|HazyDust|FairCumulus|Overcast|Mist|Drizzle|Rain|Thunderstorm|LightSnow|HeavySnow|auto (a mission lock still wins)"));
			return;
		}
		Director->SetDebugWeather(Weather);
	}

	void SetLock(const TArray<FString>& Args, UWorld* World)
	{
		UTNWKAtmosphereDirector* Director = FindDirector(World);
		if (!Director || Args.Num() == 0)
		{
			UE_LOG(LogTNWKAtmosphere, Display, TEXT("Usage: tnwk.atmo.lock <MissionId> | release"));
			return;
		}
		if (Args[0].Equals(TEXT("release"), ESearchCase::IgnoreCase))
		{
			Director->ReleaseMissionLock(NAME_None);
			return;
		}
		Director->ApplyMissionLockById(FName(*Args[0]));
	}

	void SetMission(const TArray<FString>& Args, UWorld* World)
	{
		if (UTNWKAtmosphereDirector* Director = FindDirector(World))
		{
			Director->SetDebugMissionId(IsAuto(Args) ? NAME_None : FName(*Args[0]));
		}
	}

	void DumpStack(const TArray<FString>& Args, UWorld* World)
	{
		if (UTNWKAtmosphereDirector* Director = FindDirector(World))
		{
			Director->DumpStack(*GLog);
		}
	}

	FAutoConsoleCommandWithWorldAndArgs GTimeCommand(TEXT("tnwk.atmo.time"),
		TEXT("Set the game clock: tnwk.atmo.time HH:MM"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SetTime));
	FAutoConsoleCommandWithWorldAndArgs GDateCommand(TEXT("tnwk.atmo.date"),
		TEXT("Force the story date for lighting: tnwk.atmo.date YYYY-MM-DD | auto"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SetDate));
	FAutoConsoleCommandWithWorldAndArgs GSeasonCommand(TEXT("tnwk.atmo.season"),
		TEXT("Force a season profile: tnwk.atmo.season Winter | auto"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SetSeason));
	FAutoConsoleCommandWithWorldAndArgs GWeatherCommand(TEXT("tnwk.atmo.weather"),
		TEXT("Force free-roam weather: tnwk.atmo.weather Rain | auto"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SetWeather));
	FAutoConsoleCommandWithWorldAndArgs GLockCommand(TEXT("tnwk.atmo.lock"),
		TEXT("Apply or release a mission lock: tnwk.atmo.lock C4_04 | release"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SetLock));
	FAutoConsoleCommandWithWorldAndArgs GMissionCommand(TEXT("tnwk.atmo.mission"),
		TEXT("Pretend the current mission is this ID for the override registry: tnwk.atmo.mission P02 | auto"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SetMission));
	FAutoConsoleCommandWithWorldAndArgs GStackCommand(TEXT("tnwk.atmo.stack"),
		TEXT("Print every atmosphere field, its value and the layer that supplied it."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&DumpStack));
}

#endif // !UE_BUILD_SHIPPING
