#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Horse/TNWKHorseTypes.h"
#include "TNWKHorseIdentity.generated.h"

/**
 * The fixed identity of one named horse (HRS-01, HRS-06): who owns it, its name key, coat,
 * markings and the tack it starts with. One asset per horse, keyed by a stable id.
 *
 * New detail (pipeline section 8, awaiting the writers): Amos's dun gelding with plain worn
 * tack, Nell's chestnut mare with paper-cut saddlebags and a waxed-canvas document roll,
 * Rosa's sorrel saddle horse and bay draught horses. Names stay empty text keys until the
 * writers sign off. Tack comes from period sources only (HRS-09).
 */
UCLASS(BlueprintType)
class TNWKHORSES_API UTNWKHorseIdentity : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    static const FPrimaryAssetType AssetType;

    /** Stable id, for example `horse.amos`. Never rename: saves key on it. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
    FName HorseId;

    /** World-state person id of the owner (`amos`, `nell`, `rosa`). */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
    FName OwnerId;

    /** String-table key for the name; empty until the writers name the horse. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
    FString NameKey;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
    ETNWKHorseKind Kind = ETNWKHorseKind::Saddle;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look")
    FTNWKHorseCoat Coat;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look")
    FTNWKHorseMarkings Markings;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look")
    TArray<FTNWKTackPiece> StartingTack;

    /**
     * Principals' horses keep a bond floor so neglect never strands the player (US-HOR-02).
     * C++ only: no Blueprint reads it.
     */
    UPROPERTY(EditDefaultsOnly, Category = "Behaviour")
    bool bPrincipalHorse = false;

    /** Starting behaviour value, 0 to 1. Editor data only; never shown (D-CH-10). */
    UPROPERTY(EditDefaultsOnly, Category = "Behaviour", meta = (ClampMin = "0", ClampMax = "1"))
    float StartingBond = 0.3f;

    /** Bond floor applied to principals' horses. */
    static constexpr float PrincipalBondFloor = 0.3f;

    /** The record a new game starts with. */
    FTNWKHorseRecord MakeInitialRecord() const;

    float GetBondFloor() const { return bPrincipalHorse ? PrincipalBondFloor : 0.0f; }

    virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};
