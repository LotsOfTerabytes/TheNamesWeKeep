#pragma once

#include "CoreMinimal.h"
#include "Seasons/TNWKSeasonSchedule.h"
#include "Subsystems/WorldSubsystem.h"
#include "TNWKSeasonController.generated.h"

class ITNWKSeasonLayerSource;

DECLARE_MULTICAST_DELEGATE_OneParam(FTNWKOnSeasonChanged, const FTNWKSeasonState& /*Season*/);

/**
 * The Season Controller (US-WLD-05): the season follows the story date and nothing else, and changes only under cover.
 *
 * UTNWKWorldChangeSubsystem forwards the date and the running mission. A new season waits for the next cover, then
 * goes out in one step: the Atmosphere Director's season profile (it writes `MPC_World`), the `S_*` Data Layers, and
 * OnSeasonChanged, on which grey-box sets recolour from GetPalette. Never saved: it is derived from the date.
 */
UCLASS()
class TNWKWORLD_API UTNWKSeasonController final : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    static UTNWKSeasonController* Get(const UWorld* World);

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    /** bAtLoad publishes at once: the load screen is up. The first call always does. */
    void SetStory(const FDateTime& Date, FName RunningMission, bool bAtLoad = false);

    /** The season on screen. Before any story date arrives, the season of the calendar's start date. */
    const FTNWKSeasonState& GetSeason() const { return Published; }
    const FTNWKSeasonPalette& GetPalette() const { return Published.Palette; }
    const FDateTime& GetStoryDate() const { return StoryDate; }

    /** The story has reached another season and it waits for a cover. */
    bool IsChangePending() const { return bHasPublished && !Target.LooksLike(Published); }

    /** The World State Director's season source; it reports the season on screen. */
    TSharedRef<ITNWKSeasonLayerSource> MakeLayerSource();

    /** Broadcast under cover, or at load. */
    FTNWKOnSeasonChanged OnSeasonChanged;

protected:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
    void Publish(bool bAtLoad);
    void PushProfile();
    void ApplySeasonLayers();

    FDateTime StoryDate;
    FTNWKSeasonState Target;
    FTNWKSeasonState Published;
    bool bHasPublished = false;

    /** The transient UTNWKSeasonProfile handed to the Atmosphere Director. */
    UPROPERTY(Transient)
    TObjectPtr<UObject> Profile;
};
