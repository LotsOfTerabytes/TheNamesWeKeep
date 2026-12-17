#include "Horse/TNWKHorseIdentity.h"

const FPrimaryAssetType UTNWKHorseIdentity::AssetType(TEXT("TNWKHorseIdentity"));

FTNWKHorseRecord UTNWKHorseIdentity::MakeInitialRecord() const
{
    FTNWKHorseRecord Record;
    Record.HorseId = HorseId;
    Record.OwnerId = OwnerId;
    Record.NameKey = NameKey;
    Record.Kind = Kind;
    Record.Coat = Coat;
    Record.Markings = Markings;
    for (const FTNWKTackPiece& Piece : StartingTack)
    {
        Record.SetTackPiece(Piece);
    }
    Record.Condition.Bond = StartingBond;
    Record.Condition.Health = 1.0f;
    Record.Condition.Stamina = 1.0f;
    Record.Condition.Clamp(GetBondFloor());
    return Record;
}

FPrimaryAssetId UTNWKHorseIdentity::GetPrimaryAssetId() const
{
    return FPrimaryAssetId(AssetType, HorseId.IsNone() ? GetFName() : HorseId);
}

