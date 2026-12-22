// The Names We Keep: unofficial fan concept.
#include "Barks/TNWKConversationFocus.h"

float FTNWKConversationFocus::Score(const FVector& Eye, const FVector& Look, const FVector& Moving, const FVector& Talk)
{
    const FVector To = Talk - Eye;
    const FVector Way = To.GetSafeNormal();
    const float Facing = 0.5f + 0.5f * static_cast<float>(FVector::DotProduct(Look.GetSafeNormal(), Way));
    const float Near = 1.f / (1.f + FMath::Square(static_cast<float>(To.Size()) / 500.f));
    const float Towards = FMath::Clamp(static_cast<float>(FVector::DotProduct(Moving, Way)) / 300.f, 0.f, 1.f);
    return 0.6f * Facing * Facing + 0.3f * Near + 0.1f * Towards;
}

bool FTNWKConversationFocus::Update(float DeltaSeconds, const FVector& Eye, const FVector& Look, const FVector& Moving, TConstArrayView<FTalk> Talks)
{
    FTNWKConversationHandle Best;
    float BestScore = -1.f;
    float FocusScore = -1.f;
    for (const FTalk& Talk : Talks)
    {
        const float Value = Score(Eye, Look, Moving, Talk.Location);
        if (Talk.Handle == Focus) { FocusScore = Value; }
        if (Value > BestScore)
        {
            BestScore = Value;
            Best = Talk.Handle;
        }
    }
    if (Best == Focus)
    {
        RivalFor = 0.f;
        Rival = FTNWKConversationHandle();
        return false;
    }
    // The one being listened to has ended, or there was none: take the best at once.
    bool bMove = FocusScore < 0.f;
    if (!bMove && BestScore > FocusScore + Better)
    {
        RivalFor = Best == Rival ? RivalFor + DeltaSeconds : 0.f;
        Rival = Best;
        bMove = RivalFor >= HoldSeconds;
    }
    else if (!bMove)
    {
        RivalFor = 0.f;
        Rival = FTNWKConversationHandle();
    }
    if (bMove)
    {
        Focus = Best;
        RivalFor = 0.f;
        Rival = FTNWKConversationHandle();
    }
    return bMove;
}
