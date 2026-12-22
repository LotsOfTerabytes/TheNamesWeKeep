#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Templates/Function.h"
#include "TNWKMissionSetSubsystem.generated.h"

enum class ETNWKMissionSetState : uint8
{
    Unloaded,
    /** In memory, nothing shown. */
    Prefetched,
    /** Asked for; waits for a cover, or until its place can't be seen. */
    Activating,
    Active,
    /** Its mission is over; it goes at the next cover, or unseen. */
    Releasing
};

TNWKWORLD_API const TCHAR* LexToString(ETNWKMissionSetState State);

/** For dressing built in code rather than in a Data Layer. */
struct FTNWKMissionSetHooks
{
    TFunction<void()> OnActivate;
    TFunction<void()> OnRelease;
    /** Where the dressing stands. Given, the set may also come and go while nobody looks. */
    FBox Bounds = FBox(ForceInit);
};

/**
 * Mission sets (US-WLD-04, tier M): dressing named `M_<MissionId>_<Name>` that exists only while its mission runs. The
 * mission script activates and releases it; this owns the life cycle, so a checkpoint restart never doubles a set and
 * a set never outlives its mission. Each set is a runtime Data Layer of the same name, hooks, or both.
 */
UCLASS()
class TNWKWORLD_API UTNWKMissionSetSubsystem final : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    static UTNWKMissionSetSubsystem* Get(const UWorld* World);

    /** Optional: only for sets with hooks. Registering again replaces the hooks. */
    bool RegisterSet(FName SetName, FTNWKMissionSetHooks&& Hooks);

    /** Loads the set's Data Layer ahead of its mission. */
    bool Prefetch(FName SetName);

    /**
     * Brings the set in: at once behind a cover, which waits for it. Refused, naming both missions, unless the set's
     * own mission is running. Asking again, as a checkpoint restart does, changes nothing.
     */
    bool Activate(FName SetName);

    /** Lets the set go at the next cover. */
    void Release(FName SetName);

    /** Releases every set whose mission isn't running. The change policy calls this on story events. */
    void ReleaseFinishedMissions();

    ETNWKMissionSetState GetState(FName SetName) const;
    int32 GetResidentCount() const;

    /** `M_C4_04_WhatCameBack` to `C4_04`; None if it isn't a mission set's name. */
    static FName GetMissionOf(FName SetName);

protected:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
    struct FSet
    {
        ETNWKMissionSetState State = ETNWKMissionSetState::Unloaded;
        FTNWKMissionSetHooks Hooks;
    };

    void SubmitChange(FName SetName, bool bActivate);
    void ApplyActive(FName SetName);
    void ApplyReleased(FName SetName);

    TMap<FName, FSet> Sets;
};
