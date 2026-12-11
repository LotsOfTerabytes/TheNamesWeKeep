#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Player/TNWKPlayerTypes.h"
#include "TNWKPlayableCharacterDefinition.generated.h"

class UAnimInstance;
class USkeletalMesh;
class UTNWKCameraProfileSet;

/**
 * One playable protagonist (DA_Playable_Amos, DA_Playable_Nell). Body, animation and camera profiles are data,
 * so a swap (C3_01, C6_02, E01) changes data behind a cover and never code. Gait speeds are stand-ins until
 * US-ANI-03's motion matching owns speed.
 */
UCLASS(BlueprintType)
class TNWKGAME_API UTNWKPlayableCharacterDefinition : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Playable")
    ETNWKPlayableCharacter Character = ETNWKPlayableCharacter::Amos;

    /** Body mesh. Until US-ANI-01's SK_Human_Base exists, a TEMP_ mannequin (D-CH-16: never ships). */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Playable")
    TSoftObjectPtr<USkeletalMesh> Mesh;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Playable")
    TSoftClassPtr<UAnimInstance> AnimClass;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Playable")
    TObjectPtr<UTNWKCameraProfileSet> CameraProfiles;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Playable|Speed", meta = (ClampMin = "50", ClampMax = "400"))
    float WalkSpeed = 150.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Playable|Speed", meta = (ClampMin = "100", ClampMax = "600"))
    float JogSpeed = 320.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Playable|Speed", meta = (ClampMin = "200", ClampMax = "900"))
    float RunSpeed = 520.0f;

    float GetSpeedForGait(ETNWKMoveGait Gait) const;
};
