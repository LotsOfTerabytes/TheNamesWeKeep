#include "Horse/TNWKHorseRecordCodec.h"
#include "Dom/JsonValue.h"
#include "UObject/Class.h"

const TCHAR* FTNWKHorseRecordCodec::EntityKind = TEXT("horse");

namespace TNWKHorseCodec
{
    template <typename EnumType>
    FString EnumToString(EnumType Value)
    {
        return StaticEnum<EnumType>()->GetNameStringByValue(static_cast<int64>(Value));
    }

    template <typename EnumType>
    bool StringToEnum(const FString& Text, EnumType& OutValue)
    {
        const int64 Value = StaticEnum<EnumType>()->GetValueByNameString(Text);
        if (Value == INDEX_NONE)
        {
            return false;
        }
        OutValue = static_cast<EnumType>(Value);
        return true;
    }

    template <typename EnumType>
    bool ReadEnum(const FJsonObject& Object, const TCHAR* Field, EnumType& InOutValue, FString& OutError)
    {
        FString Text;
        if (!Object.TryGetStringField(Field, Text))
        {
            return true; // optional: keep the default
        }
        if (!StringToEnum(Text, InOutValue))
        {
            OutError = FString::Printf(TEXT("unknown %s '%s'"), Field, *Text);
            return false;
        }
        return true;
    }

    FName ReadName(const FJsonObject& Object, const TCHAR* Field)
    {
        FString Text;
        return Object.TryGetStringField(Field, Text) && !Text.IsEmpty() ? FName(*Text) : NAME_None;
    }

    FString NameToString(FName Name)
    {
        return Name.IsNone() ? FString() : Name.ToString();
    }

    float ReadUnit(const FJsonObject& Object, const TCHAR* Field, float Default)
    {
        double Value = Default;
        Object.TryGetNumberField(Field, Value);
        return FMath::Clamp(static_cast<float>(Value), 0.0f, 1.0f);
    }
}

bool FTNWKHorseRecordCodec::IsHorseEntity(const FJsonObject& Object)
{
    FString Kind;
    return Object.TryGetStringField(TEXT("kind"), Kind) && Kind == EntityKind;
}

TSharedRef<FJsonObject> FTNWKHorseRecordCodec::ToJson(const FTNWKHorseRecord& Record)
{
    using namespace TNWKHorseCodec;
    TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
    Root->SetStringField(TEXT("kind"), EntityKind);
    Root->SetNumberField(TEXT("v"), FormatVersion);
    Root->SetStringField(TEXT("owner"), NameToString(Record.OwnerId));
    Root->SetStringField(TEXT("nameKey"), Record.NameKey);
    Root->SetStringField(TEXT("horseKind"), EnumToString(Record.Kind));

    TSharedRef<FJsonObject> Coat = MakeShared<FJsonObject>();
    Coat->SetStringField(TEXT("base"), EnumToString(Record.Coat.Base));
    Coat->SetStringField(TEXT("shade"), NameToString(Record.Coat.ShadeVariant));
    Root->SetObjectField(TEXT("coat"), Coat);

    TSharedRef<FJsonObject> Markings = MakeShared<FJsonObject>();
    Markings->SetStringField(TEXT("face"), EnumToString(Record.Markings.Face));
    Markings->SetStringField(TEXT("fl"), EnumToString(Record.Markings.FrontLeft));
    Markings->SetStringField(TEXT("fr"), EnumToString(Record.Markings.FrontRight));
    Markings->SetStringField(TEXT("hl"), EnumToString(Record.Markings.HindLeft));
    Markings->SetStringField(TEXT("hr"), EnumToString(Record.Markings.HindRight));
    Root->SetObjectField(TEXT("markings"), Markings);

    TArray<TSharedPtr<FJsonValue>> Tack;
    for (const FTNWKTackPiece& Piece : Record.Tack)
    {
        TSharedRef<FJsonObject> PieceObject = MakeShared<FJsonObject>();
        PieceObject->SetStringField(TEXT("slot"), EnumToString(Piece.Slot));
        PieceObject->SetStringField(TEXT("piece"), NameToString(Piece.PieceId));
        TArray<TSharedPtr<FJsonValue>> Items;
        for (FName Item : Piece.CarriedItems)
        {
            Items.Add(MakeShared<FJsonValueString>(NameToString(Item)));
        }
        PieceObject->SetArrayField(TEXT("items"), Items);
        Tack.Add(MakeShared<FJsonValueObject>(PieceObject));
    }
    Root->SetArrayField(TEXT("tack"), Tack);

    TSharedRef<FJsonObject> Condition = MakeShared<FJsonObject>();
    Condition->SetNumberField(TEXT("bond"), Record.Condition.Bond);
    Condition->SetNumberField(TEXT("health"), Record.Condition.Health);
    Condition->SetNumberField(TEXT("stamina"), Record.Condition.Stamina);
    Root->SetObjectField(TEXT("condition"), Condition);

    TSharedRef<FJsonObject> Where = MakeShared<FJsonObject>();
    Where->SetStringField(TEXT("zone"), NameToString(Record.Whereabouts.ZoneId));
    Where->SetStringField(TEXT("place"), NameToString(Record.Whereabouts.PlaceId));
    Where->SetBoolField(TEXT("stabled"), Record.Whereabouts.bStabled);
    TArray<TSharedPtr<FJsonValue>> Position;
    Position.Add(MakeShared<FJsonValueNumber>(Record.Whereabouts.Location.X));
    Position.Add(MakeShared<FJsonValueNumber>(Record.Whereabouts.Location.Y));
    Position.Add(MakeShared<FJsonValueNumber>(Record.Whereabouts.Location.Z));
    Where->SetArrayField(TEXT("position"), Position);
    Where->SetNumberField(TEXT("yaw"), Record.Whereabouts.YawDegrees);
    Root->SetObjectField(TEXT("whereabouts"), Where);
    return Root;
}

bool FTNWKHorseRecordCodec::FromJson(FName HorseId, const FJsonObject& Object, FTNWKHorseRecord& OutRecord, FString& OutError)
{
    using namespace TNWKHorseCodec;
    if (!TNWKHorseIds::IsValidHorseId(HorseId))
    {
        OutError = FString::Printf(TEXT("invalid horse id '%s'"), *HorseId.ToString());
        return false;
    }
    if (!IsHorseEntity(Object))
    {
        OutError = TEXT("entity kind is not 'horse'");
        return false;
    }
    int32 Version = 0;
    if (!Object.TryGetNumberField(TEXT("v"), Version) || Version < 1)
    {
        OutError = TEXT("missing or invalid version");
        return false;
    }
    if (Version > FormatVersion)
    {
        OutError = FString::Printf(TEXT("horse record version %d is newer than this build (%d)"), Version, FormatVersion);
        return false;
    }

    FTNWKHorseRecord Record;
    Record.HorseId = HorseId;
    Record.OwnerId = ReadName(Object, TEXT("owner"));
    Object.TryGetStringField(TEXT("nameKey"), Record.NameKey);
    if (!ReadEnum(Object, TEXT("horseKind"), Record.Kind, OutError))
    {
        return false;
    }

    const TSharedPtr<FJsonObject>* Coat = nullptr;
    if (Object.TryGetObjectField(TEXT("coat"), Coat) && Coat && Coat->IsValid())
    {
        if (!ReadEnum(**Coat, TEXT("base"), Record.Coat.Base, OutError))
        {
            return false;
        }
        Record.Coat.ShadeVariant = ReadName(**Coat, TEXT("shade"));
    }

    const TSharedPtr<FJsonObject>* Markings = nullptr;
    if (Object.TryGetObjectField(TEXT("markings"), Markings) && Markings && Markings->IsValid())
    {
        const FJsonObject& M = **Markings;
        if (!ReadEnum(M, TEXT("face"), Record.Markings.Face, OutError)
            || !ReadEnum(M, TEXT("fl"), Record.Markings.FrontLeft, OutError)
            || !ReadEnum(M, TEXT("fr"), Record.Markings.FrontRight, OutError)
            || !ReadEnum(M, TEXT("hl"), Record.Markings.HindLeft, OutError)
            || !ReadEnum(M, TEXT("hr"), Record.Markings.HindRight, OutError))
        {
            return false;
        }
    }

    const TArray<TSharedPtr<FJsonValue>>* Tack = nullptr;
    if (Object.TryGetArrayField(TEXT("tack"), Tack) && Tack)
    {
        for (const TSharedPtr<FJsonValue>& Value : *Tack)
        {
            const TSharedPtr<FJsonObject>* PieceObject = nullptr;
            if (!Value.IsValid() || !Value->TryGetObject(PieceObject) || !PieceObject || !PieceObject->IsValid())
            {
                OutError = TEXT("tack entry is not an object");
                return false;
            }
            FTNWKTackPiece Piece;
            FString SlotText;
            if (!(*PieceObject)->TryGetStringField(TEXT("slot"), SlotText) || !StringToEnum(SlotText, Piece.Slot))
            {
                OutError = FString::Printf(TEXT("unknown tack slot '%s'"), *SlotText);
                return false;
            }
            Piece.PieceId = ReadName(**PieceObject, TEXT("piece"));
            const TArray<TSharedPtr<FJsonValue>>* Items = nullptr;
            if ((*PieceObject)->TryGetArrayField(TEXT("items"), Items) && Items)
            {
                for (const TSharedPtr<FJsonValue>& Item : *Items)
                {
                    FString ItemText;
                    if (Item.IsValid() && Item->TryGetString(ItemText) && !ItemText.IsEmpty())
                    {
                        Piece.CarriedItems.Add(FName(*ItemText));
                    }
                }
            }
            Record.SetTackPiece(Piece);
        }
    }

    const TSharedPtr<FJsonObject>* Condition = nullptr;
    if (Object.TryGetObjectField(TEXT("condition"), Condition) && Condition && Condition->IsValid())
    {
        Record.Condition.Bond = ReadUnit(**Condition, TEXT("bond"), Record.Condition.Bond);
        Record.Condition.Health = ReadUnit(**Condition, TEXT("health"), Record.Condition.Health);
        Record.Condition.Stamina = ReadUnit(**Condition, TEXT("stamina"), Record.Condition.Stamina);
    }

    const TSharedPtr<FJsonObject>* Where = nullptr;
    if (Object.TryGetObjectField(TEXT("whereabouts"), Where) && Where && Where->IsValid())
    {
        const FJsonObject& W = **Where;
        Record.Whereabouts.ZoneId = ReadName(W, TEXT("zone"));
        Record.Whereabouts.PlaceId = ReadName(W, TEXT("place"));
        W.TryGetBoolField(TEXT("stabled"), Record.Whereabouts.bStabled);
        const TArray<TSharedPtr<FJsonValue>>* Position = nullptr;
        if (W.TryGetArrayField(TEXT("position"), Position) && Position && Position->Num() == 3)
        {
            double X = 0.0, Y = 0.0, Z = 0.0;
            if ((*Position)[0]->TryGetNumber(X) && (*Position)[1]->TryGetNumber(Y) && (*Position)[2]->TryGetNumber(Z))
            {
                Record.Whereabouts.Location = FVector(X, Y, Z);
            }
        }
        double Yaw = 0.0;
        if (W.TryGetNumberField(TEXT("yaw"), Yaw))
        {
            Record.Whereabouts.YawDegrees = static_cast<float>(Yaw);
        }
    }

    OutRecord = MoveTemp(Record);
    return true;
}
