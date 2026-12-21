// The Names We Keep: unofficial fan concept. Reference loader for `Saved/Dialogue/lines.json` (US-AUD-02).
#include "Lines/TNWKLinesJsonProvider.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "HAL/PlatformTime.h"
#include "Lines/TNWKLineHash.h"
#include "Lines/TNWKSubtitleSplit.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeLock.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "TNWKLinesLog.h"

namespace TNWKLinesJsonPrivate
{
    constexpr int32 MaxReportedProblems = 25;

    bool ParseKind(const FString& Text, ETNWKLineRecordKind& OutKind)
    {
        struct FEntry { const TCHAR* Name; ETNWKLineRecordKind Kind; };
        static const FEntry Entries[] = {
            { TEXT("line"), ETNWKLineRecordKind::Line },
            { TEXT("choice"), ETNWKLineRecordKind::ChoiceOption },
            { TEXT("variant"), ETNWKLineRecordKind::Variant },
            { TEXT("nameVariant"), ETNWKLineRecordKind::NameVariant },
            { TEXT("bridge"), ETNWKLineRecordKind::Bridge },
            { TEXT("bark"), ETNWKLineRecordKind::Bark },
        };
        for (const FEntry& Entry : Entries)
        {
            if (Text.Equals(Entry.Name, ESearchCase::IgnoreCase))
            {
                OutKind = Entry.Kind;
                return true;
            }
        }
        return false;
    }

    bool ParseDelivery(const FString& Text, ETNWKScriptDelivery& OutDelivery)
    {
        struct FEntry { const TCHAR* Name; ETNWKScriptDelivery Delivery; };
        static const FEntry Entries[] = {
            { TEXT("Spoken"), ETNWKScriptDelivery::Spoken },
            { TEXT("Whispered"), ETNWKScriptDelivery::Whispered },
            { TEXT("Muttered"), ETNWKScriptDelivery::Muttered },
            { TEXT("Shouted"), ETNWKScriptDelivery::Shouted },
            { TEXT("CalledOut"), ETNWKScriptDelivery::CalledOut },
            { TEXT("ReadAloud"), ETNWKScriptDelivery::ReadAloud },
            { TEXT("Sung"), ETNWKScriptDelivery::Sung },
        };
        for (const FEntry& Entry : Entries)
        {
            if (Text.Equals(Entry.Name, ESearchCase::IgnoreCase))
            {
                OutDelivery = Entry.Delivery;
                return true;
            }
        }
        return false;
    }

    FString GetString(const FJsonObject& Object, const TCHAR* Field)
    {
        FString Value;
        Object.TryGetStringField(Field, Value);
        return Value;
    }

    FName GetName(const FJsonObject& Object, const TCHAR* Field)
    {
        const FString Value = GetString(Object, Field);
        return Value.IsEmpty() ? NAME_None : FName(*Value);
    }

    bool GetBool(const FJsonObject& Object, const TCHAR* Field)
    {
        bool bValue = false;
        Object.TryGetBoolField(Field, bValue);
        return bValue;
    }

    int32 GetInt(const FJsonObject& Object, const TCHAR* Field, int32 Default)
    {
        int32 Value = Default;
        Object.TryGetNumberField(Field, Value);
        return Value;
    }

    void GetStrings(const FJsonObject& Object, const TCHAR* Field, TArray<FString>& OutValues)
    {
        const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
        if (Object.TryGetArrayField(Field, Values) && Values != nullptr)
        {
            for (const TSharedPtr<FJsonValue>& Value : *Values)
            {
                FString Text;
                if (Value.IsValid() && Value->TryGetString(Text))
                {
                    OutValues.Add(MoveTemp(Text));
                }
            }
        }
    }
}

namespace TNWKLinesJsonPrivate
{
    /** Optional `conditionJson`: a JSON string, or a condition object written back out condensed. */
    FString GetConditionJson(const FJsonObject& Object)
    {
        FString Text;
        if (Object.TryGetStringField(TEXT("conditionJson"), Text))
        {
            return Text;
        }
        const TSharedPtr<FJsonObject>* Condition = nullptr;
        if (Object.TryGetObjectField(TEXT("conditionJson"), Condition) && Condition != nullptr && Condition->IsValid())
        {
            const TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer =
                TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Text);
            FJsonSerializer::Serialize(Condition->ToSharedRef(), Writer);
        }
        return Text;
    }
}

FString FTNWKLinesJsonProvider::DefaultPath()
{
    // The importer writes to the project's own Saved folder, and packages stage it there. ProjectSavedDir moves with
    // -UserDir and in installed builds, so it is not used.
    return FPaths::Combine(FPaths::ProjectDir(), TEXT("Saved"), TEXT("Dialogue"), TEXT("lines.json"));
}

FTNWKLinesJsonProvider::FTNWKLinesJsonProvider(FString InPath)
    : Path(MoveTemp(InPath))
{
}

bool FTNWKLinesJsonProvider::Load(FString& OutError) const
{
    FScopeLock ScopeLock(&Lock);
    return EnsureParsedLocked(OutError);
}

bool FTNWKLinesJsonProvider::LoadFromString(const FString& JsonText, FString& OutError)
{
    FScopeLock ScopeLock(&Lock);
    bParsed = true;
    bParseSucceeded = ParseLocked(JsonText, ParseError);
    OutError = ParseError;
    return bParseSucceeded;
}

FTNWKLineScriptSummary FTNWKLinesJsonProvider::GetSummary() const
{
    FScopeLock ScopeLock(&Lock);
    return Summary;
}

bool FTNWKLinesJsonProvider::BuildChunk(FName ChunkId, FTNWKLineChunk& OutChunk, FString& OutError) const
{
    FScopeLock ScopeLock(&Lock);
    if (!EnsureParsedLocked(OutError))
    {
        return false;
    }
    const FTNWKLineChunk* Found = Chunks.Find(ChunkId);
    if (Found == nullptr)
    {
        OutError = FString::Printf(TEXT("%s has no chunk %s"), *Path, *ChunkId.ToString());
        return false;
    }
    OutChunk = *Found;
    return true;
}

void FTNWKLinesJsonProvider::GetChunkIds(TArray<FName>& OutChunkIds) const
{
    FScopeLock ScopeLock(&Lock);
    FString Error;
    OutChunkIds.Reset();
    if (EnsureParsedLocked(Error))
    {
        OutChunkIds = ChunkOrder;
    }
}

bool FTNWKLinesJsonProvider::EnsureParsedLocked(FString& OutError) const
{
    if (!bParsed)
    {
        bParsed = true;
        FString Text;
        if (!FFileHelper::LoadFileToString(Text, *Path))
        {
            ParseError = FString::Printf(TEXT("Cannot read %s (run node tools/import-screenplay.js)"), *Path);
            bParseSucceeded = false;
        }
        else
        {
            const double Start = FPlatformTime::Seconds();
            bParseSucceeded = ParseLocked(Text, ParseError);
            UE_LOG(LogTNWKLines, Log, TEXT("Parsed %s in %.1f ms: %d lines, %d chunks%s"), *Path,
                (FPlatformTime::Seconds() - Start) * 1000.0, Summary.Lines, ChunkOrder.Num(),
                bParseSucceeded ? TEXT("") : TEXT(" (failed)"));
        }
    }
    OutError = ParseError;
    return bParseSucceeded;
}

bool FTNWKLinesJsonProvider::ParseLocked(const FString& JsonText, FString& OutError) const
{
    using namespace TNWKLinesJsonPrivate;

    Chunks.Reset();
    ChunkOrder.Reset();
    Summary = FTNWKLineScriptSummary();
    OutError.Reset();

    TSharedPtr<FJsonObject> Root;
    const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(JsonText);
    if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
    {
        OutError = FString::Printf(TEXT("%s is not valid JSON: %s"), *Path, *Reader->GetErrorMessage());
        return false;
    }

    const TArray<TSharedPtr<FJsonValue>>* SceneValues = nullptr;
    const TArray<TSharedPtr<FJsonValue>>* ChoiceValues = nullptr;
    const TArray<TSharedPtr<FJsonValue>>* LineValues = nullptr;
    if (!Root->TryGetArrayField(TEXT("scenes"), SceneValues) || !Root->TryGetArrayField(TEXT("choices"), ChoiceValues)
        || !Root->TryGetArrayField(TEXT("lines"), LineValues))
    {
        OutError = FString::Printf(TEXT("%s needs top-level scenes, choices and lines arrays"), *Path);
        return false;
    }

    const TArray<TSharedPtr<FJsonValue>>* DeclaredVariantValues = nullptr;
    if (Root->TryGetArrayField(TEXT("variants"), DeclaredVariantValues) && DeclaredVariantValues != nullptr)
    {
        Summary.DeclaredVariants = DeclaredVariantValues->Num();
    }

    TArray<FString> Problems;
    TMap<FName, FName> SceneToChunk;

    // Scenes: one chunk per mission.
    for (const TSharedPtr<FJsonValue>& Value : *SceneValues)
    {
        const TSharedPtr<FJsonObject>* Object = nullptr;
        if (!Value.IsValid() || !Value->TryGetObject(Object) || Object == nullptr || !Object->IsValid())
        {
            Problems.Add(TEXT("a scene entry is not an object"));
            continue;
        }
        const FName SceneId = GetName(**Object, TEXT("id"));
        const FName MissionId = GetName(**Object, TEXT("mission"));
        if (SceneId.IsNone() || MissionId.IsNone())
        {
            Problems.Add(TEXT("a scene has no id or mission"));
            continue;
        }
        FTNWKLineChunk* Chunk = Chunks.Find(MissionId);
        if (Chunk == nullptr)
        {
            Chunk = &Chunks.Add(MissionId);
            Chunk->ChunkId = MissionId;
            Chunk->MissionId = MissionId;
            ChunkOrder.Add(MissionId);
        }
        Chunk->SceneIds.AddUnique(SceneId);
        SceneToChunk.Add(SceneId, MissionId);
        ++Summary.Scenes;
    }

    // Choices, numbered per scene in script order.
    TMap<FName, int32> ChoicesPerScene;
    for (const TSharedPtr<FJsonValue>& Value : *ChoiceValues)
    {
        const TSharedPtr<FJsonObject>* Object = nullptr;
        if (!Value.IsValid() || !Value->TryGetObject(Object) || Object == nullptr || !Object->IsValid())
        {
            Problems.Add(TEXT("a choice entry is not an object"));
            continue;
        }
        const FName SceneId = GetName(**Object, TEXT("scene"));
        const FName* ChunkId = SceneToChunk.Find(SceneId);
        if (ChunkId == nullptr)
        {
            Problems.Add(FString::Printf(TEXT("choice in unknown scene %s"), *SceneId.ToString()));
            continue;
        }
        const int32 Number = ++ChoicesPerScene.FindOrAdd(SceneId);
        FTNWKLineDbChoice Choice;
        Choice.ChoiceId = FName(*FString::Printf(TEXT("%s_choice_%02d"), *SceneId.ToString(), Number));
        Choice.SceneId = SceneId;
        Choice.Prompt = GetString(**Object, TEXT("prompt"));
        GetStrings(**Object, TEXT("options"), Choice.Options);
        Choice.OptionLineIds.SetNum(Choice.Options.Num());
        Chunks[*ChunkId].Choices.Add(MoveTemp(Choice));
        ++Summary.Choices;
    }

    // Lines.
    TSet<FName> Speakers;
    TSet<FName> UnlistedSpeakers;
    TMap<FString, int32> VariantGroups;
    TMap<FName, int32> VariantGroupsPerChunk;
    for (const TSharedPtr<FJsonValue>& Value : *LineValues)
    {
        const TSharedPtr<FJsonObject>* ObjectPtr = nullptr;
        if (!Value.IsValid() || !Value->TryGetObject(ObjectPtr) || ObjectPtr == nullptr || !ObjectPtr->IsValid())
        {
            Problems.Add(TEXT("a line entry is not an object"));
            continue;
        }
        const FJsonObject& Object = **ObjectPtr;

        FTNWKLineDbRecord Record;
        Record.LineId = GetName(Object, TEXT("id"));
        Record.SceneId = GetName(Object, TEXT("scene"));
        Record.MissionId = GetName(Object, TEXT("mission"));
        Record.Speaker = GetName(Object, TEXT("speaker"));
        Record.TextKey = Record.LineId;
        Record.SourceText = GetString(Object, TEXT("subtitle"));
        GetStrings(Object, TEXT("directions"), Record.Directions);
        Record.bFixed = GetBool(Object, TEXT("fixed"));
        Record.RecordingStatus = Record.bFixed ? ETNWKRecordingStatus::Locked : ETNWKRecordingStatus::Draft;
        Record.bUnlistedSpeaker = GetBool(Object, TEXT("unlistedSpeaker"));
        Record.SourceLine = GetInt(Object, TEXT("source"), 0);
        Record.VariantConditionText = GetString(Object, TEXT("condition"));
        Record.ConditionJson = GetConditionJson(Object);
        Record.NameTag = GetName(Object, TEXT("nameTag"));
        Record.NameVariantId = GetName(Object, TEXT("nameVariant"));

        const FString LineName = Record.LineId.ToString();
        const FName* ChunkId = SceneToChunk.Find(Record.SceneId);
        if (ChunkId == nullptr)
        {
            Problems.Add(FString::Printf(TEXT("%s is in unknown scene %s"), *LineName, *Record.SceneId.ToString()));
            continue;
        }
        FTNWKLineChunk& Chunk = Chunks[*ChunkId];

        const FString KindText = GetString(Object, TEXT("kind"));
        if (!KindText.IsEmpty() && !ParseKind(KindText, Record.Kind))
        {
            Problems.Add(FString::Printf(TEXT("%s has unknown kind '%s'"), *LineName, *KindText));
        }
        const FString DeliveryText = GetString(Object, TEXT("delivery"));
        if (!DeliveryText.IsEmpty() && !ParseDelivery(DeliveryText, Record.Delivery))
        {
            Problems.Add(FString::Printf(TEXT("%s has unknown delivery '%s'"), *LineName, *DeliveryText));
        }

        const TArray<TSharedPtr<FJsonValue>>* Marks = nullptr;
        if (Object.TryGetArrayField(TEXT("phraseMarks"), Marks) && Marks != nullptr)
        {
            for (const TSharedPtr<FJsonValue>& MarkValue : *Marks)
            {
                int32 Mark = -1;
                if (!MarkValue.IsValid() || !MarkValue->TryGetNumber(Mark) || Mark < 0 || Mark > MAX_uint16)
                {
                    Problems.Add(FString::Printf(TEXT("%s has an invalid phrase mark"), *LineName));
                    break;
                }
                Record.PhraseMarks.Add(static_cast<uint16>(Mark));
            }
        }

        if (Record.Kind == ETNWKLineRecordKind::ChoiceOption)
        {
            const FString Prompt = GetString(Object, TEXT("choicePrompt"));
            Record.ChoiceOptionLabel = GetString(Object, TEXT("option"));
            Record.ChoiceIndex = Chunk.Choices.IndexOfByPredicate([&Record, &Prompt](const FTNWKLineDbChoice& Choice)
            {
                return Choice.SceneId == Record.SceneId && Choice.Prompt == Prompt;
            });
            if (Record.ChoiceIndex == INDEX_NONE)
            {
                Problems.Add(FString::Printf(TEXT("%s answers unknown choice '%s'"), *LineName, *Prompt));
            }
            else
            {
                FTNWKLineDbChoice& Choice = Chunk.Choices[Record.ChoiceIndex];
                Record.ChoiceOptionIndex = Choice.Options.IndexOfByKey(Record.ChoiceOptionLabel);
                if (Record.ChoiceOptionIndex == INDEX_NONE)
                {
                    Problems.Add(FString::Printf(TEXT("%s answers unknown option '%s'"), *LineName, *Record.ChoiceOptionLabel));
                }
                else if (Choice.OptionLineIds[Record.ChoiceOptionIndex].IsNone())
                {
                    Choice.OptionLineIds[Record.ChoiceOptionIndex] = Record.LineId;
                }
            }
            ++Summary.ChoiceOptionLines;
        }
        else if (Record.Kind == ETNWKLineRecordKind::Variant)
        {
            // Lines of one variant paragraph share its source line.
            const FString GroupKey = FString::Printf(TEXT("%s:%d"), *Record.SceneId.ToString(), Record.SourceLine);
            if (const int32* Existing = VariantGroups.Find(GroupKey))
            {
                Record.VariantGroup = *Existing;
            }
            else
            {
                Record.VariantGroup = VariantGroupsPerChunk.FindOrAdd(*ChunkId)++;
                VariantGroups.Add(GroupKey, Record.VariantGroup);
                ++Summary.SpokenVariantGroups;
            }
            ++Summary.VariantLines;
        }

        ++Summary.Lines;
        Summary.FixedLines += Record.bFixed ? 1 : 0;
        Summary.LongSubtitles += Record.SourceText.Len() > TNWKSubtitle::MaxCharsPerPage ? 1 : 0;
        Speakers.Add(Record.Speaker);
        if (Record.bUnlistedSpeaker)
        {
            UnlistedSpeakers.Add(Record.Speaker);
        }
        Chunk.Records.Add(MoveTemp(Record));
    }
    Summary.Speakers = Speakers.Num();
    Summary.UnlistedSpeakers = UnlistedSpeakers.Num();

    // Finalize every chunk now so a bad script fails at load, not mid-mission; IDs must be unique across chunks.
    TMap<uint64, FName> Owners;
    for (const FName& ChunkId : ChunkOrder)
    {
        FTNWKLineChunk& Chunk = Chunks[ChunkId];
        Chunk.Finalize(Problems);
        for (const FTNWKLineDbRecord& Record : Chunk.Records)
        {
            if (const FName* Owner = Owners.Find(Record.IdHash))
            {
                Problems.Add(FString::Printf(TEXT("%s in %s repeats an ID or hash already used in %s"),
                    *Record.LineId.ToString(), *ChunkId.ToString(), *Owner->ToString()));
            }
            else
            {
                Owners.Add(Record.IdHash, ChunkId);
            }
        }
    }

    if (Problems.Num() > 0)
    {
        OutError = FString::Printf(TEXT("%s: %d problem(s); nothing loaded.\n  "), *Path, Problems.Num());
        const int32 Shown = FMath::Min(Problems.Num(), MaxReportedProblems);
        for (int32 Index = 0; Index < Shown; ++Index)
        {
            OutError += Problems[Index];
            OutError += TEXT("\n  ");
        }
        Chunks.Reset();
        ChunkOrder.Reset();
        return false;
    }
    return true;
}
