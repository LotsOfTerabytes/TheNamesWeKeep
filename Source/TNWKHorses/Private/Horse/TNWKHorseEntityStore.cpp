#include "Horse/TNWKHorseEntityStore.h"
#include "Dom/JsonValue.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

void FTNWKHorseMemoryEntityStore::GetEntityIds(TArray<FString>& OutEntityIds) const
{
    Entities.GetKeys(OutEntityIds);
    OutEntityIds.Sort();
}

TSharedPtr<FJsonObject> FTNWKHorseMemoryEntityStore::ReadEntity(const FString& EntityId) const
{
    const TSharedRef<FJsonObject>* Found = Entities.Find(EntityId);
    return Found ? TSharedPtr<FJsonObject>(*Found) : TSharedPtr<FJsonObject>();
}

void FTNWKHorseMemoryEntityStore::WriteEntity(const FString& EntityId, const TSharedRef<FJsonObject>& Entity)
{
    Entities.Add(EntityId, Entity);
}

FString FTNWKHorseMemoryEntityStore::ToJsonString() const
{
    TArray<FString> Ids;
    GetEntityIds(Ids);
    TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
    for (const FString& Id : Ids)
    {
        Root->SetObjectField(Id, Entities.FindChecked(Id));
    }
    FString Text;
    const TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer =
        TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Text);
    FJsonSerializer::Serialize(Root, Writer);
    return Text;
}

bool FTNWKHorseMemoryEntityStore::FromJsonString(const FString& Text)
{
    Entities.Reset();
    TSharedPtr<FJsonObject> Root;
    const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Text);
    if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
    {
        return false;
    }
    for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Root->Values)
    {
        const TSharedPtr<FJsonObject>* Object = nullptr;
        if (!Pair.Value.IsValid() || !Pair.Value->TryGetObject(Object) || !Object || !Object->IsValid())
        {
            Entities.Reset();
            return false;
        }
        Entities.Add(Pair.Key, Object->ToSharedRef());
    }
    return true;
}
