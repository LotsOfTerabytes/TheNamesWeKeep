// The Names We Keep: unofficial fan concept. What the music may know about the game, and nothing else (US-AUD-05).
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "TNWKMusicTypes.generated.h"

/** Where the player is, for music and ambience. A new place is a new value here plus a data row. */
UENUM(BlueprintType)
enum class ETNWKSoundPlace : uint8
{
    /** The yard and houses of Mercy. */
    Mercy,
    /** Open country and roads. */
    Valley,
    /** By running water. */
    Creek,
    /** Riggs Station, the county seat and other working towns. */
    Town,
    /** Inside a building; the outside is heard through the walls. */
    Interior,
    /** Black Creek, 1891 (P02 and the C2_01 insert). */
    Memory1891,
    Count UMETA(Hidden)
};

UENUM(BlueprintType)
enum class ETNWKSoundSeason : uint8
{
    Spring,
    Summer,
    Autumn,
    Winter
};

/** What the player is doing. */
UENUM(BlueprintType)
enum class ETNWKMusicActivity : uint8
{
    OnFoot,
    Riding,
    Working,
    /** Sitting down with people: supper, the campfire. */
    AtTheTable,
    /** Somebody means harm. */
    UnderThreat
};

/** Music states (US-AUD-01, completed by US-AUD-05). */
UENUM(BlueprintType)
enum class ETNWKMusicState : uint8
{
    Silence,
    Explore,
    Ride,
    Work,
    Supper,
    NightFire,
    Tension,
    Danger,
    Memory1891,
    /** An authored hold: nothing plays, and nothing starts. */
    Hold,
    Count UMETA(Hidden)
};

/**
 * Everything the music director reads. It has no choice, outcome, fact, conduct or bond field on purpose: music
 * never tells the player that a choice was right (US-AUD-05 criterion 1). Do not add one.
 */
USTRUCT(BlueprintType)
struct TNWKAUDIO_API FTNWKMusicContext
{
    GENERATED_BODY()

    /** The bible's mission ID while one runs, else None for free roam. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Music")
    FName Mission;

    /** The mission record's stage (`ride`, `supper`), or None. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Music")
    FName Stage;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Music")
    ETNWKSoundPlace Place = ETNWKSoundPlace::Mercy;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Music")
    ETNWKSoundSeason Season = ETNWKSoundSeason::Spring;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Music")
    ETNWKMusicActivity Activity = ETNWKMusicActivity::OnFoot;

    /** Story clock, 0 to 24. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Music")
    float Hour = 12.f;

    /** The horse's ground speed in metres a second while riding. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Music")
    float RideSpeed = 0.f;

    /** A cover (chapter card, fade, sleep) hides the world. Nothing scores a card. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Music")
    bool bCovered = false;
};

/** One authored override: this stage of this mission has this state. */
USTRUCT(BlueprintType)
struct TNWKAUDIO_API FTNWKMissionMusicRow
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Music")
    FName Mission;

    /** None covers every stage of the mission that has no row of its own. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Music")
    FName Stage;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Music")
    ETNWKMusicState State = ETNWKMusicState::Silence;
};

/** Optional `DA_MissionMusic`: rows here win over the ones in code. */
UCLASS(BlueprintType)
class TNWKAUDIO_API UTNWKMissionMusicAsset : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Music")
    TArray<FTNWKMissionMusicRow> Rows;
};
