#include "Horse/TNWKHorseTypes.h"
#include "Horse/TNWKHorseIdentity.h"
#include "Horse/TNWKHorseGaitSet.h"
#include "TNWKHorseLog.h"

DEFINE_LOG_CATEGORY(LogTNWKHorses);

void FTNWKHorseCondition::Clamp(float BondFloor)
{
    const float Floor = FMath::Clamp(BondFloor, 0.0f, 1.0f);
    Bond = FMath::Clamp(Bond, Floor, 1.0f);
    Health = FMath::Clamp(Health, 0.0f, 1.0f);
    Stamina = FMath::Clamp(Stamina, 0.0f, 1.0f);
}

bool FTNWKHorseCondition::Equals(const FTNWKHorseCondition& Other, float Tolerance) const
{
    return FMath::IsNearlyEqual(Bond, Other.Bond, Tolerance)
        && FMath::IsNearlyEqual(Health, Other.Health, Tolerance)
        && FMath::IsNearlyEqual(Stamina, Other.Stamina, Tolerance);
}

bool FTNWKHorseWhereabouts::Equals(const FTNWKHorseWhereabouts& Other, float LocationToleranceCm) const
{
    return ZoneId == Other.ZoneId
        && PlaceId == Other.PlaceId
        && bStabled == Other.bStabled
        && Location.Equals(Other.Location, LocationToleranceCm)
        && FMath::IsNearlyEqual(YawDegrees, Other.YawDegrees, 0.01f);
}

FTNWKHorseAppearance FTNWKHorseRecord::MakeAppearance() const
{
    FTNWKHorseAppearance Result;
    Result.HorseId = HorseId;
    Result.OwnerId = OwnerId;
    Result.NameKey = NameKey;
    Result.Kind = Kind;
    Result.Coat = Coat;
    Result.Markings = Markings;
    Result.Tack = Tack;
    return Result;
}

void FTNWKHorseRecord::SetTackPiece(const FTNWKTackPiece& Piece)
{
    for (FTNWKTackPiece& Existing : Tack)
    {
        if (Existing.Slot == Piece.Slot)
        {
            Existing = Piece;
            return;
        }
    }
    Tack.Add(Piece);
    // Keep slot order stable so saves and look comparisons do not depend on fitting order.
    Tack.StableSort([](const FTNWKTackPiece& A, const FTNWKTackPiece& B)
    {
        return static_cast<uint8>(A.Slot) < static_cast<uint8>(B.Slot);
    });
}

bool FTNWKHorseRecord::RemoveTackSlot(ETNWKTackSlot Slot)
{
    return Tack.RemoveAll([Slot](const FTNWKTackPiece& Piece) { return Piece.Slot == Slot; }) > 0;
}

const FTNWKTackPiece* FTNWKHorseRecord::FindTack(ETNWKTackSlot Slot) const
{
    return Tack.FindByPredicate([Slot](const FTNWKTackPiece& Piece) { return Piece.Slot == Slot; });
}

bool FTNWKHorseRecord::Equals(const FTNWKHorseRecord& Other) const
{
    return HorseId == Other.HorseId
        && OwnerId == Other.OwnerId
        && NameKey == Other.NameKey
        && Kind == Other.Kind
        && Coat == Other.Coat
        && Markings == Other.Markings
        && Tack == Other.Tack
        && Condition.Equals(Other.Condition)
        && Whereabouts.Equals(Other.Whereabouts);
}

bool TNWKHorseIds::IsValidHorseId(FName HorseId)
{
    if (HorseId.IsNone())
    {
        return false;
    }
    const FString Id = HorseId.ToString();
    static const FString Prefix = TEXT("horse.");
    if (!Id.StartsWith(Prefix, ESearchCase::CaseSensitive) || Id.Len() == Prefix.Len())
    {
        return false;
    }
    for (int32 Index = Prefix.Len(); Index < Id.Len(); ++Index)
    {
        const TCHAR Char = Id[Index];
        const bool bAllowed = (Char >= TEXT('a') && Char <= TEXT('z')) || (Char >= TEXT('0') && Char <= TEXT('9')) || Char == TEXT('_');
        if (!bAllowed)
        {
            return false;
        }
    }
    return true;
}

// --- Identity asset ---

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

// --- Gait set asset ---

FPrimaryAssetId UTNWKHorseGaitSet::GetPrimaryAssetId() const
{
    return FPrimaryAssetId(FPrimaryAssetType(TEXT("TNWKHorseGaitSet")), GetFName());
}
