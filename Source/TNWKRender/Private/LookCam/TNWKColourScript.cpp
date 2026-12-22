#include "LookCam/TNWKColourScript.h"

#include "Atmosphere/TNWKAtmosphereState.h"

namespace TNWKColourScriptData
{
	// Copied from the `c:[...]` lists of docs/VISUAL_REQUIREMENTS.html. TNWK.Render.LookCam.ColourScript fails when
	// the page and this table part ways.
	const FTNWKColourScriptTile Tiles[] = {
		{ TEXT("P01"), { 0xb9cfdc, 0xe8b872, 0x6b4a2f }, 17 * 60 + 0, ETNWKAtmosphereWeather::Clear, false },
		{ TEXT("P02"), { 0x2a3a4e, 0xf0702a, 0x1c1a18 }, 23 * 60 + 0, ETNWKAtmosphereWeather::Clear, true },
		{ TEXT("C1_01"), { 0x8fb6d6, 0xe3c58a, 0x7a5a3a }, 12 * 60 + 0, ETNWKAtmosphereWeather::Clear, false },
		{ TEXT("C1_02"), { 0xc6dbe4, 0xf0e6cf, 0x6f8a4e }, 8 * 60 + 30, ETNWKAtmosphereWeather::Clear, false },
		{ TEXT("C1_03"), { 0xa9bccb, 0xb5714f, 0x3e3a36 }, 11 * 60 + 0, ETNWKAtmosphereWeather::FairCumulus, false },
		{ TEXT("C1_04"), { 0xcfd6d8, 0xe0a95c, 0x23201d }, 10 * 60 + 0, ETNWKAtmosphereWeather::FairCumulus, false },
		{ TEXT("C1_05"), { 0xb3cde0, 0xece8df, 0x1f2a38 }, 12 * 60 + 0, ETNWKAtmosphereWeather::Clear, false },
		{ TEXT("C2_01"), { 0xcbd3cf, 0xd9b36a, 0x5e4b3a }, 15 * 60 + 30, ETNWKAtmosphereWeather::HazyDust, false },
		{ TEXT("C2_02"), { 0xb0b4b2, 0xa99a80, 0x514a40 }, 12 * 60 + 0, ETNWKAtmosphereWeather::Overcast, false },
		{ TEXT("C2_03"), { 0xf2c98a, 0xe59a4c, 0x3f5b3c }, 18 * 60 + 45, ETNWKAtmosphereWeather::Clear, false },
		{ TEXT("C2_04"), { 0x2e3b4e, 0xd8a24a, 0x1c1a18 }, 21 * 60 + 30, ETNWKAtmosphereWeather::Clear, false },
		{ TEXT("C2_05"), { 0x47607a, 0xe2b36b, 0x2a2420 }, 20 * 60 + 0, ETNWKAtmosphereWeather::Clear, false },
		{ TEXT("C3_01"), { 0x8ec3e6, 0xe9d7a6, 0x8c7a4e }, 11 * 60 + 0, ETNWKAtmosphereWeather::Clear, false },
		{ TEXT("C3_02"), { 0xc4cfd3, 0xd8b07a, 0x5a4632 }, 15 * 60 + 0, ETNWKAtmosphereWeather::FairCumulus, false },
		{ TEXT("C3_03"), { 0xd9c8a8, 0xe08a4c, 0x6a5038 }, 18 * 60 + 45, ETNWKAtmosphereWeather::Clear, false },
		{ TEXT("C3_04"), { 0xb9c3c9, 0xc9b48a, 0x3a3633 }, 14 * 60 + 0, ETNWKAtmosphereWeather::FairCumulus, false },
		{ TEXT("C3_05"), { 0xcde3ee, 0xf3e2b8, 0x8a6a45 }, 9 * 60 + 0, ETNWKAtmosphereWeather::Clear, false },
		{ TEXT("C4_01"), { 0xa7adb0, 0xb59a72, 0x4d4339 }, 14 * 60 + 0, ETNWKAtmosphereWeather::Overcast, false },
		{ TEXT("C4_02"), { 0xc5ccd4, 0xd48b55, 0x3b3f44 }, 6 * 60 + 0, ETNWKAtmosphereWeather::Mist, false },
		{ TEXT("C4_03"), { 0x59636b, 0xd9cfc0, 0x2b2a28 }, 16 * 60 + 0, ETNWKAtmosphereWeather::Thunderstorm, false },
		{ TEXT("C4_04"), { 0x7b8288, 0x9a8d7e, 0x3a3633 }, 18 * 60 + 30, ETNWKAtmosphereWeather::Rain, false },
		{ TEXT("C4_05"), { 0x1f2a36, 0xe8a650, 0x2a2522 }, 22 * 60 + 0, ETNWKAtmosphereWeather::Clear, false },
		{ TEXT("C5_01"), { 0x9fc4dc, 0xe0a640, 0x6a4a2e }, 11 * 60 + 0, ETNWKAtmosphereWeather::Clear, false },
		{ TEXT("C5_02"), { 0xc9d1d6, 0xeef0ee, 0x5b5650 }, 12 * 60 + 0, ETNWKAtmosphereWeather::LightSnow, false },
		{ TEXT("C5_03"), { 0x3d5168, 0xe3b56a, 0x2b2f33 }, 17 * 60 + 15, ETNWKAtmosphereWeather::Clear, false },
		{ TEXT("C5_04"), { 0x1b2430, 0xf0702a, 0x141414 }, 23 * 60 + 0, ETNWKAtmosphereWeather::LightSnow, true },
		{ TEXT("C5_05"), { 0x5d7086, 0xd9dde0, 0x3a3b3d }, 5 * 60 + 45, ETNWKAtmosphereWeather::Clear, false },
		{ TEXT("C6_01"), { 0xc3ccd2, 0xd7c4a0, 0x4a3c30 }, 11 * 60 + 0, ETNWKAtmosphereWeather::FairCumulus, false },
		{ TEXT("C6_02"), { 0xc8d3d8, 0xd0b98c, 0x3b3a37 }, 11 * 60 + 0, ETNWKAtmosphereWeather::FairCumulus, false },
		{ TEXT("C6_03"), { 0x8f969a, 0xc2b8a6, 0x2e2e2e }, 14 * 60 + 0, ETNWKAtmosphereWeather::Overcast, false },
		{ TEXT("C6_04"), { 0xa9b6bd, 0xe5cf9a, 0x3a3530 }, 12 * 60 + 0, ETNWKAtmosphereWeather::FairCumulus, false },
		{ TEXT("C6_05"), { 0xd8e4ea, 0xf1d08e, 0x4a4038 }, 14 * 60 + 0, ETNWKAtmosphereWeather::Clear, false },
		{ TEXT("E01"), { 0xa8d0ea, 0xf0cf8a, 0x7c8a52 }, 9 * 60 + 0, ETNWKAtmosphereWeather::Clear, false },
		{ TEXT("E02"), { 0xd4dade, 0xe6b764, 0x1e1c1a }, 14 * 60 + 0, ETNWKAtmosphereWeather::FairCumulus, false },
		{ TEXT("E03"), { 0xc2cdd3, 0xc98e4e, 0x5e4a36 }, 15 * 60 + 0, ETNWKAtmosphereWeather::HazyDust, false },
		{ TEXT("E04"), { 0x2f3d55, 0xf0b765, 0x6b4a2f }, 20 * 60 + 0, ETNWKAtmosphereWeather::Clear, false },
	};

	constexpr int32 Count = static_cast<int32>(UE_ARRAY_COUNT(Tiles));

	/** The text between Open and Close after From, or empty. */
	FString Between(const FString& Text, const TCHAR* Open, const TCHAR* Close, int32 From)
	{
		const int32 Start = Text.Find(Open, ESearchCase::CaseSensitive, ESearchDir::FromStart, From);
		if (Start == INDEX_NONE)
		{
			return FString();
		}
		const int32 Inside = Start + FCString::Strlen(Open);
		const int32 End = Text.Find(Close, ESearchCase::CaseSensitive, ESearchDir::FromStart, Inside);
		return End == INDEX_NONE ? FString() : Text.Mid(Inside, End - Inside);
	}
}

FLinearColor FTNWKColourScriptTile::GetLinear(ETNWKLookBand Band) const
{
	const uint32 Value = Hex[static_cast<int32>(Band)];
	return FLinearColor::FromSRGBColor(FColor(
		static_cast<uint8>((Value >> 16) & 0xFF), static_cast<uint8>((Value >> 8) & 0xFF), static_cast<uint8>(Value & 0xFF)));
}

FVector3f FTNWKColourScriptTile::GetLab(ETNWKLookBand Band) const
{
	return TNWKOKLab::FromLinear(GetLinear(Band));
}

TConstArrayView<FTNWKColourScriptTile> TNWKColourScript::GetTiles()
{
	return MakeArrayView(TNWKColourScriptData::Tiles);
}

const FTNWKColourScriptTile* TNWKColourScript::Find(FName MissionId)
{
	if (MissionId.IsNone())
	{
		return nullptr;
	}
	for (const FTNWKColourScriptTile& Tile : TNWKColourScriptData::Tiles)
	{
		if (MissionId == FName(Tile.MissionId, FNAME_Find))
		{
			return &Tile;
		}
	}
	return nullptr;
}

bool TNWKColourScript::MatchesPage(const FString& Html, TArray<FString>& OutDifferences)
{
	const int32 Before = OutDifferences.Num();
	int32 Row = 0;
	int32 From = 0;
	while (true)
	{
		// A mission row opens with its ID and chapter; the page's other lists have no `ch:`.
		From = Html.Find(TEXT("{id:'"), ESearchCase::CaseSensitive, ESearchDir::FromStart, From);
		if (From == INDEX_NONE)
		{
			break;
		}
		const FString MissionId = TNWKColourScriptData::Between(Html, TEXT("{id:'"), TEXT("'"), From);
		const FString Colours = TNWKColourScriptData::Between(Html, TEXT(",c:["), TEXT("]"), From);
		From += 5;

		if (Row >= TNWKColourScriptData::Count)
		{
			OutDifferences.Add(FString::Printf(TEXT("%s is on the page and not in the table"), *MissionId));
			++Row;
			continue;
		}
		const FTNWKColourScriptTile& Tile = TNWKColourScriptData::Tiles[Row++];
		const FString Expected = FString::Printf(TEXT("'#%06x','#%06x','#%06x'"), Tile.Hex[0], Tile.Hex[1], Tile.Hex[2]);
		if (!MissionId.Equals(Tile.MissionId, ESearchCase::CaseSensitive))
		{
			OutDifferences.Add(FString::Printf(TEXT("Row %d is %s on the page and %s in the table"), Row, *MissionId, Tile.MissionId));
		}
		else if (!Colours.Equals(Expected, ESearchCase::IgnoreCase))
		{
			OutDifferences.Add(FString::Printf(TEXT("%s is %s on the page and %s in the table"), *MissionId, *Colours, *Expected));
		}
	}
	if (Row < TNWKColourScriptData::Count)
	{
		OutDifferences.Add(FString::Printf(TEXT("The page has %d missions; the table has %d"), Row, TNWKColourScriptData::Count));
	}
	return OutDifferences.Num() == Before;
}
