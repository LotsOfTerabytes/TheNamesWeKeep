#include "Seasons/TNWKStoryCalendar.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "WorldState/TNWKWorldStateLog.h"

const TCHAR* LexToString(ETNWKWorldSeason Season)
{
    switch (Season)
    {
    case ETNWKWorldSeason::Spring: return TEXT("Spring");
    case ETNWKWorldSeason::Summer: return TEXT("Summer");
    case ETNWKWorldSeason::Autumn: return TEXT("Autumn");
    case ETNWKWorldSeason::Winter: return TEXT("Winter");
    case ETNWKWorldSeason::LateSummer1910: return TEXT("LateSummer1910");
    default: return TEXT("Unknown");
    }
}

FTNWKStoryCalendar::FTNWKStoryCalendar()
    : StartDate(1903, 4, 18)
{
    using ESeason = ETNWKWorldSeason;
    static const ESeason Defaults[12] = {
        ESeason::Winter, ESeason::Winter, ESeason::Spring, ESeason::Spring, ESeason::Spring, ESeason::Summer,
        ESeason::Summer, ESeason::Summer, ESeason::Autumn, ESeason::Autumn, ESeason::Autumn, ESeason::Winter };
    for (int32 Index = 0; Index < 12; ++Index)
    {
        MonthSeasons[Index] = Defaults[Index];
    }
}

const FTNWKStoryCalendar& FTNWKStoryCalendar::Get()
{
    static const FTNWKStoryCalendar Calendar = []()
    {
        FTNWKStoryCalendar Loaded;
        const FString Path = FPaths::ConvertRelativePathToFull(
            FPaths::Combine(FPaths::ProjectDir(), TEXT("world-state"), TEXT("data"), TEXT("calendar.json")));
        FString JsonText;
        FString Error;
        if (!FFileHelper::LoadFileToString(JsonText, *Path))
        {
            Error = TEXT("the file could not be read");
        }
        else
        {
            Loaded.LoadFromString(JsonText, Error);
        }
        if (!Error.IsEmpty())
        {
            UE_LOG(LogTNWKWorldState, Warning, TEXT("Story calendar %s: %s. Seasons use the month table and any weather may occur."), *Path, *Error);
        }
        return Loaded;
    }();
    return Calendar;
}

bool FTNWKStoryCalendar::ParseDate(const FString& Text, FDateTime& OutDate)
{
    TArray<FString> Parts;
    Text.ParseIntoArray(Parts, TEXT("-"));
    if (Parts.Num() != 3 || !Parts[0].IsNumeric() || !Parts[1].IsNumeric() || !Parts[2].IsNumeric())
    {
        return false;
    }
    const int32 Year = FCString::Atoi(*Parts[0]);
    const int32 Month = FCString::Atoi(*Parts[1]);
    const int32 Day = FCString::Atoi(*Parts[2]);
    if (!FDateTime::Validate(Year, Month, Day, 0, 0, 0, 0))
    {
        return false;
    }
    OutDate = FDateTime(Year, Month, Day);
    return true;
}

bool FTNWKStoryCalendar::LoadFromString(const FString& JsonText, FString& OutError)
{
    TSharedPtr<FJsonObject> Root;
    const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
    if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
    {
        OutError = FString::Printf(TEXT("not valid JSON (%s)"), *Reader->GetErrorMessage());
        return false;
    }

    FTNWKStoryCalendar Loaded;
    FString Text;
    if (!Root->TryGetStringField(TEXT("startDate"), Text) || !ParseDate(Text, Loaded.StartDate))
    {
        OutError = TEXT("startDate is missing or is not YYYY-MM-DD");
        return false;
    }

    const TSharedPtr<FJsonObject>* Seasons = nullptr;
    if (Root->TryGetObjectField(TEXT("seasons"), Seasons))
    {
        const TPair<const TCHAR*, ETNWKWorldSeason> Names[] = {
            { TEXT("winter"), ETNWKWorldSeason::Winter }, { TEXT("spring"), ETNWKWorldSeason::Spring },
            { TEXT("summer"), ETNWKWorldSeason::Summer }, { TEXT("autumn"), ETNWKWorldSeason::Autumn } };
        for (const TPair<const TCHAR*, ETNWKWorldSeason>& Name : Names)
        {
            const TArray<TSharedPtr<FJsonValue>>* Months = nullptr;
            if (!(*Seasons)->TryGetArrayField(Name.Key, Months))
            {
                continue;
            }
            for (const TSharedPtr<FJsonValue>& Value : *Months)
            {
                double Month = 0.0;
                if (Value.IsValid() && Value->TryGetNumber(Month) && Month >= 1.0 && Month <= 12.0)
                {
                    Loaded.MonthSeasons[static_cast<int32>(Month) - 1] = Name.Value;
                }
            }
        }
    }

    const TArray<TSharedPtr<FJsonValue>>* ChapterValues = nullptr;
    if (!Root->TryGetArrayField(TEXT("chapters"), ChapterValues))
    {
        OutError = TEXT("chapters is missing");
        return false;
    }
    for (const TSharedPtr<FJsonValue>& Value : *ChapterValues)
    {
        const TSharedPtr<FJsonObject>* Entry = nullptr;
        const TSharedPtr<FJsonObject>* Window = nullptr;
        FString Id;
        FString Earliest;
        FString Latest;
        FTNWKStoryChapter Chapter;
        if (!Value.IsValid() || !Value->TryGetObject(Entry) || !(*Entry)->TryGetStringField(TEXT("id"), Id)
            || !(*Entry)->TryGetObjectField(TEXT("window"), Window)
            || !(*Window)->TryGetStringField(TEXT("earliest"), Earliest) || !ParseDate(Earliest, Chapter.Earliest)
            || !(*Window)->TryGetStringField(TEXT("latest"), Latest) || !ParseDate(Latest, Chapter.Latest))
        {
            OutError = FString::Printf(TEXT("chapter %d has no id or a bad window"), Loaded.Chapters.Num());
            return false;
        }
        Chapter.Id = FName(*Id);
        const TArray<TSharedPtr<FJsonValue>>* Tags = nullptr;
        if ((*Entry)->TryGetArrayField(TEXT("weather"), Tags))
        {
            for (const TSharedPtr<FJsonValue>& Tag : *Tags)
            {
                FString TagText;
                if (Tag.IsValid() && Tag->TryGetString(TagText))
                {
                    Chapter.Weather.Add(FName(*TagText));
                }
            }
        }
        Loaded.Chapters.Add(MoveTemp(Chapter));
    }
    if (Loaded.Chapters.IsEmpty())
    {
        OutError = TEXT("there are no chapters");
        return false;
    }
    Loaded.Chapters.Sort([](const FTNWKStoryChapter& A, const FTNWKStoryChapter& B) { return A.Earliest < B.Earliest; });
    *this = MoveTemp(Loaded);
    return true;
}

const FTNWKStoryChapter* FTNWKStoryCalendar::FindChapterById(FName Id) const
{
    return Chapters.FindByPredicate([Id](const FTNWKStoryChapter& Chapter) { return Chapter.Id == Id; });
}

const FTNWKStoryChapter* FTNWKStoryCalendar::FindChapter(const FDateTime& Date) const
{
    const FTNWKStoryChapter* Found = Chapters.IsEmpty() ? nullptr : &Chapters[0];
    for (const FTNWKStoryChapter& Chapter : Chapters)
    {
        if (Chapter.Earliest <= Date)
        {
            Found = &Chapter;
        }
    }
    return Found;
}

ETNWKWorldSeason FTNWKStoryCalendar::GetMonthSeason(int32 Month) const
{
    return MonthSeasons[FMath::Clamp(Month, 1, 12) - 1];
}
