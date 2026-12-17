#pragma once

#include "CoreMinimal.h"
#include "Atmosphere/TNWKAtmosphereSources.h"

class UTNWKStorySubsystem;

/**
 * REN-01's story date source over the narrative core (US-NAR-01's IStoryState through UTNWKStorySubsystem).
 * Lives in TNWKGame so TNWKStory and TNWKRender never depend on each other. Read every Atmosphere Director tick;
 * no allocation.
 */
class FTNWKStoryDateAdapter final : public ITNWKStoryDateSource
{
public:
    explicit FTNWKStoryDateAdapter(UTNWKStorySubsystem* InStory);

    virtual bool GetStoryDate(FTNWKAtmosphereDate& OutDate) const override;
    virtual FName GetCurrentMissionId() const override;

private:
    TWeakObjectPtr<UTNWKStorySubsystem> Story;
};
