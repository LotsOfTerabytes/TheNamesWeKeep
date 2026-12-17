// The Names We Keep: unofficial fan concept. The conversation director API contract (backlog contracts table).
#pragma once

#include "CoreMinimal.h"
#include "Conversation/TNWKConversationTypes.h"

class UTNWKConversationAsset;

/**
 * The conversation director API for gameplay-missions, cinematics, ai-behaviour, ui-ux and character-animation.
 * Every line in the game is scheduled through this (D-CH-05, DLG-01); nothing posts a voice event directly.
 * Line, subtitle, choice, interruption, resume, end and gaze events are multicast delegates on the implementation.
 * The director never writes story state: `OnChoiceResolved` goes to the mission script, which calls `choose`.
 */
class ITNWKConversationDirector
{
public:
    virtual ~ITNWKConversationDirector() = default;

    /** Returns an invalid handle if the asset is invalid, its start condition fails, or a bark finds a participant claimed. */
    virtual FTNWKConversationHandle StartConversation(const UTNWKConversationAsset* Conversation, const FTNWKConversationStartParams& Params) = 0;

    /** Holds the conversation for this source; a playing line stops at its next phrase mark. */
    virtual bool Interrupt(FTNWKConversationHandle Handle, ETNWKInterruptSource Source) = 0;

    /** Releases this source; with none left the conversation resumes with a bridge line after the resume delay. */
    virtual bool Resume(FTNWKConversationHandle Handle, ETNWKInterruptSource Source) = 0;

    /** Ends the conversation at the next phrase mark. */
    virtual bool Stop(FTNWKConversationHandle Handle) = 0;

    virtual bool GetProgress(FTNWKConversationHandle Handle, FTNWKConversationProgress& OutProgress) const = 0;

    virtual bool SelectChoice(FTNWKConversationHandle Handle, int32 OptionIndex) = 0;

    /**
     * Skipped scenes: moves the conversation to `LineId` without replaying a completed beat or passing a choice,
     * and owes no bridge for what was skipped. Full rules on `FTNWKConversationScheduler::SeekToLine`.
     */
    virtual bool SeekToLine(FTNWKConversationHandle Handle, FName LineId) = 0;

    /**
     * Threat interruption, called by ai-behaviour (DLG-04, the "combat or threat" source). The contract:
     * - `ThreatId` names one threat for its whole life (an encounter, an armed stranger, a fire); use the same ID
     *   for `EndThreat`. Calling `BeginThreat` again with the same ID replaces its participant list.
     * - `Participants` are conversation participant IDs (character IDs such as `amos`, `nell`) the threat is near.
     *   An empty list means every conversation. Only priority classes in the tuning's `ThreatInterruptsClassMask`
     *   are interrupted (Ambient, Companion, Mission and Story by default); scenes and barks play on, so combat
     *   barks (US-AUD-04) still work.
     * - Affected conversations stop at the next phrase mark. Conversations started while the threat is active
     *   start held and wait.
     * - Call `EndThreat` as soon as the threat is gone. Do not wait yourself: the director holds for
     *   `ThreatClearHoldSeconds` (3 s) plus `ResumeDelaySeconds` (0.6 s), then each conversation resumes with its
     *   interrupted speaker's own bridge line. Ending an unknown ID does nothing.
     * - Threats are not saved; end them when the encounter is torn down. Neither call writes story state.
     * Game thread only.
     */
    virtual void BeginThreat(FName ThreatId, const TArray<FName>& Participants) = 0;
    virtual void EndThreat(FName ThreatId) = 0;
};
