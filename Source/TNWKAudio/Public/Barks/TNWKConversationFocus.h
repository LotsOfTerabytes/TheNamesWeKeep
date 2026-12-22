// The Names We Keep: unofficial fan concept. Which of several conversations the player is listening to (US-AUD-04, DLG-05).
#pragma once

#include "Containers/ArrayView.h"
#include "Conversation/TNWKConversationTypes.h"
#include "CoreMinimal.h"

/** Run about ten times a second. No world and no allocation. */
class TNWKAUDIO_API FTNWKConversationFocus
{
public:
    struct FTalk
    {
        FTNWKConversationHandle Handle;
        /** Where its voices come from. */
        FVector Location = FVector::ZeroVector;
    };

    /** What an out-of-focus conversation loses. It goes on in place and keeps its own time. */
    static constexpr float BackgroundDb = -9.f;
    static constexpr float BackgroundLowPassHz = 2600.f;
    /** A new focus must be this much better for this long; inside DLG-05's 0.5 s with a tenth of a second to spare. */
    static constexpr float Better = 0.10f;
    static constexpr float HoldSeconds = 0.2f;

    /** Eye and Look are the camera's; Moving is the player's velocity in cm/s. Returns true if the focus moved. */
    bool Update(float DeltaSeconds, const FVector& Eye, const FVector& Look, const FVector& Moving, TConstArrayView<FTalk> Talks);

    /** Invalid with no conversation anywhere. */
    FTNWKConversationHandle GetFocus() const { return Focus; }
    /** For `ui-ux`: background subtitles can be hidden or shown apart (US-UI-02). */
    ETNWKSubtitleChannel GetChannel(FTNWKConversationHandle Handle) const
    {
        return !Focus.IsValid() || Handle == Focus ? ETNWKSubtitleChannel::Focus : ETNWKSubtitleChannel::Background;
    }

    /** 0 to about 1: facing first, then nearness, then walking towards. */
    static float Score(const FVector& Eye, const FVector& Look, const FVector& Moving, const FVector& Talk);

private:
    FTNWKConversationHandle Focus;
    FTNWKConversationHandle Rival;
    float RivalFor = 0.f;
};
