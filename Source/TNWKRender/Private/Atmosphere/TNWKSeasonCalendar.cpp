#include "Atmosphere/TNWKSeasonCalendar.h"

FTNWKSeasonCalendar::FTNWKSeasonCalendar()
{
	// calendar.json: "seasons": { "winter": [12, 1, 2], "spring": [3, 4, 5], "summer": [6, 7, 8], "autumn": [9, 10, 11] }
	using ESeason = ETNWKSeasonProfileId;
	MonthSeasons = {
		ESeason::Winter, ESeason::Winter,
		ESeason::Spring, ESeason::Spring, ESeason::Spring,
		ESeason::Summer, ESeason::Summer, ESeason::Summer,
		ESeason::Autumn, ESeason::Autumn, ESeason::Autumn,
		ESeason::Winter
	};

	FTNWKSeasonDateOverride FirstSnow;
	FirstSnow.From = FTNWKAtmosphereDate(1903, 11, 1);
	FirstSnow.To = FTNWKAtmosphereDate(1903, 12, 1);
	FirstSnow.Season = ESeason::Winter;
	FirstSnow.Source = TEXT("WORLD_STREAMING_ARCHITECTURE.md section 6: C5_02 - C5_05, November 1903, Winter (first snow)");
	DateOverrides.Add(FirstSnow);

	FTNWKSeasonDateOverride Epilogue;
	Epilogue.From = FTNWKAtmosphereDate(1910, 8, 1);
	Epilogue.To = FTNWKAtmosphereDate(1910, 10, 1);
	Epilogue.Season = ESeason::LateSummer1910;
	Epilogue.Source = TEXT("WORLD_STREAMING_ARCHITECTURE.md section 6: Epilogue 1910, late summer 1910 (October falls to the month table: autumn for E03)");
	DateOverrides.Add(Epilogue);
}

ETNWKSeasonProfileId FTNWKSeasonCalendar::ResolveSeason(const FTNWKAtmosphereDate& Date) const
{
	for (const FTNWKSeasonDateOverride& Override : DateOverrides)
	{
		if (!(Date < Override.From) && Date < Override.To)
		{
			return Override.Season;
		}
	}
	const int32 MonthIndex = Date.Month - 1;
	if (MonthSeasons.IsValidIndex(MonthIndex))
	{
		return MonthSeasons[MonthIndex];
	}
	return ETNWKSeasonProfileId::Spring;
}

bool FTNWKSeasonCalendar::ComputeWeights(const FTNWKAtmosphereDate& Date, float* OutWeights) const
{
	check(OutWeights);
	for (int32 Index = 0; Index < TNWKSeasonProfileCount; ++Index)
	{
		OutWeights[Index] = 0.f;
	}
	if (!Date.IsValid())
	{
		OutWeights[static_cast<int32>(ETNWKSeasonProfileId::Spring)] = 1.f;
		return false;
	}

	const int32 HalfWindow = FMath::Clamp(BlendHalfWindowDays, 0, 45);
	const int32 Centre = Date.ToDayNumber();
	int32 Counts[TNWKSeasonProfileCount] = {};
	for (int32 Offset = -HalfWindow; Offset <= HalfWindow; ++Offset)
	{
		const ETNWKSeasonProfileId Season = ResolveSeason(FTNWKAtmosphereDate::FromDayNumber(Centre + Offset));
		++Counts[static_cast<int32>(Season)];
	}
	const float Total = static_cast<float>(2 * HalfWindow + 1);
	for (int32 Index = 0; Index < TNWKSeasonProfileCount; ++Index)
	{
		OutWeights[Index] = static_cast<float>(Counts[Index]) / Total;
	}
	return true;
}
