// The Names We Keep: unofficial fan concept. World-state core (US-NAR-02).

#include "WorldState/StoryCoreTypes.h"

FStoryCoreValue FStoryCoreValue::MakeBool(bool bIn)
{
	FStoryCoreValue V;
	V.Type = EStoryCoreValueType::Bool;
	V.bBool = bIn;
	return V;
}

FStoryCoreValue FStoryCoreValue::MakeNumber(double In)
{
	FStoryCoreValue V;
	V.Type = EStoryCoreValueType::Number;
	V.Number = In;
	return V;
}

FStoryCoreValue FStoryCoreValue::MakeString(const FString& In)
{
	FStoryCoreValue V;
	V.Type = EStoryCoreValueType::String;
	V.String = In;
	return V;
}

FStoryCoreValue FStoryCoreValue::MakeList(const TArray<FString>& In)
{
	FStoryCoreValue V;
	V.Type = EStoryCoreValueType::List;
	V.List = In;
	return V;
}

bool FStoryCoreValue::StrictEquals(const FStoryCoreValue& Other) const
{
	if (Type != Other.Type)
	{
		return false;
	}
	switch (Type)
	{
	case EStoryCoreValueType::None:
		return true;
	case EStoryCoreValueType::Bool:
		return bBool == Other.bBool;
	case EStoryCoreValueType::Number:
		return Number == Other.Number;
	case EStoryCoreValueType::String:
		// A packaged build doesn't keep an FName's capitals, so an ID that has been one can come back as "Player".
		// No two story IDs differ only by capitals: compare them without. The same goes for every ID comparison here.
		return String.Equals(Other.String, ESearchCase::IgnoreCase);
	case EStoryCoreValueType::List:
	default:
		return false; // arrays are compared by identity in JS
	}
}

bool FStoryCoreValue::EqualsOrContains(const FStoryCoreValue& Needle) const
{
	if (Type == EStoryCoreValueType::List)
	{
		if (Needle.Type != EStoryCoreValueType::String)
		{
			return false;
		}
		for (const FString& Item : List)
		{
			if (Item.Equals(Needle.String, ESearchCase::IgnoreCase))
			{
				return true;
			}
		}
		return false;
	}
	return StrictEquals(Needle);
}

namespace StoryCoreTypesPrivate
{
	static FString NumberToJs(double Value)
	{
		if (FMath::IsFinite(Value) && Value == FMath::RoundToDouble(Value) && FMath::Abs(Value) < 9.0e15)
		{
			return FString::Printf(TEXT("%lld"), static_cast<long long>(Value));
		}
		// World-state amounts are whole numbers by validation; this branch is a readable fallback only.
		return FString::SanitizeFloat(Value);
	}
}

FString FStoryCoreValue::ToJsString() const
{
	switch (Type)
	{
	case EStoryCoreValueType::Bool:
		return bBool ? TEXT("true") : TEXT("false");
	case EStoryCoreValueType::Number:
		return StoryCoreTypesPrivate::NumberToJs(Number);
	case EStoryCoreValueType::String:
		return String;
	case EStoryCoreValueType::List:
		return FString::Join(List, TEXT(","));
	case EStoryCoreValueType::None:
	default:
		return TEXT("undefined");
	}
}

namespace StoryCoreNames
{
	const TCHAR* MissionStatusName(EStoryMissionStatus Status)
	{
		switch (Status)
		{
		case EStoryMissionStatus::Available: return TEXT("available");
		case EStoryMissionStatus::Active: return TEXT("active");
		case EStoryMissionStatus::Complete: return TEXT("complete");
		case EStoryMissionStatus::Expired: return TEXT("expired");
		case EStoryMissionStatus::Locked:
		default: return TEXT("locked");
		}
	}

	bool ParseMissionStatus(const FString& In, EStoryMissionStatus& Out)
	{
		static const EStoryMissionStatus All[] = {
			EStoryMissionStatus::Locked, EStoryMissionStatus::Available, EStoryMissionStatus::Active,
			EStoryMissionStatus::Complete, EStoryMissionStatus::Expired };
		for (EStoryMissionStatus S : All)
		{
			if (In.Equals(MissionStatusName(S), ESearchCase::IgnoreCase))
			{
				Out = S;
				return true;
			}
		}
		return false;
	}

	const TCHAR* BandName(EStoryCoreBand Band)
	{
		switch (Band)
		{
		case EStoryCoreBand::Mid: return TEXT("mid");
		case EStoryCoreBand::High: return TEXT("high");
		case EStoryCoreBand::Low:
		default: return TEXT("low");
		}
	}

	bool ParseBand(const FString& In, EStoryCoreBand& Out)
	{
		if (In.Equals(TEXT("low"), ESearchCase::CaseSensitive)) { Out = EStoryCoreBand::Low; return true; }
		if (In.Equals(TEXT("mid"), ESearchCase::CaseSensitive)) { Out = EStoryCoreBand::Mid; return true; }
		if (In.Equals(TEXT("high"), ESearchCase::CaseSensitive)) { Out = EStoryCoreBand::High; return true; }
		return false;
	}

	const TCHAR* FreeRoamName(EStoryFreeRoam FreeRoam)
	{
		switch (FreeRoam)
		{
		case EStoryFreeRoam::Open: return TEXT("open");
		case EStoryFreeRoam::Closed: return TEXT("closed");
		case EStoryFreeRoam::Mercy:
		default: return TEXT("mercy");
		}
	}

	bool ParseFreeRoam(const FString& In, EStoryFreeRoam& Out)
	{
		if (In.Equals(TEXT("open"), ESearchCase::CaseSensitive)) { Out = EStoryFreeRoam::Open; return true; }
		if (In.Equals(TEXT("mercy"), ESearchCase::CaseSensitive)) { Out = EStoryFreeRoam::Mercy; return true; }
		if (In.Equals(TEXT("closed"), ESearchCase::CaseSensitive)) { Out = EStoryFreeRoam::Closed; return true; }
		return false;
	}
}

// Howard Hinnant's days-from-civil, shifted so 0001-01-01 is day 1.
int32 FStoryDay::FromCivil(int32 Year, int32 Month, int32 DayOfMonth)
{
	const int32 Y = Year - (Month <= 2 ? 1 : 0);
	const int32 Era = (Y >= 0 ? Y : Y - 399) / 400;
	const int32 Yoe = Y - Era * 400;
	const int32 Doy = (153 * (Month + (Month > 2 ? -3 : 9)) + 2) / 5 + DayOfMonth - 1;
	const int32 Doe = Yoe * 365 + Yoe / 4 - Yoe / 100 + Doy;
	const int32 DaysFrom0000_03_01 = Era * 146097 + Doe;
	// 0001-01-01 is 306 days after 0000-03-01.
	return DaysFrom0000_03_01 - 306 + 1;
}

void FStoryDay::ToCivil(int32 Day, int32& OutYear, int32& OutMonth, int32& OutDayOfMonth)
{
	const int32 Z = Day - 1 + 306;
	const int32 Era = (Z >= 0 ? Z : Z - 146096) / 146097;
	const int32 Doe = Z - Era * 146097;
	const int32 Yoe = (Doe - Doe / 1460 + Doe / 36524 - Doe / 146096) / 365;
	const int32 Y = Yoe + Era * 400;
	const int32 Doy = Doe - (365 * Yoe + Yoe / 4 - Yoe / 100);
	const int32 Mp = (5 * Doy + 2) / 153;
	OutDayOfMonth = Doy - (153 * Mp + 2) / 5 + 1;
	OutMonth = Mp < 10 ? Mp + 3 : Mp - 9;
	OutYear = Y + (OutMonth <= 2 ? 1 : 0);
}

int32 FStoryDay::Never()
{
	static const int32 Value = FromCivil(9999, 12, 31);
	return Value;
}

int32 FStoryDay::Parse(const FString& Iso)
{
	if (Iso.Len() != 10 || Iso[4] != TEXT('-') || Iso[7] != TEXT('-'))
	{
		return None;
	}
	for (int32 I = 0; I < 10; ++I)
	{
		if (I != 4 && I != 7 && !FChar::IsDigit(Iso[I]))
		{
			return None;
		}
	}
	const int32 Year = FCString::Atoi(*Iso.Mid(0, 4));
	const int32 Month = FCString::Atoi(*Iso.Mid(5, 2));
	const int32 Dom = FCString::Atoi(*Iso.Mid(8, 2));
	if (Year < 1 || Month < 1 || Month > 12 || Dom < 1)
	{
		return None;
	}
	const int32 Day = FromCivil(Year, Month, Dom);
	int32 Y2 = 0;
	int32 M2 = 0;
	int32 D2 = 0;
	ToCivil(Day, Y2, M2, D2);
	return (Y2 == Year && M2 == Month && D2 == Dom) ? Day : None; // rejects 1903-02-30
}

FString FStoryDay::Format(int32 Day)
{
	if (Day == None)
	{
		return FString();
	}
	int32 Y = 0;
	int32 M = 0;
	int32 D = 0;
	ToCivil(Day, Y, M, D);
	return FString::Printf(TEXT("%04d-%02d-%02d"), Y, M, D);
}

int32 FStoryDay::Month(int32 Day)
{
	int32 Y = 0;
	int32 M = 0;
	int32 D = 0;
	ToCivil(Day, Y, M, D);
	return M;
}
