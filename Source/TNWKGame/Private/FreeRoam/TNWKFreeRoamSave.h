// The Names We Keep: unofficial fan concept. Free roam (US-GPL-08): its slice of the physical save, "roam.known".
// Places found and heard of, how often each small thing was done, and the last safe place. Never story state.

#pragma once

#include "CoreMinimal.h"
#include "FreeRoam/TNWKFreeRoamDirector.h"
#include "Save/StorySaveTypes.h"
#include "UObject/WeakObjectPtrTemplates.h"

class FTNWKFreeRoamSave final : public ISaveContributor
{
public:
    explicit FTNWKFreeRoamSave(UTNWKFreeRoamDirector& InDirector) : Director(&InDirector) {}

    virtual FString GetSaveContributorName() const override { return TEXT("freeroam"); }
    virtual void SaveTo(FStorySavePhysical& Physical) override
    {
        if (const UTNWKFreeRoamDirector* Roam = Director.Get()) { Roam->SaveTo(Physical); }
    }
    virtual void LoadFrom(const FStorySavePhysical& Physical) override
    {
        if (UTNWKFreeRoamDirector* Roam = Director.Get()) { Roam->LoadFrom(Physical); }
    }

private:
    TWeakObjectPtr<UTNWKFreeRoamDirector> Director;
};
