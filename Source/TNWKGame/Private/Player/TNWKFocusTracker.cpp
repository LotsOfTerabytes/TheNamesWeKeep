#include "Player/TNWKFocusTracker.h"

namespace
{
    FVector Flat(const FVector& V)
    {
        return FVector(V.X, V.Y, 0.0).GetSafeNormal();
    }
}

float FTNWKFocusTracker::Score(const FTNWKFocusCandidate& Candidate, const FTNWKFocusViewer& Viewer, bool bAssist, const FTNWKFocusTuning& Tuning)
{
    const FVector ToTarget = Candidate.Location - Viewer.Location;
    if (FMath::Abs(ToTarget.Z) > Tuning.MaxHeightDelta)
    {
        return -1.0f;
    }

    const float Range = Candidate.Range * (bAssist ? Tuning.AssistRangeScale : 1.0f);
    const float Distance = static_cast<float>(FVector(ToTarget.X, ToTarget.Y, 0.0).Size());
    if (Distance > Range || Range <= KINDA_SMALL_NUMBER)
    {
        return -1.0f;
    }

    const FVector DirToTarget = Distance > 1.0f ? Flat(ToTarget) : Flat(Viewer.Forward);

    // Approach cone: the player must stand on the side the target opens toward.
    const FVector Approach = Flat(Candidate.ApproachForward);
    if (!Approach.IsNearlyZero())
    {
        const float Cone = FMath::Min(180.0f, Candidate.ConeHalfAngleDeg * (bAssist ? Tuning.AssistConeScale : 1.0f));
        if (Cone < 180.0f && Distance > 1.0f)
        {
            const float CosCone = FMath::Cos(FMath::DegreesToRadians(Cone));
            const float ApproachDot = static_cast<float>(FVector::DotProduct(-DirToTarget, Approach));
            if (ApproachDot < CosCone)
            {
                return -1.0f;
            }
        }
    }

    const float CameraDot = static_cast<float>(FVector::DotProduct(Flat(Viewer.CameraForward), DirToTarget));
    if (CameraDot < Tuning.MinCameraDot && Distance > 1.0f)
    {
        return -1.0f;
    }
    const float FacingDot = static_cast<float>(FVector::DotProduct(Flat(Viewer.Forward), DirToTarget));

    return Tuning.WeightDistance * (1.0f - Distance / Range)
        + Tuning.WeightCamera * (0.5f + 0.5f * CameraDot)
        + Tuning.WeightFacing * (0.5f + 0.5f * FacingDot)
        + Tuning.WeightPriority * Candidate.Priority
        + 0.01f; // Valid candidates always score above zero.
}

bool FTNWKFocusTracker::Update(TConstArrayView<FTNWKFocusCandidate> Candidates, const FTNWKFocusViewer& Viewer, bool bAssist, float DeltaSeconds, const FTNWKFocusTuning& Tuning)
{
    uint32 Best = 0;
    float BestScore = 0.0f;
    bool bCurrentValid = false;
    for (const FTNWKFocusCandidate& Candidate : Candidates)
    {
        if (Candidate.Handle == 0)
        {
            continue;
        }
        const float S = Score(Candidate, Viewer, bAssist, Tuning);
        if (S <= 0.0f)
        {
            continue;
        }
        if (Candidate.Handle == Current)
        {
            bCurrentValid = true;
        }
        if (S > BestScore)
        {
            BestScore = S;
            Best = Candidate.Handle;
        }
    }

    const uint32 Previous = Current;
    if (Current == 0 || !bCurrentValid)
    {
        // Gain from none, or lose an invalid focus, at once.
        Current = Best;
        Pending = 0;
        PendingTime = 0.0f;
    }
    else if (Best == Current || Best == 0)
    {
        Pending = 0;
        PendingTime = 0.0f;
    }
    else
    {
        if (Best != Pending)
        {
            Pending = Best;
            PendingTime = 0.0f;
        }
        PendingTime += DeltaSeconds;
        if (PendingTime >= Tuning.HysteresisSeconds - KINDA_SMALL_NUMBER)
        {
            Current = Pending;
            Pending = 0;
            PendingTime = 0.0f;
        }
    }
    return Current != Previous;
}
