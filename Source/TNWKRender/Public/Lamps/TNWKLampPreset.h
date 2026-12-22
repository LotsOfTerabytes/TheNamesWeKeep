#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "TNWKLampPreset.generated.h"

/** The lamp library (US-REN-02). Add new kinds before Count. */
UENUM(BlueprintType)
enum class ETNWKLampKind : uint8
{
	/** A kerosene lamp on a table: 1,950 K, 12 cd. */
	KeroseneTable,
	/** A barn lantern on a hook, a post or a wagon: 1,900 K, 4 cd. */
	BarnLantern,
	/** 1,850 K, 1 cd. */
	Candle,
	/** Carbon filament, steady: 2,100 K, 16 cd. The county seat only; Mercy has no electricity. */
	CountySeatBulb,
	/** A lit pane seen from outside: it glows but lights nothing. */
	WindowGlow,
	/** A soft, steady fill for a lamp-lit face. Requested by cinematics; the values stay here. */
	SpeakerFill,
	/** Fire. Refused by the library: the Fire System makes these. */
	StoveGlow,
	FireSource,
	Count UMETA(Hidden)
};

/** When a lamp burns. */
UENUM(BlueprintType)
enum class ETNWKLampHours : uint8
{
	/** From dusk until dawn: lanterns by a door or a path. */
	DuskToDawn,
	/** From dusk until the household sleeps, and again before a dark dawn: windows, table lamps. */
	Evenings,
	Always
};

/** Someone's hand on the lamp, over its hours. */
UENUM(BlueprintType)
enum class ETNWKLampSwitch : uint8
{
	Auto,
	On,
	Off
};

/** One lamp's light. Candela are what such a lamp really gives; TNWKLamps::GetEyeMatch fits them to the eye. */
USTRUCT(BlueprintType)
struct TNWKRENDER_API FTNWKLampValues
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lamp", meta = (ClampMin = "0"))
	float Candela = 0.f;

	/** Warm, but as eyes used to lamplight see it, far below ember. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lamp")
	FLinearColor Colour = FLinearColor(1.f, 0.86f, 0.66f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lamp", meta = (ClampMin = "0", Units = "cm"))
	float Radius = 1400.f;

	/** Size of the flame and glass: larger gives a softer highlight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lamp", meta = (ClampMin = "0", Units = "cm"))
	float SourceRadius = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lamp", meta = (ClampMin = "0", ClampMax = "1"))
	float SpecularScale = 0.6f;

	/** How far the flame wavers either side of steady. Always slower than 1.5 a second. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lamp", meta = (ClampMin = "0", ClampMax = "0.1"))
	float Waver = 0.f;

	/** The glass's own brightness, for the material's Glow parameter. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lamp", meta = (ClampMin = "0"))
	float GlassGlow = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lamp")
	ETNWKLampHours Hours = ETNWKLampHours::DuskToDawn;
};

/** `LP_*`: optional tuned values over the code defaults. */
UCLASS(BlueprintType)
class TNWKRENDER_API UTNWKLampPreset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Lamp")
	FTNWKLampValues Values;
};

/** The rules every lamp follows, without a world. */
namespace TNWKLamps
{
	TNWKRENDER_API const FTNWKLampValues& GetValues(ETNWKLampKind Kind);

	/** True for the kinds only the Fire System may light. */
	TNWKRENDER_API bool IsFire(ETNWKLampKind Kind);

	/**
	 * How much stronger than life a lamp burns on screen. Moonlit nights are exposed far more open than a real camera
	 * would be, so outdoor lamps burn lower to keep their colour; a lamplit room competes with the last of the day.
	 */
	TNWKRENDER_API float GetEyeMatch(bool bIndoors, float SunElevationDeg);

	/**
	 * Whether a lamp burns now. Seed (0 to 1) makes each household a few minutes earlier or later than its neighbour;
	 * heavy cloud brings the evening forward.
	 */
	TNWKRENDER_API bool IsBurning(ETNWKLampHours Hours, float ClockMinutes, float SunElevationDeg, float CloudCover, float Seed);

	/** The waver of a flame around 1. */
	TNWKRENDER_API float GetFlame(float Waver, double Seconds, float Seed);

	/**
	 * `REN.EmberRange`: whether light of this colour on a grey card falls in ember's place in OKLCh (hue 35 to 60,
	 * chroma 0.14 and up). Judged at ember's own luminance; the graded grey-card capture is still to come.
	 */
	TNWKRENDER_API bool IsEmber(const FLinearColor& LightColour);
}
