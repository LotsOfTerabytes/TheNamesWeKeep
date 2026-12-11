// The Names We Keep: unofficial fan concept. Original work.

#include "Interaction/TNWKInteractionTypes.h"
#include "TNWKInteractionLog.h"

DEFINE_LOG_CATEGORY(LogTNWKInteraction);
DEFINE_STAT(STAT_TNWKInteractableHolds);
DEFINE_STAT(STAT_TNWKInteractableQueries);

namespace TNWKInteraction
{
    // Tolerance so authored values like 0.3 and 2.0 pass after float round-trips.
    static constexpr float HoldTolerance = 1.0e-4f;

    float ClampHoldSeconds(float Seconds)
    {
        if (!FMath::IsFinite(Seconds))
        {
            return DefaultHoldSeconds;
        }
        return FMath::Clamp(Seconds, MinHoldSeconds, MaxHoldSeconds);
    }

    bool IsHoldInRange(float Seconds)
    {
        return FMath::IsFinite(Seconds)
            && Seconds >= MinHoldSeconds - HoldTolerance
            && Seconds <= MaxHoldSeconds + HoldTolerance;
    }
}

FString FTNWKValidationIssue::ToString() const
{
    return FString::Printf(TEXT("%s %s: %s (%s). Fix: %s"),
        Severity == ETNWKValidationSeverity::Error ? TEXT("Error") : TEXT("Warning"),
        *Rule.ToString(), *Message, *AssetPath, *Fix);
}
