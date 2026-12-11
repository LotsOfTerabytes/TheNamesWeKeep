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

    /** ai-behaviour's threat interruption: empty participants means every conversation a threat may interrupt. */
    virtual void BeginThreat(FName ThreatId, const TArray<FName>& Participants) = 0;
    virtual void EndThreat(FName ThreatId) = 0;
};
