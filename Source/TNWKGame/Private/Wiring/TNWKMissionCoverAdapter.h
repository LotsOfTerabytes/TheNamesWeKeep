// The Names We Keep: unofficial fan concept. ITNWKCoverService (the mission toolkit) answered by the Cover API (US-UI-04).

#pragma once

#include "CoreMinimal.h"
#include "Cover/TNWKCoverTypes.h"
#include "Script/TNWKMissionServices.h"
#include "Templates/SharedPointer.h"

class UTNWKCoverSubsystem;

class FTNWKMissionCoverAdapter final : public ITNWKCoverService, public TSharedFromThis<FTNWKMissionCoverAdapter>
{
public:
    /** CardFor chooses what a cover shows, by the director's reason (MissionStart, MissionEnd, MissionRestart, MissionAbandon). */
    FTNWKMissionCoverAdapter(UTNWKCoverSubsystem* InCover, TFunction<FTNWKCoverCard(FName)> InCardFor);
    virtual ~FTNWKMissionCoverAdapter() override;

    /** Call once after MakeShared. */
    void Bind();

    virtual FName BeginCover(FName Reason, TFunction<void()> OnCovered) override;
    virtual bool IsCovered() const override;
    virtual void AddPendingWork(FName WorkToken) override;
    virtual void CompleteWork(FName WorkToken) override;
    virtual void EndCoverWhenReady(FName CoverToken) override;

private:
    void HandleCoverEvent(const FTNWKCoverEvent& Event);

    TWeakObjectPtr<UTNWKCoverSubsystem> Cover;
    TFunction<FTNWKCoverCard(FName)> CardFor;
    FDelegateHandle EventHandle;
    TMap<FName, FTNWKCoverToken> Tokens;
    TMap<int32, TFunction<void()>> Waiting;
    TMap<FName, FTNWKCoverWorkHandle> Works;
    FTNWKCoverToken Latest;
};
