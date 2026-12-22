#include "LookCam/TNWKLookCam.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#define TNWK_LOOKCAM_TEST_FLAGS (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

namespace TNWKLookCamTest
{
	constexpr int32 Width = 16;
	constexpr int32 Height = 1080;

	/** Three flat bands; the ground starts where the ground band does, inside the key band. */
	TArray64<FColor> Bands(const FColor& Sky, const FColor& Key, const FColor& Ground)
	{
		TArray64<FColor> Pixels;
		Pixels.Reserve(Width * Height);
		for (int32 Row = 0; Row < Height; ++Row)
		{
			const FColor& Colour = Row < 300 ? Sky : Row < 648 ? Key : Ground;
			for (int32 Column = 0; Column < Width; ++Column)
			{
				Pixels.Add(Colour);
			}
		}
		return Pixels;
	}

	/** Any light at all, near Colour, as a finished frame would have. */
	FTNWKLookMeasure Flat(const FTNWKColourScriptTile& Tile, float Off)
	{
		FTNWKLookMeasure Measure;
		Measure.Brightest = 1.f;
		for (int32 Band = 0; Band < TNWKLookBandCount; ++Band)
		{
			Measure.Lab[Band] = Tile.GetLab(static_cast<ETNWKLookBand>(Band)) + FVector3f(Off, 0.f, 0.f);
		}
		return Measure;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKLookCamMeasureTest, "TNWK.Render.LookCam.Measure", TNWK_LOOKCAM_TEST_FLAGS)

bool FTNWKLookCamMeasureTest::RunTest(const FString& Parameters)
{
	using namespace TNWKLookCamTest;
	int32 First = 0;
	int32 Last = 0;
	TNWKLookCam::GetRows(ETNWKLookBand::Sky, Height, First, Last);
	TestTrue(TEXT("Sky rows 0 to 215"), First == 0 && Last == 216);
	TNWKLookCam::GetRows(ETNWKLookBand::Key, Height, First, Last);
	TestTrue(TEXT("Key rows 572 to 679"), First == 572 && Last == 680);
	TNWKLookCam::GetRows(ETNWKLookBand::Ground, Height, First, Last);
	TestTrue(TEXT("Ground rows 648 to 1079"), First == 648 && Last == 1080);

	// OKLab of #6f8fb5, #e8b56a and #4a5b34, worked out apart from this code.
	const FVector3f Sky(0.64033f, -0.01971f, -0.06490f);
	const FVector3f Key(0.80392f, 0.02715f, 0.10677f);
	const FVector3f Ground(0.44624f, -0.03896f, 0.04997f);
	const TArray64<FColor> Pixels = Bands(FColor(0x6F, 0x8F, 0xB5), FColor(0xE8, 0xB5, 0x6A), FColor(0x4A, 0x5B, 0x34));
	FTNWKLookMeasure Measure;
	TestTrue(TEXT("Measured"), TNWKLookCam::Measure(Pixels, Width, Height, Measure));
	const FVector3f Expected[TNWKLookBandCount] = { Sky, (Key * 76.f + Ground * 32.f) / 108.f, Ground };
	for (int32 Band = 0; Band < TNWKLookBandCount; ++Band)
	{
		TestTrue(*FString::Printf(TEXT("The %s matches the reference to 0.001"), TNWKLookCam::GetBandName(static_cast<ETNWKLookBand>(Band))),
			(Measure.Lab[Band] - Expected[Band]).GetAbsMax() <= 0.001f);
	}
	TestFalse(TEXT("A frame of the wrong size is refused"), TNWKLookCam::Measure(Pixels, Width + 1, Height, Measure));

	const TArray64<FColor> Black = Bands(FColor::Black, FColor::Black, FColor::Black);
	TNWKLookCam::Measure(Black, Width, Height, Measure);
	TestTrue(TEXT("Black is black"), Measure.IsBlack());

	const TArray64<FColor> Split = Bands(FColor::White, FColor::White, FColor::Black);
	TestEqual(TEXT("White on black is 21 to 1"),
		TNWKLookCam::MeasureContrast(Split, Width, Height, FIntRect(0, 0, 4, 4), FIntRect(0, 1000, 4, 1004)), 21.f, 0.01f);
	TestEqual(TEXT("A region off the picture gives nothing"),
		TNWKLookCam::MeasureContrast(Split, Width, Height, FIntRect(0, 0, 99, 4), FIntRect(0, 1000, 4, 1004)), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKLookCamCompareTest, "TNWK.Render.LookCam.Compare", TNWK_LOOKCAM_TEST_FLAGS)

bool FTNWKLookCamCompareTest::RunTest(const FString& Parameters)
{
	using namespace TNWKLookCamTest;
	const FTNWKColourScriptTile* Tile = TNWKColourScript::Find(TEXT("C4_04"));
	if (!TestNotNull(TEXT("C4_04 has a tile"), Tile))
	{
		return false;
	}
	const auto StateOf = [Tile](const FTNWKLookMeasure& Laptop, const FTNWKLookMeasure* High)
	{
		FTNWKLookResult Result;
		Result.Tile = Tile;
		TNWKLookCam::Compare(Laptop, High, Result);
		return Result.State;
	};
	TestTrue(TEXT("Within 0.10 passes"), StateOf(Flat(*Tile, 0.09f), nullptr) == ETNWKLookState::Pass);
	TestTrue(TEXT("Past 0.10 goes to art review"), StateOf(Flat(*Tile, 0.11f), nullptr) == ETNWKLookState::Miss);
	const FTNWKLookMeasure Near = Flat(*Tile, 0.04f);
	const FTNWKLookMeasure Far = Flat(*Tile, 0.06f);
	TestTrue(TEXT("High within 0.05 of Laptop passes"), StateOf(Flat(*Tile, 0.f), &Near) == ETNWKLookState::Pass);
	TestTrue(TEXT("High past 0.05 is a miss"), StateOf(Flat(*Tile, 0.f), &Far) == ETNWKLookState::Miss);
	TestTrue(TEXT("A black frame is a failure"), StateOf(FTNWKLookMeasure(), nullptr) == ETNWKLookState::Failed);

	TArray<FTNWKLookResult> Results;
	for (const FTNWKColourScriptTile& Each : TNWKColourScript::GetTiles())
	{
		Results.AddDefaulted_GetRef().Tile = &Each;
	}
	const FString Report = TNWKLookCam::BuildReport(Results, TEXT("2026-12-21"), {});
	TestTrue(TEXT("The report counts all 36 as having no content yet"), Report.Contains(TEXT("36 with no content yet")));
	TestTrue(TEXT("It runs from P01 to E04"), Report.Find(TEXT("<h2>P01</h2>")) != INDEX_NONE
		&& Report.Find(TEXT("<h2>P01</h2>")) < Report.Find(TEXT("<h2>E04</h2>")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKLookCamPageTest, "TNWK.Render.LookCam.ColourScriptPage", TNWK_LOOKCAM_TEST_FLAGS)

bool FTNWKLookCamPageTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("36 missions"), TNWKColourScript::GetTiles().Num(), 36);
	FString Html;
	if (!FFileHelper::LoadFileToString(Html, *(FPaths::ProjectDir() / TEXT("docs/VISUAL_REQUIREMENTS.html"))))
	{
		AddInfo(TEXT("The colour script page is not beside this build; nothing to compare."));
		return true;
	}
	TArray<FString> Differences;
	TNWKColourScript::MatchesPage(Html, Differences);
	for (const FString& Difference : Differences)
	{
		AddError(Difference);
	}

	// A changed colour is found.
	const int32 At = Html.Find(TEXT(",c:['#"));
	if (TestTrue(TEXT("The page has tiles"), At != INDEX_NONE))
	{
		Html[At + 6] = Html[At + 6] == TEXT('0') ? TEXT('1') : TEXT('0');
		Differences.Reset();
		TestFalse(TEXT("A changed colour fails"), TNWKColourScript::MatchesPage(Html, Differences));
		TestEqual(TEXT("and only that one"), Differences.Num(), 1);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
