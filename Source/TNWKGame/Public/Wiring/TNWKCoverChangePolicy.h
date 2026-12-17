#pragma once

#include "CoreMinimal.h"
#include "Cover/TNWKCoverTypes.h"
#include "Templates/SharedPointer.h"
#include "WorldState/TNWKWorldChangePolicy.h"

class UTNWKCoverSubsystem;
class UWorldStateDirector;

/**
 * Proof-of-concept change policy for the World State Director: layer changes go behind the Cover API, so nothing
 * changes in view (D-WS-04). US-WLD-03 owns the real policy (Cover, Out of sight, Prefetch); this replaces only
 * FTNWKLoadOnlyChangePolicy until it lands.
 *
 *  - Load: applied at once (map start or save load, behind the load screen).
 *  - Beat, Date, Debug: BeginFade, AddPendingWork, then apply on the first fully covered frame, CompleteWork, and
 *    the cover reveals (EndCoverWhenReady was called up front). Several submissions before the screen is covered
 *    share one cover; the newest change set wins.
 *  - Outcome (free roam): held. The Director resolves the whole state each time, so the next covered change
 *    includes it. US-WLD-03 adds the out-of-sight path.
 */
class FTNWKCoverChangePolicy final : public IWorldChangePolicy, public TSharedFromThis<FTNWKCoverChangePolicy>
{
public:
    explicit FTNWKCoverChangePolicy(UTNWKCoverSubsystem* InCover);
    virtual ~FTNWKCoverChangePolicy() override;

    /** Subscribes to cover events. Call once the policy is owned by a shared pointer. */
    void Bind();

    virtual void SubmitChangeSet(UWorldStateDirector& InDirector, const FWorldStateChangeSet& ChangeSet) override;

    bool IsWaitingForCover() const { return Pending.IsSet(); }

    /** Work name shown in CoverOverrun logs. */
    static const FName WorkName;

private:
    void HandleCoverEvent(const FTNWKCoverEvent& Event);
    void ApplyPending();

    TWeakObjectPtr<UTNWKCoverSubsystem> Cover;
    TWeakObjectPtr<UWorldStateDirector> Director;
    TOptional<FWorldStateChangeSet> Pending;
    FTNWKCoverToken Token;
    FTNWKCoverWorkHandle Work;
    FDelegateHandle EventHandle;
};
