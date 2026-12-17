// The Names We Keep - unofficial fan concept. Cinematics department (US-CIN-01). Test-only fakes.

#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Scene/TNWKSceneInterfaces.h"

/** A fake IStoryState slice: outcomes and object variants set by the test. */
class FTNWKFakeSceneStory final : public ITNWKSceneStoryReader
{
public:
    FName Beat = TEXT("C2_01");
    FString Date = TEXT("1903-06-14");
    TMap<FName, FString> Outcomes;
    TMap<FName, FName> Objects;
    mutable int32 Reads = 0;

    virtual FName GetCurrentBeat() const override { ++Reads; return Beat; }
    virtual FString GetStoryDate() const override { ++Reads; return Date; }
    virtual TOptional<FString> GetOutcome(FName Key) const override
    {
        ++Reads;
        const FString* Found = Outcomes.Find(Key);
        return Found ? TOptional<FString>(*Found) : TOptional<FString>();
    }
    virtual FName ResolveObject(FName ObjectId) const override
    {
        ++Reads;
        const FName* Found = Objects.Find(ObjectId);
        return Found ? *Found : NAME_None;
    }
};

#endif
