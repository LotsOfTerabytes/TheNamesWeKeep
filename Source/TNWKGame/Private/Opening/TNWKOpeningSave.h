// The Names We Keep: unofficial fan concept. What the early playable adds to a save, and when it must not be made.
// The story is the journal; this is only where play was, for US-NAR-03's physical half:
//   physical.player   feet, facing and mount (its reserved fields), on a free day only
//   horse.amos        US-HOR-01's record, with where he stands
//   world.*           the reserved clock, weather and surface records, answered here from the sky and the weather
//   roam.scene        which part of the evening-day-mission round this is, and what need not be shown twice
// A save inside a mission says only that: the mission goes on from its last checkpoint, staged afresh.

#pragma once

#include "CoreMinimal.h"
#include "Save/StoryAutosave.h"
#include "Save/StoryWorldSources.h"

class ATNWKOpeningDirector;

enum class ETNWKOpeningPhase : uint8
{
    /** The title, or between two scenes. Nothing is saved here. */
    None,
    /** The night after a mission, up to lying down. */
    Evening,
    /** A free day. */
    Day,
    Mission
};

struct FTNWKOpeningPlace
{
    struct FStand
    {
        FVector Feet = FVector::ZeroVector;
        float Yaw = 0.0f;
    };

    ETNWKOpeningPhase Phase = ETNWKOpeningPhase::None;
    /** Evenings whose talk by the fire has been heard, and missions whose content notice has been answered. */
    TArray<FName> Firesides;
    TArray<FName> Notices;
    /** Small talk already heard, by first line. */
    TArray<FName> Talks;
    TOptional<FStand> Player;
    bool bRiding = false;
    TOptional<FStand> Horse;

    void Write(FStorySavePhysical& Physical) const;
    /** A save from before autosaves reads as Phase None: the evening after its last mission, as it always was. */
    static FTNWKOpeningPlace Read(const FStorySavePhysical& Physical);
};

/** The opening's side of UTNWKSaveSubsystem. Owned by the opening director, which registers and unregisters it. */
class FTNWKOpeningSaves final : public ISaveContributor, public ISaveBlocker, public IStoryClockSource, public IStoryWeatherSource, public IStorySurfaceSource
{
public:
    explicit FTNWKOpeningSaves(ATNWKOpeningDirector& InDirector) : Director(InDirector) {}

    virtual FString GetSaveContributorName() const override { return TEXT("opening"); }
    virtual void SaveTo(FStorySavePhysical& Physical) override;
    virtual void LoadFrom(const FStorySavePhysical& Physical) override;

    virtual FString GetSaveBlockerName() const override;
    virtual bool IsSaveBlocked() const override;

    virtual void CaptureForSave(FStoryClockRecord& Out) const override;
    virtual void CaptureForSave(FStoryWeatherRecord& Out) const override;
    virtual void CaptureForSave(FStorySurfaceRecord& Out) const override;
    // Kept, not applied: a scene sets its own sky, and a free day takes these once it is staged (RestoreDay).
    virtual void RestoreFromSave(const FStoryClockRecord&) override {}
    virtual void RestoreFromSave(const FStoryWeatherRecord&) override {}
    virtual void RestoreFromSave(const FStorySurfaceRecord&) override {}

    /** What the last load held. */
    FTNWKOpeningPlace Loaded;
    TOptional<FStoryClockRecord> LoadedClock;
    TOptional<FStoryWeatherRecord> LoadedWeather;
    TOptional<FStorySurfaceRecord> LoadedSurface;
    TSharedPtr<FJsonObject> LoadedHorse;

private:
    ATNWKOpeningDirector& Director;
};
