#include "Grading/TNWKLookOverride.h"

#include "Atmosphere/TNWKAtmosphereAuthority.h"
#include "Atmosphere/TNWKAtmosphereState.h"

const FTNWKLookOverrideEntry& TNWKLookOverrides::Memory1891()
{
	static const FTNWKLookOverrideEntry Entry = []()
	{
		FTNWKLookOverrideEntry Memory;
		FTNWKLookOverrideRequest& Request = Memory.Request;
		Request.OverrideName = FTNWKLookOverrideRegistry::Memory1891();
		Request.bFixClock = true;
		Request.FixedClockMinutes = 23 * 60;
		Request.FixedDate = FTNWKAtmosphereDate(1891, 1, 24); // The moon is full and high.
		Request.bFixWeather = true;
		Request.FixedWeather = ETNWKAtmosphereWeather::Clear;
		Request.bFixSeasonProfile = true;
		Request.SeasonProfile = ETNWKSeasonProfileId::Winter;
		Request.bFixExposure = true;
		Request.FixedExposureEV100 = -2.f; // Where the eye already rests on a moonlit night.
		Request.LUTWeight = 1.f;
		// Cold comes from the moon and the frost. The grade adds almost none: greys stay grey, and nothing goes sepia.
		Memory.Grade = FTNWKGradeValues::Make(6500.f, 1.f, 1.02f, FLinearColor(0.985f, 1.f, 1.02f), FLinearColor(1.f, 1.f, 1.f));
		for (const FName Mission : FTNWKLookOverrideRegistry::GetApprovedMissions(Request.OverrideName))
		{
			Memory.AllowedMissions.Add(Mission);
		}
		return Memory;
	}();
	return Entry;
}

const FTNWKLookOverrideEntry* TNWKLookOverrides::Find(FName OverrideName)
{
	return OverrideName == Memory1891().Request.OverrideName ? &Memory1891() : nullptr;
}

void TNWKLookOverrides::Validate(const FTNWKLookOverrideEntry& Entry, TArray<FString>& OutProblems)
{
	const FName Name = Entry.Request.OverrideName;
	if (!FTNWKLookOverrideRegistry::IsRegistered(Name))
	{
		OutProblems.Add(FString::Printf(TEXT("%s is not an approved override"), *Name.ToString()));
	}
	if (Entry.Approver.TrimStartAndEnd().IsEmpty())
	{
		OutProblems.Add(FString::Printf(TEXT("%s names no approver"), *Name.ToString()));
	}
	FTNWKAtmosphereDate Date;
	if (!FTNWKAtmosphereDate::Parse(Entry.ApprovedOn, Date))
	{
		OutProblems.Add(FString::Printf(TEXT("%s has no approval date (YYYY-MM-DD)"), *Name.ToString()));
	}
	if (Entry.AllowedMissions.IsEmpty())
	{
		OutProblems.Add(FString::Printf(TEXT("%s lists no missions"), *Name.ToString()));
	}
	for (const FName Mission : Entry.AllowedMissions)
	{
		const FString Problem = ValidateUse(Name, Mission);
		if (!Problem.IsEmpty())
		{
			OutProblems.Add(Problem);
		}
	}

	// The colour rules: the memory is not tinted. A grey must come out grey.
	for (const float Level : { 0.02f, 0.18f, 0.7f })
	{
		const FVector3f Lab = TNWKOKLab::FromLinear(Entry.Grade.Apply(FLinearColor(Level, Level, Level, 1.f)));
		// Relative to lightness as well: a tint in deep shadow is a small number but a strong colour.
		if (FMath::Sqrt(Lab.Y * Lab.Y + Lab.Z * Lab.Z) > FMath::Min(0.02f, 0.04f * Lab.X))
		{
			OutProblems.Add(FString::Printf(TEXT("%s tints greys (at %.2f)"), *Name.ToString(), Level));
			break;
		}
	}
	if (FMath::Abs(Entry.Grade.WhiteTemp - 6500.f) > 150.f)
	{
		OutProblems.Add(FString::Printf(TEXT("%s shifts white to %.0f K"), *Name.ToString(), Entry.Grade.WhiteTemp));
	}
}

FString TNWKLookOverrides::ValidateUse(FName OverrideName, FName MissionId)
{
	return FTNWKLookOverrideRegistry::IsApproved(OverrideName, MissionId) ? FString()
		: FString::Printf(TEXT("%s is not approved in %s"), *OverrideName.ToString(), *MissionId.ToString());
}
