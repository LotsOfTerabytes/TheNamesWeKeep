#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Player/TNWKPlayerTypes.h"
#include "TNWKCameraProfile.generated.h"

/**
 * One camera profile as plain scalars, so any two profiles blend by Lerp and new modes are data (US-GPL-07).
 * Values that read as switches (LevelBoom, RecentreAllowed, side biases) are 0..1 floats so they blend too.
 * Units: centimetres, degrees, seconds.
 */
USTRUCT(BlueprintType)
struct TNWKGAME_API FTNWKCameraProfileData
{
    GENERATED_BODY()

    /** Pivot offset from the camera target's pivot, in the target's yaw space (X forward, Y right, Z up). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pivot")
    FVector PivotOffset = FVector(0.0, 0.0, 60.0);

    /** Lateral offset at the shoulder point; the side comes from the shoulder choice or partner side. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Framing", meta = (ClampMin = "0", ClampMax = "120"))
    float ShoulderOffset = 40.0f;

    /** Height of the shoulder point above the pivot. The carry profile raises this by 40 cm. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Framing", meta = (ClampMin = "-60", ClampMax = "120"))
    float HeightOffset = 10.0f;

    /** Boom length behind the shoulder point at level pitch, before the comfort distance scale. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boom", meta = (ClampMin = "0", ClampMax = "900"))
    float BoomLength = 300.0f;

    /** Boom scale when pitched fully down (PitchMin). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boom", meta = (ClampMin = "0.3", ClampMax = "1.5"))
    float BoomScaleLookingDown = 1.05f;

    /** Boom scale when pitched fully up (PitchMax): shorter, so the ground does not fill the frame. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boom", meta = (ClampMin = "0.3", ClampMax = "1.5"))
    float BoomScaleLookingUp = 0.7f;

    /** 1 keeps the boom level so pitch never changes camera height (P02's memory at Amos's eye height, CIN-06). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Boom", meta = (ClampMin = "0", ClampMax = "1"))
    float LevelBoom = 0.0f;

    /** Added to the player's comfort horizontal FOV. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lens", meta = (ClampMin = "-30", ClampMax = "20"))
    float FOVOffset = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pitch", meta = (ClampMin = "-89", ClampMax = "0"))
    float PitchMin = -60.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pitch", meta = (ClampMin = "0", ClampMax = "89"))
    float PitchMax = 50.0f;

    /** Pitch a manual recentre returns to. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pitch", meta = (ClampMin = "-45", ClampMax = "30"))
    float DefaultPitch = -10.0f;

    /** Horizontal pivot lag, exponential rate per second; 0 is rigid. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lag", meta = (ClampMin = "0", ClampMax = "60"))
    float PivotLagSpeed = 14.0f;

    /** Vertical pivot lag rate per second; lower values settle mount and step motion. 0 is rigid. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Lag", meta = (ClampMin = "0", ClampMax = "60"))
    float VerticalLagSpeed = 10.0f;

    /** Seconds to blend into this profile. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Blend", meta = (ClampMin = "0", ClampMax = "3"))
    float BlendInTime = 0.5f;

    /** 1 allows auto-recentre in this profile (if the player's comfort setting allows it). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Recentre", meta = (ClampMin = "0", ClampMax = "1"))
    float RecentreAllowed = 1.0f;

    /** 1 puts the shoulder on the side away from the carry partner (INT-05's doorway read from behind). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Framing", meta = (ClampMin = "0", ClampMax = "1"))
    float PartnerSideBias = 0.0f;

    /** 1 puts the shoulder on the side away from the listener, favouring them in frame (talk profile). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Framing", meta = (ClampMin = "0", ClampMax = "1"))
    float ListenerSideBias = 0.0f;

    static FTNWKCameraProfileData Lerp(const FTNWKCameraProfileData& A, const FTNWKCameraProfileData& B, float Alpha);

    /** Boom scale at a pitch, piecewise linear through 1.0 at level. */
    float GetBoomScaleForPitch(float Pitch) const;

    /** Largest absolute difference across the scalar fields, for tests. */
    static float MaxDifference(const FTNWKCameraProfileData& A, const FTNWKCameraProfileData& B);
};

/** A profile asset, so designers tune modes as data. Missing assets fall back to TNWKCameraDefaults. */
UCLASS(BlueprintType)
class TNWKGAME_API UTNWKCameraProfile : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
    ETNWKCameraMode Mode = ETNWKCameraMode::OnFoot;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
    FTNWKCameraProfileData Data;
};

/** The profiles for one playable character (for example DA_CameraProfiles_Amos, DA_CameraProfiles_Nell). */
UCLASS(BlueprintType)
class TNWKGAME_API UTNWKCameraProfileSet : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
    TMap<ETNWKCameraMode, TObjectPtr<UTNWKCameraProfile>> Profiles;

    /** The profile for a mode, or the code default for the character if the set has none. */
    FTNWKCameraProfileData Resolve(ETNWKPlayableCharacter Character, ETNWKCameraMode Mode) const;
};

namespace TNWKCameraDefaults
{
    /**
     * Code defaults for every mode, so the camera works before any asset exists.
     * Proposal from US-GPL-07: Nell's on-foot view is 4 degrees wider and 30 cm farther back than Amos's.
     */
    TNWKGAME_API FTNWKCameraProfileData MakeDefault(ETNWKPlayableCharacter Character, ETNWKCameraMode Mode);

    /** A Close profile built from an interactable's CloseView framing. */
    TNWKGAME_API FTNWKCameraProfileData MakeClose(const FTNWKPlayerCloseViewFraming& Framing);
}
