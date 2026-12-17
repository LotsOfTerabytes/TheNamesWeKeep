// The Names We Keep - unofficial fan concept. Cinematics department (US-CIN-01).
//
// Adapters from the scene director's narrow ports to the real contracts: IStoryState (narrative-systems,
// TNWKStory) and the Cover API (ui-ux, TNWKUI). Kept private so neither module leaks into the Scene API's headers.

#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtrTemplates.h"
#include "Scene/TNWKSceneInterfaces.h"

class UTNWKStorySubsystem;
class UTNWKCoverSubsystem;
class UObject;

/** Reads IStoryState through the game instance's story subsystem. Read-only: never touches the journal write path. */
class FTNWKStoryStateSceneReader final : public ITNWKSceneStoryReader
{
public:
    explicit FTNWKStoryStateSceneReader(UTNWKStorySubsystem* InStory);

    /** A reader for the game instance that owns WorldContext, or null when story state is not ready. */
    static TSharedPtr<ITNWKSceneStoryReader> MakeForWorld(const UObject* WorldContext);

    virtual FName GetCurrentBeat() const override;
    virtual FString GetStoryDate() const override;
    virtual TOptional<FString> GetOutcome(FName Key) const override;
    virtual FName ResolveObject(FName ObjectId) const override;

private:
    TWeakObjectPtr<UTNWKStorySubsystem> Story;
};

/** One cover token from the Cover API, as the scene director's cover gate. */
class FTNWKCoverSceneGate final : public ITNWKSceneCoverGate
{
public:
    FTNWKCoverSceneGate(UTNWKCoverSubsystem* InCover, int32 InTokenId);

    /** A gate for WorldContext's game instance and the given cover token ID, or null if there is no cover subsystem. */
    static TSharedPtr<ITNWKSceneCoverGate> MakeForWorld(const UObject* WorldContext, int32 InTokenId);

    virtual bool IsCoverOpaque() const override;
    virtual bool IsRevealing() const override;
    virtual int32 AddSceneWork(FName WorkName) override;
    virtual void CompleteSceneWork(int32 Handle) override;

private:
    TWeakObjectPtr<UTNWKCoverSubsystem> Cover;
    int32 TokenId = 0;
};
