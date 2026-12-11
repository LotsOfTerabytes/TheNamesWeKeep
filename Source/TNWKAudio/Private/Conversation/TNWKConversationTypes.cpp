// The Names We Keep: unofficial fan concept.
#include "Conversation/TNWKConversationTypes.h"

FTNWKConversationDirectorTuning::FTNWKConversationDirectorTuning()
{
    // DLG-11: no timed choices in these missions (bible mission IDs).
    UntimedChoiceMissions = { FName(TEXT("C2_05")), FName(TEXT("C6_01")), FName(TEXT("C6_05")) };
    ThreatInterruptsClassMask = TNWKPriorityBit(ETNWKPriorityClass::Ambient)
        | TNWKPriorityBit(ETNWKPriorityClass::Companion)
        | TNWKPriorityBit(ETNWKPriorityClass::Mission)
        | TNWKPriorityBit(ETNWKPriorityClass::Story);
}

bool FTNWKConversationDefinition::Validate(int32 MaxChoiceOptions, FString& OutError) const
{
    if (ConversationId.IsNone())
    {
        OutError = TEXT("no conversation ID");
        return false;
    }
    if (Participants.Num() == 0)
    {
        OutError = TEXT("no participants");
        return false;
    }
    if (Beats.Num() == 0)
    {
        OutError = TEXT("no beats");
        return false;
    }

    for (int32 BeatIndex = 0; BeatIndex < Beats.Num(); ++BeatIndex)
    {
        const FTNWKConversationBeat& Beat = Beats[BeatIndex];
        if (Beat.NextBeat != INDEX_NONE && !Beats.IsValidIndex(Beat.NextBeat))
        {
            OutError = FString::Printf(TEXT("beat %d continues at missing beat %d"), BeatIndex, Beat.NextBeat);
            return false;
        }
        const FTNWKConversationChoice& Choice = Beat.Choice;
        if (Choice.Options.Num() > MaxChoiceOptions)
        {
            OutError = FString::Printf(TEXT("beat %d offers %d options; at most %d are allowed (DLG-11)"),
                BeatIndex, Choice.Options.Num(), MaxChoiceOptions);
            return false;
        }
        if (Choice.Options.Num() > 0 && !Choice.Options.IsValidIndex(Choice.DefaultOption))
        {
            OutError = FString::Printf(TEXT("beat %d has a default option outside its options"), BeatIndex);
            return false;
        }
        for (const FTNWKChoiceOption& Option : Choice.Options)
        {
            if (Option.LineId.IsNone())
            {
                OutError = FString::Printf(TEXT("beat %d has an option without a line"), BeatIndex);
                return false;
            }
            if (Option.ContinueAtBeat != INDEX_NONE && !Beats.IsValidIndex(Option.ContinueAtBeat))
            {
                OutError = FString::Printf(TEXT("beat %d option %s continues at missing beat %d"), BeatIndex,
                    *Option.LineId.ToString(), Option.ContinueAtBeat);
                return false;
            }
        }
    }

    for (const FTNWKBridgePool& Pool : BridgePools)
    {
        if (Pool.Speaker.IsNone() || !Participants.Contains(Pool.Speaker))
        {
            OutError = FString::Printf(TEXT("bridge pool for %s, who is not a participant"), *Pool.Speaker.ToString());
            return false;
        }
    }
    return true;
}
