#pragma once

#include "CoreMinimal.h"
#include "Containers/ArrayView.h"

/** One focus candidate as plain data. Handle 0 means none. */
struct TNWKGAME_API FTNWKFocusCandidate
{
    uint32 Handle = 0;
    FVector Location = FVector::ZeroVector;
    /** Approach direction (unit, from the target out toward where the player should stand). Zero accepts any side. */
    FVector ApproachForward = FVector::ZeroVector;
    float ConeHalfAngleDeg = 60.0f;
    float Range = 250.0f;
    float Priority = 0.0f;
};

struct TNWKGAME_API FTNWKFocusViewer
{
    FVector Location = FVector::ZeroVector;
    /** The character's facing (unit). */
    FVector Forward = FVector::ForwardVector;
    /** The camera's forward (unit). */
    FVector CameraForward = FVector::ForwardVector;
};

struct TNWKGAME_API FTNWKFocusTuning
{
    /** A new best candidate must stay best this long before focus moves to it (US-GPL-07: 0.2 s). */
    float HysteresisSeconds = 0.2f;
    /** Assist mode (INT-14) widens cones and range. */
    float AssistConeScale = 1.5f;
    float AssistRangeScale = 1.2f;
    /** Height difference beyond which a target is out of reach (cm). */
    float MaxHeightDelta = 160.0f;
    /** Candidates more than this far behind the camera are ignored (dot of camera forward, ground plane). */
    float MinCameraDot = -0.35f;
    float WeightDistance = 0.45f;
    float WeightCamera = 0.35f;
    float WeightFacing = 0.2f;
    float WeightPriority = 0.1f;
};

/**
 * Chooses the focused candidate with time hysteresis. Pure: no world access, no allocation.
 * Gaining focus from none and losing an invalid focus are immediate; moving between two valid
 * candidates waits HysteresisSeconds, so prompts never flicker between neighbours.
 */
class TNWKGAME_API FTNWKFocusTracker
{
public:
    /** Score of a candidate, or a negative value if it is out of range, out of cone or behind the camera. */
    static float Score(const FTNWKFocusCandidate& Candidate, const FTNWKFocusViewer& Viewer, bool bAssist, const FTNWKFocusTuning& Tuning);

    /** Returns true when the focused handle changed this update. */
    bool Update(TConstArrayView<FTNWKFocusCandidate> Candidates, const FTNWKFocusViewer& Viewer, bool bAssist, float DeltaSeconds, const FTNWKFocusTuning& Tuning);

    uint32 GetCurrent() const { return Current; }
    uint32 GetPending() const { return Pending; }
    void Clear() { Current = 0; Pending = 0; PendingTime = 0.0f; }

private:
    uint32 Current = 0;
    uint32 Pending = 0;
    float PendingTime = 0.0f;
};
