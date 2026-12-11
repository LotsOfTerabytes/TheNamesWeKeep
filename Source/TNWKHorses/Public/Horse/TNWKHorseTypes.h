#pragma once

// Persistent horse identity (HRS-01, D-CH-09).
//
// A named horse is a character with a stable id (`horse.amos`, `horse.nell`,
// `horse.rosa_saddle`, `horse.rosa_draught_1` ... `_6`). Its changing state is a
// FTNWKHorseRecord, saved in the save file's `physical.entities` through
// narrative-systems and never read by story conditions. Actors are views of a
// record: they read it on spawn and write back on stabling, hitching and saving.
//
// D-CH-10: bond, health and stamina are behaviour state. They live in
// FTNWKHorseCondition, which no Blueprint can read or write. Anything a UI or a
// scene may read goes through FTNWKHorseAppearance, which carries no condition.
// TNWK.Horses.NoConditionMeter enforces this by reflection.

#include "CoreMinimal.h"
#include "TNWKHorseTypes.generated.h"

/** Every gait the one locomotion set provides (HRS-02). Stand is the settled idle; Stop is the braking transition into it. */
UENUM(BlueprintType)
enum class ETNWKHorseGait : uint8
{
    Stand,
    Walk,
    Trot,
    Canter,
    Gallop,
    Stop,
    Back,
    Rear
};

/** Mount and dismount work from both sides (HRS-03). Left is the traditional near side. */
UENUM(BlueprintType)
enum class ETNWKMountSide : uint8
{
    Left,
    Right
};

/** Saddle horses and draught horses share one skeleton and one database by retarget (RIG-02). */
UENUM(BlueprintType)
enum class ETNWKHorseKind : uint8
{
    Saddle,
    Draught
};

/**
 * Base coat colours for the layered coat material. Saved by name, so never rename an
 * entry; add new ones at the end.
 */
UENUM(BlueprintType)
enum class ETNWKCoatColour : uint8
{
    Dun,
    Chestnut,
    Sorrel,
    Bay,
    Brown,
    Black,
    Grey,
    Buckskin,
    Palomino,
    BlueRoan,
    RedRoan
};

/** Face marking mask. Saved by name; never rename. */
UENUM(BlueprintType)
enum class ETNWKFaceMarking : uint8
{
    None,
    Star,
    Strip,
    Snip,
    Blaze,
    BaldFace
};

/** Leg marking mask per leg. Saved by name; never rename. */
UENUM(BlueprintType)
enum class ETNWKLegMarking : uint8
{
    None,
    Coronet,
    Pastern,
    Sock,
    Stocking
};

/**
 * Slots of the modular period tack kit (HRS-09). Saddle and draught tack share the
 * enum so a horse can move between roles. Saved by name; never rename.
 */
UENUM(BlueprintType)
enum class ETNWKTackSlot : uint8
{
    Saddle,
    SaddleBlanket,
    Bridle,
    Breastcollar,
    Saddlebags,
    DocumentRoll,
    Bedroll,
    Scabbard,
    Collar,
    Harness
};

/** Coat for the one layered coat material: a base colour plus a markings-mask set. */
USTRUCT(BlueprintType)
struct TNWKHORSES_API FTNWKHorseCoat
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Horse|Coat")
    ETNWKCoatColour Base = ETNWKCoatColour::Bay;

    /** Shade and dapple variant within the base colour, as a material-layer id (empty for the base look). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Horse|Coat")
    FName ShadeVariant;

    bool operator==(const FTNWKHorseCoat& Other) const
    {
        return Base == Other.Base && ShadeVariant == Other.ShadeVariant;
    }
    bool operator!=(const FTNWKHorseCoat& Other) const { return !(*this == Other); }
};

/** White markings, drawn by masks in the coat material. */
USTRUCT(BlueprintType)
struct TNWKHORSES_API FTNWKHorseMarkings
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Horse|Markings")
    ETNWKFaceMarking Face = ETNWKFaceMarking::None;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Horse|Markings")
    ETNWKLegMarking FrontLeft = ETNWKLegMarking::None;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Horse|Markings")
    ETNWKLegMarking FrontRight = ETNWKLegMarking::None;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Horse|Markings")
    ETNWKLegMarking HindLeft = ETNWKLegMarking::None;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Horse|Markings")
    ETNWKLegMarking HindRight = ETNWKLegMarking::None;

    bool operator==(const FTNWKHorseMarkings& Other) const
    {
        return Face == Other.Face && FrontLeft == Other.FrontLeft && FrontRight == Other.FrontRight
            && HindLeft == Other.HindLeft && HindRight == Other.HindRight;
    }
    bool operator!=(const FTNWKHorseMarkings& Other) const { return !(*this == Other); }
};

/**
 * One piece of tack in one slot. Saddlebags and document rolls carry story items by id
 * (Nell's papers, Rosa's tariff book), socketed on the piece's mesh.
 */
USTRUCT(BlueprintType)
struct TNWKHORSES_API FTNWKTackPiece
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Tack")
    ETNWKTackSlot Slot = ETNWKTackSlot::Saddle;

    /** Tack kit piece id, for example `tack.saddle.plain_worn`. Resolved to meshes by the tack kit. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Tack")
    FName PieceId;

    /** Story items carried in this piece, in socket order. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horse|Tack")
    TArray<FName> CarriedItems;

    bool operator==(const FTNWKTackPiece& Other) const
    {
        return Slot == Other.Slot && PieceId == Other.PieceId && CarriedItems == Other.CarriedItems;
    }
    bool operator!=(const FTNWKTackPiece& Other) const { return !(*this == Other); }
};

/**
 * Everything a scene, a look test or a UI may read about a horse: who it belongs to and
 * how it looks. It deliberately carries no bond, health or stamina (D-CH-10).
 */
USTRUCT(BlueprintType)
struct TNWKHORSES_API FTNWKHorseAppearance
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Horse")
    FName HorseId;

    /** Character id of the owner from world-state `people` (`amos`, `nell`, `rosa`). */
    UPROPERTY(BlueprintReadOnly, Category = "Horse")
    FName OwnerId;

    /** String-table key for the horse's name. Empty until the writers name the horses. */
    UPROPERTY(BlueprintReadOnly, Category = "Horse")
    FString NameKey;

    UPROPERTY(BlueprintReadOnly, Category = "Horse")
    ETNWKHorseKind Kind = ETNWKHorseKind::Saddle;

    UPROPERTY(BlueprintReadOnly, Category = "Horse")
    FTNWKHorseCoat Coat;

    UPROPERTY(BlueprintReadOnly, Category = "Horse")
    FTNWKHorseMarkings Markings;

    UPROPERTY(BlueprintReadOnly, Category = "Horse")
    TArray<FTNWKTackPiece> Tack;

    bool operator==(const FTNWKHorseAppearance& Other) const
    {
        return HorseId == Other.HorseId && OwnerId == Other.OwnerId && NameKey == Other.NameKey
            && Kind == Other.Kind && Coat == Other.Coat && Markings == Other.Markings && Tack == Other.Tack;
    }
    bool operator!=(const FTNWKHorseAppearance& Other) const { return !(*this == Other); }
};

/**
 * Behaviour state (D-CH-10). Values are 0 to 1. Bond is raised by grooming, feeding,
 * calming and time ridden (US-HOR-02) and maps to behaviour curves only; it never feeds
 * a track, flag or outcome, and nothing on screen, in audio, rumble or the light bar
 * shows it (INP-05).
 *
 * No property here has a Blueprint specifier, and no Blueprint-callable function may take
 * or return this struct. Read it from C++ through UTNWKHorseRegistrySubsystem.
 */
USTRUCT()
struct TNWKHORSES_API FTNWKHorseCondition
{
    GENERATED_BODY()

    UPROPERTY()
    float Bond = 0.3f;

    UPROPERTY()
    float Health = 1.0f;

    UPROPERTY()
    float Stamina = 1.0f;

    /** Clamps every value to [0, 1] and bond to at least BondFloor. */
    void Clamp(float BondFloor = 0.0f);

    bool Equals(const FTNWKHorseCondition& Other, float Tolerance = 1.0e-4f) const;
};

/** Where the horse was left: stabled, hitched or loose in a zone. */
USTRUCT()
struct TNWKHORSES_API FTNWKHorseWhereabouts
{
    GENERATED_BODY()

    /** World-state zone id (`mercy`, `valley`, `mail_stop` ...). None before the horse first appears. */
    UPROPERTY()
    FName ZoneId;

    /** Stable, hitching rail or corral id; None when loose. */
    UPROPERTY()
    FName PlaceId;

    UPROPERTY()
    bool bStabled = false;

    /** World position in centimetres. */
    UPROPERTY()
    FVector Location = FVector::ZeroVector;

    UPROPERTY()
    float YawDegrees = 0.0f;

    bool Equals(const FTNWKHorseWhereabouts& Other, float LocationToleranceCm = 0.01f) const;
};

/**
 * The saved state of one named horse: identity (owner, name key, coat, markings), current
 * tack, condition and whereabouts. Keyed in `physical.entities` by HorseId.
 * Not a Blueprint type: UIs read FTNWKHorseAppearance.
 */
USTRUCT()
struct TNWKHORSES_API FTNWKHorseRecord
{
    GENERATED_BODY()

    UPROPERTY()
    FName HorseId;

    UPROPERTY()
    FName OwnerId;

    UPROPERTY()
    FString NameKey;

    UPROPERTY()
    ETNWKHorseKind Kind = ETNWKHorseKind::Saddle;

    UPROPERTY()
    FTNWKHorseCoat Coat;

    UPROPERTY()
    FTNWKHorseMarkings Markings;

    UPROPERTY()
    TArray<FTNWKTackPiece> Tack;

    UPROPERTY()
    FTNWKHorseCondition Condition;

    UPROPERTY()
    FTNWKHorseWhereabouts Whereabouts;

    /** The look and ownership only. */
    FTNWKHorseAppearance MakeAppearance() const;

    /** Replaces the piece in Piece.Slot, or adds it. Each slot holds at most one piece. */
    void SetTackPiece(const FTNWKTackPiece& Piece);

    /** Returns true if a piece was removed. */
    bool RemoveTackSlot(ETNWKTackSlot Slot);

    const FTNWKTackPiece* FindTack(ETNWKTackSlot Slot) const;

    bool Equals(const FTNWKHorseRecord& Other) const;
};

/** Stable ids of the planned named horses (14 today; the registry holds 32). */
namespace TNWKHorseIds
{
    inline FName Amos() { return FName(TEXT("horse.amos")); }
    inline FName Nell() { return FName(TEXT("horse.nell")); }
    inline FName RosaSaddle() { return FName(TEXT("horse.rosa_saddle")); }
    /** Index 1 to 6. */
    inline FName RosaDraught(int32 Index) { return FName(*FString::Printf(TEXT("horse.rosa_draught_%d"), Index)); }

    /** True for `horse.` followed by one or more of a-z, 0-9 and underscore: the `physical.entities` key pattern. */
    TNWKHORSES_API bool IsValidHorseId(FName HorseId);
}
