// The Names We Keep: an unofficial fan concept. Original work.
// US-AI-04 Valley wildlife: the species table. The built-in rows stand until an asset replaces them.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Wildlife/TNWKWildlifeTypes.h"
#include "TNWKWildlifeTable.generated.h"

UCLASS(BlueprintType)
class TNWKAI_API UTNWKWildlifeTable : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    /** At most 24 rows. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wildlife", meta = (TitleProperty = "SpeciesId"))
    TArray<FTNWKWildlifeSpecies> Species;
};

namespace TNWK::Wildlife
{
    /** The rows for M2: mule deer, pronghorn, jackrabbit, coyote, mountain lion, magpie, crow, hawk, ducks, fish. */
    TNWKAI_API TArray<FTNWKWildlifeSpecies> DefaultSpecies();

    /** Dawn and dusk move with the season. */
    TNWKAI_API ETNWKWildlifeDayPart DayPartFor(ETNWKSeason Season, float MinuteOfDay);

    /** How likely a species is to be met now, before habitat: season x hour x weather. 0 when it is not here. */
    TNWKAI_API float Presence(const FTNWKWildlifeSpecies& Species, ETNWKSeason Season, float MinuteOfDay, float SnowCover, float WeatherActivity);
}
