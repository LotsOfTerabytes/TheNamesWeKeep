// The Names We Keep: an unofficial fan concept. Original work.
// US-AI-01 Mercy daily life: one resident's schedule as a data asset.
// The backlog names this asset UTNWKScheduleAsset; the build brief names it UTNWKResidentSchedule. Same thing.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "DailyLife/TNWKDailyLifeTypes.h"
#include "TNWKResidentSchedule.generated.h"

/**
 * A resident's day: blocks of activity by game hour, season and story state, each with a place,
 * interactables from the shared interactable data and a fallback. Resolution is a pure function of
 * this data, the story date, the clock minute and story state (see TNWKScheduleResolver.h).
 */
UCLASS(BlueprintType, meta = (DisplayName = "TNWK Resident Schedule"))
class TNWKAI_API UTNWKResidentSchedule : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Daily Life", meta = (ShowOnlyInnerProperties))
    FTNWKResidentScheduleData Data;

    /** Checks the data and appends one line per problem. Returns true when there are none. Used by validation and lint. */
    bool CheckData(TArray<FText>& OutProblems) const;

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
