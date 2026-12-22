#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Seasons/TNWKFoliageDensity.h"
#include "Seasons/TNWKSeasonSchedule.h"
#include "Seasons/TNWKStoryCalendar.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "TNWKPlatformTypes.h"

#define TNWK_SEASON_TEST_FLAGS (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

namespace TNWKSeasonTests
{
    /** WORLD_STREAMING_ARCHITECTURE.md section 6, by the bible's mission IDs. False where the table names no profile. */
    bool GetExpected(const FString& Mission, ETNWKWorldSeason& OutSeason)
    {
        if (Mission.StartsWith(TEXT("P0")) || Mission.StartsWith(TEXT("C1_")))
        {
            OutSeason = ETNWKWorldSeason::Spring;
        }
        else if (Mission.StartsWith(TEXT("C2_")) || Mission.StartsWith(TEXT("C3_")) || Mission.StartsWith(TEXT("C4_")))
        {
            OutSeason = ETNWKWorldSeason::Summer;
        }
        else if (Mission == TEXT("C5_01") || Mission == TEXT("E03"))
        {
            OutSeason = ETNWKWorldSeason::Autumn;
        }
        else if (Mission.StartsWith(TEXT("C5_")))
        {
            OutSeason = ETNWKWorldSeason::Winter;
        }
        else if (Mission == TEXT("E01") || Mission == TEXT("E02"))
        {
            OutSeason = ETNWKWorldSeason::LateSummer1910;
        }
        else
        {
            return false; // Chapter 6 follows the month; E04's date may fall either side of October.
        }
        return true;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKSeasonScheduleTest, "TNWK.World.Season.Schedule", TNWK_SEASON_TEST_FLAGS)
bool FTNWKSeasonScheduleTest::RunTest(const FString& Parameters)
{
    const FTNWKStoryCalendar& Calendar = FTNWKStoryCalendar::Get();
    FString Text;
    TSharedPtr<FJsonObject> Root;
    if (!TestTrue(TEXT("calendar.json loads"), Calendar.IsLoaded())
        || !TestTrue(TEXT("missions.json is there"), FFileHelper::LoadFileToString(Text, *(FPaths::ProjectDir() / TEXT("world-state/data/missions.json"))))
        || !TestTrue(TEXT("missions.json parses"), FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) && Root.IsValid()))
    {
        return false;
    }

    int32 Checked = 0;
    for (const TSharedPtr<FJsonValue>& Value : Root->GetArrayField(TEXT("missions")))
    {
        const TSharedPtr<FJsonObject> Mission = Value->AsObject();
        const FString Id = Mission->GetStringField(TEXT("id"));
        ETNWKWorldSeason Expected = ETNWKWorldSeason::Spring;
        if (!TNWKSeasonTests::GetExpected(Id, Expected))
        {
            continue;
        }
        const TSharedPtr<FJsonObject> Window = Mission->GetObjectField(TEXT("window"));
        for (const TCHAR* Edge : { TEXT("earliest"), TEXT("latest") })
        {
            FDateTime Date;
            TestTrue(TEXT("The date parses"), FTNWKStoryCalendar::ParseDate(Window->GetStringField(Edge), Date));
            const FTNWKSeasonState State = FTNWKSeasonSchedule::Resolve(Calendar, Date, FName(*Id));
            TestEqual(FString::Printf(TEXT("%s, %s"), *Id, Edge), FString(LexToString(State.Season)), FString(LexToString(Expected)));

            TArray<FName, TInlineAllocator<4>> Layers;
            FTNWKSeasonSchedule::GetSeasonLayers(State, Layers);
            TestTrue(TEXT("Snowpack lies only in winter"), Layers.Contains(FName(TEXT("S_Snowpack"))) == State.IsWinter());
            TestTrue(TEXT("Leaves or bare trees, never both"), Layers.Contains(FName(TEXT("S_Leaf"))) == !Layers.Contains(FName(TEXT("S_Bare"))));
        }
        ++Checked;
    }
    TestEqual(TEXT("Every mission the table names was checked"), Checked, 30);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTNWKFoliageDensityTest, "TNWK.World.Season.FoliageDensity", TNWK_SEASON_TEST_FLAGS)
bool FTNWKFoliageDensityTest::RunTest(const FString& Parameters)
{
    const FName Species(TEXT("Aspen"));
    TArray<FTransform> Forward;
    for (int32 Index = 0; Index < 1000; ++Index)
    {
        Forward.Add(FTransform(FVector(Index * 137.0, Index * 53.0 - 9000.0, Index % 17)));
    }
    TArray<FTransform> Backward;
    for (int32 Index = Forward.Num() - 1; Index >= 0; --Index)
    {
        Backward.Add(Forward[Index]);
    }
    TNWKFoliageDensity::SortByHash(Forward, Species);
    TNWKFoliageDensity::SortByHash(Backward, Species);
    bool bSame = true;
    for (int32 Index = 0; Index < Forward.Num(); ++Index)
    {
        bSame &= Forward[Index].GetLocation().Equals(Backward[Index].GetLocation());
    }
    // Keeping the first N of one stable order is what makes each preset a subset of the next.
    TestTrue(TEXT("The order depends on the plants alone"), bSame);
    TestEqual(TEXT("Lowest keeps 40%"), TNWKFoliageDensity::GetKeptCount(1000, ETNWKPreset::Lowest), 400);
    TestEqual(TEXT("Laptop keeps 60%"), TNWKFoliageDensity::GetKeptCount(1000, ETNWKPreset::Laptop), 600);
    TestEqual(TEXT("High keeps all"), TNWKFoliageDensity::GetKeptCount(1000, ETNWKPreset::High), 1000);
    return true;
}

#endif
