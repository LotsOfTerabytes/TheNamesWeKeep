#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Player/TNWKPlayerTypes.h"
#include "TNWKCameraComfortSettings.generated.h"

UENUM(BlueprintType)
enum class ETNWKCameraDistance : uint8
{
    Near,
    Standard,
    Far
};

UENUM(BlueprintType)
enum class ETNWKCameraShakeMode : uint8
{
    Off,
    Scaled
};

/**
 * Camera comfort options (US-GPL-07, DESIGN.md section 7). The settings screens belong to US-UI-05.
 * Applied the frame they change; persisted per user.
 */
USTRUCT(BlueprintType)
struct TNWKGAME_API FTNWKCameraComfort
{
    GENERATED_BODY()

    /** Horizontal field of view, 70 to 100 degrees. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Comfort", meta = (ClampMin = "70", ClampMax = "100"))
    float HorizontalFOV = 80.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Comfort")
    ETNWKCameraDistance Distance = ETNWKCameraDistance::Standard;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Comfort")
    ETNWKCameraShakeMode ShakeMode = ETNWKCameraShakeMode::Scaled;

    /** Scale applied to every shake when ShakeMode is Scaled, 0 to 1. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Comfort", meta = (ClampMin = "0", ClampMax = "1"))
    float ShakeScale = 1.0f;

    /** Off removes gait bob from the camera pivot (mount and on-foot head motion). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Comfort")
    bool bHeadBob = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Comfort")
    bool bInvertXGamepad = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Comfort")
    bool bInvertYGamepad = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Comfort")
    bool bInvertXMouse = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Comfort")
    bool bInvertYMouse = false;

    /** Off means the camera never turns without look input (criterion 5). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Comfort")
    bool bAutoRecentre = true;

    /** Clamp every field into its legal range. */
    void Sanitise();

    /** Boom multiplier for the distance option: 0.85, 1.0 or 1.2. */
    float GetDistanceScale() const;

    /** The scale a requested shake gets: 0 when shake is off. */
    float GetEffectiveShakeScale(float RequestedScale) const;

    bool operator==(const FTNWKCameraComfort& Other) const;
    bool operator!=(const FTNWKCameraComfort& Other) const { return !(*this == Other); }
};

DECLARE_MULTICAST_DELEGATE_OneParam(FTNWKOnCameraComfortChanged, const FTNWKCameraComfort&);

/**
 * Per-user store for the comfort options, in GameUserSettings.ini.
 * When US-ENG-02's UTNWKGameUserSettings exists, this moves there behind the same Get and Set calls.
 */
UCLASS(Config = GameUserSettings, BlueprintType)
class TNWKGAME_API UTNWKCameraComfortSettings : public UObject
{
    GENERATED_BODY()

public:
    /** The single mutable settings object (the class default object). */
    static UTNWKCameraComfortSettings* Get();

    /** Read every frame by the camera; a reference, so a change applies the next time it is read. */
    const FTNWKCameraComfort& GetComfort() const { return Comfort; }

    UFUNCTION(BlueprintPure, Category = "TNWK|Camera", meta = (DisplayName = "Get Camera Comfort"))
    FTNWKCameraComfort GetComfortCopy() const { return Comfort; }

    /** Sanitises, applies at once and, if asked, writes the user config. */
    UFUNCTION(BlueprintCallable, Category = "TNWK|Camera")
    void SetComfort(const FTNWKCameraComfort& NewComfort, bool bPersist = true);

    /** Fires after every change, the same frame. */
    FTNWKOnCameraComfortChanged OnComfortChanged;

private:
    UPROPERTY(Config)
    FTNWKCameraComfort Comfort;
};
