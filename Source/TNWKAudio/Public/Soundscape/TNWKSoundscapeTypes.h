// The Names We Keep: unofficial fan concept. What the outdoor ambience may know about the world (US-AUD-01).
#pragma once

#include "CoreMinimal.h"
#include "Music/TNWKMusicTypes.h"
#include "TNWKSoundscapeTypes.generated.h"

/** The parts of the outdoors. The first five never stop; the rest are single calls, near or far. */
UENUM(BlueprintType)
enum class ETNWKSoundLayer : uint8
{
    Wind,
    /** Rain on open ground. */
    Rain,
    /** Rain on the roof over the player's head. */
    RainRoof,
    Creek,
    /** The dry buzz of a hot day. */
    Insects,
    Crickets,
    Songbirds,
    Raven,
    Owl,
    Coyote,
    Count UMETA(Hidden)
};

/** Everything the soundscape reads. All of it comes from the clock, the season, the weather and where the player is. */
USTRUCT(BlueprintType)
struct TNWKAUDIO_API FTNWKSoundscapeContext
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Soundscape")
    ETNWKSoundPlace Place = ETNWKSoundPlace::Mercy;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Soundscape")
    ETNWKSoundSeason Season = ETNWKSoundSeason::Spring;

    /** Story clock, 0 to 24. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Soundscape")
    float Hour = 12.f;

    /** 0 to 1 each. `SetWeather` fills in all three. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Soundscape")
    float Wind = 0.25f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Soundscape")
    float Rain = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Soundscape")
    float Snow = 0.f;

    /** To the nearest running water, in centimetres. Below 0: not known, and only `Creek` has water. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Soundscape")
    float WaterDistanceCm = -1.f;

    /** Behind a cover the change is quick, so it is over before the world is seen again (D-WS-04). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Soundscape")
    bool bCovered = false;

    /** Takes the Atmosphere Director's weather by its value's name (`Clear`, `Rain`, ...). False if it isn't known. */
    bool SetWeather(FName Weather);
};
